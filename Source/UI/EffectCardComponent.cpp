#include "EffectCardComponent.h"
#include <algorithm>
#include <cmath>

EffectCardComponent::EffectCardComponent (vxdraw::EffectType type, const juce::String& cardTitle)
    : effectType (type),
      title (cardTitle.toUpperCase()),
      accentColour (vxdraw::getEffectAccentColour (type))
{
    setRepaintsOnMouseActivity (true);
}

void EffectCardComponent::setAccentColour (juce::Colour colour) noexcept
{
    if (accentColour == colour)
        return;

    accentColour = colour;
    repaint();
}

void EffectCardComponent::setSelected (bool isSelected) noexcept
{
    if (selected == isSelected)
        return;

    selected = isSelected;
    startTimerHz (60);
    repaint();
}

void EffectCardComponent::setBypassed (bool isBypassed) noexcept
{
    if (bypassed == isBypassed)
        return;

    bypassed = isBypassed;
    repaint();
}

void EffectCardComponent::setRegionCount (int count) noexcept
{
    const int clamped = std::max (0, count);
    if (regionCount == clamped)
        return;

    regionCount = clamped;
    repaint();
}

void EffectCardComponent::setMixValue (float mix01) noexcept
{
    const float clamped = std::clamp (std::isfinite (mix01) ? mix01 : 1.0f, 0.0f, 1.0f);
    if (std::abs (mixValue - clamped) < 0.0005f)
        return;

    mixValue = clamped;
    repaint();
}

void EffectCardComponent::setAudioLoaded (bool loaded) noexcept
{
    if (audioLoaded == loaded)
        return;

    audioLoaded = loaded;
    repaint();
}

void EffectCardComponent::timerCallback()
{
    const float target = (selected || hovered) ? 1.0f : 0.0f;
    const float diff = target - glowAnim;

    if (std::abs (diff) < 0.02f)
    {
        glowAnim = target;
        stopTimer();
    }
    else
    {
        glowAnim += diff * 0.22f;
    }

    repaint();
}

juce::Rectangle<float> EffectCardComponent::getDotBounds() const noexcept
{
    auto b = getLocalBounds().toFloat().reduced (10.0f);
    const float d = 16.0f;
    return { b.getRight() - d - 2.0f, b.getY() + 1.0f, d, d };
}

juce::Rectangle<float> EffectCardComponent::getKnobBounds() const noexcept
{
    auto b = getLocalBounds().toFloat().reduced (10.0f);
    const float knobSize = std::clamp (b.getHeight() * 0.48f, 34.0f, 56.0f);
    return { b.getX() + 2.0f, b.getBottom() - knobSize - 2.0f, knobSize, knobSize };
}

