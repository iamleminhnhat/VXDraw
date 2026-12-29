#pragma once
#include <array>
#include <atomic>
#include <vector>

class VocalBuffer
{
public:
    static constexpr int kPeakPoints = 512;

    void prepare (double sampleRate, double maxSeconds = 30.0);
    void startRecording();
    void stopRecording();
    void clear();

    bool isRecording() const { return recording.load (std::memory_order_acquire); }
    bool hasAudio() const { return recordedCount.load (std::memory_order_acquire) > 0; }
    int getRecordedCount() const { return recordedCount.load (std::memory_order_acquire); }
    double getSampleRate() const { return sampleRateHz; }

    // Goi trong processBlock (khong cap phat bo nho)
    void pushSample (float left, float right);

    // Goi tu UI thread (30fps) de lay anh chup peak an toan
    void copyPeaksTo (std::array<float, kPeakPoints>& dest) const;

private:
    void recomputePeaksLocked();

    double sampleRateHz = 44100.0;
    int capacitySamples = 0;

    std::vector<float> samplesL;
    std::vector<float> samplesR;

    std::atomic<bool> recording { false };
    std::atomic<int> recordedCount { 0 };
    std::atomic<int> peakVersion { 0 };

    // Double-buffered peak snapshot cho UI
    mutable std::array<float, kPeakPoints> peaksA {};
    mutable std::array<float, kPeakPoints> peaksB {};
    mutable std::atomic<int> activePeakBuffer { 0 };
    int lastComputedCount = 0;
};