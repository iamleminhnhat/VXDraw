#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>

enum class EffectType
{
    None = 0,
    Phone,
    Stutter,
    Reverse,
    Throw,
    Tape,
    Demon,
    Doubler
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
    float curveAmount = 0.5f;     // [-1.0, 1.0] dieu chinh do cong/doc
    float fadeInBeats = 0.125f;   // fade vao dau vung (beats)
    float fadeOutBeats = 0.125f;  // fade ra cuoi vung (beats)
    float wetMix = 1.0f;          // [0.0, 1.0] cuong do hieu ung
    bool layerWithDry = false;    // false = thien wet/replace, true = tron lop
};

struct RegionEval
{
    int regionIndex = -1;
    EffectType type = EffectType::None;
    float envelope = 0.0f; // [0.0, 1.0] da ap curve + fade
    float wetMix = 0.0f;   // envelope * region.wetMix * cardMix
    bool layerWithDry = false;
};

class RegionStore
{
public:
    static constexpr int kMaxRegions = 64;
    static constexpr float kMinDurationBeats = 0.25f;

    void clear();
    void resetMixesToDefault (float mix = 1.0f);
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

    void setEffectMix (EffectType type, float mix);
    float getEffectMix (EffectType type) const;
    void applyMixToRegionsOfType (EffectType type, float mix);

    EffectType getEffectAt (float beat) const;
    RegionEval evaluateAt (float beat) const;

    std::array<EffectRegion, kMaxRegions> snapshotAll() const;
    const std::array<EffectRegion, kMaxRegions>& getAll() const { return regions; }

private:
    static int toMixSlot (EffectType type);
    static float sanitizeMix (float mix) noexcept;
    static float shapeCurve (float t, CurveShape shape, float amount);
    static float computeEnvelope (const EffectRegion& r, float beat);

    mutable juce::SpinLock lock;
    std::array<EffectRegion, kMaxRegions> regions {};
    std::array<float, 8> cardMix {{ 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f }};
};