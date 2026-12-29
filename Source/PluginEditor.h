#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "UI/WaveformCanvas.h"
#include <array>
#include <memory>
#include <vector>

class VXDrawAudioProcessorEditor : public juce::AudioProcessorEditor,
                                   private juce::Timer,
                                   private juce::ScrollBar::Listener
{
public:
    enum class CanvasTool { Draw, Load, Cut, Pipette };
    enum class InspectorTab { Presets, Edit, More };

    explicit VXDrawAudioProcessorEditor (VXDrawAudioProcessor&);
    ~VXDrawAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct EffectCardModel
    {
        EffectType type;
        const char* label;
        juce::Colour accent;
        float mix = 1.0f;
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
    void drawArcDial (juce::Graphics& g, juce::Rectangle<float> area, float norm,
                      juce::Colour accent, const juce::String& topText,
                      const juce::String& label, bool largeDial);

    VXDrawAudioProcessor& audioProcessor;
    WaveformCanvas canvas;
    juce::ScrollBar hScrollBar { false };

    std::array<float, WaveformCanvas::kPoints> visiblePeaksCache {};
    std::unique_ptr<juce::FileChooser> fileChooser;

    CanvasTool activeTool = CanvasTool::Draw;
    InspectorTab activeTab = InspectorTab::Edit;
    EffectType selectedEffect = EffectType::Stutter;

    bool snapEnabled = true;
    bool shapeMode = false;
    bool wetSolo = false;
    float outGainDb = 0.0f;
    int lengthDivIndex = 1; // 0:1/4, 1:1/8, 2:1/16, 3:1/32, 4:BUILD
    float lengthValue = 0.5f;
    int repeatsValue = 0;   // 0 = all
    float riseDb = 0.0f;
    float levelDb = 0.0f;
    int cardScrollOffset = 0;

    std::vector<std::array<EffectRegion, RegionStore::kMaxRegions>> undoStack;
    std::vector<std::array<EffectRegion, RegionStore::kMaxRegions>> redoStack;

    juce::Rectangle<int> outSliderRect, saveBtnRect, moreBtnRect;
    juce::Rectangle<int> toolDrawRect, toolLoadRect, toolCutRect, toolPipetteRect;
    juce::Rectangle<int> clearRect, undoRect, redoRect, playRect, loopRect, toDawRect, snapRect, shapeRect;
    juce::Rectangle<int> tabPresetsRect, tabEditRect, tabMoreRect, wetSoloToggleRect;
    std::array<juce::Rectangle<int>, 5> divPillRects {};
    juce::Rectangle<int> mainDialRect, minusBtnRect, plusBtnRect, cardScrollRightRect;
    std::array<juce::Rectangle<int>, 3> subDialRects {};

    std::array<EffectCardModel, 6> effectCards {{
        { EffectType::Throw,   "THROW",   juce::Colour (0xFFFF5A36), 1.0f, false },
        { EffectType::Reverse, "REVERSE", juce::Colour (0xFF29B6F6), 0.8f, false },
        { EffectType::Stutter, "STUTTER", juce::Colour (0xFFFFD54F), 1.0f, true  },
        { EffectType::Tape,    "TAPE",    juce::Colour (0xFFF48FB1), 0.2f, false },
        { EffectType::Demon,   "DEMON",   juce::Colour (0xFF9575CD), 1.0f, false },
        { EffectType::Doubler, "DOUBLER", juce::Colour (0xFF6E737A), 0.5f, false }
    }};

    enum class DragTarget { None, OutGain, MainDial, SubRepeats, SubRise, SubLevel, CardMix };
    DragTarget dragTarget = DragTarget::None;
    int dragCardIndex = -1;
    int dragStartY = 0;
    float dragStartVal = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VXDrawAudioProcessorEditor)
};