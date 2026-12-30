#pragma once
#include <vector>

class DemonEffect
{
public:
    void prepare (double sampleRate);
    void setMode (int modeIdx) noexcept { modeIndex = modeIdx; }
    void setParameters (int divIndex, double formantSemis, double growlPct,
                        double subPct, double levelDb, bool bypassed) noexcept;
    void processSample (float& left, float& right, bool active);

private:
    double sr = 44100.0;
    int divIndex = 1;
    int modeIndex = 0; // 0: FULL, 1: LAYER, 2: ABYSS
    float formantSemis = -5.0f;
    float growl = 0.5f;
    float sub = 0.4f;
    float levelGain = 1.0f;
    bool bypassed = false;

    std::vector<float> bufL, bufR;
    int writePos = 0;
    double phaseA = 0.0, phaseB = 0.5;
    float subState = 1.0f, lastSign = 1.0f;
    float subLpState = 0.0f;
    float envFollower = 0.0f;
    double modPhase = 0.0;
    float lowStateL = 0.0f, lowStateR = 0.0f;
    float formantStateL = 0.0f, formantStateR = 0.0f;
};