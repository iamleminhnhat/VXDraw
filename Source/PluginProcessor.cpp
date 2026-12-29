#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

#if VXDRAW_HAS_ARA
VXDrawARAPlaybackRenderer::VXDrawARAPlaybackRenderer (juce::ARAPlaybackRendererHostProxy* hostProxy,
                                                      VXDrawAudioProcessor& ownerProcessor) noexcept
    : juce::ARAPlaybackRenderer (hostProxy)
    , processor (ownerProcessor)
{
}

bool VXDrawARAPlaybackRenderer::processBlock (juce::AudioBuffer<float>& buffer,
                                              juce::AudioProcessor::Realtime realtime,
                                              const juce::AudioPlayHead::PositionInfo& positionInfo) noexcept
{
    if (positionInfo.getBpm().hasValue())
        processor.currentBpm.store (std::max (1.0, *positionInfo.getBpm()), std::memory_order_release);

    if (positionInfo.getPpqPosition().hasValue())
        processor.currentPlayheadBeat.store (static_cast<float> (*positionInfo.getPpqPosition()),
                                             std::memory_order_release);

    return juce::ARAPlaybackRenderer::processBlock (buffer, realtime, positionInfo);
}
#endif

VXDrawAudioProcessor::VXDrawAudioProcessor()
    : AudioProcessor (BusesProperties()
        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
}

VXDrawAudioProcessor::~VXDrawAudioProcessor() {}

float VXDrawAudioProcessor::getActiveLoopBeats() const
{
    if (vocalBuffer.hasAudio())
        return std::max (1.0f, vocalBuffer.getDurationBeats());

    return kLoopBeats;
}

bool VXDrawAudioProcessor::isAraActive() const
{
#if VXDRAW_HAS_ARA
    return isBoundToARA();
#else
    return false;
#endif
}

void VXDrawAudioProcessor::syncAraBindingOnPrepare()
{
#if VXDRAW_HAS_ARA
    if (! isBoundToARA())
        return;

    prepareToPlayForARA (currentSampleRate, currentBlockSize, getLatencySamples());

    std::lock_guard<std::mutex> lock (pendingAraMutex);
    if (hasPendingAraAudio)
        araAudioDirty.store (true, std::memory_order_release);
#endif
}

void VXDrawAudioProcessor::pushAraAudioBuffer (const float* left, const float* right,
                                                 int64_t numSamples, double sampleRate,
                                                 const juce::String& sourceName)
{
    if (left == nullptr || numSamples <= 0 || sampleRate <= 0.0)
        return;

    const float* srcR = (right != nullptr) ? right : left;
    const size_t n = static_cast<size_t> (numSamples);

    {
        std::lock_guard<std::mutex> lock (pendingAraMutex);
        pendingAraL.assign (left, left + n);
        pendingAraR.assign (srcR, srcR + n);
        pendingAraSampleRate = sampleRate;
        pendingAraName = sourceName.isNotEmpty() ? sourceName : "ARA Track Audio";
        hasPendingAraAudio = true;
    }

    araAudioDirty.store (true, std::memory_order_release);
}

bool VXDrawAudioProcessor::tryLoadFromAraTrack()
{
    std::vector<float> localL;
    std::vector<float> localR;
    double localSr = 44100.0;
    juce::String localName;

    {
        std::lock_guard<std::mutex> lock (pendingAraMutex);
        if (! hasPendingAraAudio || pendingAraL.empty())
            return false;

        localL = pendingAraL;
        localR = pendingAraR;
        localSr = pendingAraSampleRate;
        localName = pendingAraName;
        hasPendingAraAudio = false;
    }

    const double bpm = currentBpm.load (std::memory_order_acquire);
    return vocalBuffer.loadFromSamples (localL.data(), localR.data(),
                                        static_cast<int64_t> (localL.size()),
                                        localSr, localName, bpm);
}

bool VXDrawAudioProcessor::renderAraSourceBlock (juce::AudioBuffer<float>& buffer,
                                                 int numChannels,
                                                 int numSamples)
{
#if VXDRAW_HAS_ARA
    const auto renderers = getPlaybackRenderers();
    if (! renderers.empty())
    {
        juce::AudioPlayHead::PositionInfo posInfo;
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
                posInfo = *pos;

        const auto realtime = isNonRealtime() ? Realtime::no : Realtime::yes;
        bool renderedAny = false;
        for (auto* r : renderers)
            if (r != nullptr && r->processBlock (buffer, realtime, posInfo))
                renderedAny = true;

        if (renderedAny)
            return true;
    }

    std::lock_guard<std::mutex> lock (pendingAraMutex);
    if (pendingAraL.empty())
        return false;

    const double bpm = std::max (1.0, currentBpm.load (std::memory_order_acquire));
    const double sr  = pendingAraSampleRate > 0.0 ? pendingAraSampleRate : currentSampleRate;
    const double samplesPerBeat = (sr * 60.0) / bpm;
    const double startBeat = static_cast<double> (currentPlayheadBeat.load (std::memory_order_acquire));
    const size_t total = pendingAraL.size();

    auto* left  = buffer.getWritePointer (0);
    auto* right = numChannels > 1 ? buffer.getWritePointer (1) : nullptr;

    for (int i = 0; i < numSamples; ++i)
    {
        const double samplePos = (startBeat + i * (bpm / 60.0) / std::max (1.0, currentSampleRate)) * samplesPerBeat;
        const size_t idx = static_cast<size_t> (std::fmod (std::max (0.0, samplePos), static_cast<double> (total)));
        left[i] = pendingAraL[idx];
        if (right != nullptr)
            right[i] = pendingAraR.empty() ? pendingAraL[idx] : pendingAraR[idx];
    }
    return true;
#else
    juce::ignoreUnused (buffer, numChannels, numSamples);
    return false;
#endif
}

void VXDrawAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    currentBlockSize  = samplesPerBlock > 0 ? samplesPerBlock : 512;

    vocalBuffer.prepare (currentSampleRate);
    phoneEffect.prepare (currentSampleRate, currentBlockSize);
    stutterEffect.prepare (currentSampleRate);
    reverseEffect.prepare (currentSampleRate);
    throwEffect.prepare (currentSampleRate);

    syncAraBindingOnPrepare();
}

void VXDrawAudioProcessor::releaseResources() {}

bool VXDrawAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    return layouts.getMainOutputChannelSet() == layouts.getMainInputChannelSet();
}

void VXDrawAudioProcessor::sanitizeBuffer (juce::AudioBuffer<float>& buffer,
                                           int numChannels,
                                           int numSamples) noexcept
{
    const int channelsToCheck = std::min (numChannels, buffer.getNumChannels());

    for (int ch = 0; ch < channelsToCheck; ++ch)
    {
        auto* data = buffer.getWritePointer (ch);
        if (data == nullptr)
            continue;

        for (int i = 0; i < numSamples; ++i)
        {
            const float s = data[i];
            if (! std::isfinite (s))
                data[i] = 0.0f;
        }
    }
}

void VXDrawAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples  = buffer.getNumSamples();
    const int totalOut    = getTotalNumOutputChannels();
    const int totalIn     = getTotalNumInputChannels();
    const int numChannels = std::min (totalOut, buffer.getNumChannels());
    const int numInputCh  = std::min (totalIn, buffer.getNumChannels());

    if (numSamples <= 0 || numChannels <= 0)
        return;

    for (int i = numInputCh; i < numChannels; ++i)
        buffer.clear (i, 0, numSamples);

    const bool araBound = isAraActive();
    if (araBound)
        renderAraSourceBlock (buffer, numChannels, numSamples);

    if (isPluginBypassed.load (std::memory_order_acquire) || (! araBound && numInputCh <= 0))
    {
        sanitizeBuffer (buffer, numChannels, numSamples);
        return;
    }

    const float loopBeats = getActiveLoopBeats();
    double bpm = currentBpm.load (std::memory_order_acquire);
    double beatPos = static_cast<double> (currentPlayheadBeat.load (std::memory_order_acquire));

    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (pos->getBpm().hasValue())
            {
                bpm = std::max (1.0, *pos->getBpm());
                currentBpm.store (bpm, std::memory_order_release);
            }

            if (pos->getPpqPosition().hasValue())
                beatPos = std::fmod (std::max (0.0, *pos->getPpqPosition()), static_cast<double> (loopBeats));
        }
    }

    const double sr = currentSampleRate > 0.0 ? currentSampleRate : 44100.0;
    const double beatsPerSample = (bpm / 60.0) / sr;

    auto* left  = buffer.getWritePointer (0);
    auto* right = numChannels > 1 ? buffer.getWritePointer (1) : left;

    if (left == nullptr)
        return;

    const bool unlocked = vocalBuffer.canUseEffects();

    for (int i = 0; i < numSamples; ++i)
    {
        const float curBeat = static_cast<float> (
            std::fmod (beatPos + i * beatsPerSample, static_cast<double> (loopBeats)));

        const float dryL = left[i];
        const float dryR = right[i];

        float outL = dryL;
        float outR = dryR;

        if (unlocked)
        {
            const EffectType fx = regionStore.getEffectAt (curBeat);

            stutterEffect.pushSample (dryL, dryR);
            reverseEffect.pushSample (dryL, dryR);

            phoneEffect.processSample   (outL, outR, fx == EffectType::Phone);
            stutterEffect.processSample (outL, outR, fx == EffectType::Stutter, bpm);
            reverseEffect.processSample (outL, outR, fx == EffectType::Reverse);
            throwEffect.processSample   (dryL, dryR, outL, outR, fx == EffectType::Throw, bpm);
        }

        left[i] = outL;
        if (numChannels > 1)
            right[i] = outR;
    }

    sanitizeBuffer (buffer, numChannels, numSamples);

    const float nextBeat = static_cast<float> (
        std::fmod (beatPos + numSamples * beatsPerSample, static_cast<double> (loopBeats)));
    currentPlayheadBeat.store (nextBeat, std::memory_order_release);
}

juce::AudioProcessorEditor* VXDrawAudioProcessor::createEditor()
{
    return new VXDrawAudioProcessorEditor (*this);
}

void VXDrawAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree state ("VXDrawState");
    state.setProperty ("bypassed", getBypassed(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void VXDrawAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (data == nullptr || sizeInBytes <= 0)
        return;

    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        auto state = juce::ValueTree::fromXml (*xml);
        if (state.isValid())
            setBypassed (static_cast<bool> (state.getProperty ("bypassed", false)));
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VXDrawAudioProcessor();
}