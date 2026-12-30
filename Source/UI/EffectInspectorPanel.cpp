#include "EffectInspectorPanel.h"
#include "../PluginProcessor.h"
#include <algorithm>
#include <cmath>

namespace vxdraw
{

juce::Colour getEffectAccentColour (EffectType type) noexcept
{
    switch (type)
    {
        case EffectType::Phone:   return juce::Colour (0xffff9800);
        case EffectType::Throw:   return juce::Colour (0xffff5722);
        case EffectType::Reverse: return juce::Colour (0xff00b0ff);
        case EffectType::Stutter: return juce::Colour (0xffffd54f);
        case EffectType::Tape:    return juce::Colour (0xfff48fb1);
        case EffectType::Demon:   return juce::Colour (0xffb388ff);
        case EffectType::Doubler: return juce::Colour (0xff9aa0a6);
        default:                  return juce::Colour (0xff9aa0a6);
    }
}

namespace
{
const juce::Colour kBgPanel       { 0xff141517 };
const juce::Colour kBtnSurface    { 0xff1e2024 };
const juce::Colour kBtnBorder     { 0xff2b2e34 };
const juce::Colour kWetText       { 0xff67c7ff };
const juce::Colour kTrackArc      { 0xff282a30 };
const juce::Colour kTextMain      { 0xfff3f4f6 };
const juce::Colour kTextMuted     { 0xff8b909a };

juce::String formatDivisionLabel (int idx)
{
    switch (idx)
    {
        case 0:  return "1/1";
        case 1:  return "1/2";
        case 2:  return "1/4";
        case 3:  return "1/8";
        case 4:  return "1/16";
        case 5:  return "1/32";
        default: return "1/2";
    }
}

double divButtonToPrimaryValue (int divBtnIndex) noexcept
{
    switch (divBtnIndex)
    {
        case 0:  return 2.0;
        case 1:  return 3.0;
        case 2:  return 4.0;
        case 3:  return 5.0;
        default: return 1.0;
    }
}

int primaryValueToDivButton (double primaryVal) noexcept
{
    const int rounded = static_cast<int> (std::round (primaryVal));
    if (rounded >= 2 && rounded <= 5)
        return rounded - 2;
    return -1;
}
} // namespace

//==============================================================================
// ArcKnobComponent
//==============================================================================

ArcKnobComponent::ArcKnobComponent (juce::AudioProcessorValueTreeState* state, bool isPrimary)
    : apvts (state), primary (isPrimary)
{
    setRepaintsOnMouseActivity (true);
}

void ArcKnobComponent::setAccentColour (juce::Colour colour) noexcept
{
    if (accentColour == colour)
        return;

    accentColour = colour;
    repaint();
}

void ArcKnobComponent::bindParameter (const EffectKnobSpec& newSpec, double initialValue)
{
    spec = newSpec;
    currentValue = juce::jlimit (spec.minVal, spec.maxVal, initialValue);

    if (apvts != nullptr)
    {
        if (auto* param = apvts->getParameter (spec.paramId))
        {
            const double norm = static_cast<double> (param->getValue());
            currentValue = spec.minVal + norm * (spec.maxVal - spec.minVal);
        }
    }
    repaint();
}

void ArcKnobComponent::stepValue (int direction)
{
    const double step = spec.step > 0.0 ? spec.step : 0.01;
    const double nextVal = juce::jlimit (spec.minVal, spec.maxVal, currentValue + direction * step);
    const double norm = (spec.maxVal > spec.minVal)
        ? (nextVal - spec.minVal) / (spec.maxVal - spec.minVal)
        : 0.0;
    setValueNormalized (norm, true);
}

double ArcKnobComponent::getNormalized() const noexcept
{
    if (spec.maxVal <= spec.minVal)
        return 0.0;
    return juce::jlimit (0.0, 1.0, (currentValue - spec.minVal) / (spec.maxVal - spec.minVal));
}

void ArcKnobComponent::setValueNormalized (double norm, bool notify)
{
    const double clamped = juce::jlimit (0.0, 1.0, norm);
    double raw = spec.minVal + clamped * (spec.maxVal - spec.minVal);

    if (spec.isInteger || spec.isDivisionIndex)
        raw = std::round (raw);
    else if (spec.step > 0.0)
        raw = spec.minVal + std::round ((raw - spec.minVal) / spec.step) * spec.step;

    currentValue = juce::jlimit (spec.minVal, spec.maxVal, raw);

    if (notify)
    {
        if (apvts != nullptr)
        {
            if (auto* param = apvts->getParameter (spec.paramId))
            {
                const float outNorm = (spec.maxVal > spec.minVal)
                    ? static_cast<float> ((currentValue - spec.minVal) / (spec.maxVal - spec.minVal))
                    : 0.0f;
                param->setValueNotifyingHost (outNorm);
            }
        }
        if (onValueChanged)
            onValueChanged (currentValue);
    }
    repaint();
}

juce::String ArcKnobComponent::formatValueText() const
{
    if (spec.isDivisionIndex)
        return formatDivisionLabel (static_cast<int> (std::round (currentValue)));

    if (spec.isInteger)
        return juce::String (static_cast<int> (std::round (currentValue))) + spec.suffix;

    if (spec.isSignedDb)
    {
        const juce::String sign = currentValue > 0.05 ? "+" : "";
        return sign + juce::String (currentValue, 1) + spec.suffix;
    }

    return juce::String (currentValue, 1) + spec.suffix;
}

void ArcKnobComponent::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    const float diameter = std::min (bounds.getWidth(), bounds.getHeight()) - (primary ? 14.0f : 8.0f);
    const float thickness = primary ? 8.0f : 5.5f;
    const float radius = diameter * 0.5f;
    const auto centre = bounds.getCentre();

