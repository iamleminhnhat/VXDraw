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
        case EffectType::Demon:   return juce::Colour (0xffb388ff);
        case EffectType::Doubler: return juce::Colour (0xff4dd0e1);
        case EffectType::Phone:   return juce::Colour (0xffff9800);
        case EffectType::Reverse: return juce::Colour (0xff5eb3ff);
        case EffectType::Stutter: return juce::Colour (0xffffd54f);
        case EffectType::Tape:    return juce::Colour (0xfff48fb1);
        case EffectType::Throw:   return juce::Colour (0xffff5722);
        default:                  return juce::Colour (0xff9aa0a6);
    }
}

namespace
{
const juce::Colour kBgPanel       { 0xff101113 };
const juce::Colour kCardSurface   { 0xff15171a };
const juce::Colour kCardBorder    { 0xff23262c };
const juce::Colour kBtnSurface    { 0xff1a1c20 };
const juce::Colour kBtnBorder     { 0xff2b2e35 };
const juce::Colour kTextMain      { 0xfff3f4f6 };
const juce::Colour kTextMuted     { 0xff8b909a };

juce::String formatDivisionLabel (int idx)
{
    switch (idx)
    {
        case 0:  return "1/16";
        case 1:  return "1/8";
        case 2:  return "1/4";
        case 3:  return "1/2";
        case 4:  return "1/1";
        case 5:  return "4 BARS";
        default: return "1/1";
    }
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

    return juce::String (currentValue, 0) + spec.suffix;
}

void ArcKnobComponent::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    const float norm = static_cast<float> (getNormalized());

    const float startAngle = juce::degreesToRadians (215.0f);
    const float endAngle   = juce::degreesToRadians (505.0f);
    const float activeEnd  = startAngle + norm * (endAngle - startAngle);

