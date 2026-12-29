#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Core/RegionStore.h"
#include "../Core/VocalBuffer.h"
#include <array>
#include <functional>

class WaveformCanvas : public juce::Component
{
public:
    static constexpr int kPoints = VocalBuffer::kPeakPoints;
    float loopBeats = 16.0f;
    EffectType activeTool = EffectType::Phone;
    std::function<bool()> isSessionUnlocked;
    std::function<void(float, float, EffectType)> onRegionAdded;
    std::function<void(float)> onRegionRemoved;
    std::function<const std::array<EffectRegion, RegionStore::kMaxRegions>&()> getRegions;
    std::function<const std::array<float, kPoints>&()> getWaveform;
    std::function<bool()> hasRecordedVocal;
    std::function<const std::array<float, kPoints>&()> getRecordedPeaks;
    std::function<bool()> isRecordingVocal;
    std::function<float()> getPlayheadBeat;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    bool dragging = false;
    float startBeat = 0.0f;
    float endBeat = 0.0f;

    float safeLoopBeats() const;
    float xToBeat (float x) const;
    float beatToX (float beat) const;
    static juce::Colour colourFor (EffectType t);
    static juce::String nameFor (EffectType t);
};