void EffectCardComponent::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced (2.0f);
    const float corner = 12.0f;

    if (glowAnim > 0.01f)
    {
        juce::DropShadow cardGlow (accentColour.withAlpha (0.28f * glowAnim), 12, { 0, 0 });
        juce::Path cardPath;
        cardPath.addRoundedRectangle (bounds, corner);
        cardGlow.drawForPath (g, cardPath);
    }

    g.setColour (juce::Colour (0xff141517));
    g.fillRoundedRectangle (bounds, corner);

    const auto borderCol = selected
        ? accentColour.withAlpha (0.88f)
        : juce::Colour (0xff2a2d34).interpolatedWith (accentColour, 0.14f * glowAnim);
    g.setColour (borderCol);
    g.drawRoundedRectangle (bounds, corner, selected ? 1.6f : 1.0f);

    auto inner = bounds.reduced (10.0f);
    auto titleRect = inner.removeFromTop (20.0f).withTrimmedRight (24.0f);
    g.setColour (juce::Colour (0xfff3f4f6).withAlpha (audioLoaded ? 1.0f : 0.45f));
    g.setFont (juce::Font (juce::FontOptions (12.5f).withStyle ("Bold")));
    g.drawText (title, titleRect.toNearestInt(), juce::Justification::centredLeft, false);

    juce::String statusText;
    if (! audioLoaded)
        statusText = "DISABLED";
    else if (bypassed)
        statusText = "BYPASSED";
    else if (regionCount > 0)
        statusText = juce::String (regionCount) + (regionCount == 1 ? " AREA" : " AREAS");
    else
        statusText = "ON";

    g.setColour (bypassed ? juce::Colour (0xffff3b30) : juce::Colour (0xff9aa0a6));
    g.setFont (juce::Font (juce::FontOptions (9.5f).withStyle ("Bold")));
    g.drawText (statusText, inner.removeFromTop (15.0f).withTrimmedRight (24.0f).toNearestInt(),
                juce::Justification::centredLeft, false);

    const auto dotRect = getDotBounds();
    const auto dotCol = ! audioLoaded ? juce::Colour (0xff4b5563)
                                    : (bypassed ? juce::Colour (0xffff3b30) : accentColour);
    const auto dotCentre = dotRect.getCentre();

    juce::ColourGradient halo (
        dotCol.withAlpha (audioLoaded ? 0.45f : 0.15f), dotCentre.x, dotCentre.y,
        dotCol.withAlpha (0.0f), dotCentre.x + dotRect.getWidth() * 0.95f, dotCentre.y,
        true);
    g.setGradientFill (halo);
    g.fillEllipse (dotRect.expanded (8.0f));

    g.setColour (dotCol);
    g.fillEllipse (dotRect.reduced (2.0f));

    if (audioLoaded && ! bypassed)
    {
        g.setColour (dotCol.withAlpha (0.85f));
        g.fillEllipse (dotRect.getX() - 2.5f, dotRect.getBottom() - 2.0f, 2.5f, 2.5f);
        g.fillEllipse (dotRect.getRight() + 1.0f, dotRect.getBottom() - 3.5f, 2.2f, 2.2f);
    }

    const auto knobRect = getKnobBounds();
    const auto kCentre = knobRect.getCentre();
    const float radius = knobRect.getWidth() * 0.5f;
    const float arcRadius = radius - 3.0f;

    const float startAngle = juce::degreesToRadians (215.0f);
    const float endAngle   = juce::degreesToRadians (505.0f);
    const float activeEnd  = startAngle + mixValue * (endAngle - startAngle);
    const float alphaScale = (audioLoaded && ! bypassed) ? 1.0f : 0.35f;

    if (mixValue > 0.01f)
    {
        juce::Path glowArc;
        glowArc.addCentredArc (kCentre.x, kCentre.y, arcRadius, arcRadius, 0.0f, startAngle, activeEnd, true);
        g.setColour (accentColour.withAlpha (0.26f * alphaScale));
        g.strokePath (glowArc, juce::PathStrokeType (8.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    juce::Path bgArc;
    bgArc.addCentredArc (kCentre.x, kCentre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
    g.setColour (juce::Colour (0xff262930));
    g.strokePath (bgArc, juce::PathStrokeType (4.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (mixValue > 0.005f)
    {
        juce::Path fgArc;
        fgArc.addCentredArc (kCentre.x, kCentre.y, arcRadius, arcRadius, 0.0f, startAngle, activeEnd, true);
        g.setColour (accentColour.withAlpha (alphaScale));
        g.strokePath (fgArc, juce::PathStrokeType (4.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const float bodyR = std::max (6.0f, arcRadius - 3.8f);
    juce::ColourGradient knobGrad (
        juce::Colour (0xff23262c), kCentre.x, kCentre.y - bodyR,
        juce::Colour (0xff121316), kCentre.x, kCentre.y + bodyR,
        false);
    g.setGradientFill (knobGrad);
    g.fillEllipse (kCentre.x - bodyR, kCentre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);

    g.setColour (juce::Colour (0xff2f333c));
    g.drawEllipse (kCentre.x - bodyR, kCentre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f, 1.0f);

    const float pointerAngle = activeEnd - juce::MathConstants<float>::halfPi;
    const float ptrDist = bodyR * 0.62f;
    const float px = kCentre.x + std::cos (pointerAngle) * ptrDist;
    const float py = kCentre.y + std::sin (pointerAngle) * ptrDist;
    g.setColour (juce::Colours::white.withAlpha (alphaScale));
    g.fillEllipse (px - 2.3f, py - 2.3f, 4.6f, 4.6f);

    const float textX = knobRect.getRight() + 8.0f;
    const float textW = std::max (10.0f, bounds.getRight() - 10.0f - textX);

    g.setColour (juce::Colour (0xff8b909a));
    g.setFont (juce::Font (juce::FontOptions (9.5f).withStyle ("Bold")));
    g.drawText ("MIX", juce::Rectangle<float> (textX, knobRect.getY() + 4.0f, textW, 14.0f).toNearestInt(),
                juce::Justification::centredLeft, false);

    const int pct = static_cast<int> (std::round (mixValue * 100.0f));
    g.setColour (juce::Colour (0xfff3f4f6).withAlpha (audioLoaded ? 1.0f : 0.5f));
    g.setFont (juce::Font (juce::FontOptions (16.5f).withStyle ("Bold")));
    g.drawText (juce::String (pct) + "%",
                juce::Rectangle<float> (textX, knobRect.getY() + 18.0f, textW, 24.0f).toNearestInt(),
                juce::Justification::centredLeft, false);
}

void EffectCardComponent::mouseDown (const juce::MouseEvent& e)
{
    if (getDotBounds().expanded (4.0f).contains (e.position))
    {
        if (! audioLoaded)
            return;

        bypassed = ! bypassed;
        repaint();
        if (onBypassToggled)
            onBypassToggled (effectType, bypassed);
        return;
    }

    if (onSelect)
        onSelect (effectType);

    if (! audioLoaded)
        return;

    draggingMix = true;
    dragStartY = e.position.y;
    dragStartMix = mixValue;
}

void EffectCardComponent::mouseDrag (const juce::MouseEvent& e)
{
    if (! draggingMix || ! audioLoaded)
        return;

    const float deltaY = dragStartY - e.position.y;
    const float sensitivity = e.mods.isShiftDown() ? 600.0f : 140.0f;
    const float nextMix = std::clamp (dragStartMix + deltaY / sensitivity, 0.0f, 1.0f);

    if (std::abs (nextMix - mixValue) > 0.0005f)
    {
        mixValue = nextMix;
        repaint();
        if (onMixChanged)
            onMixChanged (effectType, mixValue);
    }
}

void EffectCardComponent::mouseUp (const juce::MouseEvent&)
{
    draggingMix = false;
}

void EffectCardComponent::mouseDoubleClick (const juce::MouseEvent&)
{
    if (! audioLoaded)
        return;

    mixValue = 1.0f;
    repaint();
    if (onMixChanged)
        onMixChanged (effectType, mixValue);
}

void EffectCardComponent::mouseEnter (const juce::MouseEvent&)
{
    hovered = true;
    startTimerHz (60);
}

void EffectCardComponent::mouseExit (const juce::MouseEvent&)
{
    hovered = false;
    draggingMix = false;
    startTimerHz (60);
}