    const float startAngle = juce::degreesToRadians (215.0f);
    const float endAngle   = juce::degreesToRadians (505.0f);
    const float norm = static_cast<float> (getNormalized());
    const float activeEnd = startAngle + norm * (endAngle - startAngle);

    juce::Path bgArc;
    bgArc.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, endAngle, true);
    g.setColour (kTrackArc);
    g.strokePath (bgArc, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (norm > 0.001f)
    {
        juce::Path fgArc;
        fgArc.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, activeEnd, true);
        g.setColour (accentColour);
        g.strokePath (fgArc, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    g.setColour (kTextMain);
    g.setFont (juce::Font (juce::FontOptions (primary ? 34.0f : 16.0f).withStyle ("Bold")));
    const auto valRect = juce::Rectangle<float> (centre.x - radius * 0.90f,
                                                 centre.y - (primary ? 24.0f : 14.0f),
                                                 radius * 1.80f,
                                                 primary ? 42.0f : 24.0f);
    g.drawFittedText (formatValueText(), valRect.toNearestInt(), juce::Justification::centred, 1);

    g.setColour (kTextMuted);
    g.setFont (juce::Font (juce::FontOptions (primary ? 12.0f : 9.0f).withStyle ("Bold")));
    const auto lblRect = juce::Rectangle<float> (centre.x - radius * 0.90f,
                                                 centre.y + (primary ? 16.0f : 8.0f),
                                                 radius * 1.80f,
                                                 primary ? 20.0f : 14.0f);
    g.drawFittedText (spec.label.toUpperCase(), lblRect.toNearestInt(), juce::Justification::centred, 1);
}

void ArcKnobComponent::mouseDown (const juce::MouseEvent& e)
{
    if (! isEnabled()) return;
    dragStartY = e.position.y;
    dragStartVal = getNormalized();
    if (apvts != nullptr)
        if (auto* param = apvts->getParameter (spec.paramId))
            param->beginChangeGesture();
}

void ArcKnobComponent::mouseDrag (const juce::MouseEvent& e)
{
    if (! isEnabled()) return;
    const float deltaY = dragStartY - e.position.y;
    const float sensitivity = e.mods.isShiftDown() ? 1200.0f : 220.0f;
    setValueNormalized (dragStartVal + static_cast<double> (deltaY / sensitivity), true);
}

void ArcKnobComponent::mouseDoubleClick (const juce::MouseEvent&)
{
    if (! isEnabled()) return;
    const double defNorm = (spec.maxVal > spec.minVal)
        ? (spec.defaultVal - spec.minVal) / (spec.maxVal - spec.minVal)
        : 0.0;
    setValueNormalized (defNorm, true);
    if (apvts != nullptr)
        if (auto* param = apvts->getParameter (spec.paramId))
            param->endChangeGesture();
}

//==============================================================================
// WetSoloSwitchComponent
//==============================================================================

WetSoloSwitchComponent::WetSoloSwitchComponent()
{
    setRepaintsOnMouseActivity (true);
}

void WetSoloSwitchComponent::setToggleState (bool isOn, bool notify)
{
    const bool changed = (toggled != isOn);
    toggled = isOn;
    startTimerHz (60);
    repaint();

    if (notify && changed && onToggleChanged)
        onToggleChanged (toggled);
}

void WetSoloSwitchComponent::timerCallback()
{
    const float target = toggled ? 1.0f : 0.0f;
    const float diff = target - thumbPos;

    if (std::abs (diff) < 0.015f)
    {
        thumbPos = target;
        stopTimer();
    }
    else
    {
        thumbPos += diff * 0.28f;
    }

    repaint();
}

void WetSoloSwitchComponent::mouseDown (const juce::MouseEvent& e)
{
    if (! isEnabled() || ! getLocalBounds().contains (e.getPosition()))
        return;

    setToggleState (! toggled, true);
}

void WetSoloSwitchComponent::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced (1.0f, 3.0f);
    const float radius = bounds.getHeight() * 0.5f;

    juce::ColourGradient trackGrad (
        toggled ? juce::Colour (0xff5ce6b8) : juce::Colour (0xff25282f),
        bounds.getX(), bounds.getCentreY(),
        toggled ? juce::Colour (0xff4a88e5) : juce::Colour (0xff1c1e24),
        bounds.getRight(), bounds.getCentreY(),
        false);

    g.setGradientFill (trackGrad);
    g.fillRoundedRectangle (bounds, radius);

    g.setColour (toggled ? juce::Colour (0xff7ef2cb).withAlpha (0.45f)
                         : juce::Colour (0xff343842));
    g.drawRoundedRectangle (bounds, radius, 1.0f);

    const float padding = 3.0f;
    const float thumbDiameter = std::max (8.0f, bounds.getHeight() - padding * 2.0f);
    const float travel = std::max (0.0f, bounds.getWidth() - thumbDiameter - padding * 2.0f);
    const float thumbX = bounds.getX() + padding + thumbPos * travel;
    const float thumbY = bounds.getCentreY() - thumbDiameter * 0.5f;

    juce::DropShadow shadow (juce::Colours::black.withAlpha (0.45f), 6, { 0, 2 });
    juce::Path thumbPath;
    thumbPath.addEllipse (thumbX, thumbY, thumbDiameter, thumbDiameter);
    shadow.drawForPath (g, thumbPath);

    g.setColour (juce::Colours::white);
    g.fillEllipse (thumbX, thumbY, thumbDiameter, thumbDiameter);
}

