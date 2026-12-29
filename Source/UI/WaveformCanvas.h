// Source/UI/WaveformCanvas.h
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Core/RegionStore.h"
#include <array>
#include <functional>

class WaveformCanvas : public juce::Component
{
public:
    static constexpr int kPoints = 512;
    float loopBeats = 16.0f;
    EffectType activeTool = EffectType::Phone;

    std::function<void(float, float, EffectType)> onRegionAdded;
    std::function<void(float)> onRegionRemoved;
    std::function<const std::array<EffectRegion, RegionStore::kMaxRegions>&()> getRegions;
    std::function<const std::array<float, kPoints>&()> getWaveform;
    std::function<float()> getPlayheadBeat;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    bool dragging = false;
    float startBeat = 0.0f, endBeat = 0.0f;
    float xToBeat (float x) const;
    float beatToX (float beat) const;
    static juce::Colour colourFor (EffectType t);
};