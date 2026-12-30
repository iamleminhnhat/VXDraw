// StutterEffect.cpp
#include "StutterEffect.h"
#include <algorithm>
#include <cmath>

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
    rateVal   = std::isfinite (rateV) ? static_cast<float> (std::clamp (rateV, 0.0, 5.0)) : 1.0f;
    gate      = std::clamp (static_cast<float> (gatePct) * 0.01f, 0.05f, 1.0f);
    jitter    = std::clamp (static_cast<float> (jitterPct) * 0.01f, 0.0f, 1.0f);
    const double db = std::clamp (levelDb, -24.0, 12.0);
    levelGain = static_cast<float> (std::pow (10.0, db * 0.05));
    bypassed  = isBypassed;
}

void StutterEffect::pushSample (float left, float right)
{
    if (bufL.empty()) return;
    bufL[static_cast<size_t> (writePos)] = std::isfinite (left)  ? left  : 0.0f;
    bufR[static_cast<size_t> (writePos)] = std::isfinite (right) ? right : 0.0f;
    writePos = (writePos + 1) % size;
}

void StutterEffect::processSample (float& left, float& right, bool active, double bpm)
{
    if (! active || bypassed || bufL.empty())
    {
        wasActive = false;
        offset = 0;
        return;
    }

    const double safeBpm = (bpm > 1.0 && std::isfinite (bpm)) ? bpm : 120.0;

    // Chuẩn hóa rateVal: hỗ trợ cả thang [0..5] từ Inspector lẫn [0..1]
    const double rateNorm = (rateVal > 1.0f)
        ? std::clamp (static_cast<double> (rateVal) / 5.0, 0.0, 1.0)
        : std::clamp (static_cast<double> (rateVal), 0.0, 1.0);

    // 0: 1/4 (1.0 beat), 1: 1/8 (0.5), 2: 1/16 (0.25), 3: 1/32 (0.125), 4: BUILD (thu nhỏ dần theo Rate)
    const double beatsPerSlice = (divIndex == 0) ? 1.0
                             : (divIndex == 1) ? 0.5
                             : (divIndex == 2) ? 0.25
                             : (divIndex == 3) ? 0.125
                             : std::clamp (1.0 * (1.0 - rateNorm * 0.875), 0.125, 1.0);

    const int baseLen = std::clamp (static_cast<int> ((60.0 / safeBpm) * beatsPerSlice * sr), 64, size - 1);

    if (! wasActive || offset >= activeLen)
    {
        rng = rng * 1664525u + 1013904223u;
        const float rnd = (static_cast<float> (rng & 0xffffu) / 32768.0f) - 1.0f;
        const double jitterScale = (divIndex == 4) ? 0.12 : 0.35;
        activeLen = std::clamp (static_cast<int> (baseLen * (1.0 + rnd * jitter * jitterScale)), 64, size - 1);
        startPos  = (writePos - activeLen + size) % size;
        offset    = 0;
        wasActive = true;
    }

    const int idx = (startPos + offset) % size;
    const int gateEnd = std::clamp (static_cast<int> (activeLen * gate), 1, activeLen);
    float env = (offset < gateEnd) ? 1.0f : 0.0f;

    const int fade = std::min (32, activeLen / 4);
    if (fade > 0 && env > 0.0f)
    {
        if (offset < fade) env *= static_cast<float> (offset) / static_cast<float> (fade);
        if (gateEnd - offset < fade) env *= std::max (0.0f, static_cast<float> (gateEnd - offset) / static_cast<float> (fade));
    }

    left  = std::clamp (bufL[static_cast<size_t> (idx)] * env * levelGain, -2.0f, 2.0f);
    right = std::clamp (bufR[static_cast<size_t> (idx)] * env * levelGain, -2.0f, 2.0f);
    offset = (offset + 1) % activeLen;
}