//==============================================================================
// PresetModel
//==============================================================================

int EffectInspectorPanel::PresetModel::getNumRows()
{
    const auto& profile = owner.profiles[static_cast<size_t> (owner.activeEffect)];
    return static_cast<int> (profile.presets.size());
}

void EffectInspectorPanel::PresetModel::paintListBoxItem (int rowNumber, juce::Graphics& g,
                                                          int width, int height, bool rowIsSelected)
{
    const auto& profile = owner.profiles[static_cast<size_t> (owner.activeEffect)];
    if (rowNumber < 0 || rowNumber >= static_cast<int> (profile.presets.size()))
        return;

    const auto accent = owner.accentColour;
    g.fillAll (rowIsSelected ? accent.withMultipliedAlpha (0.24f).interpolatedWith (kBtnSurface, 0.55f) : kBtnSurface);
    g.setColour (rowIsSelected ? accent.brighter (0.25f) : kTextMain);
    g.setFont (juce::Font (juce::FontOptions (13.0f).withStyle ("Bold")));
    g.drawText (profile.presets[static_cast<size_t> (rowNumber)].first,
                12, 0, width - 24, height, juce::Justification::centredLeft);
}

void EffectInspectorPanel::PresetModel::listBoxItemClicked (int row, const juce::MouseEvent&)
{
    owner.applyPreset (row);
}

//==============================================================================
// EffectInspectorPanel
//==============================================================================

EffectInspectorPanel::EffectInspectorPanel (VXDrawAudioProcessor& proc,
                                           juce::AudioProcessorValueTreeState* state)
    : processor (proc),
      apvts (state),
      primaryKnob (state, true),
      bottomKnobs { ArcKnobComponent (state, false),
                    ArcKnobComponent (state, false),
                    ArcKnobComponent (state, false) }
{
    buildProfiles();
    initDefaultStates();
    bindKnobCallbacks();

    addAndMakeVisible (presetsTabBtn);
    addAndMakeVisible (editTabBtn);
    addAndMakeVisible (moreTabBtn);

    presetsTabBtn.onClick = [this] { switchTab (TopTab::Presets); };
    editTabBtn.onClick    = [this] { switchTab (TopTab::Edit); };
    moreTabBtn.onClick    = [this] { switchTab (TopTab::More); };

    addAndMakeVisible (wetSoloSwitch);
    wetSoloSwitch.onToggleChanged = [this] (bool enabled)
    {
        processor.setWetSolo (enabled);
        effectStates[static_cast<size_t> (activeEffect)].wetSolo = enabled;

        const auto& profile = profiles[static_cast<size_t> (activeEffect)];
        if (apvts != nullptr)
            if (auto* param = apvts->getParameter (profile.wetSoloParamId))
                param->setValueNotifyingHost (enabled ? 1.0f : 0.0f);

        updateWetSoloSwitchStyle (enabled);
        notifyEffectChanged();
    };

    for (int i = 0; i < 5; ++i)
    {
        auto& btn = divButtons[static_cast<size_t> (i)];
        addAndMakeVisible (btn);
        btn.onClick = [this, i]
        {
            const auto idx = static_cast<size_t> (activeEffect);
            const auto& profile = profiles[idx];
            auto& state = effectStates[idx];

            selectedDivIndex = i;
            state.divIndex = i;

            if (i < 4 && profile.primaryKnob.isDivisionIndex)
            {
                state.primaryValue = divButtonToPrimaryValue (i);
                primaryKnob.bindParameter (profile.primaryKnob, state.primaryValue);
            }

            updateDivButtonStyles();

            if (apvts != nullptr)
                if (auto* param = apvts->getParameter (profile.divParamId))
                    param->setValueNotifyingHost (static_cast<float> (i) / 4.0f);

            notifyEffectChanged();
        };
    }

    addAndMakeVisible (primaryKnob);
    addAndMakeVisible (minusBtn);
    addAndMakeVisible (plusBtn);

    stylePillButton (minusBtn, false, false);
    stylePillButton (plusBtn, false, false);
    minusBtn.onClick = [this] { primaryKnob.stepValue (-1); };
    plusBtn.onClick  = [this] { primaryKnob.stepValue (+1); };

    for (auto& knob : bottomKnobs)
        addAndMakeVisible (knob);

    presetList.setModel (&presetModel);
    presetList.setRowHeight (36);
    addChildComponent (presetList);
    addChildComponent (applyPresetBtn);
    addChildComponent (resetEffectBtn);

    stylePillButton (applyPresetBtn, true, true);
    stylePillButton (resetEffectBtn, false, false);

    applyPresetBtn.onClick = [this] { applyPreset (std::max (0, presetList.getSelectedRow())); };
    resetEffectBtn.onClick = [this] { resetCurrentEffect(); };

    setActiveEffect (EffectType::Throw);
    switchTab (TopTab::Edit);
    startTimerHz (15);
}

