#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

VXDrawAudioProcessor::VXDrawAudioProcessor()
    : AudioProcessor (BusesProperties()
        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    waveformPeaks.fill (0.0f);
}

VXDrawAudioProcessor::~VXDrawAudioProcessor() {}

void VXDrawAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;

    vocalBuffer.prepare (currentSampleRate, 30.0);
    phoneEffect.prepare (currentSampleRate, samplesPerBlock);
    stutterEffect.prepare (currentSampleRate);
    reverseEffect.prepare (currentSampleRate);
    throwEffect.prepare (currentSampleRate);
}

void VXDrawAudioProcessor::releaseResources() {}

bool VXDrawAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainOutputChannelSet() == layouts.getMainInputChannelSet();
}

void VXDrawAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples  = buffer.getNumSamples();
    const int numChannels = getTotalNumOutputChannels();

    for (auto i = getTotalNumInputChannels(); i < numChannels; ++i)
        buffer.clear (i, 0, numSamples);

    double beatPos = static_cast<double> (currentPlayheadBeat.load (std::memory_order_acquire));
    bool isPlaying = false;

    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            isPlaying = pos->getIsPlaying();
            if (pos->getBpm().hasValue())
                currentBpm = std::max (1.0, *pos->getBpm());
            if (pos->getPpqPosition().hasValue())
                beatPos = std::fmod (std::max (0.0, *pos->getPpqPosition()), static_cast<double> (kLoopBeats));
        }
    }

    // Neu DAW dang phat roi dung (hoac het clip) khi dang REC -> tu dong chot VocalBuffer
    vocalBuffer.notifyTransportState (isPlaying, true);

    const double beatsPerSample = (currentBpm / 60.0) / currentSampleRate;
    auto* left  = buffer.getWritePointer (0);
    auto* right = numChannels > 1 ? buffer.getWritePointer (1) : left;

    const bool bypassed = isPluginBypassed.load (std::memory_order_acquire);
    const bool unlocked = vocalBuffer.canUseEffects();

    for (int i = 0; i < numSamples; ++i)
    {
        const float curBeat = static_cast<float> (std::fmod (beatPos + i * beatsPerSample, static_cast<double> (kLoopBeats)));
        const float dryL = left[i];
        const float dryR = right[i];

        vocalBuffer.pushSample (dryL, dryR);

        const int wfIdx = std::clamp (static_cast<int> ((curBeat / kLoopBeats) * kWaveformPoints), 0, kWaveformPoints - 1);
        const float peak = std::max (std::abs (dryL), std::abs (dryR));
        waveformPeaks[static_cast<size_t> (wfIdx)] = std::max (peak, waveformPeaks[static_cast<size_t> (wfIdx)] * 0.992f);

        const EffectType fx = (bypassed || ! unlocked) ? EffectType::None : regionStore.getEffectAt (curBeat);

        float outL = dryL;
        float outR = dryR;

        if (unlocked)
        {
            stutterEffect.pushSample (dryL, dryR);
            reverseEffect.pushSample (dryL, dryR);

            phoneEffect.processSample   (outL, outR, fx == EffectType::Phone);
            stutterEffect.processSample (outL, outR, fx == EffectType::Stutter, currentBpm);
            reverseEffect.processSample (outL, outR, fx == EffectType::Reverse);
            throwEffect.processSample   (dryL, dryR, outL, outR, fx == EffectType::Throw, currentBpm);
        }

        left[i] = outL;
        if (numChannels > 1) right[i] = outR;
    }

    const float nextBeat = static_cast<float> (std::fmod (beatPos + numSamples * beatsPerSample, static_cast<double> (kLoopBeats)));
    currentPlayheadBeat.store (nextBeat, std::memory_order_release);
}

juce::AudioProcessorEditor* VXDrawAudioProcessor::createEditor()
{
    return new VXDrawAudioProcessorEditor (*this);
}

void VXDrawAudioProcessor::getStateInformation (juce::MemoryBlock&) {}
void VXDrawAudioProcessor::setStateInformation (const void*, int) {}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VXDrawAudioProcessor();
}