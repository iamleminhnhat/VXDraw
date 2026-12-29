#pragma once
#include <array>

enum class EffectType
{
    None = 0,
    Phone,
    Stutter,
    Reverse,
    Throw
};

struct EffectRegion
{
    bool active = false;
    EffectType type = EffectType::None;
    float startBeat = 0.0f;
    float endBeat = 0.0f;
};

class RegionStore
{
public:
    static constexpr int kMaxRegions = 64;
    static constexpr float kMinDurationBeats = 0.25f;

    void clear();
    int add (float startBeat, float endBeat, EffectType type, float maxBeats);
    void removeAt (float beat);
    bool updateBounds (int index, float newStartBeat, float newEndBeat, float maxBeats);

    EffectType getEffectAt (float beat) const;
    const std::array<EffectRegion, kMaxRegions>& getAll() const { return regions; }

private:
    std::array<EffectRegion, kMaxRegions> regions {};
};