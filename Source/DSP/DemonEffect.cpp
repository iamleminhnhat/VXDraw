// DemonEffect.cpp
#include "DemonEffect.h"
#include <algorithm>
#include <cmath>

void DemonEffect::prepare (double sampleRate)
{
    sr = (sampleRate > 0.0) ? sampleRate : 44100.0;
    const int cap = std::max (512, static_cast<int> (sr * 0.12));
    bufL.assign (static_cast<size_t> (cap), 0.0f);
    bufR.assign (static_cast<size_t> (cap), 0.0f);
    writePos = 0;
    phaseA = 0.0;
    phaseB = 0.5;
    subState = 1.0f;
    lastSign = 1.0f;
    modPhase = 0.0;
    lowStateL = lowStateR = 0.0f;
    formantStateL = formantStateR = 0.0f;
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
    if (bufL.empty())
        return;

    const int cap = static_cast<int> (bufL.size());
    const float inL = std::isfinite (left)  ? left  : 0.0f;
    const float inR = std::isfinite (right) ? right : 0.0f;

    bufL[static_cast<size_t> (writePos)] = inL;
    bufR[static_cast<size_t> (writePos)] = inR;

    const double ratio = std::pow (2.0, static_cast<double> (formantSemis) / 12.0);
    const double grainPeriodSec = 0.045;
    const double grainSamples = std::max (64.0, sr * grainPeriodSec);
    const double rate = (1.0 - ratio) / grainSamples;
    const double twoPi = 6.283185307179586;

    auto readTap = [&] (double phase, const std::vector<float>& buf) -> float
    {
        const double maxDelay = static_cast<double> (std::max (8, cap / 2 - 4));
        const double delay = std::clamp (phase * maxDelay, 1.0, maxDelay);
        const int i0 = (writePos - static_cast<int> (delay) + cap * 4) % cap;
        const int i1 = (i0 + 1) % cap;
        const float frac = static_cast<float> (delay - std::floor (delay));
        return buf[static_cast<size_t> (i0)] * (1.0f - frac) + buf[static_cast<size_t> (i1)] * frac;
    };

    const float wA = static_cast<float> (0.5 - 0.5 * std::cos (twoPi * phaseA));
    const float wB = static_cast<float> (0.5 - 0.5 * std::cos (twoPi * phaseB));
    const float wSum = std::max (1e-4f, wA + wB);

    float pL = (readTap (phaseA, bufL) * wA + readTap (phaseB, bufL) * wB) / wSum;
    float pR = (readTap (phaseA, bufR) * wA + readTap (phaseB, bufR) * wB) / wSum;

    // Formant tilt filter mượt để giảm rít khi kéo Formant
    const float formantCoeff = std::clamp (0.18f + (formantSemis + 12.0f) * 0.025f, 0.08f, 0.78f);
    formantStateL += formantCoeff * (pL - formantStateL);
    formantStateR += formantCoeff * (pR - formantStateR);
    pL = formantStateL;
    pR = formantStateR;

    lowStateL += 0.08f * (inL - lowStateL);
    lowStateR += 0.08f * (inR - lowStateR);

    const float drive = 1.0f + growl * 3.5f;
    const float norm = std::max (1e-4f, std::tanh (drive));
    pL = std::tanh ((pL + lowStateL * growl * 0.5f) * drive) / norm;
    pR = std::tanh ((pR + lowStateR * growl * 0.5f) * drive) / norm;

    const float mono = 0.5f * (inL + inR);
    const float sign = mono >= 0.0f ? 1.0f : -1.0f;
    if (sign > 0.0f && lastSign <= 0.0f)
        subState = -subState;
    lastSign = sign;

    const double ringHz = (divIndex == 0) ? 18.0
                        : (divIndex == 1) ? 28.0
                        : (divIndex == 2) ? 42.0
                        : (divIndex == 3) ? 60.0 : 34.0;
    modPhase += ringHz / sr;
    if (modPhase >= 1.0) modPhase -= 1.0;
    const float ringDepth = 0.12f * growl;
    const float ring = (1.0f - ringDepth) + ringDepth * static_cast<float> (std::sin (twoPi * modPhase));

    phaseA += rate;
    phaseB += rate;
    while (phaseA >= 1.0) phaseA -= 1.0;
    while (phaseA <  0.0) phaseA += 1.0;
    while (phaseB >= 1.0) phaseB -= 1.0;
    while (phaseB <  0.0) phaseB += 1.0;
    writePos = (writePos + 1) % cap;

    if (! active || bypassed)
        return;

    const float subSig = subState * sub * 0.30f;
    left  = std::clamp ((pL + subSig) * ring * levelGain, -2.0f, 2.0f);
    right = std::clamp ((pR + subSig) * ring * levelGain, -2.0f, 2.0f);
}