// Source/DSP/ThrowEffect.cpp
#include "ThrowEffect.h"
#include <algorithm>

void ThrowEffect::prepare (double sampleRate)
{
    sr = sampleRate > 0.0 ? sampleRate : 44100.0;
    size = static_cast<int> (sr * 2.0);
    bufL.assign (size, 0.0f); bufR.assign (size, 0.0f);
    writePos = 0;
}

void ThrowEffect::processSample (float dryL, float dryR, float& outL, float& outR, bool active, double bpm)
{
    const int delaySamples = std::clamp (static_cast<int> ((60.0 / bpm) * 0.5 * sr), 64, size - 1);
    const int readPos = (writePos - delaySamples + size) % size;
    const float delL = bufL[readPos], delR = bufR[readPos];
    const float send = active ? 0.85f : 0.0f;

    bufL[writePos] = dryL * send + delL * 0.45f;
    bufR[writePos] = dryR * send + delR * 0.45f;
    writePos = (writePos + 1) % size;

    outL += delL * 0.7f;
    outR += delR * 0.7f;
}