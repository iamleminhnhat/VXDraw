#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cmath>
#include <algorithm>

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

    // Lay BPM va vi tri PPQ tu DAW
    double beatPos = currentPlayheadBeat.load();
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (pos->getBpm().hasValue())
                currentBpm = *pos->getBpm();
            if (pos->getPpqPosition().hasValue())
                beatPos = std::fmod (std::max (0.0, *pos->getPpqPosition()), (double) kLoopBeats);
        }
    }

    const double beatsPerSample = (currentBpm / 60.0) / currentSampleRate;
    auto* left  = buffer.getWritePointer (0);
    auto* right = numChannels > 1 ? buffer.getWritePointer (1) : left;

    for (int i = 0; i < numSamples; ++i)
    {
        const float curBeat = static_cast<float> (std::fmod (beatPos + i * beatsPerSample, (double) kLoopBeats));
        const float dryL = left[i];
        const float dryR = right[i];

        // Cap nhat waveform cho UI
        const int wfIdx = std::clamp (static_cast<int> ((curBeat / kLoopBeats) * kWaveformPoints), 0, kWaveformPoints - 1);
        const float peak = std::max (std::abs (dryL), std::abs (dryR));
        waveformPeaks[wfIdx] = std::max (peak, waveformPeaks[wfIdx] * 0.992f);

        // Luon cap nhat buffer cho Stutter & Reverse de khong bi dut tieng khi bat dot ngot
        stutterEffect.pushSample (dryL, dryR);
        reverseEffect.pushSample (dryL, dryR);

        const EffectType fx = isPluginBypassed.load() ? EffectType::None : regionStore.getEffectAt (curBeat);

        float outL = dryL;
        float outR = dryR;

        phoneEffect.processSample   (outL, outR, fx == EffectType::Phone);
        stutterEffect.processSample (outL, outR, fx == EffectType::Stutter, currentBpm);
        reverseEffect.processSample (outL, outR, fx == EffectType::Reverse);
        throwEffect.processSample   (dryL, dryR, outL, outR, fx == EffectType::Throw, currentBpm);

        left[i] = outL;
        if (numChannels > 1) right[i] = outR;
    }

    currentPlayheadBeat.store (static_cast<float> (std::fmod (beatPos + numSamples * beatsPerSample, (double) kLoopBeats)));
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