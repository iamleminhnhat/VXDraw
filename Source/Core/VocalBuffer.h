#pragma once
#include <array>
#include <atomic>
#include <vector>

class VocalBuffer
{
public:
    static constexpr int kPeakPoints = 512;

    // Mac dinh 600s (10 phut) de khong bi dung som; cap phat san trong prepare()
    void prepare (double sampleRate, double maxSeconds = 600.0);
    void startRecording();
    void stopRecording();
    void clear();

    // Goi khi DAW transport dung hoac het doan phat neu dang REC
    void notifyTransportState (bool isPlaying, bool stopOnTransportStop = true);

    bool isRecording() const { return recording.load (std::memory_order_acquire); }
    bool hasAudio() const { return recordedCount.load (std::memory_order_acquire) > 0; }
    int getRecordedCount() const { return recordedCount.load (std::memory_order_acquire); }
    double getSampleRate() const { return sampleRateHz; }
    float getFillRatio() const;

    void setAraVocalLoaded (bool loaded) { araLoaded.store (loaded, std::memory_order_release); }
    bool isAraVocalLoaded() const { return araLoaded.load (std::memory_order_acquire); }
    bool canUseEffects() const { return isAraVocalLoaded() || hasAudio(); }

    void pushSample (float left, float right);
    void copyPeaksTo (std::array<float, kPeakPoints>& dest) const;

private:
    void recomputePeaksLocked();

    double sampleRateHz = 44100.0;
    int capacitySamples = 0;

    std::vector<float> samplesL;
    std::vector<float> samplesR;

    std::atomic<bool> recording { false };
    std::atomic<bool> araLoaded { false };
    std::atomic<int> recordedCount { 0 };
    std::atomic<int> peakVersion { 0 };

    bool wasPlaying = false;
    bool stopWhenTransportStops = true;

    mutable std::array<float, kPeakPoints> peaksA {};
    mutable std::array<float, kPeakPoints> peaksB {};
    mutable std::atomic<int> activePeakBuffer { 0 };
};