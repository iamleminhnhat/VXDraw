#pragma once
#include <vector>

class TapeEffect
{
public:
    void prepare (double sampleRate);
    void processSample (float& left, float& right, bool active, double bpm = 120.0);

private:
    double sr = 44100.0;
    double phase = 0.0;
    float lpL = 0.0f;
    float lpR = 0.0f;
    float env = 0.0f;
    std::vector<float> delayL;
    std::vector<float> delayR;
    int writeIdx = 0;
};