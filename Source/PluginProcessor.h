#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Core/RegionStore.h"
#include "Core/VocalBuffer.h"
#include "DSP/PhoneEffect.h"
#include "DSP/StutterEffect.h"
#include "DSP/ReverseEffect.h"
#include "DSP/ThrowEffect.h"
#include <atomic>
#include <memory>
#include <mutex>
#include <vector>

#if defined (JucePlugin_Enable_ARA) && JucePlugin_Enable_ARA
    #define VXDRAW_HAS_ARA 1
#else
    #define VXDRAW_HAS_ARA 0
#endif

class VXDrawAudioProcessor;

#if VXDRAW_HAS_ARA
class VXDrawARAPlaybackRenderer final : public juce::ARAPlaybackRenderer
{
public:
    explicit VXDrawARAPlaybackRenderer (juce::ARAPlaybackRendererHostProxy* hostProxy,
                                          VXDrawAudioProcessor& ownerProcessor) noexcept;

    bool processBlock (juce::AudioBuffer<float>& buffer,
                       juce::AudioProcessor::Realtime realtime,
                       const juce::AudioPlayHead::PositionInfo& positionInfo) noexcept override;

private:
    VXDrawAudioProcessor& processor;
};
#endif

class VXDrawAudioProcessor : public juce::AudioProcessor
#if VXDRAW_HAS_ARA
                           , public juce::AudioProcessorARAExtension
#endif
{
public:
    static constexpr float kLoopBeats = 16.0f;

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

    float getActiveLoopBeats() const;
    float getCurrentPlayheadBeat() const { return currentPlayheadBeat.load (std::memory_order_acquire); }
    double getCurrentBpm() const { return currentBpm.load (std::memory_order_acquire); }

    void setBypassed (bool shouldBypass) { isPluginBypassed.store (shouldBypass, std::memory_order_release); }
    bool getBypassed() const { return isPluginBypassed.load (std::memory_order_acquire); }

    bool isAraActive() const;
    bool tryLoadFromAraTrack();
    void pushAraAudioBuffer (const float* left, const float* right,
                             int64_t numSamples, double sampleRate,
                             const juce::String& sourceName);
    bool consumeAraAudioDirty() { return araAudioDirty.exchange (false, std::memory_order_acq_rel); }

private:
    friend class VXDrawARAPlaybackRenderer;

    void syncAraBindingOnPrepare();
    bool renderAraSourceBlock (juce::AudioBuffer<float>& buffer, int numChannels, int numSamples);
    static void sanitizeBuffer (juce::AudioBuffer<float>& buffer, int numChannels, int numSamples) noexcept;

    RegionStore regionStore;
    VocalBuffer vocalBuffer;

    std::atomic<float> currentPlayheadBeat { 0.0f };
    std::atomic<double> currentBpm { 120.0 };
    std::atomic<bool> isPluginBypassed { false };
    std::atomic<bool> araAudioDirty { false };

    mutable std::mutex pendingAraMutex;
    bool hasPendingAraAudio = false;
    double pendingAraSampleRate = 44100.0;
    juce::String pendingAraName;
    std::vector<float> pendingAraL;
    std::vector<float> pendingAraR;

    double currentSampleRate = 44100.0;
    int currentBlockSize = 512;

    PhoneEffect   phoneEffect;
    StutterEffect stutterEffect;
    ReverseEffect reverseEffect;
    ThrowEffect   throwEffect;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VXDrawAudioProcessor)
};