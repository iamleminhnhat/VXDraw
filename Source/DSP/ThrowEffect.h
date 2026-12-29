// ThrowEffect.h
#pragma once
#include <vector>

class ThrowEffect
{
public:
    void prepare (double sampleRate);
    void setParameters (int divIndex, double lengthVal, double repeatsPct,
                        double riseDb, double levelDb, bool bypassed) noexcept;
    void processSample (float dryL, float dryR, float& outL, float& outR, bool active, double bpm);

private:
    double sr = 44100.0;
    std::vector<float> bufL, bufR;
    int size = 1, writePos = 0;

    int divIndex = 1;
    float lengthVal = 1.0f;
    float feedback = 0.45f;
    float riseGain = 1.0f;
    float levelGain = 1.0f;
    bool bypassed = false;
};