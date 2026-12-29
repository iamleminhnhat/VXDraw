// Source/UI/WaveformCanvas.cpp
#include "WaveformCanvas.h"
#include <algorithm>

float WaveformCanvas::xToBeat (float x) const
{
    return juce::jlimit (0.0f, 1.0f, x / std::max (1.0f, (float) getWidth())) * loopBeats;
}

float WaveformCanvas::beatToX (float beat) const
{
    return (beat / loopBeats) * (float) getWidth();
}

juce::Colour WaveformCanvas::colourFor (EffectType t)
{
    switch (t)
    {
        case EffectType::Phone:   return juce::Colour::fromString ("FFFF8A00");
        case EffectType::Stutter: return juce::Colour::fromString ("FF29B6F6");
        case EffectType::Reverse: return juce::Colour::fromString ("FFAB47BC");
        case EffectType::Throw:   return juce::Colour::fromString ("FF66BB6A");
        default:                  return juce::Colours::grey;
    }
}

void WaveformCanvas::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.fillAll (juce::Colour::fromString ("FF1A1A22"));

    for (int b = 0; b <= (int) loopBeats; ++b)
    {
        float x = beatToX ((float) b);
        g.setColour (b % 4 == 0 ? juce::Colours::white.withAlpha (0.20f) : juce::Colours::white.withAlpha (0.06f));
        g.drawVerticalLine ((int) x, area.getY(), area.getBottom());
    }

    if (getWaveform)
    {
        const auto& wf = getWaveform();
        const float midY = area.getCentreY(), maxH = area.getHeight() * 0.42f;
        g.setColour (juce::Colour::fromString ("FF6E7681").withAlpha (0.75f));
        for (int i = 0; i < kPoints; ++i)
        {
            float x = (i / (float) kPoints) * area.getWidth();
            float h = std::max (1.5f, wf[i] * maxH);
            g.drawVerticalLine ((int) x, midY - h, midY + h);
        }
    }

    if (getRegions)
    {
        for (const auto& r : getRegions())
        {
            if (! r.active) continue;
            juce::Rectangle<float> rect (beatToX (r.startBeat), 2.0f,
                                         std::max (4.0f, beatToX (r.endBeat) - beatToX (r.startBeat)),
                                         area.getHeight() - 4.0f);
            auto col = colourFor (r.type);
            g.setColour (col.withAlpha (0.30f)); g.fillRoundedRectangle (rect, 4.0f);
            g.setColour (col.withAlpha (0.85f)); g.drawRoundedRectangle (rect, 4.0f, 1.5f);
        }
    }

    if (dragging)
    {
        float x1 = beatToX (std::min (startBeat, endBeat)), x2 = beatToX (std::max (startBeat, endBeat));
        g.setColour (colourFor (activeTool).withAlpha (0.45f));
        g.fillRoundedRectangle (x1, 2.0f, std::max (2.0f, x2 - x1), area.getHeight() - 4.0f, 4.0f);
    }

    if (getPlayheadBeat)
    {
        float phX = beatToX (getPlayheadBeat());
        g.setColour (juce::Colours::white);
        g.drawLine (phX, 0.0f, phX, area.getHeight(), 2.0f);
    }
}

void WaveformCanvas::mouseDown (const juce::MouseEvent& e)
{
    float beat = xToBeat ((float) e.x);
    if (e.mods.isRightButtonDown()) { if (onRegionRemoved) onRegionRemoved (beat); return; }
    dragging = true; startBeat = endBeat = beat;
}

void WaveformCanvas::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    endBeat = xToBeat ((float) e.x);
    repaint();
}

void WaveformCanvas::mouseUp (const juce::MouseEvent&)
{
    if (! dragging) return;
    dragging = false;
    if (onRegionAdded) onRegionAdded (startBeat, endBeat, activeTool);
    repaint();
}