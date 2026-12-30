#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Core/RegionStore.h"
#include "Core/VocalBuffer.h"
#include "UI/EffectInspectorPanel.h"
#include "DSP/PhoneEffect.h"
#include "DSP/StutterEffect.h"
#include "DSP/ReverseEffect.h"
#include "DSP/ThrowEffect.h"
#include "DSP/TapeEffect.h"
#include "DSP/DemonEffect.h"
#include "DSP/DoublerEffect.h"
#include <array>
#include <atomic>

class VXDrawAudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr float kLoopBeats = 16.0f;

    VXDrawAudioProcessor();
    ~VXDrawAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    void setEffectInspectorState (vxdraw::EffectType fx,
                                  const vxdraw::EffectInspectorPanel::EffectStateSnapshot& snap);
    vxdraw::EffectInspectorPanel::EffectStateSnapshot getEffectInspectorState (vxdraw::EffectType fx) const noexcept;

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

    void setSyncTempoWithDaw (bool shouldSync) noexcept { syncTempoWithDaw.store (shouldSync, std::memory_order_release); }
    bool getSyncTempoWithDaw() const noexcept { return syncTempoWithDaw.load (std::memory_order_acquire); }
    void setManualBpm (double bpm) noexcept;

    void setBypassed (bool shouldBypass) { isPluginBypassed.store (shouldBypass, std::memory_order_release); }
    bool getBypassed() const { return isPluginBypassed.load (std::memory_order_acquire); }

    void setWetSolo (bool shouldSolo) { isWetSolo.store (shouldSolo, std::memory_order_release); }
    bool getWetSolo() const { return isWetSolo.load (std::memory_order_acquire); }

    void setDefaultEffectMix (EffectType type, float mix) noexcept;
    float getDefaultEffectMix (EffectType type) const noexcept;

    void setOutputGainDb (float gainDb) { outputGainDb.store (gainDb, std::memory_order_release); }
    float getOutputGainDb() const { return outputGainDb.load (std::memory_order_acquire); }

private:
    struct AtomicEffectSnapshot
    {
        std::atomic<int> divIndex { 1 };
        std::atomic<double> primaryValue { 0.0 };
        std::array<std::atomic<double>, 3> bottomValues {
            std::atomic<double> { 0.0 },
            std::atomic<double> { 0.0 },
            std::atomic<double> { 0.0 }
        };
        std::atomic<bool> bypassed { false };
    };

    static void sanitizeBuffer (juce::AudioBuffer<float>& buffer, int numChannels, int numSamples) noexcept;
    static vxdraw::EffectType toInspectorType (EffectType type) noexcept;
    static int effectTypeToIndex (EffectType type) noexcept;
    void resetEffectsState();
    void loadSnapshotIntoAtomics (size_t idx, const vxdraw::EffectInspectorPanel::EffectStateSnapshot& snap) noexcept;
    vxdraw::EffectInspectorPanel::EffectStateSnapshot readSnapshotFromAtomics (size_t idx) const noexcept;

    RegionStore regionStore;
    VocalBuffer vocalBuffer;

    std::atomic<float> currentPlayheadBeat { 0.0f };
    std::atomic<double> currentBpm { 120.0 };
    std::atomic<bool> syncTempoWithDaw { true }; // Luon mac dinh sync tempo DAW
    std::atomic<bool> isPluginBypassed { false }; // false = effect active (khong bypass)
    std::atomic<bool> isWetSolo { false };
    std::atomic<float> outputGainDb { 0.0f };

    std::array<AtomicEffectSnapshot, 7> atomicInspectorStates {};
    std::array<std::atomic<float>, 7> defaultEffectMixes {};

    double currentSampleRate = 44100.0;
    int currentBlockSize = 512;

    PhoneEffect   phoneEffect;
    StutterEffect stutterEffect;
    ReverseEffect reverseEffect;
    ThrowEffect   throwEffect;
    TapeEffect    tapeEffect;
    DemonEffect   demonEffect;
    DoublerEffect doublerEffect;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VXDrawAudioProcessor)
};