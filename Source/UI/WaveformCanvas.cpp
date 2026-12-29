#include "WaveformCanvas.h"
#include <algorithm>
#include <cmath>

float WaveformCanvas::safeLoopBeats() const
{
    return (loopBeats > 0.001f) ? loopBeats : 16.0f;
}

float WaveformCanvas::xToBeat (float x) const
{
    const float w = std::max (1.0f, static_cast<float> (getWidth()));
    const float norm = juce::jlimit (0.0f, 1.0f, x / w);
    return norm * safeLoopBeats();
}

float WaveformCanvas::beatToX (float beat) const
{
    const float clamped = juce::jlimit (0.0f, safeLoopBeats(), beat);
    return (clamped / safeLoopBeats()) * static_cast<float> (getWidth());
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

juce::String WaveformCanvas::nameFor (EffectType t)
{
    switch (t)
    {
        case EffectType::Phone:   return "PHONE";
        case EffectType::Stutter: return "STUTTER";
        case EffectType::Reverse: return "REVERSE";
        case EffectType::Throw:   return "THROW";
        default:                  return {};
    }
}

void WaveformCanvas::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    g.fillAll (juce::Colour::fromString ("FF1A1A22"));

    // Luoi beat / bar
    const int totalBeats = std::max (1, static_cast<int> (std::ceil (safeLoopBeats())));
    for (int b = 0; b <= totalBeats; ++b)
    {
        const float x = beatToX (static_cast<float> (b));
        const bool isBar = (b % 4 == 0);
        g.setColour (isBar ? juce::Colours::white.withAlpha (0.20f)
                           : juce::Colours::white.withAlpha (0.06f));
        g.drawVerticalLine (static_cast<int> (x), area.getY(), area.getBottom());
    }

    // Uu tien ve waveform vocal da thu; fallback sang peak real-time
    const bool useRecorded = (hasRecordedVocal && hasRecordedVocal() && getRecordedPeaks);
    if (useRecorded || getWaveform)
    {
        const auto& wf = useRecorded ? getRecordedPeaks() : getWaveform();
        const float midY = area.getCentreY();
        const float maxH = area.getHeight() * 0.42f;
        g.setColour (useRecorded ? juce::Colour::fromString ("FF4FC3F7").withAlpha (0.90f)
                                 : juce::Colour::fromString ("FF6E7681").withAlpha (0.75f));

        for (int i = 0; i < kPoints; ++i)
        {
            const float x = (static_cast<float> (i) / static_cast<float> (kPoints)) * area.getWidth();
            const float amp = juce::jlimit (0.0f, 1.0f, wf[static_cast<size_t> (i)]);
            const float h = std::max (1.5f, amp * maxH);
            g.drawVerticalLine (static_cast<int> (x), midY - h, midY + h);
        }
    }

    // Cac vung effect da ve
    if (getRegions)
    {
        for (const auto& r : getRegions())
        {
            if (! r.active) continue;
            const float x1 = beatToX (r.startBeat);
            const float x2 = beatToX (r.endBeat);
            const juce::Rectangle<float> rect (std::min (x1, x2), 2.0f,
                                               std::max (4.0f, std::abs (x2 - x1)),
                                               std::max (1.0f, area.getHeight() - 4.0f));
            const auto col = colourFor (r.type);
            g.setColour (col.withAlpha (0.30f));
            g.fillRoundedRectangle (rect, 4.0f);
            g.setColour (col.withAlpha (0.85f));
            g.drawRoundedRectangle (rect, 4.0f, 1.5f);

            const auto label = nameFor (r.type);
            if (label.isNotEmpty())
            {
                g.setFont (juce::Font (11.0f, juce::Font::bold));
                g.drawText (label, rect.reduced (4.0f), juce::Justification::topLeft, true);
            }
        }
    }

    // Vung dang keo chuot
    if (dragging)
    {
        const float x1 = beatToX (std::min (startBeat, endBeat));
        const float x2 = beatToX (std::max (startBeat, endBeat));
        g.setColour (colourFor (activeTool).withAlpha (0.45f));
        g.fillRoundedRectangle (x1, 2.0f, std::max (2.0f, x2 - x1),
                                std::max (1.0f, area.getHeight() - 4.0f), 4.0f);
    }

    // Badge REC neu dang thu vocal
    if (isRecordingVocal && isRecordingVocal())
    {
        const juce::Rectangle<float> badge (area.getRight() - 78.0f, 8.0f, 70.0f, 22.0f);
        g.setColour (juce::Colours::red.withAlpha (0.85f));
        g.fillRoundedRectangle (badge, 4.0f);
        g.setColour (juce::Colours::white);
        g.setFont (juce::Font (11.0f, juce::Font::bold));
        g.drawText ("REC LIVE", badge, juce::Justification::centred, false);
    }

    // Playhead
    if (getPlayheadBeat)
    {
        const float phX = beatToX (getPlayheadBeat());
        g.setColour (juce::Colours::white);
        g.drawLine (phX, 0.0f, phX, area.getHeight(), 2.0f);
    }
}

void WaveformCanvas::mouseDown (const juce::MouseEvent& e)
{   
    if (! isSessionUnlocked || ! isSessionUnlocked()) return;
    const float beat = xToBeat (static_cast<float> (e.x));
    if (e.mods.isRightButtonDown())
    {
        if (onRegionRemoved) onRegionRemoved (beat);
        repaint();
        return;
    }

    dragging = true;
    startBeat = beat;
    endBeat = beat;
}

void WaveformCanvas::mouseDrag (const juce::MouseEvent& e)
{
    if (! isSessionUnlocked || ! isSessionUnlocked()) return;
    if (! dragging) return;
    endBeat = xToBeat (static_cast<float> (e.x));
    repaint();
}

void WaveformCanvas::mouseUp (const juce::MouseEvent&)
{
    if (! isSessionUnlocked || ! isSessionUnlocked()) return;
    if (! dragging) return;
    dragging = false;
    if (onRegionAdded) onRegionAdded (startBeat, endBeat, activeTool);
    repaint();
}