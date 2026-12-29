#include "WaveformCanvas.h"
#include <algorithm>
#include <cmath>

float WaveformCanvas::safeLoopBeats() const
{
    return (loopBeats > 0.001f) ? loopBeats : 16.0f;
}

float WaveformCanvas::safeViewSpan() const
{
    const float total = safeLoopBeats();
    const float span = (viewBeats > 0.05f) ? viewBeats : total;
    return std::min (total, span);
}

float WaveformCanvas::safeViewStart() const
{
    const float total = safeLoopBeats();
    const float span = safeViewSpan();
    return juce::jlimit (0.0f, std::max (0.0f, total - span), viewStartBeat);
}

float WaveformCanvas::xToBeat (float x) const
{
    const float w = std::max (1.0f, static_cast<float> (getWidth()));
    const float norm = juce::jlimit (0.0f, 1.0f, x / w);
    return safeViewStart() + norm * safeViewSpan();
}

float WaveformCanvas::beatToX (float beat) const
{
    const float start = safeViewStart();
    const float span  = safeViewSpan();
    return ((beat - start) / span) * static_cast<float> (getWidth());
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

    const float totalBeats = safeLoopBeats();
    const float startBeatView = safeViewStart();
    const float spanBeatView  = safeViewSpan();
    const float endBeatView   = startBeatView + spanBeatView;

    const int firstBeat = std::max (0, static_cast<int> (std::floor (startBeatView)));
    const int lastBeat  = std::min (static_cast<int> (std::ceil (totalBeats)),
                                    static_cast<int> (std::ceil (endBeatView)));

    for (int b = firstBeat; b <= lastBeat; ++b)
    {
        const float x = beatToX (static_cast<float> (b));
        const bool isBar = (b % 4 == 0);
        g.setColour (isBar ? juce::Colours::white.withAlpha (0.22f)
                           : juce::Colours::white.withAlpha (0.06f));
        g.drawVerticalLine (static_cast<int> (x), area.getY(), area.getBottom());
    }

    const bool unlocked = hasLoadedVocal && hasLoadedVocal();

    if (unlocked && getVisiblePeaks)
    {
        const auto& wf = getVisiblePeaks();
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
            if (r.endBeat < startBeatView || r.startBeat > endBeatView) continue;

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
        const float phBeat = getPlayheadBeat();
        if (phBeat >= startBeatView && phBeat <= endBeatView)
        {
            const float phX = beatToX (phBeat);
            g.setColour (juce::Colours::white);
            g.drawLine (phX, 0.0f, phX, area.getHeight(), 2.0f);
        }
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

void WaveformCanvas::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (! hasLoadedVocal || ! hasLoadedVocal())
        return;

    const float total = safeLoopBeats();
    float span = safeViewSpan();
    float start = safeViewStart();

    if (e.mods.isCtrlDown() || e.mods.isCommandDown())
    {
        const float anchorNorm = juce::jlimit (0.0f, 1.0f,
            static_cast<float> (e.x) / std::max (1.0f, static_cast<float> (getWidth())));
        const float anchorBeat = start + anchorNorm * span;

        const float factor = (wheel.deltaY > 0.0f) ? 0.78f : 1.28f;
        span = juce::jlimit (1.0f, total, span * factor);
        start = juce::jlimit (0.0f, std::max (0.0f, total - span), anchorBeat - anchorNorm * span);
    }
    else
    {
        const float delta = (wheel.deltaX != 0.0f ? -wheel.deltaX : -wheel.deltaY) * span * 0.25f;
        start = juce::jlimit (0.0f, std::max (0.0f, total - span), start + delta);
    }

    viewBeats = span;
    viewStartBeat = start;

    if (onViewportChanged)
        onViewportChanged (viewStartBeat, viewBeats);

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