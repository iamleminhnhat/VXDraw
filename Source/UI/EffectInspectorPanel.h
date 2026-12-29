#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <functional>
#include <vector>

class VXDrawAudioProcessor;

namespace vxdraw
{

enum class EffectType
{
    Phone = 0,
    Stutter,
    Reverse,
    Throw,
    Tape,
    Demon,
    Doubler
};

struct EffectKnobSpec
{
    juce::String paramId;
    juce::String label;
    double minVal = 0.0;
    double maxVal = 1.0;
    double defaultVal = 0.5;
    double step = 0.01;
    juce::String suffix;
    bool isInteger = false;
    bool isSignedDb = false;
    bool isDivisionIndex = false;
};

struct EffectProfile
{
    EffectType type = EffectType::Throw;
    juce::String title;
    std::array<juce::String, 5> divLabels { "1/4", "1/8", "1/16", "1/32", "BUILD" };
    juce::String divParamId;
    juce::String wetSoloParamId;
    EffectKnobSpec primaryKnob;
    std::array<EffectKnobSpec, 3> bottomKnobs;
    std::vector<std::pair<juce::String, std::vector<std::pair<juce::String, float>>>> presets;
};

class ArcKnobComponent : public juce::Component
{
public:
    ArcKnobComponent (juce::AudioProcessorValueTreeState* state, bool isPrimary);

    void bindParameter (const EffectKnobSpec& spec, double initialValue);
    void stepValue (int direction);
    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

    double getValue() const noexcept { return currentValue; }
    void setValueNormalized (double norm, bool notify = true);

    std::function<void(double newValue)> onValueChanged;

private:
    juce::AudioProcessorValueTreeState* apvts = nullptr;
    bool primary = false;
    EffectKnobSpec spec;
    double currentValue = 0.5;
    double dragStartVal = 0.5;
    float dragStartY = 0.0f;

    juce::String formatValueText() const;
    double getNormalized() const noexcept;
};

class EffectInspectorPanel : public juce::Component,
                             private juce::Timer
{
public:
    struct EffectStateSnapshot
    {
        int divIndex = 1;
        double primaryValue = 0.5;
        std::array<double, 3> bottomValues { 0.5, 0.5, 0.0 };
        bool wetSolo = false;
        juce::String activePresetName;
    };

    explicit EffectInspectorPanel (VXDrawAudioProcessor& processor,
                                   juce::AudioProcessorValueTreeState* state = nullptr);
    ~EffectInspectorPanel() override = default;

    std::function<void(EffectType, const EffectStateSnapshot&)> onEffectChanged;

    void setActiveEffect (EffectType effect);
    EffectType getActiveEffect() const noexcept { return activeEffect; }
    const EffectStateSnapshot& getEffectState (EffectType effect) const noexcept;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    enum class TopTab { Presets, Edit, More };

    VXDrawAudioProcessor& processor;
    juce::AudioProcessorValueTreeState* apvts = nullptr;
    EffectType activeEffect = EffectType::Throw;
    TopTab currentTab = TopTab::Edit;

    std::array<EffectProfile, 7> profiles;
    std::array<EffectStateSnapshot, 7> effectStates;

    juce::TextButton presetsTabBtn { "PRESETS" };
    juce::TextButton editTabBtn    { "EDIT" };
    juce::TextButton moreTabBtn    { "MORE" };

    juce::ToggleButton wetSoloBtn  { "WET SOLO" };

    std::array<juce::TextButton, 5> divButtons;
    int selectedDivIndex = 1;

    ArcKnobComponent primaryKnob;
    juce::TextButton minusBtn { "-" };
    juce::TextButton plusBtn  { "+" };

    std::array<ArcKnobComponent, 3> bottomKnobs;

    juce::ListBox presetList;
    juce::TextButton applyPresetBtn { "APPLY PRESET" };
    juce::TextButton resetEffectBtn { "RESET EFFECT" };

    class PresetModel : public juce::ListBoxModel
    {
    public:
        explicit PresetModel (EffectInspectorPanel& ownerIn) : owner (ownerIn) {}
        int getNumRows() override;
        void paintListBoxItem (int rowNumber, juce::Graphics& g, int width, int height, bool rowIsSelected) override;
        void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    private:
        EffectInspectorPanel& owner;
    };

    PresetModel presetModel { *this };

    void buildProfiles();
    void initDefaultStates();
    void bindKnobCallbacks();
    void notifyEffectChanged();
    void switchTab (TopTab tab);
    void updateTopTabStyles();
    void updateDivButtonStyles();
    void syncFromState();
    void applyPreset (int index);
    void resetCurrentEffect();
    void stylePillButton (juce::Button& btn, bool active, bool accentGold = true);
    void timerCallback() override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EffectInspectorPanel)
};

} // namespace vxdraw