void EffectInspectorPanel::applyAccentToControls()
{
    primaryKnob.setAccentColour (accentColour);
    for (auto& knob : bottomKnobs)
        knob.setAccentColour (accentColour);

    updateTopTabStyles();
    updateDivButtonStyles();
    stylePillButton (applyPresetBtn, true, true);
    presetList.repaint();
}

void EffectInspectorPanel::setAccentColour (juce::Colour colour) noexcept
{
    if (accentColour == colour)
        return;

    accentColour = colour;
    applyAccentToControls();
    repaint();
}

void EffectInspectorPanel::buildProfiles()
{
    profiles[0] = {
        EffectType::Phone, "PHONE",
        { "1/4", "1/8", "1/16", "1/32", "BUILD" }, "phone_div", "phone_wet_solo", "phone_bypass",
        { "phone_band", "BANDWIDTH", 0.0, 100.0, 50.0, 1.0, "%" },
        {
            EffectKnobSpec { "phone_drive", "DRIVE", 0.0, 24.0, 6.0, 0.5, " dB", false, true },
            EffectKnobSpec { "phone_noise", "NOISE", 0.0, 100.0, 20.0, 1.0, "%" },
            EffectKnobSpec { "phone_level", "LEVEL", -24.0, 12.0, 0.0, 0.5, " dB", false, true }
        },
        {
            { "Classic GSM", { { "phone_band", 45.0f }, { "phone_drive", 9.0f }, { "phone_noise", 30.0f } } },
            { "Megaphone",   { { "phone_band", 75.0f }, { "phone_drive", 16.0f }, { "phone_noise", 15.0f } } }
        }
    };

    profiles[1] = {
        EffectType::Stutter, "STUTTER",
        { "1/4", "1/8", "1/16", "1/32", "BUILD" }, "stutter_div", "stutter_wet_solo", "stutter_bypass",
        { "stutter_rate", "RATE", 0.0, 5.0, 1.0, 1.0, "", false, false, true },
        {
            EffectKnobSpec { "stutter_gate",   "GATE",   0.0, 100.0, 60.0, 1.0, "%" },
            EffectKnobSpec { "stutter_jitter", "JITTER", 0.0, 100.0, 10.0, 1.0, "%" },
            EffectKnobSpec { "stutter_level",  "LEVEL",  -24.0, 12.0, 0.0, 0.5, " dB", false, true }
        },
        {
            { "Tight Chop", { { "stutter_rate", 4.0f }, { "stutter_gate", 50.0f } } },
            { "Riser Pump", { { "stutter_rate", 2.0f }, { "stutter_gate", 85.0f } } }
        }
    };

    profiles[2] = {
        EffectType::Reverse, "REVERSE",
        { "1/4", "1/8", "1/16", "1/32", "BUILD" }, "reverse_div", "reverse_wet_solo", "reverse_bypass",
        { "reverse_length", "LENGTH", 0.0, 5.0, 1.0, 1.0, "", false, false, true },
        {
            EffectKnobSpec { "reverse_fade",  "FADE",  0.0, 100.0, 35.0, 1.0, "%" },
            EffectKnobSpec { "reverse_pitch", "PITCH", -12.0, 12.0, 0.0, 1.0, " st", true, true },
            EffectKnobSpec { "reverse_level", "LEVEL", -24.0, 12.0, 0.0, 0.5, " dB", false, true }
        },
        {
            { "Swell Back", { { "reverse_length", 1.0f }, { "reverse_fade", 60.0f } } },
            { "Octave Flip",{ { "reverse_length", 2.0f }, { "reverse_pitch", 12.0f } } }
        }
    };

    profiles[3] = {
        EffectType::Throw, "THROW",
        { "1/4", "1/8", "1/16", "1/32", "BUILD" }, "throw_div", "throw_wet_solo", "throw_bypass",
        { "throw_length", "LENGTH", 0.0, 5.0, 1.0, 1.0, "", false, false, true },
        {
            EffectKnobSpec { "throw_repeats", "REPEATS", 0.0, 100.0, 100.0, 1.0, "%", false, false },
            EffectKnobSpec { "throw_rise",    "RISE",    -12.0, 24.0, 12.0, 0.5, " dB", false, true },
            EffectKnobSpec { "throw_level",   "LEVEL",   -24.0, 12.0, 0.0, 0.5, " dB", false, true }
        },
        {
            { "Vocal Tail", { { "throw_length", 1.0f }, { "throw_repeats", 100.0f }, { "throw_rise", 12.0f } } },
            { "Long Wash",  { { "throw_length", 0.0f }, { "throw_repeats", 80.0f },  { "throw_rise", 6.0f } } }
        }
    };

    profiles[4] = {
        EffectType::Tape, "TAPE",
        { "1/4", "1/8", "1/16", "1/32", "BUILD" }, "tape_div", "tape_wet_solo", "tape_bypass",
        { "tape_sat", "SATURATION", 0.0, 100.0, 45.0, 1.0, "%" },
        {
            EffectKnobSpec { "tape_flutter", "FLUTTER", 0.0, 100.0, 25.0, 1.0, "%" },
            EffectKnobSpec { "tape_age",     "AGE",     0.0, 100.0, 30.0, 1.0, "%" },
            EffectKnobSpec { "tape_level",   "LEVEL",   -24.0, 12.0, 0.0, 0.5, " dB", false, true }
        },
        {
            { "Warm Reel", { { "tape_sat", 55.0f }, { "tape_flutter", 15.0f }, { "tape_age", 25.0f } } },
            { "Lo-Fi Warble",{ { "tape_sat", 78.0f }, { "tape_flutter", 65.0f }, { "tape_age", 80.0f } } }
        }
    };

    profiles[5] = {
        EffectType::Demon, "DEMON",
        { "1/4", "1/8", "1/16", "1/32", "BUILD" }, "demon_div", "demon_wet_solo", "demon_bypass",
        { "demon_shift", "FORMANT", -12.0, 12.0, -5.0, 0.5, " st", false, true },
        {
            EffectKnobSpec { "demon_growl", "GROWL", 0.0, 100.0, 50.0, 1.0, "%" },
            EffectKnobSpec { "demon_sub",   "SUB",   0.0, 100.0, 40.0, 1.0, "%" },
            EffectKnobSpec { "demon_level", "LEVEL", -24.0, 12.0, 0.0, 0.5, " dB", false, true }
        },
        {
            { "Abyssal", { { "demon_shift", -7.0f }, { "demon_growl", 70.0f }, { "demon_sub", 60.0f } } },
            { "Demonic", { { "demon_shift", -12.0f }, { "demon_growl", 90.0f }, { "demon_sub", 80.0f } } }
        }
    };

    profiles[6] = {
        EffectType::Doubler, "DOUBLER",
        { "1/4", "1/8", "1/16", "1/32", "BUILD" }, "doubler_div", "doubler_wet_solo", "doubler_bypass",
        { "doubler_width", "WIDTH", 0.0, 100.0, 65.0, 1.0, "%" },
        {
            EffectKnobSpec { "doubler_detune", "DETUNE", 0.0, 50.0, 12.0, 0.5, " ct" },
            EffectKnobSpec { "doubler_delay",  "DELAY",  5.0, 60.0, 22.0, 1.0, " ms" },
            EffectKnobSpec { "doubler_level",  "LEVEL",  -24.0, 12.0, 0.0, 0.5, " dB", false, true }
        },
        {
            { "Wide Hook", { { "doubler_width", 85.0f }, { "doubler_detune", 15.0f } } },
            { "Chorus Vox",{ { "doubler_width", 70.0f }, { "doubler_detune", 28.0f }, { "doubler_delay", 35.0f } } }
        }
    };
}

