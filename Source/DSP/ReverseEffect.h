#pragma once
#include <vector>

class ReverseEffect
{
public:
    void prepare (double sampleRate);
    void reset() noexcept;
    void setMode (int modeIdx) noexcept { modeIndex = modeIdx; }
    void setTempo (double bpm) noexcept;
    void setParameters (int divIndex, double lengthVal, double fadePct,
                        double pitchSemis, double levelDb, bool bypassed) noexcept;
    void pushSample (float left, float right);
    void processSample (float& left, float& right, bool active);

private:
    float sampleHermite (const std::vector<float>& buf, double wrappedPos) const noexcept;
    double computeSwellLengthSamples() const noexcept;

    double sr = 44100.0;
    double currentBpm = 120.0;
    std::vector<float> bufL, bufR;
    int size = 1;
    int writePos = 0;

    int captureAnchorPos = 0;
    double readOffset = 0.0;
    double swellLenSamples = 22050.0;
    double swellProgress = 0.0;

    float prevOutL = 0.0f;
    float prevOutR = 0.0f;
    float toneLpL = 0.0f;
    float toneLpR = 0.0f;
    float toneHpStateL = 0.0f;
    float toneHpStateR = 0.0f;
    bool wasActive = false;

    int divIndex = 1;
    int modeIndex = 0; // 0: SMOOTH, 1: BRIGHT, 2: DARK
    float lengthVal = 4.0f;
    float fade = 0.25f;
    float pitchSemis = 0.0f;
    float levelGain = 1.0f;
    bool bypassed = false;
};