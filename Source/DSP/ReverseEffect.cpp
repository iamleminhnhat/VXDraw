#include "ReverseEffect.h"

void ReverseEffect::prepare (double sampleRate)
{
    const double sr = sampleRate > 0.0 ? sampleRate : 44100.0;
    size = static_cast<int> (sr * 2.0);
    bufL.assign (size, 0.0f);
    bufR.assign (size, 0.0f);
    writePos = readPos = 0;
    wasActive = false;
}

void ReverseEffect::pushSample (float left, float right)
{
    bufL[writePos] = left;
    bufR[writePos] = right;
    writePos = (writePos + 1) % size;
}

void ReverseEffect::processSample (float& left, float& right, bool active)
{
    if (! active) { wasActive = false; return; }
    if (! wasActive) { readPos = (writePos - 1 + size) % size; wasActive = true; }
    left = bufL[readPos];
    right = bufR[readPos];
    readPos = (readPos - 1 + size) % size;
}