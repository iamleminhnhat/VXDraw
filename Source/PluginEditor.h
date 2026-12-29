#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "UI/WaveformCanvas.h"
#include "UI/EffectInspectorPanel.h"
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
    struct EffectCardModel
    {
        EffectType type;
        const char* label;
        juce::Colour accent;
        float mix = 0.0f;
        bool activeCard = false;
        juce::Rectangle<int> bounds;
        juce::Rectangle<int> mixKnobBounds;
    };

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

    void pushUndoSnapshot();
    void undoRegions();
    void redoRegions();
    void bounceWetToDaw();

    static vxdraw::EffectType toInspectorEffect (EffectType type) noexcept;
    static EffectType fromInspectorEffect (vxdraw::EffectType type) noexcept;
    juce::Colour colorForEffect (EffectType type) const noexcept;
    juce::String nameForEffect (EffectType type) const noexcept;

    void drawMiniArcDial (juce::Graphics& g, juce::Rectangle<float> area, float norm,
                          juce::Colour accent, const juce::String& topText,
                          const juce::String& label);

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
    int cardScrollOffset = 0;

    std::array<double, 7> lastInspectorLevelsDb {
        std::numeric_limits<double>::quiet_NaN(),
        std::numeric_limits<double>::quiet_NaN(),
        std::numeric_limits<double>::quiet_NaN(),
        std::numeric_limits<double>::quiet_NaN(),
        std::numeric_limits<double>::quiet_NaN(),
        std::numeric_limits<double>::quiet_NaN(),
        std::numeric_limits<double>::quiet_NaN()
    };

    std::vector<std::array<EffectRegion, RegionStore::kMaxRegions>> undoStack;
    std::vector<std::array<EffectRegion, RegionStore::kMaxRegions>> redoStack;

    juce::Rectangle<int> outSliderRect, saveBtnRect, moreBtnRect;
    juce::Rectangle<int> toolDrawRect, toolLoadRect, toolCutRect, toolPipetteRect;
    juce::Rectangle<int> clearRect, undoRect, redoRect, playRect, loopRect, toDawRect, snapRect, shapeRect;
    juce::Rectangle<int> cardScrollRightRect;

    std::array<EffectCardModel, 6> effectCards {{
        { EffectType::Throw,   "THROW",   juce::Colour (0xFFFF5A36), 0.0f, false },
        { EffectType::Reverse, "REVERSE", juce::Colour (0xFF29B6F6), 0.0f, false },
        { EffectType::Stutter, "STUTTER", juce::Colour (0xFFFFD54F), 0.0f, true  },
        { EffectType::Tape,    "TAPE",    juce::Colour (0xFFF48FB1), 0.0f, false },
        { EffectType::Demon,   "DEMON",   juce::Colour (0xFF9575CD), 0.0f, false },
        { EffectType::Doubler, "DOUBLER", juce::Colour (0xFF6E737A), 0.0f, false }
    }};

    enum class DragTarget { None, OutGain, CardMix };
    DragTarget dragTarget = DragTarget::None;
    int dragCardIndex = -1;
    int dragStartY = 0;
    float dragStartVal = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VXDrawAudioProcessorEditor)
};