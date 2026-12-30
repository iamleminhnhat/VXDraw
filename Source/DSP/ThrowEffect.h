#pragma once
#include <vector>

class ThrowEffect
{
public:
    void prepare (double sampleRate);
    void reset() noexcept;
    void setMode (int modeIdx) noexcept { modeIndex = modeIdx; }
    void setParameters (int divIndex, double lengthVal, double repeatsPct,
                        double riseDb, double levelDb, bool bypassed) noexcept;
    void processSample (float dryL, float dryR, float& outL, float& outR,
                        bool active, double bpm, bool isPlaying = true);

private:
    double sr = 44100.0;
    std::vector<float> bufL, bufR;
    int size = 1, writePos = 0;

    int divIndex = 1;
    int modeIndex = 0; // 0: TAIL, 1: RISE, 2: WASH
    float lengthVal = 3.0f;
    float feedback = 0.45f;
    float riseGain = 1.0f;
    float levelGain = 1.0f;
    float riseEnv = 0.0f;
    float stopFade = 1.0f;
    float washLpL = 0.0f, washLpR = 0.0f;
    bool bypassed = false;
};