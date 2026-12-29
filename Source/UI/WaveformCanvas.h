#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Core/RegionStore.h"
#include "../Core/VocalBuffer.h"
#include <array>
#include <functional>

class WaveformCanvas : public juce::Component,
                       public juce::FileDragAndDropTarget
{
public:
    static constexpr int kPoints = VocalBuffer::kPeakPoints;

    float loopBeats     = 16.0f;
    float viewStartBeat = 0.0f;
    float viewBeats     = 16.0f;
    EffectType activeTool = EffectType::Phone;

    std::function<void(float, float, EffectType)> onRegionAdded;
    std::function<void(float)> onRegionRemoved;
    std::function<void(const juce::File&)> onFileDropped;
    std::function<void(float newStartBeat, float newViewBeats)> onViewportChanged;

    std::function<const std::array<EffectRegion, RegionStore::kMaxRegions>&()> getRegions;
    std::function<bool()> hasLoadedVocal;
    std::function<const std::array<float, kPoints>&()> getVisiblePeaks;
    std::function<float()> getPlayheadBeat;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

private:
    bool dragging = false;
    float startBeat = 0.0f;
    float endBeat = 0.0f;

    float safeLoopBeats() const;
    float safeViewSpan() const;
    float safeViewStart() const;
    float xToBeat (float x) const;
    float beatToX (float beat) const;
    static juce::Colour colourFor (EffectType t);
    static juce::String nameFor (EffectType t);
};