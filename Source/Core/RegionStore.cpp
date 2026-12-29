// Source/Core/RegionStore.cpp
#include "RegionStore.h"
#include <algorithm>

void RegionStore::add (float startBeat, float endBeat, EffectType type, float maxBeats)
{
    if (startBeat > endBeat) std::swap (startBeat, endBeat);
    startBeat = std::clamp (startBeat, 0.0f, maxBeats);
    endBeat   = std::clamp (endBeat,   0.0f, maxBeats);
    if (endBeat - startBeat < 0.05f || type == EffectType::None) return;

    for (auto& r : regions)
    {
        if (! r.active)
        {
            r = { startBeat, endBeat, type, true };
            return;
        }
    }
}

void RegionStore::removeAt (float beat)
{
    for (int i = kMaxRegions - 1; i >= 0; --i)
    {
        if (regions[i].active && beat >= regions[i].startBeat && beat <= regions[i].endBeat)
        {
            regions[i].active = false;
            return;
        }
    }
}

void RegionStore::clear()
{
    for (auto& r : regions) r.active = false;
}

EffectType RegionStore::getEffectAt (float beat) const
{
    for (int i = kMaxRegions - 1; i >= 0; --i)
    {
        if (regions[i].active && beat >= regions[i].startBeat && beat <= regions[i].endBeat)
            return regions[i].type;
    }
    return EffectType::None;
}