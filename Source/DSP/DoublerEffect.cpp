#include "DoublerEffect.h"
#include <algorithm>
#include <cmath>

void DoublerEffect::prepare (double sampleRate)
{
    sr = (sampleRate > 0.0) ? sampleRate : 44100.0;
    bufL.fill (0.0f);
    bufR.fill (0.0f);
    writePos = 0;
    lfoPhase = 0.0;
}

void DoublerEffect::setParameters (int divIdx, double widthPct, double detuneCt,
                                   double delayM, double levelDb, bool isBypassed) noexcept
{
    divIndex    = std::clamp (divIdx, 0, 4);
    width       = std::clamp (static_cast<float> (widthPct) * 0.01f, 0.0f, 1.5f);
    detuneCents = std::clamp (static_cast<float> (detuneCt), 0.0f, 50.0f);
    delayMs     = std::clamp (static_cast<float> (delayM), 2.0f, 140.0f);
    const double db = std::clamp (levelDb, -24.0, 12.0);
    levelGain   = static_cast<float> (std::pow (10.0, db * 0.05));
    bypassed    = isBypassed;
}

void DoublerEffect::processSample (float& left, float& right, bool active)
{
    const float inL = std::isfinite (left)  ? left  : 0.0f;
    const float inR = std::isfinite (right) ? right : 0.0f;

    bufL[writePos] = inL;
    bufR[writePos] = inR;

    const double twoPi = 6.283185307179586;
    const int mode = std::clamp (modeIndex, 0, 2);

    const double divScale = (divIndex == 0) ? 0.50
                          : (divIndex == 1) ? 1.00
                          : (divIndex == 2) ? 1.75
                          : (divIndex == 3) ? 2.75 : 2.25;
    const double divDelayOffsetMs = (divIndex == 0) ? 18.0
                                  : (divIndex == 1) ? 8.0
                                  : (divIndex == 2) ? 2.0
                                  : (divIndex == 3) ? -4.0 : 12.0;

    const double modeDelayOffset = (mode == 0) ? -6.0 : (mode == 1 ? 14.0 : 6.0);
    const double modHz = std::clamp ((0.35 + (detuneCents / 50.0) * 2.2) * divScale, 0.15, 9.0);
    lfoPhase += modHz / sr;
    if (lfoPhase >= 1.0) lfoPhase -= 1.0;

    const float mod = static_cast<float> (std::sin (twoPi * lfoPhase));
    const double maxSamples = static_cast<double> (bufL.size() - 4);
    const double effectiveDelayMs = std::clamp (static_cast<double> (delayMs) + divDelayOffsetMs + modeDelayOffset, 2.0, 140.0);
    const double baseDelay = std::clamp (effectiveDelayMs * 0.001 * sr, 1.0, maxSamples);
    const double depthScale = (mode == 2) ? 1.45 : (mode == 0 ? 0.65 : 1.15);
    const double depth = (detuneCents / 50.0) * 0.0035 * sr * depthScale;

    auto readFrac = [&] (const std::array<float, 8192>& buf, double d) -> float
    {
        const double clamped = std::clamp (d, 1.0, maxSamples);
        const double pos = static_cast<double> (writePos) - clamped;
        const std::size_t n = buf.size();
        double wrapped = std::fmod (pos, static_cast<double> (n));
        if (wrapped < 0.0) wrapped += static_cast<double> (n);
        const std::size_t i0 = static_cast<std::size_t> (wrapped) % n;
        const std::size_t i1 = (i0 + 1) % n;
        const float frac = static_cast<float> (wrapped - std::floor (wrapped));
        return buf[i0] * (1.0f - frac) + buf[i1] * frac;
    };

    const float tapL = readFrac (bufL, baseDelay + mod * depth);
    const float tapR = readFrac (bufR, baseDelay - mod * depth);
    const float tap2L = readFrac (bufL, baseDelay * 1.35 - mod * depth * 0.7);
    const float tap2R = readFrac (bufR, baseDelay * 1.35 + mod * depth * 0.7);

    writePos = (writePos + 1) % bufL.size();

    if (! active || bypassed)
        return;

    const float stackMix = (mode == 2) ? 0.35f : 0.0f;
    const float mixL = inL * 0.60f + tapR * 0.50f + tap2R * stackMix;
    const float mixR = inR * 0.60f + tapL * 0.50f + tap2L * stackMix;

    const float widthBoost = (mode == 1) ? 0.35f : (mode == 0 ? -0.15f : 0.15f);
    const float mid  = 0.5f * (mixL + mixR);
    const float side = 0.5f * (mixL - mixR) * std::max (0.1f, 0.4f + width + widthBoost);

    left  = std::clamp ((mid + side) * levelGain, -2.0f, 2.0f);
    right = std::clamp ((mid - side) * levelGain, -2.0f, 2.0f);
}