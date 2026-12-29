#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Core/RegionStore.h"
#include "Core/VocalBuffer.h"
#include "DSP/PhoneEffect.h"
#include "DSP/StutterEffect.h"
#include "DSP/ReverseEffect.h"
#include "DSP/ThrowEffect.h"
#include <array>
#include <atomic>

class VXDrawAudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr float kLoopBeats    = 16.0f;
    static constexpr int kWaveformPoints = VocalBuffer::kPeakPoints;

    VXDrawAudioProcessor();
    ~VXDrawAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    RegionStore& getRegionStore() { return regionStore; }
    VocalBuffer& getVocalBuffer() { return vocalBuffer; }
    const std::array<float, kWaveformPoints>& getWaveform() const { return waveformPeaks; }
    float getCurrentPlayheadBeat() const { return currentPlayheadBeat.load (std::memory_order_acquire); }
    void setBypassed (bool shouldBypass) { isPluginBypassed.store (shouldBypass, std::memory_order_release); }
    bool getBypassed() const { return isPluginBypassed.load (std::memory_order_acquire); }

private:
    RegionStore regionStore;
    VocalBuffer vocalBuffer;
    std::array<float, kWaveformPoints> waveformPeaks {};
    std::atomic<float> currentPlayheadBeat { 0.0f };
    std::atomic<bool> isPluginBypassed { false };
    double currentSampleRate = 44100.0;
    double currentBpm = 120.0;

    PhoneEffect   phoneEffect;
    StutterEffect stutterEffect;
    ReverseEffect reverseEffect;
    ThrowEffect   throwEffect;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VXDrawAudioProcessor)
};