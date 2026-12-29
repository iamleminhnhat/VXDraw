// DemonEffect.cpp
#include "DemonEffect.h"
#include <algorithm>
#include <cmath>

void DemonEffect::prepare (double sampleRate)
{
    sr = (sampleRate > 0.0) ? sampleRate : 44100.0;
    const int cap = std::max (256, static_cast<int> (sr * 0.12));
    bufL.assign (static_cast<size_t> (cap), 0.0f);
    bufR.assign (static_cast<size_t> (cap), 0.0f);
    writePos = 0;
    phaseA = 0.0;
    phaseB = 0.5;
    subState = 1.0f;
    lastSign = 1.0f;
    modPhase = 0.0;
    lowStateL = lowStateR = 0.0f;
}

void DemonEffect::setParameters (int divIdx, double formantSt, double growlPct,
                                 double subPct, double levelDb, bool isBypassed) noexcept
{
    divIndex     = std::clamp (divIdx, 0, 4);
    formantSemis = std::clamp (static_cast<float> (formantSt), -12.0f, 12.0f);
    growl        = std::clamp (static_cast<float> (growlPct) * 0.01f, 0.0f, 1.0f);
    sub          = std::clamp (static_cast<float> (subPct) * 0.01f, 0.0f, 1.0f);
    levelGain    = std::pow (10.0f, std::clamp (static_cast<float> (levelDb), -24.0f, 12.0f) / 20.0f);
    bypassed     = isBypassed;
}

void DemonEffect::processSample (float& left, float& right, bool active)
{
    if (! active || bypassed || bufL.empty())
        return;

    const int cap = static_cast<int> (bufL.size());
    bufL[static_cast<size_t> (writePos)] = left;
    bufR[static_cast<size_t> (writePos)] = right;

    const double ratio = std::pow (2.0, static_cast<double> (formantSemis) / 12.0);
    const double rate  = (1.0 - ratio) / (static_cast<double> (cap) * 0.25);
    const double twoPi = 6.283185307179586;

    auto readTap = [&] (double phase, const std::vector<float>& buf) -> float
    {
        const double delay = phase * static_cast<double> (cap - 4);
        const int i0 = (writePos - static_cast<int> (delay) + cap * 2) % cap;
        const int i1 = (i0 + 1) % cap;
        const float frac = static_cast<float> (delay - std::floor (delay));
        return buf[static_cast<size_t> (i0)] * (1.0f - frac) + buf[static_cast<size_t> (i1)] * frac;
    };

    const float wA = static_cast<float> (0.5 - 0.5 * std::cos (twoPi * phaseA));
    const float wB = static_cast<float> (0.5 - 0.5 * std::cos (twoPi * phaseB));

    float pL = readTap (phaseA, bufL) * wA + readTap (phaseB, bufL) * wB;
    float pR = readTap (phaseA, bufR) * wA + readTap (phaseB, bufR) * wB;

    lowStateL += 0.12f * (left - lowStateL);
    lowStateR += 0.12f * (right - lowStateR);

    const float drive = 1.0f + growl * 5.0f;
    pL = std::tanh ((pL + lowStateL * growl) * drive) / std::tanh (drive);
    pR = std::tanh ((pR + lowStateR * growl) * drive) / std::tanh (drive);

    const float mono = 0.5f * (left + right);
    const float sign = mono >= 0.0f ? 1.0f : -1.0f;
    if (sign > 0.0f && lastSign <= 0.0f)
        subState = -subState;
    lastSign = sign;

    const double ringHz = (divIndex == 0) ? 18.0
                        : (divIndex == 1) ? 30.0
                        : (divIndex == 2) ? 45.0
                        : (divIndex == 3) ? 65.0 : 36.0;
    modPhase += ringHz / sr;
    if (modPhase >= 1.0) modPhase -= 1.0;
    const float ring = 0.80f + 0.20f * static_cast<float> (std::sin (twoPi * modPhase));

    left  = (pL + subState * sub * 0.45f) * ring * levelGain;
    right = (pR + subState * sub * 0.45f) * ring * levelGain;

    phaseA += rate;
    phaseB += rate;
    while (phaseA >= 1.0) phaseA -= 1.0;
    while (phaseA <  0.0) phaseA += 1.0;
    while (phaseB >= 1.0) phaseB -= 1.0;
    while (phaseB <  0.0) phaseB += 1.0;
    writePos = (writePos + 1) % cap;
}