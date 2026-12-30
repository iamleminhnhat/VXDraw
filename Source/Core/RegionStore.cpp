#include "RegionStore.h"
#include <algorithm>
#include <cmath>

int RegionStore::toMixSlot (EffectType type)
{
    const int idx = static_cast<int> (type);
    return (idx >= 0 && idx < 8) ? idx : 0;
}

float RegionStore::sanitizeMix (float mix) noexcept
{
    if (! std::isfinite (mix))
        return 1.0f;
    return std::clamp (mix, 0.0f, 1.0f);
}

void RegionStore::clear()
{
    const juce::SpinLock::ScopedLockType sl (lock);
    for (auto& r : regions)
        r = EffectRegion {};
}

void RegionStore::resetMixesToDefault (float mix)
{
    const juce::SpinLock::ScopedLockType sl (lock);
    const float val = sanitizeMix (mix);
    cardMix.fill (val);
}

int RegionStore::add (float startBeat, float endBeat, EffectType type, float maxBeats)
{
    if (type == EffectType::None)
        return -1;

    const juce::SpinLock::ScopedLockType sl (lock);

    const float limit = std::max (kMinDurationBeats, maxBeats);
    float s = std::min (startBeat, endBeat);
    float e = std::max (startBeat, endBeat);

    if (std::abs (e - s) < 0.05f)
        e = s + 1.0f;

    s = std::clamp (s, 0.0f, std::max (0.0f, limit - kMinDurationBeats));
    e = std::clamp (e, std::min (limit, s + kMinDurationBeats), limit);

    if (e <= s)
        return -1;

    const float defaultMix = sanitizeMix (cardMix[static_cast<size_t> (toMixSlot (type))]);

    for (int i = 0; i < kMaxRegions; ++i)
    {
        auto& slot = regions[static_cast<size_t> (i)];
        if (! slot.active)
        {
            slot = EffectRegion {};
            slot.active = true;
            slot.type = type;
            slot.startBeat = s;
            slot.endBeat = e;
            slot.wetMix = defaultMix;

            if (type == EffectType::Reverse)
            {
                slot.curveShape = CurveShape::Swell;
                slot.fadeInBeats = std::min (0.5f, (e - s) * 0.5f);
                slot.fadeOutBeats = 0.05f;
            }
            else if (type == EffectType::Throw)
            {
                slot.curveShape = CurveShape::EaseOut;
                slot.fadeInBeats = 0.05f;
                slot.fadeOutBeats = std::min (0.75f, (e - s) * 0.6f);
            }

            return i;
        }
    }

    return -1;
}

void RegionStore::removeAt (float beat)
{
    const juce::SpinLock::ScopedLockType sl (lock);
    const int idx = findIndexAt (beat);
    if (idx >= 0)
        regions[static_cast<size_t> (idx)] = EffectRegion {};
}

bool RegionStore::updateBounds (int index, float newStartBeat, float newEndBeat, float maxBeats)
{
    const juce::SpinLock::ScopedLockType sl (lock);

    if (index < 0 || index >= kMaxRegions)
        return false;

    auto& r = regions[static_cast<size_t> (index)];
    if (! r.active)
        return false;

    const float limit = std::max (kMinDurationBeats, maxBeats);
    float s = std::min (newStartBeat, newEndBeat);
    float e = std::max (newStartBeat, newEndBeat);

    s = std::clamp (s, 0.0f, std::max (0.0f, limit - kMinDurationBeats));
    e = std::clamp (e, std::min (limit, s + kMinDurationBeats), limit);

    r.startBeat = s;
    r.endBeat   = e;

    const float span = std::max (0.001f, e - s);
    r.fadeInBeats  = std::clamp (r.fadeInBeats, 0.0f, span * 0.5f);
    r.fadeOutBeats = std::clamp (r.fadeOutBeats, 0.0f, span * 0.5f);
    return true;
}

bool RegionStore::setEnvelope (int index,
                               CurveShape shape,
                               float curveAmount,
                               float fadeInBeats,
                               float fadeOutBeats,
                               float wetMix,
                               bool layerWithDry)
{
    const juce::SpinLock::ScopedLockType sl (lock);

    if (index < 0 || index >= kMaxRegions)
        return false;

    auto& r = regions[static_cast<size_t> (index)];
    if (! r.active)
        return false;

    const float span = std::max (0.0f, r.endBeat - r.startBeat);
    r.curveShape   = shape;
    r.curveAmount  = std::clamp (std::isfinite (curveAmount) ? curveAmount : 0.5f, -1.0f, 1.0f);
    r.fadeInBeats  = std::clamp (fadeInBeats, 0.0f, span * 0.5f);
    r.fadeOutBeats = std::clamp (fadeOutBeats, 0.0f, span * 0.5f);
    r.wetMix       = sanitizeMix (wetMix);
    r.layerWithDry = layerWithDry;
    return true;
}

