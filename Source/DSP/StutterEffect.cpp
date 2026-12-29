#include "StutterEffect.h"
#include <algorithm>

void StutterEffect::prepare (double sampleRate)
{
    sr = sampleRate > 0.0 ? sampleRate : 44100.0;
    size = static_cast<int> (sr * 2.0);
    bufL.assign (size, 0.0f);
    bufR.assign (size, 0.0f);
    writePos = startPos = offset = 0;
    wasActive = false;
}

void StutterEffect::pushSample (float left, float right)
{
    bufL[writePos] = left;
    bufR[writePos] = right;
    writePos = (writePos + 1) % size;
}

void StutterEffect::processSample (float& left, float& right, bool active, double bpm)
{
    if (! active) { wasActive = false; return; }
    const double safeBpm = bpm > 1.0 ? bpm : 120.0;
    const int len = std::max (64, static_cast<int> ((60.0 / safeBpm) * 0.25 * sr));
    if (! wasActive) { startPos = (writePos - len + size) % size; offset = 0; wasActive = true; }
    const int idx = (startPos + offset) % size;
    left = bufL[idx];
    right = bufR[idx];
    offset = (offset + 1) % len;
}