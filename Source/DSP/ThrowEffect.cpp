#include "ThrowEffect.h"
#include <algorithm>
#include <cmath>

void ThrowEffect::prepare (double sampleRate)
{
    sr = sampleRate > 0.0 ? sampleRate : 44100.0;
    // Đủ chứa 4 bars (16 beats) ở nhịp chậm để không bị kẹp cứng
    size = std::max (256, static_cast<int> (sr * 16.0));
    bufL.assign (static_cast<size_t> (size), 0.0f);
    bufR.assign (static_cast<size_t> (size), 0.0f);
    reset();
}

void ThrowEffect::reset() noexcept
{
    std::fill (bufL.begin(), bufL.end(), 0.0f);
    std::fill (bufR.begin(), bufR.end(), 0.0f);
    writePos = 0;
    riseEnv = 0.0f;
    stopFade = 1.0f;
    washLpL = washLpR = 0.0f;
}

void ThrowEffect::setParameters (int divIdx, double lengthV, double repeatsPct,
                                 double riseDb, double levelDb, bool isBypassed) noexcept
{
    divIndex  = std::clamp (divIdx, 0, 5);
    lengthVal = static_cast<float> (std::clamp (lengthV, 0.0, 5.0));
    feedback  = std::clamp (static_cast<float> (repeatsPct) * 0.01f * 0.85f, 0.0f, 0.85f);
    const double riseClamped = std::clamp (riseDb, -12.0, 12.0) * 0.25;
    riseGain  = static_cast<float> (std::pow (10.0, std::clamp (riseClamped, -3.0, 3.0) * 0.05));
    const double db = std::clamp (levelDb, -24.0, 12.0);
    levelGain = static_cast<float> (std::pow (10.0, db * 0.05));
    bypassed  = isBypassed;
}

void ThrowEffect::processSample (float dryL, float dryR, float& outL, float& outR,
                                 bool active, double bpm, bool isPlaying)
{
    if (bufL.empty())
        return;

    const float inL = std::isfinite (dryL) ? dryL : 0.0f;
    const float inR = std::isfinite (dryR) ? dryR : 0.0f;

    // Khi host bấm dừng: xả dần buffer & triệt feedback để tránh rè/nổ loop
    if (! isPlaying)
    {
        const float decay = 0.992f;
        stopFade = std::max (0.0f, stopFade - static_cast<float> (1.0 / (sr * 0.04)));
        riseEnv  = std::max (0.0f, riseEnv - static_cast<float> (1.0 / (sr * 0.04)));
        washLpL *= decay;
        washLpR *= decay;

        const size_t wp = static_cast<size_t> (writePos);
        bufL[wp] *= decay;
        bufR[wp] *= decay;
        writePos = (writePos + 1) % size;

        outL *= stopFade;
        outR *= stopFade;
        return;
    }

    stopFade = std::min (1.0f, stopFade + static_cast<float> (1.0 / (sr * 0.015)));

    const int mode = std::clamp (modeIndex, 0, 2);
    const double safeBpm = (bpm > 1.0 && std::isfinite (bpm)) ? bpm : 120.0;

    // 6 nấc: 0=1/16 (0.25), 1=1/8 (0.5), 2=1/4 (1.0), 3=1/2 (2.0), 4=1/1 (4.0), 5=4 BARS (16.0)
    static constexpr double kLengthBeats[6] = { 0.25, 0.5, 1.0, 2.0, 4.0, 16.0 };
    const int lenIdx = std::clamp (static_cast<int> (std::llround (lengthVal)), 0, 5);
    const double beats = kLengthBeats[lenIdx];

    const double modeBeatsMult = (mode == 2) ? 1.25 : (mode == 1 ? 0.75 : 1.0);
    const long long rawDelay = std::llround ((60.0 / safeBpm) * beats * modeBeatsMult * sr);
    const int delaySamples = std::clamp (static_cast<int> (rawDelay), 64, std::max (65, size - 1));
    const int readPos = (writePos - delaySamples + size) % size;

    float delL = bufL[static_cast<size_t> (readPos)];
    float delR = bufR[static_cast<size_t> (readPos)];

    if (mode == 2) // WASH: làm mềm đuôi delay thành nền
    {
        washLpL += 0.12f * (delL - washLpL);
        washLpR += 0.12f * (delR - washLpR);
        delL = washLpL;
        delR = washLpR;
    }

    if (active && ! bypassed)
        riseEnv = std::min (1.0f, riseEnv + static_cast<float> (1.0 / (sr * 0.85)));
    else
        riseEnv = std::max (0.0f, riseEnv - static_cast<float> (1.0 / (sr * 0.35)));

    const float send = (active && ! bypassed) ? 0.80f : 0.0f;
    const float modeFbBoost = (mode == 2) ? 1.04f : (mode == 1 ? 1.02f : 1.0f);
    const float fb   = (bypassed || ! active) ? 0.0f : std::min (0.88f, feedback * riseGain * modeFbBoost);

    bufL[static_cast<size_t> (writePos)] = std::tanh (inL * send + delL * fb);
    bufR[static_cast<size_t> (writePos)] = std::tanh (inR * send + delR * fb);
    writePos = (writePos + 1) % size;

    if (active && ! bypassed)
    {
        const float riseMult = (mode == 1) ? (0.65f + 0.75f * riseEnv) : 1.0f;
        outL += delL * 0.70f * riseMult * levelGain;
        outR += delR * 0.70f * riseMult * levelGain;
    }
}