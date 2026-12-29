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

juce::Colour WaveformCanvas::colourFor (EffectType t) const
{
    if (getEffectColor)
        return getEffectColor (t);

    switch (t)
    {
        case EffectType::Throw:   return juce::Colour (0xFFFF5A36);
        case EffectType::Reverse: return juce::Colour (0xFF29B6F6);
        case EffectType::Stutter: return juce::Colour (0xFFFFD54F);
        case EffectType::Tape:    return juce::Colour (0xFFF48FB1);
        case EffectType::Demon:   return juce::Colour (0xFF9575CD);
        case EffectType::Doubler: return juce::Colour (0xFF6E737A);
        case EffectType::Phone:   return juce::Colour (0xFFFF8A00);
        default:                  return juce::Colour (0xFFFFD54F);
    }
}

juce::String WaveformCanvas::nameFor (EffectType t) const
{
    if (getEffectName)
        return getEffectName (t);

    switch (t)
    {
        case EffectType::Phone:   return "PHONE";
        case EffectType::Stutter: return "STUTTER";
        case EffectType::Reverse: return "REVERSE";
        case EffectType::Throw:   return "THROW";
        case EffectType::Tape:    return "TAPE";
        case EffectType::Demon:   return "DEMON";
        case EffectType::Doubler: return "DOUBLER";
        default:                  return {};
    }
}

int WaveformCanvas::hitTestRegionEdge (float x, bool& isLeftEdge) const
{
    if (! getRegions)
        return -1;

    const auto& regs = getRegions();
    int bestIdx = -1;
    float bestDist = kEdgeHitPx;

    for (int i = 0; i < RegionStore::kMaxRegions; ++i)
    {
        const auto& r = regs[static_cast<size_t> (i)];
        if (! r.active)
            continue;

        const float x1 = beatToX (r.startBeat);
        const float x2 = beatToX (r.endBeat);

        const float dLeft  = std::abs (x - x1);
        const float dRight = std::abs (x - x2);

        if (dLeft <= bestDist && dLeft <= dRight)
        {
            bestDist = dLeft;
            bestIdx = i;
            isLeftEdge = true;
        }
        else if (dRight <= bestDist)
        {
            bestDist = dRight;
            bestIdx = i;
            isLeftEdge = false;
        }
    }

    return bestIdx;
}