void EffectInspectorPanel::initDefaultStates()
{
    for (size_t i = 0; i < profiles.size(); ++i)
    {
        const auto& p = profiles[i];
        effectStates[i].divIndex = 1;
        effectStates[i].primaryValue = p.primaryKnob.defaultVal;
        effectStates[i].bottomValues = {
            p.bottomKnobs[0].defaultVal,
            p.bottomKnobs[1].defaultVal,
            p.bottomKnobs[2].defaultVal
        };
        effectStates[i].wetSolo = false;
        effectStates[i].bypassed = false;
        effectStates[i].activePresetName.clear();
    }
}

void EffectInspectorPanel::bindKnobCallbacks()
{
    primaryKnob.onValueChanged = [this] (double val)
    {
        const auto idx = static_cast<size_t> (activeEffect);
        effectStates[idx].primaryValue = val;

        if (profiles[idx].primaryKnob.isDivisionIndex)
        {
            const int mappedDiv = primaryValueToDivButton (val);
            if (mappedDiv >= 0)
            {
                selectedDivIndex = mappedDiv;
                effectStates[idx].divIndex = mappedDiv;
                updateDivButtonStyles();
            }
        }
        notifyEffectChanged();
    };

    for (int i = 0; i < 3; ++i)
    {
        bottomKnobs[static_cast<size_t> (i)].onValueChanged = [this, i] (double val)
        {
            effectStates[static_cast<size_t> (activeEffect)].bottomValues[static_cast<size_t> (i)] = val;
            notifyEffectChanged();
        };
    }
}

