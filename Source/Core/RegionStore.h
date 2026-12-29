// Source/Core/RegionStore.h
#pragma once
#include <array>

enum class EffectType : int { None = 0, Phone, Stutter, Reverse, Throw };

struct EffectRegion
{
    float startBeat = 0.0f;
    float endBeat   = 0.0f;
    EffectType type = EffectType::None;
    bool active     = false;
};

class RegionStore
{
public:
    static constexpr int kMaxRegions = 64;

    void add (float startBeat, float endBeat, EffectType type, float maxBeats);
    void removeAt (float beat);
    void clear();
    EffectType getEffectAt (float beat) const;
    const std::array<EffectRegion, kMaxRegions>& getAll() const { return regions; }

private:
    std::array<EffectRegion, kMaxRegions> regions {};
};