#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

class TapeEffect
{
public:
    void prepare (double sampleRate);
    void setMode (int modeIdx) noexcept { modeIndex = modeIdx; }
    void setParameters (int divIndex, double satNorm, double flutterPct,
                        double agePct, double levelDb, bool bypassed) noexcept;
    void processSample (float& left, float& right, bool active, double bpm);

private:
    double sr = 44100.0;
    double lfoPhase = 0.0;
    std::array<float, 16384> delayL {};
    std::array<float, 16384> delayR {};
    std::size_t writePos = 0;

    int divIndex = 1;
    int modeIndex = 0; // 0: STOP, 1: SPIN, 2: WARBLE
    float satDrive = 1.25f;
    float flutterAmt = 0.25f;
    float ageAmt = 0.25f;
    float levelGain = 1.0f;
    bool bypassed = false;
    float ageStateL = 0.0f;
    float ageStateR = 0.0f;
    float stopEnv = 1.0f;
    uint32_t rng = 0x74617065u;
};