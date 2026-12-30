#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "EffectInspectorPanel.h"
#include <functional>

class EffectCardComponent : public juce::Component,
                            private juce::Timer
{
public:
    EffectCardComponent (vxdraw::EffectType type, const juce::String& cardTitle);
    ~EffectCardComponent() override = default;

    vxdraw::EffectType getEffectType() const noexcept { return effectType; }

    void setAccentColour (juce::Colour colour) noexcept;
    void setSelected (bool isSelected) noexcept;
    void setBypassed (bool isBypassed) noexcept;
    void setRegionCount (int count) noexcept;
    void setMixValue (float mix01) noexcept;
    void setAudioLoaded (bool loaded) noexcept;

    float getMixValue() const noexcept { return mixValue; }

    std::function<void (vxdraw::EffectType)> onSelect;
    std::function<void (vxdraw::EffectType, float)> onMixChanged;
    std::function<void (vxdraw::EffectType, bool)> onBypassToggled;

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void mouseEnter (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;

private:
    void timerCallback() override;
    juce::Rectangle<float> getKnobBounds() const noexcept;
    juce::Rectangle<float> getDotBounds() const noexcept;

    vxdraw::EffectType effectType;
    juce::String title;
    juce::Colour accentColour;

    bool selected = false;
    bool bypassed = false;
    bool hovered = false;
    bool audioLoaded = false;
    int regionCount = 0;
    float mixValue = 1.0f;

    float glowAnim = 0.0f;
    bool draggingMix = false;
    float dragStartY = 0.0f;
    float dragStartMix = 1.0f;
};