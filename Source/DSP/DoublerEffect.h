#pragma once
#include <array>
#include <cstddef>

class DoublerEffect
{
public:
    void prepare (double sampleRate);
    void processSample (float& left, float& right, bool active);

private:
    double sr = 44100.0;
    std::array<float, 4096> bufL {};
    std::array<float, 4096> bufR {};
    std::size_t writePos = 0;
};