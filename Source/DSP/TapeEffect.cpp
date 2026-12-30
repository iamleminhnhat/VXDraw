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
    stopEnv = 1.0f;
}

void TapeEffect::setParameters (int divIdx, double satNorm, double flutterPct,
                                double agePct, double levelDb, bool isBypassed) noexcept
{
    divIndex   = std::clamp (divIdx, 0, 4);
    satDrive   = 1.0f + std::clamp (static_cast<float> (satNorm), 0.0f, 1.0f) * 2.5f;
    flutterAmt = std::clamp (static_cast<float> (flutterPct) * 0.01f, 0.0f, 1.0f);
    ageAmt     = std::clamp (static_cast<float> (agePct) * 0.01f, 0.0f, 1.0f);
    const double db = std::clamp (levelDb, -24.0, 12.0);
    levelGain  = static_cast<float> (std::pow (10.0, db * 0.05));
    bypassed   = isBypassed;
}

void TapeEffect::processSample (float& left, float& right, bool active, double bpm)
{
    const float inL = std::isfinite (left)  ? left  : 0.0f;
    const float inR = std::isfinite (right) ? right : 0.0f;

    const int mode = std::clamp (modeIndex, 0, 2);
    const double safeBpm = (bpm > 1.0 && std::isfinite (bpm)) ? bpm : 120.0;
    const double divMult = (divIndex == 0) ? 0.5
                         : (divIndex == 1) ? 1.0
                         : (divIndex == 2) ? 2.0
                         : (divIndex == 3) ? 4.0 : 1.5;

    const double flutterMult = (mode == 2) ? 2.4 : (mode == 1 ? 1.3 : 0.6);
    const double rateHz = std::clamp ((safeBpm / 240.0) * divMult * (0.5 + flutterAmt * flutterMult), 0.15, 9.0);
    const double step = rateHz / sr;

    lfoPhase += step;
    if (lfoPhase >= 1.0)
        lfoPhase -= 1.0;

    const float mod = static_cast<float> (std::sin (lfoPhase * 6.283185307179586));
    const float baseDelaySamples = static_cast<float> (sr * (mode == 1 ? 0.018 : 0.012));
    const float flutterDepth = static_cast<float> (sr * (0.0005 + flutterAmt * (mode == 2 ? 0.0095 : 0.0045)));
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

    const float fbAmt = (active && ! bypassed) ? (mode == 1 ? 0.35f : 0.25f) : 0.0f;
    delayL[writePos] = std::tanh (inL + wetL * fbAmt);
    delayR[writePos] = std::tanh (inR + wetR * fbAmt);
    writePos = (writePos + 1) % delayL.size();

    // STOP: kéo tốc độ/biên độ xuống êm khi active; SPIN: nâng lại; WARBLE: giữ ổn định
    const float targetStop = (active && ! bypassed && mode == 0) ? 0.28f : 1.0f;
    const float stopCoeff = (mode == 1) ? 0.003f : 0.0012f;
    stopEnv += stopCoeff * (targetStop - stopEnv);

    if (! active || bypassed)
        return;

    const float satL = std::tanh (inL * satDrive);
    const float satR = std::tanh (inR * satDrive);

    float outL = satL * 0.65f + wetL * 0.35f;
    float outR = satR * 0.65f + wetR * 0.35f;

    const float lpAlpha = std::clamp (0.85f - ageAmt * 0.62f - (mode == 0 ? 0.22f : 0.0f), 0.08f, 0.95f);
    ageStateL += lpAlpha * (outL - ageStateL);
    ageStateR += lpAlpha * (outR - ageStateR);

    rng = rng * 1664525u + 1013904223u;
    const float hissScale = (mode == 2) ? 0.014f : 0.008f;
    const float hiss = ((static_cast<float> (rng & 0xffffu) / 32768.0f) - 1.0f) * (ageAmt * hissScale);

    left  = std::clamp ((ageStateL + hiss) * stopEnv * levelGain, -2.0f, 2.0f);
    right = std::clamp ((ageStateR - hiss * 0.7f) * stopEnv * levelGain, -2.0f, 2.0f);
}