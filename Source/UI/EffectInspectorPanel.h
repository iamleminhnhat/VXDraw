#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <functional>
#include <string>
#include <utility>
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
    Doubler,
    Count
};

juce::Colour getEffectAccentColour (EffectType type) noexcept;

struct EffectKnobSpec
{
    juce::String paramId;
    juce::String label;
    double minVal = 0.0;
    double maxVal = 100.0;
    double defaultVal = 0.0;
    double step = 1.0;
    juce::String suffix;
    bool isInteger = false;
    bool isSignedDb = false;
    bool isDivisionIndex = false;
};

struct EffectPresetItem
{
    juce::String name;
    juce::String category;
    bool favorite = false;
    std::vector<std::pair<juce::String, float>> params;
};

struct EffectProfile
{
    EffectType type = EffectType::Phone;
    juce::String title;
    std::array<juce::String, 3> modeLabels { "SMOOTH", "BRIGHT", "DARK" };
    juce::String modeParamId;
    juce::String wetSoloParamId;
    juce::String bypassParamId;
    juce::String minRangeLabel { "1/16" };
    juce::String maxRangeLabel { "4 BARS" };
    EffectKnobSpec primaryKnob;
    std::array<EffectKnobSpec, 3> bottomKnobs;
    std::vector<EffectPresetItem> presets;
};

class ArcKnobComponent : public juce::Component
{
public:
    ArcKnobComponent (juce::AudioProcessorValueTreeState* state, bool isPrimary);

    void bindParameter (const EffectKnobSpec& spec, double initialValue);
    void setAccentColour (juce::Colour colour) noexcept;
    void stepValue (int direction);
    double getValue() const noexcept { return currentValue; }
    double getNormalized() const noexcept;
    void setValueNormalized (double norm, bool notify);

    std::function<void (double)> onValueChanged;

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;

private:
    juce::String formatValueText() const;

    juce::AudioProcessorValueTreeState* apvts = nullptr;
    bool primary = false;
    juce::Colour accentColour { 0xff5eb3ff };
    EffectKnobSpec spec;
    double currentValue = 0.0;
    float dragStartY = 0.0f;
    double dragStartVal = 0.0;
};

class WetSoloSwitchComponent : public juce::Component,
                               public juce::SettableTooltipClient,
                               private juce::Timer
{
public:
    WetSoloSwitchComponent();
    ~WetSoloSwitchComponent() override = default;

    void setToggleState (bool isOn, bool notify = false);
    bool getToggleState() const noexcept { return toggled; }

    std::function<void (bool)> onToggleChanged;

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;

private:
    void timerCallback() override;

    bool toggled = false;
    float thumbPos = 0.0f;
};

class EffectInspectorPanel : public juce::Component,
                             private juce::Timer
{
public:
    enum class TopTab { Presets, Edit, More };

    struct EffectStateSnapshot
    {
        int divIndex = 0;
        int modeIndex = 0;
        double primaryValue = 0.0;
        std::array<double, 3> bottomValues { 0.0, 0.0, 0.0 };
        bool wetSolo = false;
        bool bypassed = false;
        juce::String activePresetName;
    };

    EffectInspectorPanel (VXDrawAudioProcessor& processor,
                          juce::AudioProcessorValueTreeState* apvts);

    void setActiveEffect (EffectType effect);
    void setAccentColour (juce::Colour colour) noexcept;
    EffectType getActiveEffect() const noexcept { return activeEffect; }
    void switchTab (TopTab tab);
    void setEffectBypassed (EffectType effect, bool bypassed);

    const EffectStateSnapshot& getEffectState (EffectType effect) const noexcept;
    std::function<void (EffectType, const EffectStateSnapshot&)> onEffectChanged;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    struct PresetModel : public juce::ListBoxModel
    {
        explicit PresetModel (EffectInspectorPanel& o) : owner (o) {}
        int getNumRows() override;
        void paintListBoxItem (int rowNumber, juce::Graphics& g, int width, int height, bool rowIsSelected) override;
        void listBoxItemClicked (int row, const juce::MouseEvent& e) override;
        EffectInspectorPanel& owner;
    };

    void buildProfiles();
    void initDefaultStates();
    void bindKnobCallbacks();
    void notifyEffectChanged();
    void applyAccentToControls();

    void updateTopTabStyles();
    void updateModeButtonStyles();
    void updateWetSoloSwitchStyle (bool enabled);
    void stylePillButton (juce::Button& btn, bool active, bool useAccent);
    void syncFromState();
    void applyPreset (int index);
    void resetCurrentEffect();
    void timerCallback() override;

    VXDrawAudioProcessor& processor;
    juce::AudioProcessorValueTreeState* apvts = nullptr;

    std::array<EffectProfile, 7> profiles;
    std::array<EffectStateSnapshot, 7> effectStates;

    EffectType activeEffect = EffectType::Reverse;
    TopTab currentTab = TopTab::Edit;
    int selectedModeIndex = 0;
    juce::Colour accentColour { 0xff5eb3ff };

    juce::Rectangle<int> topBarBounds;
    juce::Rectangle<int> heroCardBounds;
    std::array<juce::Rectangle<int>, 3> bottomCardBounds;

    juce::TextButton presetsTabBtn { "PRESETS" };
    juce::TextButton editTabBtn    { "EDIT" };
    juce::TextButton moreTabBtn    { "MORE" };

    WetSoloSwitchComponent wetSoloSwitch;

    std::array<juce::TextButton, 3> modeButtons;
    ArcKnobComponent primaryKnob;
    juce::TextButton minusBtn { "-" };
    juce::TextButton plusBtn  { "+" };
    std::array<ArcKnobComponent, 3> bottomKnobs;

    PresetModel presetModel { *this };
    juce::ListBox presetList;
    juce::TextButton applyPresetBtn { "APPLY PRESET" };
    juce::TextButton resetEffectBtn { "RESET EFFECT" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EffectInspectorPanel)
};

} // namespace vxdraw