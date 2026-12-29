#include "RegionStore.h"
#include <algorithm>
#include <cmath>

void RegionStore::clear()
{
    for (auto& r : regions)
    {
        r.active = false;
        r.type = EffectType::None;
        r.startBeat = 0.0f;
        r.endBeat = 0.0f;
    }
}

int RegionStore::add (float startBeat, float endBeat, EffectType type, float maxBeats)
{
    if (type == EffectType::None)
        return -1;

    const float limit = std::max (kMinDurationBeats, maxBeats);
    float s = std::min (startBeat, endBeat);
    float e = std::max (startBeat, endBeat);

    if (std::abs (e - s) < 0.05f)
        e = s + 1.0f;

    s = std::clamp (s, 0.0f, std::max (0.0f, limit - kMinDurationBeats));
    e = std::clamp (e, std::min (limit, s + kMinDurationBeats), limit);

    if (e <= s)
        return -1;

    for (int i = 0; i < kMaxRegions; ++i)
    {
        if (! regions[static_cast<size_t> (i)].active)
        {
            regions[static_cast<size_t> (i)] = { true, type, s, e };
            return i;
        }
    }

    return -1;
}

void RegionStore::removeAt (float beat)
{
    for (int i = kMaxRegions - 1; i >= 0; --i)
    {
        auto& r = regions[static_cast<size_t> (i)];
        if (r.active && beat >= r.startBeat && beat <= r.endBeat)
        {
            r.active = false;
            r.type = EffectType::None;
            return;
        }
    }
}

bool RegionStore::updateBounds (int index, float newStartBeat, float newEndBeat, float maxBeats)
{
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
    return true;
}

EffectType RegionStore::getEffectAt (float beat) const
{
    for (int i = kMaxRegions - 1; i >= 0; --i)
    {
        const auto& r = regions[static_cast<size_t> (i)];
        if (r.active && beat >= r.startBeat && beat < r.endBeat)
            return r.type;
    }

    return EffectType::None;
}