void EffectInspectorPanel::notifyEffectChanged()
{
    if (onEffectChanged)
        onEffectChanged (activeEffect, effectStates[static_cast<size_t> (activeEffect)]);
}

void EffectInspectorPanel::setEffectBypassed (EffectType effect, bool bypassed)
{
    const auto idx = static_cast<size_t> (effect);
    if (idx >= effectStates.size())
        return;

    effectStates[idx].bypassed = bypassed;

    const auto& profile = profiles[idx];
    if (apvts != nullptr)
        if (auto* param = apvts->getParameter (profile.bypassParamId))
            param->setValueNotifyingHost (bypassed ? 1.0f : 0.0f);

    if (effect == activeEffect)
        notifyEffectChanged();
    else if (onEffectChanged)
        onEffectChanged (effect, effectStates[idx]);

    repaint();
}

const EffectInspectorPanel::EffectStateSnapshot& EffectInspectorPanel::getEffectState (EffectType effect) const noexcept
{
    return effectStates[static_cast<size_t> (effect)];
}

void EffectInspectorPanel::setActiveEffect (EffectType effect)
{
    activeEffect = effect;
    accentColour = getEffectAccentColour (activeEffect);
    applyAccentToControls();

    const auto& profile = profiles[static_cast<size_t> (activeEffect)];

    for (int i = 0; i < 5; ++i)
    {
        auto& btn = divButtons[static_cast<size_t> (i)];
        btn.setButtonText (profile.divLabels[static_cast<size_t> (i)]);
        if (activeEffect == EffectType::Demon)
            btn.setTooltip (i == 4 ? "DEMON BUILD: Formant/ring sweep" : "DEMON DIV: Ring/modulation rate");
        else if (activeEffect == EffectType::Doubler)
            btn.setTooltip (i == 4 ? "DOUBLER BUILD: Stereo sweep" : "DOUBLER DIV: LFO & tap delay rate");
        else
            btn.setTooltip (i == 4 ? "BUILD: Progressive rhythmic ramp" : "Rhythmic division");
    }

    presetList.updateContent();
    syncFromState();
    repaint();
}

void EffectInspectorPanel::switchTab (TopTab tab)
{
    currentTab = tab;
    updateTopTabStyles();

    const bool isEdit = (currentTab == TopTab::Edit);
    const bool isPresets = (currentTab == TopTab::Presets);
    const bool isMore = (currentTab == TopTab::More);

    wetSoloSwitch.setVisible (isEdit);
    for (auto& b : divButtons) b.setVisible (isEdit);
    primaryKnob.setVisible (isEdit);
    minusBtn.setVisible (isEdit);
    plusBtn.setVisible (isEdit);
    for (auto& k : bottomKnobs) k.setVisible (isEdit);

    presetList.setVisible (isPresets);
    applyPresetBtn.setVisible (isPresets);
    resetEffectBtn.setVisible (isMore);

    resized();
}

void EffectInspectorPanel::updateTopTabStyles()
{
    stylePillButton (presetsTabBtn, currentTab == TopTab::Presets, true);
    stylePillButton (editTabBtn,    currentTab == TopTab::Edit,    true);
    stylePillButton (moreTabBtn,    currentTab == TopTab::More,    true);
}

void EffectInspectorPanel::updateDivButtonStyles()
{
    for (int i = 0; i < 5; ++i)
        stylePillButton (divButtons[static_cast<size_t> (i)], i == selectedDivIndex, true);
}

