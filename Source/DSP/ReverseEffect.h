// ReverseEffect.h
#pragma once
#include <vector>

class ReverseEffect
{
public:
    void prepare (double sampleRate);
    void setParameters (int divIndex, double lengthVal, double fadePct,
                        double pitchSemis, double levelDb, bool bypassed) noexcept;
    void pushSample (float left, float right);
    void processSample (float& left, float& right, bool active);

private:
    double sr = 44100.0;
    std::vector<float> bufL, bufR;
    int size = 1, writePos = 0, chunkLen = 1;
    int captureAnchorPos = 0;
    double readPos = 0.0;
    bool wasActive = false;

    int divIndex = 1;
    float lengthVal = 1.0f;
    float fade = 0.25f;
    float pitchSemis = 0.0f;
    float levelGain = 1.0f;
    bool bypassed = false;
};