    if (primary)
    {
        const auto centre = bounds.getCentre().translated (0.0f, -6.0f);
        const float radius = std::min (bounds.getWidth() * 0.40f, bounds.getHeight() * 0.38f);
        const float thickness = 11.0f;

        if (norm > 0.01f)
        {
            juce::Path glowArc;
            glowArc.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, activeEnd, true);
            g.setColour (accentColour.withAlpha (0.22f));
            g.strokePath (glowArc, juce::PathStrokeType (thickness + 10.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        juce::Path bgArc;
        bgArc.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, endAngle, true);
        g.setColour (juce::Colour (0xff23262d));
        g.strokePath (bgArc, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        for (int t = 0; t <= 6; ++t)
        {
            const float f = static_cast<float> (t) / 6.0f;
            const float ang = (startAngle + f * (endAngle - startAngle)) - juce::MathConstants<float>::halfPi;
            const float tx = centre.x + std::cos (ang) * radius;
            const float ty = centre.y + std::sin (ang) * radius;
            g.setColour (f <= norm ? juce::Colour (0xff0d1520).withAlpha (0.55f) : juce::Colour (0xff6b7280).withAlpha (0.6f));
            g.fillEllipse (tx - 1.6f, ty - 1.6f, 3.2f, 3.2f);
        }

        if (norm > 0.002f)
        {
            juce::Path fgArc;
            fgArc.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, activeEnd, true);
            g.setColour (accentColour);
            g.strokePath (fgArc, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        const float thumbAng = activeEnd - juce::MathConstants<float>::halfPi;
        const float tx = centre.x + std::cos (thumbAng) * radius;
        const float ty = centre.y + std::sin (thumbAng) * radius;
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillEllipse (tx - 10.0f, ty - 8.5f, 20.0f, 20.0f);
        g.setColour (juce::Colours::white);
        g.fillEllipse (tx - 9.0f, ty - 9.0f, 18.0f, 18.0f);

        g.setColour (kTextMain);
        g.setFont (juce::Font (juce::FontOptions (32.0f).withStyle ("Bold")));
        g.drawFittedText (formatValueText(),
                         juce::Rectangle<float> (centre.x - radius * 0.88f, centre.y - 26.0f, radius * 1.76f, 40.0f).toNearestInt(),
                         juce::Justification::centred, 1);

        g.setColour (kTextMuted);
        g.setFont (juce::Font (juce::FontOptions (11.0f).withStyle ("Bold")));
        g.drawFittedText (spec.label.toUpperCase(),
                         juce::Rectangle<float> (centre.x - radius * 0.88f, centre.y + 12.0f, radius * 1.76f, 18.0f).toNearestInt(),
                         juce::Justification::centred, 1);
    }
    else
    {
        auto knobArea = bounds.removeFromTop (bounds.getHeight() - 20.0f);
        const auto centre = knobArea.getCentre();
        const float radius = std::min (knobArea.getWidth(), knobArea.getHeight()) * 0.40f;
        const float arcR = radius;

        if (norm > 0.01f)
        {
            juce::Path glowArc;
            glowArc.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, activeEnd, true);
            g.setColour (accentColour.withAlpha (0.28f));
            g.strokePath (glowArc, juce::PathStrokeType (6.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        juce::Path bgArc;
        bgArc.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
        g.setColour (juce::Colour (0xff262930));
        g.strokePath (bgArc, juce::PathStrokeType (2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        if (norm > 0.002f)
        {
            juce::Path fgArc;
            fgArc.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, activeEnd, true);
            g.setColour (accentColour);
            g.strokePath (fgArc, juce::PathStrokeType (2.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        const float bodyR = std::max (6.0f, arcR - 4.0f);
        juce::ColourGradient knobGrad (
            juce::Colour (0xff22252b), centre.x, centre.y - bodyR,
            juce::Colour (0xff101114), centre.x, centre.y + bodyR,
            false);
        g.setGradientFill (knobGrad);
        g.fillEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);

        const float ptrAng = activeEnd - juce::MathConstants<float>::halfPi;
        const float px = centre.x + std::cos (ptrAng) * (bodyR * 0.64f);
        const float py = centre.y + std::sin (ptrAng) * (bodyR * 0.64f);
        g.setColour (juce::Colours::white);
        g.fillEllipse (px - 2.3f, py - 2.3f, 4.6f, 4.6f);

        g.setColour (kTextMuted);
        g.setFont (juce::Font (juce::FontOptions (9.5f).withStyle ("Bold")));
        g.drawFittedText (spec.label.toUpperCase(),
                         bounds.toNearestInt(),
                         juce::Justification::centred, 1);
    }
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

    g.setColour (toggled ? juce::Colour (0xff3d8bfd) : juce::Colour (0xff23262d));
    g.fillRoundedRectangle (bounds, radius);

    g.setColour (toggled ? juce::Colour (0xff74b0ff).withAlpha (0.55f) : juce::Colour (0xff343842));
    g.drawRoundedRectangle (bounds, radius, 1.0f);

    const float pad = 2.5f;
    const float diam = std::max (8.0f, bounds.getHeight() - pad * 2.0f);
    const float travel = std::max (0.0f, bounds.getWidth() - diam - pad * 2.0f);
    const float tx = bounds.getX() + pad + thumbPos * travel;
    const float ty = bounds.getCentreY() - diam * 0.5f;

    g.setColour (juce::Colours::white);
    g.fillEllipse (tx, ty, diam, diam);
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

    const auto& item = profile.presets[static_cast<size_t> (rowNumber)];
    const auto accent = owner.accentColour;

    g.fillAll (rowIsSelected ? accent.withMultipliedAlpha (0.22f).interpolatedWith (kBtnSurface, 0.55f) : kBtnSurface);
    g.setColour (rowIsSelected ? accent.brighter (0.2f) : kTextMain);
    g.setFont (juce::Font (juce::FontOptions (12.5f).withStyle ("Bold")));
    g.drawText (item.name, 12, 0, width - 110, height, juce::Justification::centredLeft);

    g.setColour (kTextMuted);
    g.setFont (juce::Font (juce::FontOptions (9.5f).withStyle ("Bold")));
    g.drawText (item.category.toUpperCase(), width - 98, 0, 86, height, juce::Justification::centredRight);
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

    for (int i = 0; i < 3; ++i)
    {
        auto& btn = modeButtons[static_cast<size_t> (i)];
        addAndMakeVisible (btn);
        btn.onClick = [this, i]
        {
            const auto idx = static_cast<size_t> (activeEffect);
            const auto& profile = profiles[idx];
            auto& state = effectStates[idx];

            selectedModeIndex = i;
            state.modeIndex = i;
            state.divIndex  = i;
            updateModeButtonStyles();

            if (apvts != nullptr)
                if (auto* param = apvts->getParameter (profile.modeParamId))
                    param->setValueNotifyingHost (static_cast<float> (i) / 2.0f);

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

    setActiveEffect (EffectType::Reverse);
    switchTab (TopTab::Edit);
    startTimerHz (15);
}

void EffectInspectorPanel::applyAccentToControls()
{
    primaryKnob.setAccentColour (accentColour);
    for (auto& knob : bottomKnobs)
        knob.setAccentColour (accentColour);

    updateTopTabStyles();
    updateModeButtonStyles();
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

// Trong EffectInspectorPanel::buildProfiles() — khớp enum Phone(0)..Doubler(6)
void EffectInspectorPanel::buildProfiles()
{
    // 0: Phone
    profiles[0] = {
        EffectType::Phone, "PHONE",
        { "PHONE", "RADIO", "MEGA" }, "phone_mode", "phone_wet_solo", "phone_bypass",
        "0%", "100%",
        { "phone_band", "DRIVE", 0.0, 100.0, 40.0, 1.0, "%" },
        {
            EffectKnobSpec { "phone_drive", "BAND",  0.0, 24.0, 6.0, 0.5, " dB", false, true },
            EffectKnobSpec { "phone_noise", "NOISE", 0.0, 100.0, 20.0, 1.0, "%" },
            EffectKnobSpec { "phone_level", "LEVEL", -24.0, 12.0, 0.0, 0.5, " dB", false, true }
        },
        {
            { "Cell",     "PHONE", true,  { { "phone_band", 40.0f }, { "phone_drive", 6.0f },  { "phone_noise", 15.0f } } },
            { "Red Line", "RADIO", false, { { "phone_band", 75.0f }, { "phone_drive", 16.0f }, { "phone_noise", 35.0f } } },
            { "Club",     "MEGA",  false, { { "phone_band", 88.0f }, { "phone_drive", 20.0f }, { "phone_noise", 10.0f } } }
        }
    };

    // 1: Stutter
    profiles[1] = {
        EffectType::Stutter, "STUTTER",
        { "SIMPLE", "ROLL", "BOUNCE" }, "stutter_mode", "stutter_wet_solo", "stutter_bypass",
        "1/32", "2 BARS",
        { "stutter_rate", "RATE", 0.0, 5.0, 2.0, 1.0, "", false, false, true },
        {
            EffectKnobSpec { "stutter_gate",   "GATE",   0.0, 100.0, 60.0, 1.0, "%" },
            EffectKnobSpec { "stutter_jitter", "JITTER", 0.0, 100.0, 10.0, 1.0, "%" },
            EffectKnobSpec { "stutter_level",  "LEVEL",  -24.0, 12.0, 0.0, 0.5, " dB", false, true }
        },
        {
            { "Dry Stutter", "SIMPLE", true,  { { "stutter_rate", 2.0f }, { "stutter_gate", 55.0f }, { "stutter_jitter", 0.0f } } },
            { "Roll",        "COLOUR", true,  { { "stutter_rate", 0.0f }, { "stutter_gate", 80.0f }, { "stutter_jitter", 12.0f } } },
            { "Bounce",      "FAVS",   false, { { "stutter_rate", 3.0f }, { "stutter_gate", 68.0f }, { "stutter_jitter", 25.0f } } }
        }
    };

    // 2: Reverse
    profiles[2] = {
        EffectType::Reverse, "REVERSE",
        { "SMOOTH", "BRIGHT", "DARK" }, "reverse_mode", "reverse_wet_solo", "reverse_bypass",
        "1/16", "4 BARS",
        { "reverse_length", "LENGTH", 0.0, 5.0, 4.0, 1.0, "", false, false, true },
        {
            EffectKnobSpec { "reverse_fade",  "SIZE",  0.0, 100.0, 35.0, 1.0, "%" },
            EffectKnobSpec { "reverse_pitch", "TONE",  -12.0, 12.0, 0.0, 1.0, " st", true, true },
            EffectKnobSpec { "reverse_level", "LEVEL", -24.0, 12.0, 0.0, 0.5, " dB", false, true }
        },
        {
            { "Half Bar Smooth", "SHORT",  true,  { { "reverse_length", 2.0f }, { "reverse_fade", 40.0f }, { "reverse_pitch", 0.0f } } },
            { "One Bar Bright",  "LONG",   true,  { { "reverse_length", 4.0f }, { "reverse_fade", 55.0f }, { "reverse_pitch", 12.0f } } },
            { "Quick Suck",      "COLOUR", false, { { "reverse_length", 1.0f }, { "reverse_fade", 75.0f }, { "reverse_pitch", -12.0f } } }
        }
    };

    // 3: Throw
    profiles[3] = {
        EffectType::Throw, "THROW",
        { "TAIL", "RISE", "WASH" }, "throw_mode", "throw_wet_solo", "throw_bypass",
        "1/16", "4 BARS",
        { "throw_length", "LENGTH", 0.0, 5.0, 3.0, 1.0, "", false, false, true },
        {
            EffectKnobSpec { "throw_repeats", "REPEATS", 0.0, 100.0, 100.0, 1.0, "%", false, false },
            EffectKnobSpec { "throw_rise",    "RISE",    -12.0, 24.0, 12.0, 0.5, " dB", false, true },
            EffectKnobSpec { "throw_level",   "LEVEL",   -24.0, 12.0, 0.0, 0.5, " dB", false, true }
        },
        {
            { "Vocal Tail", "TAIL", true,  { { "throw_length", 3.0f }, { "throw_repeats", 100.0f }, { "throw_rise", 12.0f } } },
            { "Long Wash",  "WASH", false, { { "throw_length", 4.0f }, { "throw_repeats", 80.0f },  { "throw_rise", 6.0f } } }
        }
    };

    // 4: Tape
    profiles[4] = {
        EffectType::Tape, "TAPE",
        { "STOP", "SPIN", "WARBLE" }, "tape_mode", "tape_wet_solo", "tape_bypass",
        "0%", "100%",
        { "tape_sat", "SATURATION", 0.0, 100.0, 45.0, 1.0, "%" },
        {
            EffectKnobSpec { "tape_flutter", "FLUTTER", 0.0, 100.0, 25.0, 1.0, "%" },
            EffectKnobSpec { "tape_age",     "AGE",     0.0, 100.0, 30.0, 1.0, "%" },
            EffectKnobSpec { "tape_level",   "LEVEL",   -24.0, 12.0, 0.0, 0.5, " dB", false, true }
        },
        {
            { "Stop 1/4",    "ALL",  true,  { { "tape_sat", 50.0f }, { "tape_flutter", 20.0f }, { "tape_age", 35.0f } } },
            { "Stop 1 Bar",  "FAVS", true,  { { "tape_sat", 65.0f }, { "tape_flutter", 35.0f }, { "tape_age", 55.0f } } },
            { "Spin-up 1/4", "ALL",  false, { { "tape_sat", 78.0f }, { "tape_flutter", 60.0f }, { "tape_age", 75.0f } } }
        }
    };

    // 5: Demon
    profiles[5] = {
        EffectType::Demon, "DEMON",
        { "FULL", "LAYER", "ABYSS" }, "demon_mode", "demon_wet_solo", "demon_bypass",
        "-12 st", "+12 st",
        { "demon_shift", "PITCH", -12.0, 12.0, -12.0, 1.0, " st", true, true },
        {
            EffectKnobSpec { "demon_growl", "GROWL", 0.0, 100.0, 50.0, 1.0, "%" },
            EffectKnobSpec { "demon_sub",   "SUB",   0.0, 100.0, 40.0, 1.0, "%" },
            EffectKnobSpec { "demon_level", "LEVEL", -24.0, 12.0, 0.0, 0.5, " dB", false, true }
        },
        {
            { "Full Demon",  "FULL",  true,  { { "demon_shift", -12.0f }, { "demon_growl", 70.0f }, { "demon_sub", 60.0f } } },
            { "Light Layer", "LAYER", false, { { "demon_shift", -5.0f },  { "demon_growl", 35.0f }, { "demon_sub", 30.0f } } },
            { "Abyss Build", "BUILD", true,  { { "demon_shift", -12.0f }, { "demon_growl", 85.0f }, { "demon_sub", 80.0f } } },
            { "Throat Grit", "HEAVY", false, { { "demon_shift", -7.0f },  { "demon_growl", 92.0f }, { "demon_sub", 50.0f } } }
        }
    };

    // 6: Doubler
    profiles[6] = {
        EffectType::Doubler, "DOUBLER",
        { "TIGHT", "WIDE", "STACK" }, "doubler_mode", "doubler_wet_solo", "doubler_bypass",
        "0%", "100%",
        { "doubler_width", "WIDTH", 0.0, 100.0, 65.0, 1.0, "%" },
        {
            EffectKnobSpec { "doubler_detune", "DETUNE", 0.0, 50.0, 12.0, 0.5, " ct" },
            EffectKnobSpec { "doubler_delay",  "DELAY",  5.0, 60.0, 22.0, 1.0, " ms" },
            EffectKnobSpec { "doubler_level",  "LEVEL",  -24.0, 12.0, 0.0, 0.5, " dB", false, true }
        },
        {
            { "Tight",     "TIGHT", true,  { { "doubler_width", 35.0f }, { "doubler_detune", 8.0f },  { "doubler_delay", 12.0f } } },
            { "Wide",      "WIDE",  true,  { { "doubler_width", 85.0f }, { "doubler_detune", 16.0f }, { "doubler_delay", 24.0f } } },
            { "Rap Stack", "STACK", false, { { "doubler_width", 95.0f }, { "doubler_detune", 22.0f }, { "doubler_delay", 18.0f } } },
            { "Haas",      "SPACE", false, { { "doubler_width", 75.0f }, { "doubler_detune", 4.0f },  { "doubler_delay", 36.0f } } }
        }
    };
}

void EffectInspectorPanel::initDefaultStates()
{
    for (size_t i = 0; i < profiles.size(); ++i)
    {
        const auto& p = profiles[i];
        effectStates[i].divIndex = 0;
        effectStates[i].modeIndex = 0;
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
        effectStates[static_cast<size_t> (activeEffect)].primaryValue = val;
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
    for (int i = 0; i < 3; ++i)
        modeButtons[static_cast<size_t> (i)].setButtonText (profile.modeLabels[static_cast<size_t> (i)]);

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
    for (auto& b : modeButtons) b.setVisible (isEdit);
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
    auto styleTab = [this] (juce::TextButton& btn, bool active, bool accentLabel)
    {
        btn.setColour (juce::TextButton::buttonColourId, active ? juce::Colour (0xff23262d) : juce::Colours::transparentBlack);
        btn.setColour (juce::TextButton::textColourOffId, accentLabel ? accentColour : (active ? kTextMain : kTextMuted));
        btn.setColour (juce::ComboBox::outlineColourId, active ? juce::Colour (0xff3a3f4a) : juce::Colours::transparentBlack);
    };

    styleTab (presetsTabBtn, currentTab == TopTab::Presets, true);
    styleTab (editTabBtn,    currentTab == TopTab::Edit,    false);
    styleTab (moreTabBtn,    currentTab == TopTab::More,    false);
}

void EffectInspectorPanel::updateModeButtonStyles()
{
    for (int i = 0; i < 3; ++i)
    {
        const bool active = (i == selectedModeIndex);
        auto& btn = modeButtons[static_cast<size_t> (i)];
        btn.setColour (juce::TextButton::buttonColourId, active ? juce::Colour (0xff25282f) : juce::Colour (0xff121316));
        btn.setColour (juce::TextButton::textColourOffId, active ? kTextMain : kTextMuted);
        btn.setColour (juce::ComboBox::outlineColourId, active ? juce::Colour (0xff3c414d) : juce::Colour (0xff23262d));
    }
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
    selectedModeIndex = juce::jlimit (0, 2, procSnap.modeIndex);
    state.modeIndex = selectedModeIndex;
    state.divIndex  = procSnap.divIndex;
    updateModeButtonStyles();

    bool solo = processor.getWetSolo();
    if (apvts != nullptr)
        if (auto* param = apvts->getParameter (profile.wetSoloParamId))
            solo = param->getValue() >= 0.5f;
    state.wetSolo = solo;
    wetSoloSwitch.setToggleState (solo, false);
    updateWetSoloSwitchStyle (solo);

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
    state.activePresetName = preset.name;

    for (const auto& [paramId, value] : preset.params)
    {
        if (paramId == profile.primaryKnob.paramId)
            state.primaryValue = juce::jlimit (profile.primaryKnob.minVal, profile.primaryKnob.maxVal, static_cast<double> (value));

        for (int i = 0; i < 3; ++i)
            if (paramId == profile.bottomKnobs[static_cast<size_t> (i)].paramId)
                state.bottomValues[static_cast<size_t> (i)] = juce::jlimit (
                    profile.bottomKnobs[static_cast<size_t> (i)].minVal,
                    profile.bottomKnobs[static_cast<size_t> (i)].maxVal,
                    static_cast<double> (value));
    }

    syncFromState();
    notifyEffectChanged();
    switchTab (TopTab::Edit);
}

void EffectInspectorPanel::resetCurrentEffect()
{
    const auto& profile = profiles[static_cast<size_t> (activeEffect)];
    auto& state = effectStates[static_cast<size_t> (activeEffect)];

    state.divIndex = 0;
    state.modeIndex = 0;
    state.primaryValue = profile.primaryKnob.defaultVal;
    state.bottomValues = {
        profile.bottomKnobs[0].defaultVal,
        profile.bottomKnobs[1].defaultVal,
        profile.bottomKnobs[2].defaultVal
    };
    state.wetSolo = false;
    state.bypassed = false;
    state.activePresetName.clear();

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

    g.setColour (juce::Colour (0xff15171b));
    g.fillRoundedRectangle (topBarBounds.toFloat(), 9.0f);
    g.setColour (kCardBorder);
    g.drawRoundedRectangle (topBarBounds.toFloat(), 9.0f, 1.0f);

    if (currentTab == TopTab::Edit)
    {
        const auto& profile = profiles[static_cast<size_t> (activeEffect)];
        const auto& state = effectStates[static_cast<size_t> (activeEffect)];

        g.setColour (kTextMain);
        g.setFont (juce::Font (juce::FontOptions (15.0f).withStyle ("Bold")));
        g.drawText (profile.title, 18, 66, 130, 26, juce::Justification::centredLeft);

        const juce::Rectangle<float> pill (static_cast<float> (getWidth() - 156), 69.0f, 76.0f, 22.0f);
        g.setColour (juce::Colour (0xff1a1d22));
        g.fillRoundedRectangle (pill, 11.0f);
        g.setColour (juce::Colour (0xff313640));
        g.drawRoundedRectangle (pill, 11.0f, 1.0f);
        g.setColour (kTextMuted);
        g.setFont (juce::Font (juce::FontOptions (9.0f).withStyle ("Bold")));
        g.drawText ("WET SOLO", pill.toNearestInt(), juce::Justification::centred);

        g.setColour (state.wetSolo ? kTextMain : kTextMuted);
        g.setFont (juce::Font (juce::FontOptions (9.5f).withStyle ("Bold")));
        g.drawText (state.wetSolo ? "ON" : "OFF", getWidth() - 75, 69, 24, 22, juce::Justification::centredRight);

        g.setColour (kCardSurface);
        g.fillRoundedRectangle (heroCardBounds.toFloat(), 14.0f);
        g.setColour (kCardBorder);
        g.drawRoundedRectangle (heroCardBounds.toFloat(), 14.0f, 1.0f);

        g.setColour (kTextMuted);
        g.setFont (juce::Font (juce::FontOptions (11.0f).withStyle ("Bold")));
        g.drawText (profile.minRangeLabel, heroCardBounds.getX() + 14, heroCardBounds.getBottom() - 32, 66, 20,
                   juce::Justification::centredLeft);
        g.drawText (profile.maxRangeLabel, heroCardBounds.getRight() - 80, heroCardBounds.getBottom() - 32, 66, 20,
                   juce::Justification::centredRight);

        for (const auto& card : bottomCardBounds)
        {
            g.setColour (kCardSurface);
            g.fillRoundedRectangle (card.toFloat(), 12.0f);
            g.setColour (kCardBorder);
            g.drawRoundedRectangle (card.toFloat(), 12.0f, 1.0f);
        }
    }

    if (! isEnabled())
    {
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRect (getLocalBounds());
    }
}

void EffectInspectorPanel::resized()
{
    auto area = getLocalBounds().reduced (10);

    topBarBounds = area.removeFromTop (40);
    auto topBar = topBarBounds.reduced (3);
    const int tabGap = 4;
    const int tabW = (topBar.getWidth() - tabGap * 2) / 3;
    presetsTabBtn.setBounds (topBar.removeFromLeft (tabW));
    topBar.removeFromLeft (tabGap);
    editTabBtn.setBounds (topBar.removeFromLeft (tabW));
    topBar.removeFromLeft (tabGap);
    moreTabBtn.setBounds (topBar);

    area.removeFromTop (12);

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

    auto headerRow = area.removeFromTop (32);
    wetSoloSwitch.setBounds (headerRow.removeFromRight (42));

    area.removeFromTop (10);

    auto modeRow = area.removeFromTop (36);
    const int modeGap = 6;
    const int modeW = (modeRow.getWidth() - modeGap * 2) / 3;
    for (int i = 0; i < 3; ++i)
    {
        modeButtons[static_cast<size_t> (i)].setBounds (modeRow.removeFromLeft (modeW));
        if (i < 2) modeRow.removeFromLeft (modeGap);
    }

    area.removeFromTop (12);

    auto bottomRow = area.removeFromBottom (106);
    const int bGap = 8;
    const int bW = (bottomRow.getWidth() - bGap * 2) / 3;
    for (int i = 0; i < 3; ++i)
    {
        auto rect = bottomRow.removeFromLeft (bW);
        bottomCardBounds[static_cast<size_t> (i)] = rect;
        bottomKnobs[static_cast<size_t> (i)].setBounds (rect.reduced (4, 6));
        if (i < 2) bottomRow.removeFromLeft (bGap);
    }

    area.removeFromBottom (10);

    heroCardBounds = area;
    auto heroInner = heroCardBounds.reduced (8);

    auto stepRow = heroInner.removeFromBottom (34);
    const int stepW = 46;
    const int cx = stepRow.getCentreX();
    minusBtn.setBounds (cx - stepW - 6, stepRow.getY(), stepW, stepRow.getHeight());
    plusBtn.setBounds  (cx + 6,         stepRow.getY(), stepW, stepRow.getHeight());

    primaryKnob.setBounds (heroInner);
}

} // namespace vxdraw