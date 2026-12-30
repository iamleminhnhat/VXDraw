#pragma once
#include <vector>
#include <cstdint>

class StutterEffect
{
public:
    void prepare (double sampleRate);
    void reset() noexcept;
    void setMode (int modeIdx) noexcept { modeIndex = modeIdx; }
    void setParameters (int divIndex, double rateVal, double gatePct,
                        double jitterPct, double levelDb, bool bypassed) noexcept;
    void pushSample (float left, float right);
    void processSample (float& left, float& right, bool active, double bpm);

private:
    static double rateIndexToBeats (int rateIdx) noexcept;

    double sr = 44100.0;
    std::vector<float> bufL, bufR;
    int size = 1, writePos = 0, startPos = 0, offset = 0, activeLen = 64;
    bool wasActive = false;

    int divIndex = 1;
    int lastRateIdx = 2;
    int modeIndex = 0; // 0: SIMPLE, 1: ROLL, 2: BOUNCE
    float rateVal = 2.0f;
    float gate = 0.65f;
    float jitter = 0.1f;
    float levelGain = 1.0f;
    float buildProgress = 0.0f;
    bool bypassed = false;
    uint32_t rng = 0x12345678u;
};