// StutterEffect.h
#pragma once
#include <vector>
#include <cstdint>

class StutterEffect
{
public:
    void prepare (double sampleRate);
    void setParameters (int divIndex, double rateVal, double gatePct,
                        double jitterPct, double levelDb, bool bypassed) noexcept;
    void pushSample (float left, float right);
    void processSample (float& left, float& right, bool active, double bpm);

private:
    double sr = 44100.0;
    std::vector<float> bufL, bufR;
    int size = 1, writePos = 0, startPos = 0, offset = 0, activeLen = 64;
    bool wasActive = false;

    int divIndex = 1;
    float rateVal = 1.0f;
    float gate = 0.65f;
    float jitter = 0.1f;
    float levelGain = 1.0f;
    bool bypassed = false;
    uint32_t rng = 0x12345678u;
};