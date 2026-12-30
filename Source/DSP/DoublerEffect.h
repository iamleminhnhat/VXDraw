#pragma once
#include <array>
#include <cstddef>

class DoublerEffect
{
public:
    void prepare (double sampleRate);
    void setMode (int modeIdx) noexcept { modeIndex = modeIdx; }
    void setParameters (int divIndex, double widthPct, double detuneCents,
                        double delayMs, double levelDb, bool bypassed) noexcept;
    void processSample (float& left, float& right, bool active);

private:
    double sr = 44100.0;
    int divIndex = 1;
    int modeIndex = 0; // 0: TIGHT, 1: WIDE, 2: STACK
    float width = 0.7f;
    float detuneCents = 12.0f;
    float delayMs = 22.0f;
    float levelGain = 1.0f;
    bool bypassed = false;

    std::array<float, 8192> bufL {};
    std::array<float, 8192> bufR {};
    std::size_t writePos = 0;
    double lfoPhase = 0.0;
};