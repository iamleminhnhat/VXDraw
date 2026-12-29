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
}

void TapeEffect::processSample (float& left, float& right, bool active, double bpm)
{
    const double safeBpm = (bpm > 1.0) ? bpm : 120.0;
    const double rateHz = std::clamp (safeBpm / 240.0, 0.25, 2.0);
    const double step = rateHz / sr;

    lfoPhase += step;
    if (lfoPhase >= 1.0)
        lfoPhase -= 1.0;

    const float mod = static_cast<float> (std::sin (lfoPhase * 6.283185307179586));
    const float baseDelaySamples = static_cast<float> (sr * 0.012);
    const float delaySamples = std::clamp (baseDelaySamples + mod * static_cast<float> (sr * 0.003),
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

    const float wetL = std::tanh (readInterp (delayL) * 1.35f);
    const float wetR = std::tanh (readInterp (delayR) * 1.35f);

    delayL[writePos] = std::tanh (left + wetL * 0.25f);
    delayR[writePos] = std::tanh (right + wetR * 0.25f);
    writePos = (writePos + 1) % delayL.size();

    if (active)
    {
        const float satL = std::tanh (left * 1.25f);
        const float satR = std::tanh (right * 1.25f);
        left  = satL * 0.65f + wetL * 0.35f;
        right = satR * 0.65f + wetR * 0.35f;
    }
}