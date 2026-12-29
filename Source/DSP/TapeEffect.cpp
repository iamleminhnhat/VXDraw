// TapeEffect.cpp
#include "TapeEffect.h"
#include <algorithm>
#include <cmath>

void TapeEffect::prepare (double sampleRate)
{
    sr = (sampleRate > 0.0) ? sampleRate : 44100.0;
    lfoPhase = 0.0;
    delayL.fill (0.0f);
    delayR.fill (0.0f);
    writePos = 0;
    ageStateL = 0.0f;
    ageStateR = 0.0f;
}

void TapeEffect::setParameters (int divIdx, double satNorm, double flutterPct,
                                double agePct, double levelDb, bool isBypassed) noexcept
{
    divIndex   = std::clamp (divIdx, 0, 4);
    satDrive   = 1.0f + std::clamp (static_cast<float> (satNorm), 0.0f, 1.0f) * 2.5f;
    flutterAmt = std::clamp (static_cast<float> (flutterPct) * 0.01f, 0.0f, 1.0f);
    ageAmt     = std::clamp (static_cast<float> (agePct) * 0.01f, 0.0f, 1.0f);
    levelGain  = std::pow (10.0f, std::clamp (static_cast<float> (levelDb), -24.0f, 12.0f) / 20.0f);
    bypassed   = isBypassed;
}

void TapeEffect::processSample (float& left, float& right, bool active, double bpm)
{
    const double safeBpm = (bpm > 1.0) ? bpm : 120.0;
    const double divMult = (divIndex == 0) ? 0.5
                         : (divIndex == 1) ? 1.0
                         : (divIndex == 2) ? 2.0
                         : (divIndex == 3) ? 4.0 : 1.5;
    const double rateHz = std::clamp ((safeBpm / 240.0) * divMult * (0.5 + flutterAmt * 1.8), 0.15, 8.0);
    const double step = rateHz / sr;

    lfoPhase += step;
    if (lfoPhase >= 1.0)
        lfoPhase -= 1.0;

    const float mod = static_cast<float> (std::sin (lfoPhase * 6.283185307179586));
    const float baseDelaySamples = static_cast<float> (sr * 0.012);
    const float flutterDepth = static_cast<float> (sr * (0.0005 + flutterAmt * 0.0045));
    const float delaySamples = std::clamp (baseDelaySamples + mod * flutterDepth,
                                             1.0f, static_cast<float> (delayL.size() - 2));

    auto readInterp = [&] (const std::array<float, 16384>& buf) -> float
    {
        const std::size_t maxSize = buf.size();
        const double readIdx = static_cast<double> (writePos) - static_cast<double> (delaySamples);
        double wrapped = std::fmod (readIdx, static_cast<double> (maxSize));
        if (wrapped < 0.0)
            wrapped += static_cast<double> (maxSize);

        const std::size_t i0 = static_cast<std::size_t> (wrapped) % maxSize;
        const std::size_t i1 = (i0 + 1) % maxSize;
        const float frac = static_cast<float> (wrapped - std::floor (wrapped));
        return buf[i0] + (buf[i1] - buf[i0]) * frac;
    };

    const float wetL = std::tanh (readInterp (delayL) * satDrive);
    const float wetR = std::tanh (readInterp (delayR) * satDrive);

    delayL[writePos] = std::tanh (left + wetL * 0.25f);
    delayR[writePos] = std::tanh (right + wetR * 0.25f);
    writePos = (writePos + 1) % delayL.size();

    if (! active || bypassed)
        return;

    const float satL = std::tanh (left * satDrive);
    const float satR = std::tanh (right * satDrive);

    float outL = satL * 0.65f + wetL * 0.35f;
    float outR = satR * 0.65f + wetR * 0.35f;

    // Age: low-pass tilt + hiss nhẹ
    const float lpAlpha = 0.85f - ageAmt * 0.62f;
    ageStateL += lpAlpha * (outL - ageStateL);
    ageStateR += lpAlpha * (outR - ageStateR);

    rng = rng * 1664525u + 1013904223u;
    const float hiss = ((static_cast<float> (rng & 0xffffu) / 32768.0f) - 1.0f) * (ageAmt * 0.008f);

    left  = (ageStateL + hiss) * levelGain;
    right = (ageStateR - hiss * 0.7f) * levelGain;
}