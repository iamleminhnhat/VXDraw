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

enum class CurveShape
{
    Linear = 0,
    EaseIn,
    EaseOut,
    SCurve,
    Swell
};

struct EffectRegion
{
    bool active = false;
    EffectType type = EffectType::None;
    float startBeat = 0.0f;
    float endBeat = 0.0f;

    CurveShape curveShape = CurveShape::SCurve;
    float curveAmount = 0.5f;     // [-1.0, 1.0] điều chỉnh độ cong/dốc
    float fadeInBeats = 0.125f;   // fade vào đầu vùng (beats)
    float fadeOutBeats = 0.125f;  // fade ra cuối vùng (beats)
    float wetMix = 1.0f;          // [0.0, 1.0] cường độ hiệu ứng
    bool layerWithDry = false;    // false = thiên wet/replace, true = trộn lớp
};

struct RegionEval
{
    int regionIndex = -1;
    EffectType type = EffectType::None;
    float envelope = 0.0f; // [0.0, 1.0] đã áp curve + fade
    float wetMix = 0.0f;   // envelope * region.wetMix
    bool layerWithDry = false;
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

    bool setEnvelope (int index,
                      CurveShape shape,
                      float curveAmount,
                      float fadeInBeats,
                      float fadeOutBeats,
                      float wetMix,
                      bool layerWithDry = false);

    int findIndexAt (float beat) const;
    bool copyStyle (int sourceIndex, int targetIndex);

    EffectType getEffectAt (float beat) const;
    RegionEval evaluateAt (float beat) const;

    const std::array<EffectRegion, kMaxRegions>& getAll() const { return regions; }

private:
    static float shapeCurve (float t, CurveShape shape, float amount);
    static float computeEnvelope (const EffectRegion& r, float beat);

    std::array<EffectRegion, kMaxRegions> regions {};
};