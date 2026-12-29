#pragma once
#include <vector>

class ReverseEffect
{
public:
    void prepare (double sampleRate);
    void pushSample (float left, float right);
    void processSample (float& left, float& right, bool active);

private:
    std::vector<float> bufL, bufR;
    int size = 1;
    int writePos = 0;
    int readPos = 0;
    bool wasActive = false;
};