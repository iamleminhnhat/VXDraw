#include "StutterEffect.h"
#include <algorithm>
#include <cmath>

void StutterEffect::prepare (double sampleRate)
{
    sr = sampleRate > 0.0 ? sampleRate : 44100.0;
    size = std::max (256, static_cast<int> (sr * 2.0));
    bufL.assign (static_cast<size_t> (size), 0.0f);
    bufR.assign (static_cast<size_t> (size), 0.0f);
    reset();
}

void StutterEffect::reset() noexcept
{
    writePos = startPos = offset = 0;
    activeLen = 64;
    wasActive = false;
    buildProgress = 0.0f;
    lastRateIdx = std::clamp (static_cast<int> (std::llround (rateVal)), 0, 5);
}

double StutterEffect::rateIndexToBeats (int rateIdx) noexcept
{
    // 0: 1/32, 1: 1/16, 2: 1/8, 3: 1/4, 4: 1/2, 5: 1/1 (4/4 bar)
    switch (std::clamp (rateIdx, 0, 5))
    {
        case 0:  return 0.125;
        case 1:  return 0.25;
        case 2:  return 0.5;
        case 3:  return 1.0;
        case 4:  return 2.0;
        case 5:  return 4.0;
        default: return 0.5;
    }
}

void StutterEffect::setParameters (int divIdx, double rateV, double gatePct,
                                   double jitterPct, double levelDb, bool isBypassed) noexcept
{
    divIndex  = std::clamp (divIdx, 0, 5);
    rateVal   = std::isfinite (rateV) ? static_cast<float> (std::clamp (rateV, 0.0, 5.0)) : 2.0f;
    gate      = std::clamp (static_cast<float> (gatePct) * 0.01f, 0.05f, 1.0f);
    jitter    = std::clamp (static_cast<float> (jitterPct) * 0.01f, 0.0f, 1.0f);
    const double db = std::clamp (std::isfinite (levelDb) ? levelDb : 0.0, -24.0, 12.0);
    levelGain = static_cast<float> (std::pow (10.0, db * 0.05));
    bypassed  = isBypassed;
}

void StutterEffect::pushSample (float left, float right)
{
    if (bufL.empty())
        return;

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
        buildProgress = 0.0f;
        return;
    }

    const int rateIdx = std::clamp (static_cast<int> (std::llround (rateVal)), 0, 5);
    if (rateIdx != lastRateIdx)
    {
        buildProgress = 0.0f;
        lastRateIdx = rateIdx;
        wasActive = false;
    }

    const double safeBpm = (bpm >= 40.0 && bpm <= 300.0 && std::isfinite (bpm)) ? bpm : 120.0;
    const double samplesPerBeat = (60.0 / safeBpm) * sr;
    const double rateNorm = static_cast<double> (rateIdx) / 5.0;

    const int mode = std::clamp (modeIndex, 0, 2);
    const bool isRollBuild = (mode == 1);

    if (! wasActive || offset >= activeLen)
    {
        double beatsPerSlice = rateIndexToBeats (rateIdx);

        if (isRollBuild)
        {
            const double shaped = std::pow (static_cast<double> (buildProgress), 1.35);
            const double minBeats = std::min (beatsPerSlice, 0.125);
            beatsPerSlice = beatsPerSlice + (minBeats - beatsPerSlice) * std::clamp (shaped, 0.0, 1.0);

            const double step = 0.05 + 0.14 * (1.0 - rateNorm * 0.5);
            buildProgress = static_cast<float> (std::min (1.0, static_cast<double> (buildProgress) + step));
        }

        const int baseLen = std::clamp (
            static_cast<int> (std::llround (samplesPerBeat * beatsPerSlice)),
            64,
            size - 1);

        rng = rng * 1664525u + 1013904223u;
        const float rnd = (static_cast<float> (rng & 0xffffu) / 32768.0f) - 1.0f;
        const double jitterScale = (mode == 2) ? 0.35 : (isRollBuild ? 0.08 : 0.25);

        activeLen = std::clamp (
            static_cast<int> (std::llround (static_cast<double> (baseLen) * (1.0 + rnd * jitter * jitterScale))),
            64,
            size - 1);

        startPos  = (writePos - activeLen + size) % size;
        offset    = 0;
        wasActive = true;
    }

    const int idx = (startPos + offset) % size;
    const int gateEnd = std::clamp (static_cast<int> (std::llround (activeLen * gate)), 1, activeLen);
    float env = (offset < gateEnd) ? 1.0f : 0.0f;

    const int fade = std::min (32, activeLen / 4);
    if (fade > 0 && env > 0.0f)
    {
        if (offset < fade)
            env *= static_cast<float> (offset) / static_cast<float> (fade);
        if (gateEnd - offset < fade)
            env *= std::max (0.0f, static_cast<float> (gateEnd - offset) / static_cast<float> (fade));
    }

    // BOUNCE thêm nhịp nảy biên độ nhẹ theo từng slice
    if (mode == 2 && activeLen > 0)
    {
        const float normPos = static_cast<float> (offset) / static_cast<float> (activeLen);
        env *= (0.72f + 0.28f * std::sin (3.14159265f * normPos));
    }

    left  = std::clamp (bufL[static_cast<size_t> (idx)] * env * levelGain, -2.0f, 2.0f);
    right = std::clamp (bufR[static_cast<size_t> (idx)] * env * levelGain, -2.0f, 2.0f);

    ++offset;
    if (offset >= activeLen)
        offset = activeLen;
}