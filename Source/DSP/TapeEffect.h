#pragma once
#include <array>
#include <cstddef>

class TapeEffect
{
public:
    void prepare (double sampleRate);
    void processSample (float& left, float& right, bool active, double bpm);

private:
    double sr = 44100.0;
    double lfoPhase = 0.0;
    std::array<float, 16384> delayL {};
    std::array<float, 16384> delayR {};
    std::size_t writePos = 0;
};