void WaveformCanvas::updateCursorForPos (float x)
{
    if (! hasLoadedVocal || ! hasLoadedVocal())
    {
        setMouseCursor (juce::MouseCursor::NormalCursor);
        return;
    }

    bool isLeft = false;
    if (hitTestRegionEdge (x, isLeft) >= 0)
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
    else
        setMouseCursor (juce::MouseCursor::NormalCursor);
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
        const auto& regs = getRegions();
        for (int i = 0; i < RegionStore::kMaxRegions; ++i)
        {
            const auto& r = regs[static_cast<size_t> (i)];
            if (! r.active) continue;
            if (r.endBeat < startBeatView || r.startBeat > endBeatView) continue;

            const float x1 = beatToX (r.startBeat);
            const float x2 = beatToX (r.endBeat);
            const juce::Rectangle<float> rect (std::min (x1, x2), 2.0f,
                                               std::max (4.0f, std::abs (x2 - x1)),
                                               std::max (1.0f, area.getHeight() - 4.0f));
            const auto col = colourFor (r.type);
            const bool isResizingThis = (i == activeRegionIndex
                                         && (dragMode == DragMode::ResizingLeft || dragMode == DragMode::ResizingRight));

            const float mixFactor = juce::jlimit (0.35f, 1.0f, r.wetMix <= 0.0f ? 0.35f : r.wetMix);

            g.setColour (col.withAlpha ((isResizingThis ? 0.45f : 0.26f) * mixFactor));
            g.fillRoundedRectangle (rect, 4.0f);
            g.setColour (col.withAlpha (isResizingThis ? 1.0f : 0.88f));
            g.drawRoundedRectangle (rect, 4.0f, isResizingThis ? 2.5f : 1.5f);

            g.setColour (col);
            g.fillRect (rect.getX() - 1.5f, rect.getCentreY() - 12.0f, 3.0f, 24.0f);
            g.fillRect (rect.getRight() - 1.5f, rect.getCentreY() - 12.0f, 3.0f, 24.0f);

            const auto label = nameFor (r.type);
            if (label.isNotEmpty())
            {
                g.setColour (col.brighter (0.28f));
                g.setFont (juce::Font (juce::FontOptions (11.0f).withStyle ("Bold")));
                auto labelRect = rect.toNearestInt().reduced (6, 4);
                labelRect.setHeight (18);
                labelRect.setWidth (std::max (labelRect.getWidth(), 84));
                g.drawFittedText (label, labelRect, juce::Justification::topLeft, 1);
            }
        }
    }

    if (dragMode == DragMode::Creating && unlocked)
    {
        const float x1 = beatToX (std::min (startBeat, endBeat));
        const float x2 = beatToX (std::max (startBeat, endBeat));
        const juce::Rectangle<float> draftRect (std::min (x1, x2), 2.0f,
                                                  std::max (2.0f, std::abs (x2 - x1)),
                                                  std::max (1.0f, area.getHeight() - 4.0f));
        const auto draftCol = colourFor (activeTool);
        g.setColour (draftCol.withAlpha (0.42f));
        g.fillRoundedRectangle (draftRect, 4.0f);
        g.setColour (draftCol.withAlpha (0.95f));
        g.drawRoundedRectangle (draftRect, 4.0f, 1.5f);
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

void WaveformCanvas::mouseMove (const juce::MouseEvent& e)
{
    updateCursorForPos (static_cast<float> (e.x));
}

void WaveformCanvas::mouseDown (const juce::MouseEvent& e)
{
    if (! hasLoadedVocal || ! hasLoadedVocal())
        return;

    const float x = static_cast<float> (e.x);
    const float beat = xToBeat (x);

    if (e.mods.isRightButtonDown())
    {
        if (onRegionRemoved) onRegionRemoved (beat);
        dragMode = DragMode::None;
        activeRegionIndex = -1;
        repaint();
        return;
    }

    bool isLeftEdge = false;
    const int hitIdx = hitTestRegionEdge (x, isLeftEdge);
    if (hitIdx >= 0 && getRegions)
    {
        const auto& r = getRegions()[static_cast<size_t> (hitIdx)];
        activeRegionIndex = hitIdx;

        if (isLeftEdge)
        {
            dragMode = DragMode::ResizingLeft;
            resizeFixedBeat = r.endBeat;
        }
        else
        {
            dragMode = DragMode::ResizingRight;
            resizeFixedBeat = r.startBeat;
        }

        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
        repaint();
        return;
    }

    dragMode = DragMode::Creating;
    activeRegionIndex = -1;
    startBeat = beat;
    endBeat = beat;
}

void WaveformCanvas::mouseDrag (const juce::MouseEvent& e)
{
    if (dragMode == DragMode::None)
        return;

    const float beat = xToBeat (static_cast<float> (e.x));
    const float maxBeats = safeLoopBeats();

    if (dragMode == DragMode::Creating)
    {
        endBeat = beat;
    }
    else if (dragMode == DragMode::ResizingLeft && activeRegionIndex >= 0)
    {
        const float newStart = juce::jlimit (0.0f, resizeFixedBeat - kMinRegionBeats, beat);
        if (onRegionResized)
            onRegionResized (activeRegionIndex, newStart, resizeFixedBeat);
    }
    else if (dragMode == DragMode::ResizingRight && activeRegionIndex >= 0)
    {
        const float newEnd = juce::jlimit (resizeFixedBeat + kMinRegionBeats, maxBeats, beat);
        if (onRegionResized)
            onRegionResized (activeRegionIndex, resizeFixedBeat, newEnd);
    }

    repaint();
}

void WaveformCanvas::mouseUp (const juce::MouseEvent& e)
{
    if (dragMode == DragMode::Creating && onRegionAdded)
        onRegionAdded (startBeat, endBeat, activeTool);

    dragMode = DragMode::None;
    activeRegionIndex = -1;
    updateCursorForPos (static_cast<float> (e.x));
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