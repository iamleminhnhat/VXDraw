// Source/DSP/StutterEffect.h
#pragma once
#include <vector>

class StutterEffect
{
public:
    void prepare (double sampleRate);
    void pushSample (float left, float right);
    void processSample (float& left, float& right, bool active, double bpm);
private:
    double sr = 44100.0;
    std::vector<float> bufL, bufR;
    int size = 1, writePos = 0, startPos = 0, offset = 0;
    bool wasActive = false;
};