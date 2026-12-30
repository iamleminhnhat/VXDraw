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
    subLpState = 0.0f;
    envFollower = 0.0f;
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
    const double db = std::clamp (levelDb, -24.0, 12.0);
    levelGain    = static_cast<float> (std::pow (10.0, db * 0.05));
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

    const double twoPi = 6.283185307179586;
    const int mode = std::clamp (modeIndex, 0, 2);

    const double divModScale = (divIndex == 0) ? 0.65
                             : (divIndex == 1) ? 1.00
                             : (divIndex == 2) ? 1.45
                             : (divIndex == 3) ? 2.00 : 1.75;
    const double buildSweep = (divIndex == 4 || mode == 2)
        ? 0.5 + 0.5 * std::sin (twoPi * modPhase)
        : 0.0;

    const double modeShiftOffset = (mode == 2) ? -3.0 : (mode == 1 ? -1.0 : 0.0);
    const double effectiveFormant = std::clamp (
        static_cast<double> (formantSemis) + modeShiftOffset + buildSweep * (mode == 2 ? 3.0 : 1.5),
        -12.0, 12.0);
    const double ratio = std::pow (2.0, effectiveFormant / 12.0);
    const double grainPeriodSec = (mode == 2) ? 0.060 : 0.045;
    const double grainSamples = std::max (64.0, sr * grainPeriodSec);
    const double rate = (1.0 - ratio) / grainSamples;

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

    const float formantBase = (mode == 2) ? 0.12f : (mode == 1 ? 0.22f : 0.18f);
    const float formantCoeff = std::clamp (formantBase + (static_cast<float> (effectiveFormant) + 12.0f) * 0.022f, 0.06f, 0.76f);
    formantStateL += formantCoeff * (pL - formantStateL);
    formantStateR += formantCoeff * (pR - formantStateR);
    pL = formantStateL;
    pR = formantStateR;

    lowStateL += 0.08f * (inL - lowStateL);
    lowStateR += 0.08f * (inR - lowStateR);

    const float growlBoost = (mode == 2) ? 1.35f : (mode == 1 ? 0.75f : 1.0f);
    const float drive = 1.0f + growl * 3.0f * growlBoost;
    const float norm = std::max (1e-4f, std::tanh (drive));
    pL = std::tanh ((pL + lowStateL * growl * 0.4f) * drive) / norm;
    pR = std::tanh ((pR + lowStateR * growl * 0.4f) * drive) / norm;

    const float mono = 0.5f * (inL + inR);
    const float absMono = std::abs (mono);
    const float envCoeff = (absMono > envFollower) ? 0.05f : 0.004f;
    envFollower += envCoeff * (absMono - envFollower);

    const float sign = mono >= 0.0f ? 1.0f : -1.0f;
    if (sign > 0.0f && lastSign <= 0.0f)
        subState = -subState;
    lastSign = sign;

    const float subLpCoeff = (mode == 2) ? 0.014f : 0.022f;
    subLpState += subLpCoeff * (subState - subLpState);

    const double ringHz = std::clamp ((mode == 2 ? 18.0 : 24.0) * divModScale, 10.0, 96.0);
    modPhase += ringHz / sr;
    if (modPhase >= 1.0) modPhase -= 1.0;

    const float ringDepth = (0.08f + (divIndex == 4 ? 0.10f : 0.04f)) * growl;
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

    const float subScale = (mode == 2) ? 0.90f : (mode == 1 ? 0.45f : 0.65f);
    const float subSig = std::tanh (subLpState * 1.4f) * envFollower * sub * subScale;

    float wetL = std::clamp ((pL + subSig) * ring * levelGain, -2.0f, 2.0f);
    float wetR = std::clamp ((pR + subSig) * ring * levelGain, -2.0f, 2.0f);

    if (mode == 1) // LAYER: trộn thêm vocal gốc để giữ độ rõ chữ
    {
        left  = std::clamp (inL * 0.55f + wetL * 0.75f, -2.0f, 2.0f);
        right = std::clamp (inR * 0.55f + wetR * 0.75f, -2.0f, 2.0f);
    }
    else
    {
        left  = wetL;
        right = wetR;
    }
}