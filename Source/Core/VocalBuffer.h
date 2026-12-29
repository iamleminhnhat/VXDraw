#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_core/juce_core.h>
#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

class VocalBuffer
{
public:
    static constexpr int kPeakPoints = 512;

    VocalBuffer();

    void prepare (double sampleRate);
    bool loadFromFile (const juce::File& file, double targetBpm);
    bool loadFromSamples (const float* left, const float* right,
                          int64_t numSamples, double sourceSampleRate,
                          const juce::String& sourceName, double targetBpm);
    void clear();

    bool hasAudio() const { return loaded.load (std::memory_order_acquire); }
    bool canUseEffects() const { return hasAudio(); }
    int64_t getNumSamples() const { return totalSamples.load (std::memory_order_acquire); }
    double getSampleRate() const { return fileSampleRate; }
    double getDurationSeconds() const;
    float getDurationBeats() const { return durationBeats.load (std::memory_order_acquire); }
    juce::String getFileName() const { return loadedFileName; }

    void copyPeaksTo (std::array<float, kPeakPoints>& dest) const;
    void copyPeaksForRange (double startBeat, double spanBeats, double totalBeats,
                            std::array<float, kPeakPoints>& dest) const;

private:
    void computePeaks();

    juce::AudioFormatManager formatManager;
    std::vector<float> samplesL;
    std::vector<float> samplesR;

    double fileSampleRate = 44100.0;
    double hostSampleRate = 44100.0;
    std::atomic<int64_t> totalSamples { 0 };
    std::atomic<float> durationBeats { 16.0f };
    std::atomic<bool> loaded { false };
    juce::String loadedFileName;

    std::array<float, kPeakPoints> peaks {};
};