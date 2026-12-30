// ThrowEffect.cpp
#include "ThrowEffect.h"
#include <algorithm>
#include <cmath>

void ThrowEffect::prepare (double sampleRate)
{
    sr = sampleRate > 0.0 ? sampleRate : 44100.0;
    size = std::max (256, static_cast<int> (sr * 3.0));
    bufL.assign (static_cast<size_t> (size), 0.0f);
    bufR.assign (static_cast<size_t> (size), 0.0f);
    writePos = 0;
}

void ThrowEffect::setParameters (int divIdx, double lengthV, double repeatsPct,
                                 double riseDb, double levelDb, bool isBypassed) noexcept
{
    divIndex  = std::clamp (divIdx, 0, 4);
    lengthVal = static_cast<float> (std::clamp (lengthV, 0.0, 4.0));
    feedback  = std::clamp (static_cast<float> (repeatsPct) * 0.01f * 0.85f, 0.0f, 0.85f);
    const double riseClamped = std::clamp (riseDb, -12.0, 12.0) * 0.25;
    riseGain  = static_cast<float> (std::pow (10.0, std::clamp (riseClamped, -3.0, 3.0) * 0.05));
    const double db = std::clamp (levelDb, -24.0, 12.0);
    levelGain = static_cast<float> (std::pow (10.0, db * 0.05));
    bypassed  = isBypassed;
}

void ThrowEffect::processSample (float dryL, float dryR, float& outL, float& outR, bool active, double bpm)
{
    if (bufL.empty())
        return;

    const float inL = std::isfinite (dryL) ? dryL : 0.0f;
    const float inR = std::isfinite (dryR) ? dryR : 0.0f;

    const double safeBpm = (bpm > 1.0 && std::isfinite (bpm)) ? bpm : 120.0;
    const double beats = (divIndex == 0) ? 1.0
                       : (divIndex == 1) ? 0.5
                       : (divIndex == 2) ? 0.25
                       : (divIndex == 3) ? 0.125
                       : std::clamp (1.5 - static_cast<double> (lengthVal) * 0.3, 0.125, 2.0);

    const int delaySamples = std::clamp (static_cast<int> ((60.0 / safeBpm) * beats * sr), 64, size - 1);
    const int readPos = (writePos - delaySamples + size) % size;
    const float delL = bufL[static_cast<size_t> (readPos)];
    const float delR = bufR[static_cast<size_t> (readPos)];

    const float send = (active && ! bypassed) ? 0.80f : 0.0f;
    // Khóa feedback <= 0.92 và dùng tanh để tránh tích lũy nổ gain khi loop DAW
    const float fb   = bypassed ? 0.0f : std::min (0.92f, feedback * riseGain);

    bufL[static_cast<size_t> (writePos)] = std::tanh (inL * send + delL * fb);
    bufR[static_cast<size_t> (writePos)] = std::tanh (inR * send + delR * fb);
    writePos = (writePos + 1) % size;

    if (active && ! bypassed)
    {
        outL += delL * 0.70f * levelGain;
        outR += delR * 0.70f * levelGain;
    }
}