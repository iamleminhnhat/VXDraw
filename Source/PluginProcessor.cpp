#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

VXDrawAudioProcessor::VXDrawAudioProcessor()
    : AudioProcessor (BusesProperties()
        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
}

VXDrawAudioProcessor::~VXDrawAudioProcessor() {}

vxdraw::EffectType VXDrawAudioProcessor::toInspectorType (EffectType type) noexcept
{
    switch (type)
    {
        case EffectType::Phone:   return vxdraw::EffectType::Phone;
        case EffectType::Stutter: return vxdraw::EffectType::Stutter;
        case EffectType::Reverse: return vxdraw::EffectType::Reverse;
        case EffectType::Throw:   return vxdraw::EffectType::Throw;
        case EffectType::Tape:    return vxdraw::EffectType::Tape;
        case EffectType::Demon:   return vxdraw::EffectType::Demon;
        case EffectType::Doubler: return vxdraw::EffectType::Doubler;
        default:                  return vxdraw::EffectType::Phone;
    }
}

float VXDrawAudioProcessor::getActiveLoopBeats() const
{
    if (vocalBuffer.hasAudio())
        return std::max (1.0f, vocalBuffer.getDurationBeats());

    return kLoopBeats;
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
    tapeEffect.prepare (currentSampleRate);
    demonEffect.prepare (currentSampleRate);
    doublerEffect.prepare (currentSampleRate);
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

    if (isPluginBypassed.load (std::memory_order_acquire) || numInputCh <= 0)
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
    const bool soloWet  = isWetSolo.load (std::memory_order_acquire);
    const float outGain = juce::Decibels::decibelsToGain (
        std::clamp (outputGainDb.load (std::memory_order_acquire), -24.0f, 12.0f));

    std::array<vxdraw::EffectInspectorPanel::EffectStateSnapshot, 7> snapCopy {};
    {
        const juce::ScopedLock sl (inspectorStateLock);
        snapCopy = inspectorStates;
    }

    const auto sPhone   = snapCopy[static_cast<size_t> (vxdraw::EffectType::Phone)];
    const auto sStutter = snapCopy[static_cast<size_t> (vxdraw::EffectType::Stutter)];
    const auto sReverse = snapCopy[static_cast<size_t> (vxdraw::EffectType::Reverse)];
    const auto sThrow   = snapCopy[static_cast<size_t> (vxdraw::EffectType::Throw)];
    const auto sTape    = snapCopy[static_cast<size_t> (vxdraw::EffectType::Tape)];
    const auto sDemon   = snapCopy[static_cast<size_t> (vxdraw::EffectType::Demon)];
    const auto sDoubler = snapCopy[static_cast<size_t> (vxdraw::EffectType::Doubler)];

    phoneEffect.setParameters   (sPhone.primaryValue, sPhone.bottomValues[0], sPhone.bottomValues[1], sPhone.bottomValues[2], sPhone.bypassed);
    stutterEffect.setParameters (sStutter.divIndex, sStutter.primaryValue, sStutter.bottomValues[0], sStutter.bottomValues[1], sStutter.bottomValues[2], sStutter.bypassed);
    reverseEffect.setParameters (sReverse.divIndex, sReverse.primaryValue, sReverse.bottomValues[0], sReverse.bottomValues[1], sReverse.bottomValues[2], sReverse.bypassed);
    throwEffect.setParameters   (sThrow.divIndex,   sThrow.primaryValue,   sThrow.bottomValues[0],   sThrow.bottomValues[1],   sThrow.bottomValues[2],   sThrow.bypassed);
    tapeEffect.setParameters    (sTape.divIndex,    sTape.primaryValue,    sTape.bottomValues[0],    sTape.bottomValues[1],    sTape.bottomValues[2],    sTape.bypassed);
    demonEffect.setParameters   (sDemon.divIndex,   sDemon.primaryValue,   sDemon.bottomValues[0],   sDemon.bottomValues[1],   sDemon.bottomValues[2],   sDemon.bypassed);
    doublerEffect.setParameters (sDoubler.divIndex, sDoubler.primaryValue, sDoubler.bottomValues[0], sDoubler.bottomValues[1], sDoubler.bottomValues[2], sDoubler.bypassed);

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
            const auto ev = regionStore.evaluateAt (curBeat);
            const auto fxType = toInspectorType (ev.type);
            const auto& fxSnap = snapCopy[static_cast<size_t> (fxType)];
            const bool activeEffectBypassed = (ev.type == EffectType::None) || fxSnap.bypassed;

            stutterEffect.pushSample (dryL, dryR);
            reverseEffect.pushSample (dryL, dryR);

            float fxL = dryL;
            float fxR = dryR;

            const bool runPhone   = (ev.type == EffectType::Phone   && ! sPhone.bypassed);
            const bool runStutter = (ev.type == EffectType::Stutter && ! sStutter.bypassed);
            const bool runReverse = (ev.type == EffectType::Reverse && ! sReverse.bypassed);
            const bool runThrow   = (ev.type == EffectType::Throw   && ! sThrow.bypassed);
            const bool runTape    = (ev.type == EffectType::Tape    && ! sTape.bypassed);
            const bool runDemon   = (ev.type == EffectType::Demon   && ! sDemon.bypassed);
            const bool runDoubler = (ev.type == EffectType::Doubler && ! sDoubler.bypassed);

            phoneEffect.processSample   (fxL, fxR, runPhone);
            stutterEffect.processSample (fxL, fxR, runStutter, bpm);
            reverseEffect.processSample (fxL, fxR, runReverse);

            if (ev.type == EffectType::Throw)
            {
                fxL = 0.0f;
                fxR = 0.0f;
            }
            throwEffect.processSample   (dryL, dryR, fxL, fxR, runThrow, bpm);

            tapeEffect.processSample    (fxL, fxR, runTape, bpm);
            demonEffect.processSample   (fxL, fxR, runDemon);
            doublerEffect.processSample (fxL, fxR, runDoubler);

            const float mix = std::clamp (ev.wetMix, 0.0f, 1.0f);
            if (! activeEffectBypassed && mix > 0.0f)
            {
                if (soloWet)
                {
                    outL = fxL * mix;
                    outR = fxR * mix;
                }
                else
                {
                    const float dryGain = ev.layerWithDry ? std::max (0.35f, 1.0f - mix * 0.65f)
                                                          : (1.0f - mix);
                    outL = dryL * dryGain + fxL * mix;
                    outR = dryR * dryGain + fxR * mix;
                }
            }
            else if (soloWet)
            {
                outL = 0.0f;
                outR = 0.0f;
            }
        }

        left[i] = outL * outGain;
        if (numChannels > 1)
            right[i] = outR * outGain;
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
    state.setProperty ("wetSolo", getWetSolo(), nullptr);
    state.setProperty ("outputGainDb", getOutputGainDb(), nullptr);

    juce::ValueTree regionsTree ("Regions");
    const auto& allRegions = regionStore.getAll();
    for (int i = 0; i < RegionStore::kMaxRegions; ++i)
    {
        const auto& r = allRegions[static_cast<size_t> (i)];
        if (! r.active)
            continue;

        juce::ValueTree node ("Region");
        node.setProperty ("index", i, nullptr);
        node.setProperty ("type", static_cast<int> (r.type), nullptr);
        node.setProperty ("startBeat", r.startBeat, nullptr);
        node.setProperty ("endBeat", r.endBeat, nullptr);
        node.setProperty ("curveShape", static_cast<int> (r.curveShape), nullptr);
        node.setProperty ("curveAmount", r.curveAmount, nullptr);
        node.setProperty ("fadeInBeats", r.fadeInBeats, nullptr);
        node.setProperty ("fadeOutBeats", r.fadeOutBeats, nullptr);
        node.setProperty ("wetMix", r.wetMix, nullptr);
        node.setProperty ("layerWithDry", r.layerWithDry, nullptr);
        regionsTree.addChild (node, -1, nullptr);
    }

    state.addChild (regionsTree, -1, nullptr);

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
        if (! state.isValid())
            return;

        setBypassed (static_cast<bool> (state.getProperty ("bypassed", false)));
        setWetSolo (static_cast<bool> (state.getProperty ("wetSolo", false)));
        setOutputGainDb (static_cast<float> (state.getProperty ("outputGainDb", 0.0)));

        regionStore.clear();
        const auto regionsTree = state.getChildWithName ("Regions");
        if (regionsTree.isValid())
        {
            const float loopBeats = getActiveLoopBeats();
            for (int i = 0; i < regionsTree.getNumChildren(); ++i)
            {
                const auto node = regionsTree.getChild (i);
                const auto type = static_cast<EffectType> (static_cast<int> (node.getProperty ("type", 0)));
                const float startBeat = static_cast<float> (node.getProperty ("startBeat", 0.0));
                const float endBeat   = static_cast<float> (node.getProperty ("endBeat", 1.0));

                const int idx = regionStore.add (startBeat, endBeat, type, loopBeats);
                if (idx >= 0)
                {
                    const auto shape      = static_cast<CurveShape> (static_cast<int> (node.getProperty ("curveShape", 3)));
                    const float amount    = static_cast<float> (node.getProperty ("curveAmount", 0.5));
                    const float fadeIn    = static_cast<float> (node.getProperty ("fadeInBeats", 0.125));
                    const float fadeOut   = static_cast<float> (node.getProperty ("fadeOutBeats", 0.125));
                    const float wetMix    = static_cast<float> (node.getProperty ("wetMix", 1.0));
                    const bool layerDry   = static_cast<bool> (node.getProperty ("layerWithDry", false));

                    regionStore.setEnvelope (idx, shape, amount, fadeIn, fadeOut, wetMix, layerDry);
                }
            }
        }
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VXDrawAudioProcessor();
}

void VXDrawAudioProcessor::setEffectInspectorState (
    vxdraw::EffectType fx,
    const vxdraw::EffectInspectorPanel::EffectStateSnapshot& snap)
{
    const auto idx = static_cast<size_t> (fx);
    if (idx >= inspectorStates.size())
        return;

    const juce::ScopedLock sl (inspectorStateLock);
    inspectorStates[idx] = snap;
}

vxdraw::EffectInspectorPanel::EffectStateSnapshot VXDrawAudioProcessor::getEffectInspectorState (
    vxdraw::EffectType fx) const noexcept
{
    const auto idx = static_cast<size_t> (fx);
    const juce::ScopedLock sl (inspectorStateLock);
    if (idx >= inspectorStates.size())
        return {};
    return inspectorStates[idx];
}