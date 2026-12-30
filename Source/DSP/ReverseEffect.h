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
    float sampleHermite (const std::vector<float>& buf, double wrappedPos) const noexcept;
    double computeSwellLengthSamples() const noexcept;

    double sr = 44100.0;
    std::vector<float> bufL, bufR;
    int size = 1;
    int writePos = 0;

    int captureAnchorPos = 0;
    double readOffset = 0.0;
    double swellLenSamples = 22050.0;
    double swellProgress = 0.0; // 0.0 -> 1.0 (builds into the word)

    float prevOutL = 0.0f;
    float prevOutR = 0.0f;
    bool wasActive = false;

    int divIndex = 1;
    float lengthVal = 1.0f;
    float fade = 0.25f;
    float pitchSemis = 0.0f;
    float levelGain = 1.0f;
    bool bypassed = false;
};