void EffectInspectorPanel::updateWetSoloSwitchStyle (bool enabled)
{
    wetSoloSwitch.setTooltip (enabled
        ? "Wet Solo ON: monitoring wet signal only (independent of Mix & Bypass)"
        : "Wet Solo OFF: click to toggle wet-only monitoring (independent of Mix & Bypass)");
    repaint();
}

void EffectInspectorPanel::stylePillButton (juce::Button& btn, bool active, bool useAccent)
{
    const bool highlight = active && useAccent;
    const auto activeBg = accentColour.withMultipliedAlpha (0.24f).interpolatedWith (kBtnSurface, 0.55f);
    btn.setColour (juce::TextButton::buttonColourId, highlight ? activeBg : kBtnSurface);
    btn.setColour (juce::TextButton::textColourOffId, highlight ? accentColour.brighter (0.25f) : kTextMain);
    btn.setColour (juce::ComboBox::outlineColourId, highlight ? accentColour.withAlpha (0.7f) : kBtnBorder);
}

void EffectInspectorPanel::syncFromState()
{
    const auto& profile = profiles[static_cast<size_t> (activeEffect)];
    auto& state = effectStates[static_cast<size_t> (activeEffect)];

    const auto procSnap = processor.getEffectInspectorState (activeEffect);
    state.bypassed = procSnap.bypassed;
    state.divIndex = juce::jlimit (0, 4, procSnap.divIndex);

    bool solo = processor.getWetSolo();
    if (apvts != nullptr)
        if (auto* param = apvts->getParameter (profile.wetSoloParamId))
            solo = param->getValue() >= 0.5f;
    state.wetSolo = solo;
    wetSoloSwitch.setToggleState (solo, false);
    updateWetSoloSwitchStyle (solo);

    selectedDivIndex = state.divIndex;
    if (apvts != nullptr)
        if (auto* param = apvts->getParameter (profile.divParamId))
            selectedDivIndex = juce::jlimit (0, 4, static_cast<int> (std::round (param->getValue() * 4.0f)));
    state.divIndex = selectedDivIndex;
    updateDivButtonStyles();

    primaryKnob.bindParameter (profile.primaryKnob, state.primaryValue);
    for (int i = 0; i < 3; ++i)
        bottomKnobs[static_cast<size_t> (i)].bindParameter (profile.bottomKnobs[static_cast<size_t> (i)],
                                                              state.bottomValues[static_cast<size_t> (i)]);
}

void EffectInspectorPanel::applyPreset (int index)
{
    const auto& profile = profiles[static_cast<size_t> (activeEffect)];
    if (index < 0 || index >= static_cast<int> (profile.presets.size()))
        return;

    const auto& preset = profile.presets[static_cast<size_t> (index)];
    auto& state = effectStates[static_cast<size_t> (activeEffect)];
    state.activePresetName = preset.first;

    for (const auto& [paramId, value] : preset.second)
    {
        if (paramId == profile.primaryKnob.paramId)
            state.primaryValue = juce::jlimit (profile.primaryKnob.minVal, profile.primaryKnob.maxVal, static_cast<double> (value));

        for (int i = 0; i < 3; ++i)
            if (paramId == profile.bottomKnobs[static_cast<size_t> (i)].paramId)
                state.bottomValues[static_cast<size_t> (i)] = juce::jlimit (
                    profile.bottomKnobs[static_cast<size_t> (i)].minVal,
                    profile.bottomKnobs[static_cast<size_t> (i)].maxVal,
                    static_cast<double> (value));

        if (apvts != nullptr)
        {
            if (auto* param = apvts->getParameter (paramId))
            {
                const auto range = apvts->getParameterRange (paramId);
                const float norm = (range.end > range.start)
                    ? (value - range.start) / (range.end - range.start)
                    : 0.0f;
                param->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, norm));
            }
        }
    }

    syncFromState();
    notifyEffectChanged();
    switchTab (TopTab::Edit);
}

void EffectInspectorPanel::resetCurrentEffect()
{
    const auto& profile = profiles[static_cast<size_t> (activeEffect)];
    auto& state = effectStates[static_cast<size_t> (activeEffect)];

    state.divIndex = 1;
    state.primaryValue = profile.primaryKnob.defaultVal;
    state.bottomValues = {
        profile.bottomKnobs[0].defaultVal,
        profile.bottomKnobs[1].defaultVal,
        profile.bottomKnobs[2].defaultVal
    };
    state.wetSolo = false;
    state.bypassed = false;
    state.activePresetName.clear();

    auto setDefault = [this] (const EffectKnobSpec& spec)
    {
        if (apvts != nullptr)
        {
            if (auto* param = apvts->getParameter (spec.paramId))
            {
                const double norm = (spec.maxVal > spec.minVal)
                    ? (spec.defaultVal - spec.minVal) / (spec.maxVal - spec.minVal)
                    : 0.0;
                param->setValueNotifyingHost (static_cast<float> (norm));
            }
        }
    };

    setDefault (profile.primaryKnob);
    for (const auto& k : profile.bottomKnobs)
        setDefault (k);

    syncFromState();
    notifyEffectChanged();
    switchTab (TopTab::Edit);
}

