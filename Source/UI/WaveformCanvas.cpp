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
    return juce::jlimit (0.0f, 1.0f, x / w) * safeLoopBeats();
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

    const int totalBeats = std::max (1, static_cast<int> (std::ceil (safeLoopBeats())));
    for (int b = 0; b <= totalBeats; ++b)
    {
        const float x = beatToX (static_cast<float> (b));
        const bool isBar = (b % 4 == 0);
        g.setColour (isBar ? juce::Colours::white.withAlpha (0.20f)
                           : juce::Colours::white.withAlpha (0.06f));
        g.drawVerticalLine (static_cast<int> (x), area.getY(), area.getBottom());
    }

    const bool unlocked = hasLoadedVocal && hasLoadedVocal();

    if (unlocked && getLoadedPeaks)
    {
        const auto& wf = getLoadedPeaks();
        const float midY = area.getCentreY();
        const float maxH = area.getHeight() * 0.42f;
        g.setColour (juce::Colour::fromString ("FF4FC3F7").withAlpha (0.90f));

        for (int i = 0; i < kPoints; ++i)
        {
            const float x = (static_cast<float> (i) / static_cast<float> (kPoints)) * area.getWidth();
            const float amp = juce::jlimit (0.0f, 1.0f, wf[static_cast<size_t> (i)]);
            const float h = std::max (1.5f, amp * maxH);
            g.drawVerticalLine (static_cast<int> (x), midY - h, midY + h);
        }
    }

    if (unlocked && getRegions)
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
                g.setFont (juce::Font (juce::FontOptions (11.0f).withStyle ("Bold")));
                g.drawText (label, rect.reduced (4.0f), juce::Justification::topLeft, true);
            }
        }
    }

    if (dragging && unlocked)
    {
        const float x1 = beatToX (std::min (startBeat, endBeat));
        const float x2 = beatToX (std::max (startBeat, endBeat));
        g.setColour (colourFor (activeTool).withAlpha (0.45f));
        g.fillRoundedRectangle (x1, 2.0f, std::max (2.0f, x2 - x1),
                                std::max (1.0f, area.getHeight() - 4.0f), 4.0f);
    }

    if (unlocked && getPlayheadBeat)
    {
        const float phX = beatToX (getPlayheadBeat());
        g.setColour (juce::Colours::white);
        g.drawLine (phX, 0.0f, phX, area.getHeight(), 2.0f);
    }

    if (! unlocked)
    {
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillAll();

        g.setColour (juce::Colours::white.withAlpha (0.92f));
        g.setFont (juce::Font (juce::FontOptions (16.0f).withStyle ("Bold")));
        g.drawText ("No vocal loaded", area.withTrimmedBottom (20.0f),
                    juce::Justification::centred, false);

        g.setColour (juce::Colour::fromString ("FFB0BEC5"));
        g.setFont (juce::Font (juce::FontOptions (12.0f)));
        g.drawText ("Click LOAD VOCAL or drag & drop WAV / MP3 / FLAC / AIFF here",
                    area.withTrimmedTop (24.0f),
                    juce::Justification::centred, false);
    }
}

void WaveformCanvas::mouseDown (const juce::MouseEvent& e)
{
    if (! hasLoadedVocal || ! hasLoadedVocal())
        return;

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
    if (! dragging) return;
    endBeat = xToBeat (static_cast<float> (e.x));
    repaint();
}

void WaveformCanvas::mouseUp (const juce::MouseEvent&)
{
    if (! dragging) return;
    dragging = false;
    if (onRegionAdded) onRegionAdded (startBeat, endBeat, activeTool);
    repaint();
}

bool WaveformCanvas::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& path : files)
    {
        if (path.endsWithIgnoreCase (".wav") || path.endsWithIgnoreCase (".mp3")
         || path.endsWithIgnoreCase (".flac") || path.endsWithIgnoreCase (".aiff")
         || path.endsWithIgnoreCase (".aif"))
            return true;
    }
    return false;
}

void WaveformCanvas::filesDropped (const juce::StringArray& files, int, int)
{
    if (files.isEmpty() || ! onFileDropped)
        return;

    const juce::File f (files[0]);
    if (f.existsAsFile())
        onFileDropped (f);
}