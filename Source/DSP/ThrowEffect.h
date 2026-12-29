// Source/DSP/ThrowEffect.h
#pragma once
#include <vector>

class ThrowEffect
{
public:
    void prepare (double sampleRate);
    void processSample (float dryL, float dryR, float& outL, float& outR, bool active, double bpm);
private:
    double sr = 44100.0;
    std::vector<float> bufL, bufR;
    int size = 1, writePos = 0;
};