void EffectInspectorPanel::timerCallback()
{
    if (apvts != nullptr)
        syncFromState();
    else
    {
        const bool solo = processor.getWetSolo();
        if (wetSoloSwitch.getToggleState() != solo)
        {
            wetSoloSwitch.setToggleState (solo, false);
            updateWetSoloSwitchStyle (solo);
        }
    }
}

void EffectInspectorPanel::paint (juce::Graphics& g)
{
    g.fillAll (kBgPanel);

    if (currentTab == TopTab::Edit)
    {
        const auto& profile = profiles[static_cast<size_t> (activeEffect)];
        const auto& state = effectStates[static_cast<size_t> (activeEffect)];
        const bool bypassed = state.bypassed;

        g.setColour (accentColour.brighter (0.15f));
        g.setFont (juce::Font (juce::FontOptions (18.0f).withStyle ("Bold")));
        g.drawText (profile.title, 20, 72, 150, 30, juce::Justification::centredLeft);

        g.setColour (bypassed ? juce::Colour (0xffff3b30) : juce::Colour (0xff4ade80));
        g.setFont (juce::Font (juce::FontOptions (10.0f).withStyle ("Bold")));
        g.drawText (bypassed ? "BYPASSED (RED DOT)" : "ACTIVE",
                    20, 99, 180, 16, juce::Justification::centredLeft);

        g.setColour (state.wetSolo ? kWetText : kTextMuted);
        g.setFont (juce::Font (juce::FontOptions (10.5f).withStyle ("Bold")));
        g.drawText (state.wetSolo ? "WET SOLO: ON" : "WET SOLO",
                    getWidth() - 96, 102, 84, 16, juce::Justification::centredRight);
    }

    if (! isEnabled())
    {
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRect (getLocalBounds());
        g.setColour (kTextMuted);
        g.setFont (juce::Font (juce::FontOptions (12.0f).withStyle ("Bold")));
        g.drawText ("LOAD VOCAL TO ENABLE", getLocalBounds().removeFromBottom (36), juce::Justification::centred);
    }
}

void EffectInspectorPanel::resized()
{
    auto area = getLocalBounds().reduced (12);

    auto topBar = area.removeFromTop (44);
    const int tabGap = 6;
    const int tabW = (topBar.getWidth() - tabGap * 2) / 3;
    presetsTabBtn.setBounds (topBar.removeFromLeft (tabW));
    topBar.removeFromLeft (tabGap);
    editTabBtn.setBounds (topBar.removeFromLeft (tabW));
    topBar.removeFromLeft (tabGap);
    moreTabBtn.setBounds (topBar);

    area.removeFromTop (14);

    if (currentTab == TopTab::Presets)
    {
        applyPresetBtn.setBounds (area.removeFromBottom (40));
        area.removeFromBottom (10);
        presetList.setBounds (area);
        return;
    }

    if (currentTab == TopTab::More)
    {
        resetEffectBtn.setBounds (area.removeFromTop (44));
        return;
    }

    auto headerRow = area.removeFromTop (36);
    wetSoloSwitch.setBounds (headerRow.removeFromRight (66));

    area.removeFromTop (12);

    auto divRow = area.removeFromTop (36);
    const int divGap = 3;
    const int divW = (divRow.getWidth() - divGap * 4) / 5;
    for (int i = 0; i < 5; ++i)
    {
        auto& btn = divButtons[static_cast<size_t> (i)];
        btn.setBounds (divRow.removeFromLeft (divW));
        if (i < 4) divRow.removeFromLeft (divGap);
    }

    area.removeFromTop (18);

    auto bottomRow = area.removeFromBottom (116);
    const int bGap = 8;
    const int bW = (bottomRow.getWidth() - bGap * 2) / 3;
    for (int i = 0; i < 3; ++i)
    {
        bottomKnobs[static_cast<size_t> (i)].setBounds (bottomRow.removeFromLeft (bW));
        if (i < 2) bottomRow.removeFromLeft (bGap);
    }

    area.removeFromBottom (12);

    auto stepRow = area.removeFromBottom (34);
    const int stepW = 54;
    const int centerX = stepRow.getCentreX();
    minusBtn.setBounds (centerX - stepW - 8, stepRow.getY(), stepW, stepRow.getHeight());
    plusBtn.setBounds  (centerX + 8,         stepRow.getY(), stepW, stepRow.getHeight());

    primaryKnob.setBounds (area);
}

} // namespace vxdraw