#include "DoublerEffect.h"
#include <algorithm>
#include <cmath>

void DoublerEffect::prepare (double sampleRate)
{
    sr = sampleRate > 0.0 ? sampleRate : 44100.0;
    const int maxSamples = static_cast<int> (sr * 0.12) + 4;
    bufL.assign (static_cast<size_t> (maxSamples), 0.0f);
    bufR.assign (static_cast<size_t> (maxSamples), 0.0f);
    writeIdx = 0;
    phaseL = 0.0;
    phaseR = 0.25;
}

void DoublerEffect::processSample (float& left, float& right, bool active)
{
    const int size = static_cast<int> (bufL.size());
    if (size <= 4)
        return;

    bufL[static_cast<size_t> (writeIdx)] = left;
    bufR[static_cast<size_t> (writeIdx)] = right;

    if (active)
    {
        phaseL += 0.35 / sr;
        phaseR += 0.41 / sr;
        if (phaseL >= 1.0) phaseL -= 1.0;
        if (phaseR >= 1.0) phaseR -= 1.0;

        const float dSamplesL = (19.0f + 5.0f * std::sin (static_cast<float> (phaseL * 6.28318530718))) * 0.001f * static_cast<float> (sr);
        const float dSamplesR = (27.0f + 6.0f * std::sin (static_cast<float> (phaseR * 6.28318530718))) * 0.001f * static_cast<float> (sr);

        auto readInterp = [&] (const std::vector<float>& buf, float delaySamples) -> float
        {
            const float clamped = std::clamp (delaySamples, 1.0f, static_cast<float> (size - 2));
            float pos = static_cast<float> (writeIdx) - clamped;
            if (pos < 0.0f) pos += static_cast<float> (size);
            const int i0 = static_cast<int> (pos) % size;
            const int i1 = (i0 + 1) % size;
            const float frac = pos - static_cast<float> (i0);
            return buf[static_cast<size_t> (i0)] * (1.0f - frac) + buf[static_cast<size_t> (i1)] * frac;
        };

        const float dblL = readInterp (bufL, dSamplesL);
        const float dblR = readInterp (bufR, dSamplesR);

        // Hơi đảo pha nhẹ giữa 2 kênh để tạo độ rộng stereo
        left  = left  * 0.72f + dblL * 0.42f - dblR * 0.12f;
        right = right * 0.72f + dblR * 0.42f - dblL * 0.12f;
    }

    writeIdx = (writeIdx + 1) % size;
}