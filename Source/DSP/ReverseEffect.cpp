// ReverseEffect.cpp
#include "ReverseEffect.h"
#include <algorithm>
#include <cmath>

void ReverseEffect::prepare (double sampleRate)
{
    sr = sampleRate > 0.0 ? sampleRate : 44100.0;
    size = std::max (256, static_cast<int> (sr * 3.0));
    bufL.assign (static_cast<size_t> (size), 0.0f);
    bufR.assign (static_cast<size_t> (size), 0.0f);
    writePos = 0;
    readPos = 0.0;
    chunkLen = std::max (128, static_cast<int> (sr * 0.5));
    wasActive = false;
}

void ReverseEffect::setParameters (int divIdx, double lengthV, double fadePct,
                                   double pitchSt, double levelDb, bool isBypassed) noexcept
{
    divIndex   = std::clamp (divIdx, 0, 4);
    lengthVal  = static_cast<float> (lengthV);
    fade       = std::clamp (static_cast<float> (fadePct) * 0.01f, 0.01f, 0.45f);
    pitchSemis = std::clamp (static_cast<float> (pitchSt), -12.0f, 12.0f);
    levelGain  = std::pow (10.0f, std::clamp (static_cast<float> (levelDb), -24.0f, 12.0f) / 20.0f);
    bypassed   = isBypassed;
}

void ReverseEffect::pushSample (float left, float right)
{
    if (bufL.empty()) return;
    bufL[static_cast<size_t> (writePos)] = left;
    bufR[static_cast<size_t> (writePos)] = right;
    writePos = (writePos + 1) % size;
}

void ReverseEffect::processSample (float& left, float& right, bool active)
{
    if (! active || bypassed || bufL.empty())
    {
        wasActive = false;
        return;
    }

    const double beats = (divIndex == 0) ? 1.0
                       : (divIndex == 1) ? 0.5
                       : (divIndex == 2) ? 0.25
                       : (divIndex == 3) ? 0.125
                       : std::clamp (0.75 - lengthVal * 0.1, 0.125, 1.5);
    chunkLen = std::clamp (static_cast<int> (beats * sr * 0.5), 256, size - 2);

    const double step = std::pow (2.0, static_cast<double> (pitchSemis) / 12.0);
    if (! wasActive)
    {
        readPos = 0.0;
        wasActive = true;
    }

    const double rem = static_cast<double> (chunkLen) - readPos;
    const int idx = (writePos - static_cast<int> (rem) + size * 4) % size;

    const double norm = std::clamp (readPos / static_cast<double> (chunkLen), 0.0, 1.0);
    float env = 1.0f;
    if (norm < fade)      env = static_cast<float> (norm / fade);
    else if (norm > 1.0 - fade) env = static_cast<float> ((1.0 - norm) / fade);

    left  = bufL[static_cast<size_t> (idx)] * env * levelGain;
    right = bufR[static_cast<size_t> (idx)] * env * levelGain;

    readPos += step;
    if (readPos >= static_cast<double> (chunkLen))
        readPos = 0.0;
}