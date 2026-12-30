#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "UI/WaveformCanvas.h"
#include "UI/EffectInspectorPanel.h"
#include "UI/EffectCardComponent.h"
#include <array>
#include <limits>
#include <memory>
#include <vector>

class VXDrawAudioProcessorEditor : public juce::AudioProcessorEditor,
                                   private juce::Timer,
                                   private juce::ScrollBar::Listener
{
public:
    enum class CanvasTool { Draw, Load, Cut, Pipette };

    explicit VXDrawAudioProcessorEditor (VXDrawAudioProcessor&);
    ~VXDrawAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void selectEffect (vxdraw::EffectType effect);

private:
    void timerCallback() override;
    void scrollBarMoved (juce::ScrollBar* scrollBarThatHasMoved, double newRangeStart) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;

    void openFileChooser();
    void loadVocalFile (const juce::File& file);
    void applyLoadedVocalViewport();
    void refreshVisiblePeaks();
    void syncScrollBarRange();
    void updateLockState();
    void syncEffectCardsFromState();

    void pushUndoSnapshot();
    void undoRegions();
    void redoRegions();
    void bounceWetToDaw();

    static vxdraw::EffectType toInspectorEffect (EffectType type) noexcept;
    static EffectType fromInspectorEffect (vxdraw::EffectType type) noexcept;
    juce::Colour colorForEffect (EffectType type) const noexcept;
    juce::String nameForEffect (EffectType type) const noexcept;

    VXDrawAudioProcessor& audioProcessor;
    WaveformCanvas canvas;
    vxdraw::EffectInspectorPanel effectInspector;
    juce::ScrollBar hScrollBar { false };

    std::array<float, WaveformCanvas::kPoints> visiblePeaksCache {};
    std::unique_ptr<juce::FileChooser> fileChooser;

    CanvasTool activeTool = CanvasTool::Draw;
    EffectType selectedEffect = EffectType::Stutter;

    bool snapEnabled = true;
    bool shapeMode = false;
    bool wetSolo = false;
    float outGainDb = 0.0f;

    std::vector<std::array<EffectRegion, RegionStore::kMaxRegions>> undoStack;
    std::vector<std::array<EffectRegion, RegionStore::kMaxRegions>> redoStack;

    juce::Rectangle<int> outSliderRect, saveBtnRect, moreBtnRect;
    juce::Rectangle<int> toolDrawRect, toolLoadRect, toolCutRect, toolPipetteRect;
    juce::Rectangle<int> clearRect, undoRect, redoRect, playRect, loopRect, toDawRect, snapRect, shapeRect;

    std::array<std::unique_ptr<EffectCardComponent>, 7> effectCards;

    enum class DragTarget { None, OutGain };
    DragTarget dragTarget = DragTarget::None;
    int dragStartY = 0;
    float dragStartVal = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VXDrawAudioProcessorEditor)
};