int RegionStore::findIndexAt (float beat) const
{
    for (int i = kMaxRegions - 1; i >= 0; --i)
    {
        const auto& r = regions[static_cast<size_t> (i)];
        if (r.active && beat >= r.startBeat && beat < r.endBeat)
            return i;
    }

    return -1;
}

bool RegionStore::copyStyle (int sourceIndex, int targetIndex)
{
    const juce::SpinLock::ScopedLockType sl (lock);

    if (sourceIndex < 0 || sourceIndex >= kMaxRegions
     || targetIndex < 0 || targetIndex >= kMaxRegions
     || sourceIndex == targetIndex)
        return false;

    const auto& src = regions[static_cast<size_t> (sourceIndex)];
    auto& dst       = regions[static_cast<size_t> (targetIndex)];
    if (! src.active || ! dst.active)
        return false;

    dst.type         = src.type;
    dst.curveShape   = src.curveShape;
    dst.curveAmount  = src.curveAmount;
    dst.fadeInBeats  = src.fadeInBeats;
    dst.fadeOutBeats = src.fadeOutBeats;
    dst.wetMix       = src.wetMix;
    dst.layerWithDry = src.layerWithDry;
    return true;
}

void RegionStore::setEffectMix (EffectType type, float mix)
{
    const juce::SpinLock::ScopedLockType sl (lock);
    cardMix[static_cast<size_t> (toMixSlot (type))] = sanitizeMix (mix);
}

float RegionStore::getEffectMix (EffectType type) const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    return cardMix[static_cast<size_t> (toMixSlot (type))];
}

void RegionStore::applyMixToRegionsOfType (EffectType type, float mix)
{
    const juce::SpinLock::ScopedLockType sl (lock);
    const float clamped = sanitizeMix (mix);
    cardMix[static_cast<size_t> (toMixSlot (type))] = clamped;

    for (auto& r : regions)
    {
        if (r.active && r.type == type)
            r.wetMix = clamped;
    }
}

EffectType RegionStore::getEffectAt (float beat) const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    const int idx = findIndexAt (beat);
    if (idx < 0)
        return EffectType::None;
    return regions[static_cast<size_t> (idx)].type;
}

float RegionStore::shapeCurve (float t, CurveShape shape, float amount)
{
    const float x = std::clamp (t, 0.0f, 1.0f);
    float base = x;

    switch (shape)
    {
        case CurveShape::Linear:
            base = x;
            break;
        case CurveShape::EaseIn:
            base = x * x;
            break;
        case CurveShape::EaseOut:
            base = 1.0f - (1.0f - x) * (1.0f - x);
            break;
        case CurveShape::SCurve:
            base = x * x * (3.0f - 2.0f * x);
            break;
        case CurveShape::Swell:
            base = std::sin (x * 3.14159265f * 0.5f);
            break;
    }

    const float bend = std::clamp (amount, -1.0f, 1.0f) * 0.35f;
    const float shaped = base + bend * (base - base * base);
    return std::clamp (shaped, 0.0f, 1.0f);
}

float RegionStore::computeEnvelope (const EffectRegion& r, float beat)
{
    const float span = r.endBeat - r.startBeat;
    if (span <= 0.0001f || beat < r.startBeat || beat >= r.endBeat)
        return 0.0f;

    float env = 1.0f;

    if (r.fadeInBeats > 0.0001f && beat < r.startBeat + r.fadeInBeats)
    {
        const float t = (beat - r.startBeat) / r.fadeInBeats;
        env = std::min (env, shapeCurve (t, r.curveShape, r.curveAmount));
    }

    if (r.fadeOutBeats > 0.0001f && beat > r.endBeat - r.fadeOutBeats)
    {
        const float t = (r.endBeat - beat) / r.fadeOutBeats;
        env = std::min (env, shapeCurve (t, r.curveShape, r.curveAmount));
    }

    return std::clamp (env, 0.0f, 1.0f);
}

RegionEval RegionStore::evaluateAt (float beat) const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    const int idx = findIndexAt (beat);
    if (idx < 0)
        return {};

    const auto& r = regions[static_cast<size_t> (idx)];
    const float env = computeEnvelope (r, beat);
    const float cardScale = sanitizeMix (cardMix[static_cast<size_t> (toMixSlot (r.type))]);
    const float regMix = sanitizeMix (r.wetMix);

    RegionEval out;
    out.regionIndex  = idx;
    out.type         = r.type;
    out.envelope     = env;
    out.wetMix       = std::clamp (env * regMix * cardScale, 0.0f, 1.0f);
    out.layerWithDry = r.layerWithDry;
    return out;
}

std::array<EffectRegion, RegionStore::kMaxRegions> RegionStore::snapshotAll() const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    return regions;
}