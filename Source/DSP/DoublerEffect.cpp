// DoublerEffect.cpp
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
    delayMs     = std::clamp (static_cast<float> (delayM), 2.0f, 80.0f);
    levelGain   = std::pow (10.0f, std::clamp (static_cast<float> (levelDb), -24.0f, 12.0f) / 20.0f);
    bypassed    = isBypassed;
}

void DoublerEffect::processSample (float& left, float& right, bool active)
{
    const float inL = left;
    const float inR = right;

    bufL[writePos] = inL;
    bufR[writePos] = inR;

    const double twoPi = 6.283185307179586;
    const double modHz = 0.35 + (detuneCents / 50.0) * 2.2;
    lfoPhase += modHz / sr;
    if (lfoPhase >= 1.0) lfoPhase -= 1.0;

    const float mod = static_cast<float> (std::sin (twoPi * lfoPhase));
    const double baseDelay = delayMs * 0.001 * sr;
    const double depth = (detuneCents / 50.0) * 0.004 * sr;

    auto readFrac = [&] (const std::array<float, 8192>& buf, double d) -> float
    {
        const double clamped = std::clamp (d, 1.0, static_cast<double> (buf.size() - 3));
        const std::size_t i0 = (writePos + buf.size() - static_cast<std::size_t> (clamped)) % buf.size();
        const std::size_t i1 = (i0 + 1) % buf.size();
        const float frac = static_cast<float> (clamped - std::floor (clamped));
        return buf[i0] * (1.0f - frac) + buf[i1] * frac;
    };

    const float tapL = readFrac (bufL, baseDelay + mod * depth);
    const float tapR = readFrac (bufR, baseDelay - mod * depth);

    writePos = (writePos + 1) % bufL.size();

    if (! active || bypassed)
        return;

    const float mixL = inL * 0.65f + tapR * 0.45f;
    const float mixR = inR * 0.65f + tapL * 0.45f;

    const float mid  = 0.5f * (mixL + mixR);
    const float side = 0.5f * (mixL - mixR) * (0.4f + width);

    left  = (mid + side) * levelGain;
    right = (mid - side) * levelGain;
}