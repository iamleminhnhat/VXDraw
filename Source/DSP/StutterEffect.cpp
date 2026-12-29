// StutterEffect.cpp
#include "StutterEffect.h"
#include <algorithm>

void StutterEffect::prepare (double sampleRate)
{
    sr = sampleRate > 0.0 ? sampleRate : 44100.0;
    size = std::max (256, static_cast<int> (sr * 2.0));
    bufL.assign (static_cast<size_t> (size), 0.0f);
    bufR.assign (static_cast<size_t> (size), 0.0f);
    writePos = startPos = offset = 0;
    activeLen = 64;
    wasActive = false;
}

void StutterEffect::setParameters (int divIdx, double rateV, double gatePct,
                                   double jitterPct, double levelDb, bool isBypassed) noexcept
{
    divIndex  = std::clamp (divIdx, 0, 4);
    rateVal   = static_cast<float> (rateV);
    gate      = std::clamp (static_cast<float> (gatePct) * 0.01f, 0.05f, 1.0f);
    jitter    = std::clamp (static_cast<float> (jitterPct) * 0.01f, 0.0f, 1.0f);
    levelGain = std::pow (10.0f, std::clamp (static_cast<float> (levelDb), -24.0f, 12.0f) / 20.0f);
    bypassed  = isBypassed;
}

void StutterEffect::pushSample (float left, float right)
{
    if (bufL.empty()) return;
    bufL[static_cast<size_t> (writePos)] = left;
    bufR[static_cast<size_t> (writePos)] = right;
    writePos = (writePos + 1) % size;
}

void StutterEffect::processSample (float& left, float& right, bool active, double bpm)
{
    if (! active || bypassed || bufL.empty())
    {
        wasActive = false;
        return;
    }

    const double safeBpm = bpm > 1.0 ? bpm : 120.0;
    const double beatsPerSlice = (divIndex == 0) ? 0.25
                             : (divIndex == 1) ? 0.125
                             : (divIndex == 2) ? 0.0625
                             : (divIndex == 3) ? 0.03125
                             : std::clamp (0.25 - rateVal * 0.03, 0.02, 0.5);

    const int baseLen = std::clamp (static_cast<int> ((60.0 / safeBpm) * beatsPerSlice * sr), 64, size - 1);

    if (! wasActive || offset >= activeLen)
    {
        rng = rng * 1664525u + 1013904223u;
        const float rnd = (static_cast<float> (rng & 0xffffu) / 32768.0f) - 1.0f;
        activeLen = std::clamp (static_cast<int> (baseLen * (1.0 + rnd * jitter * 0.35)), 64, size - 1);
        startPos  = (writePos - activeLen + size) % size;
        offset    = 0;
        wasActive = true;
    }

    const int idx = (startPos + offset) % size;
    const int gateEnd = static_cast<int> (activeLen * gate);
    float env = (offset < gateEnd) ? 1.0f : 0.0f;

    const int fade = std::min (32, activeLen / 4);
    if (fade > 0 && env > 0.0f)
    {
        if (offset < fade) env *= static_cast<float> (offset) / static_cast<float> (fade);
        if (gateEnd - offset < fade) env *= std::max (0.0f, static_cast<float> (gateEnd - offset) / static_cast<float> (fade));
    }

    left  = bufL[static_cast<size_t> (idx)] * env * levelGain;
    right = bufR[static_cast<size_t> (idx)] * env * levelGain;
    offset = (offset + 1) % activeLen;
}