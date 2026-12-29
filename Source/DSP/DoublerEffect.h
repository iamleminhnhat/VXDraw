#pragma once
#include <vector>

class DoublerEffect
{
public:
    void prepare (double sampleRate);
    void processSample (float& left, float& right, bool active);

private:
    double sr = 44100.0;
    double phaseL = 0.0;
    double phaseR = 0.25;
    std::vector<float> bufL;
    std::vector<float> bufR;
    int writeIdx = 0;
};