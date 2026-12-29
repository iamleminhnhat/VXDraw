#include "ReverseEffect.h"

void ReverseEffect::prepare (double sampleRate)
{
    size = static_cast<int> ((sampleRate > 0.0 ? sampleRate : 44100.0) * 2.0);
    bufL.assign (size, 0.0f);
    bufR.assign (size, 0.0f);
    writePos = 0;
    readPos = 0;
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
    if (! active)
    {
        wasActive = false;
        return;
    }

    if (! wasActive)
    {
        readPos = (writePos - 1 + size) % size;
        wasActive = true;
    }

    left  = bufL[readPos];
    right = bufR[readPos];
    readPos = (readPos - 1 + size) % size;
}