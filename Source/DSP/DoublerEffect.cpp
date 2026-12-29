#include "DoublerEffect.h"
#include <algorithm>
#include <cmath>

void DoublerEffect::prepare (double sampleRate)
{
    sr = (sampleRate > 0.0) ? sampleRate : 44100.0;
    bufL.fill (0.0f);
    bufR.fill (0.0f);
    writePos = 0;
}

void DoublerEffect::processSample (float& left, float& right, bool active)
{
    const std::size_t delayL = static_cast<std::size_t> (std::clamp (sr * 0.018, 1.0, static_cast<double> (bufL.size() - 2)));
    const std::size_t delayR = static_cast<std::size_t> (std::clamp (sr * 0.027, 1.0, static_cast<double> (bufR.size() - 2)));

    const std::size_t readL = (writePos + bufL.size() - delayL) % bufL.size();
    const std::size_t readR = (writePos + bufR.size() - delayR) % bufR.size();

    const float tapL = bufL[readL];
    const float tapR = bufR[readR];

    bufL[writePos] = left;
    bufR[writePos] = right;
    writePos = (writePos + 1) % bufL.size();

    if (active)
    {
        const float wideL = left * 0.72f + tapR * 0.35f;
        const float wideR = right * 0.72f + tapL * 0.35f;
        left  = wideL;
        right = wideR;
    }
}