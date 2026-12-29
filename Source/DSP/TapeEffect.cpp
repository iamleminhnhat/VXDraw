#include "TapeEffect.h"
#include <algorithm>
#include <cmath>

void TapeEffect::prepare (double sampleRate)
{
    sr = sampleRate > 0.0 ? sampleRate : 44100.0;
    const int maxSamples = static_cast<int> (sr * 0.25) + 4;
    delayL.assign (static_cast<size_t> (maxSamples), 0.0f);
    delayR.assign (static_cast<size_t> (maxSamples), 0.0f);
    writeIdx = 0;
    phase = 0.0;
    lpL = lpR = 0.0f;
    env = 0.0f;
}

void TapeEffect::processSample (float& left, float& right, bool active, double bpm)
{
    const int size = static_cast<int> (delayL.size());
    if (size <= 4)
        return;

    // Ghi buffer liên tục để khi bật vùng tape không bị hụt
    delayL[static_cast<size_t> (writeIdx)] = left;
    delayR[static_cast<size_t> (writeIdx)] = right;

    const float targetEnv = active ? 1.0f : 0.0f;
    const float coeff = active ? 0.0025f : 0.008f;
    env += (targetEnv - env) * coeff;

    const double lfoRate = std::max (0.5, bpm / 60.0) * 0.05;
    phase += lfoRate / sr;
    if (phase >= 1.0)
        phase -= 1.0;

    const float flutter = std::sin (static_cast<float> (phase * 6.28318530718));
    const float delayMs = 18.0f + env * 28.0f + flutter * (2.5f + env * 3.5f);
    const float delaySamples = std::clamp (delayMs * 0.001f * static_cast<float> (sr), 1.0f, static_cast<float> (size - 2));

    float readPos = static_cast<float> (writeIdx) - delaySamples;
    if (readPos < 0.0f)
        readPos += static_cast<float> (size);

    const int idx0 = static_cast<int> (readPos) % size;
    const int idx1 = (idx0 + 1) % size;
    const float frac = readPos - static_cast<float> (idx0);

    const float dL = delayL[static_cast<size_t> (idx0)] * (1.0f - frac) + delayL[static_cast<size_t> (idx1)] * frac;
    const float dR = delayR[static_cast<size_t> (idx0)] * (1.0f - frac) + delayR[static_cast<size_t> (idx1)] * frac;

    const float cut = 1.0f - env * 0.55f;
    lpL += (dL - lpL) * std::clamp (cut, 0.08f, 0.95f);
    lpR += (dR - lpR) * std::clamp (cut, 0.08f, 0.95f);

    const float drive = 1.0f + env * 1.8f;
    const float satL = std::tanh (lpL * drive) / std::tanh (drive);
    const float satR = std::tanh (lpR * drive) / std::tanh (drive);

    if (active || env > 0.001f)
    {
        left  = left  * (1.0f - env) + satL * env;
        right = right * (1.0f - env) + satR * env;
    }

    writeIdx = (writeIdx + 1) % size;
}