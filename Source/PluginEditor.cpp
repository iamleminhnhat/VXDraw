#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

namespace
{
constexpr int kInspectorWidth = 310;
} // namespace

vxdraw::EffectType VXDrawAudioProcessorEditor::toInspectorEffect (EffectType type) noexcept
{
    switch (type)
    {
        case EffectType::Throw:   return vxdraw::EffectType::Throw;
        case EffectType::Reverse: return vxdraw::EffectType::Reverse;
        case EffectType::Stutter: return vxdraw::EffectType::Stutter;
        case EffectType::Tape:    return vxdraw::EffectType::Tape;
        case EffectType::Demon:   return vxdraw::EffectType::Demon;
        case EffectType::Doubler: return vxdraw::EffectType::Doubler;
        default:                  return vxdraw::EffectType::Phone;
    }
}

EffectType VXDrawAudioProcessorEditor::fromInspectorEffect (vxdraw::EffectType type) noexcept
{
    switch (type)
    {
        case vxdraw::EffectType::Throw:   return EffectType::Throw;
        case vxdraw::EffectType::Reverse: return EffectType::Reverse;
        case vxdraw::EffectType::Stutter: return EffectType::Stutter;
        case vxdraw::EffectType::Tape:    return EffectType::Tape;
        case vxdraw::EffectType::Demon:   return EffectType::Demon;
        case vxdraw::EffectType::Doubler: return EffectType::Doubler;
        default:                          return EffectType::Stutter;
    }
}

juce::Colour VXDrawAudioProcessorEditor::colorForEffect (EffectType type) const noexcept
{
    for (const auto& card : effectCards)
        if (card.type == type)
            return card.accent;

    switch (type)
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

juce::String VXDrawAudioProcessorEditor::nameForEffect (EffectType type) const noexcept
{
    for (const auto& card : effectCards)
        if (card.type == type)
            return card.label;

    switch (type)
    {
        case EffectType::Phone:   return "PHONE";
        case EffectType::Throw:   return "THROW";
        case EffectType::Reverse: return "REVERSE";
        case EffectType::Stutter: return "STUTTER";
        case EffectType::Tape:    return "TAPE";
        case EffectType::Demon:   return "DEMON";
        case EffectType::Doubler: return "DOUBLER";
        default:                  return {};
    }
}

VXDrawAudioProcessorEditor::VXDrawAudioProcessorEditor (VXDrawAudioProcessor& p)
    : AudioProcessorEditor (&p),
      audioProcessor (p),
      effectInspector (p, nullptr)
{
    visiblePeaksCache.fill (0.0f);

    wetSolo   = audioProcessor.getWetSolo();
    outGainDb = audioProcessor.getOutputGainDb();

    auto& store = audioProcessor.getRegionStore();
    for (auto& card : effectCards)
    {
        store.setEffectMix (card.type, 0.0f);
        card.mix = 0.0f;
    }

    const float initialTotal = audioProcessor.getActiveLoopBeats();
    canvas.loopBeats     = initialTotal;
    canvas.viewStartBeat = 0.0f;
    canvas.viewBeats     = initialTotal;

    canvas.getEffectColor = [this] (EffectType type) { return colorForEffect (type); };
    canvas.getEffectName  = [this] (EffectType type) { return nameForEffect (type); };

    canvas.onRegionAdded = [this] (float start, float end, EffectType type)
    {
        if (! audioProcessor.getVocalBuffer().hasAudio()) return;
        pushUndoSnapshot();
        const float s = snapEnabled ? std::round (start * 4.0f) / 4.0f : start;
        const float e = snapEnabled ? std::round (end   * 4.0f) / 4.0f : end;
        audioProcessor.getRegionStore().add (s, e, type, canvas.loopBeats);
        selectEffect (toInspectorEffect (type));
    };
    canvas.onRegionRemoved = [this] (float beat)
    {
        if (! audioProcessor.getVocalBuffer().hasAudio()) return;
        pushUndoSnapshot();
        audioProcessor.getRegionStore().removeAt (beat);
    };
    canvas.onRegionResized = [this] (int index, float newStart, float newEnd)
    {
        if (! audioProcessor.getVocalBuffer().hasAudio()) return;
        pushUndoSnapshot();
        audioProcessor.getRegionStore().updateBounds (index, newStart, newEnd, canvas.loopBeats);
    };
    canvas.onFileDropped = [this] (const juce::File& file) { loadVocalFile (file); };
    canvas.onViewportChanged = [this] (float newStart, float newSpan)
    {
        canvas.viewStartBeat = newStart;
        canvas.viewBeats     = newSpan;
        syncScrollBarRange();
        refreshVisiblePeaks();
    };
    canvas.getRegions = [this]() -> const std::array<EffectRegion, RegionStore::kMaxRegions>&
    {
        return audioProcessor.getRegionStore().getAll();
    };
    canvas.hasLoadedVocal = [this]() -> bool { return audioProcessor.getVocalBuffer().hasAudio(); };
    canvas.getVisiblePeaks = [this]() -> const std::array<float, WaveformCanvas::kPoints>&
    {
        return visiblePeaksCache;
    };
    canvas.getPlayheadBeat = [this]() -> float { return audioProcessor.getCurrentPlayheadBeat(); };

    addAndMakeVisible (canvas);
    addAndMakeVisible (effectInspector);

    effectInspector.onEffectChanged = [this] (vxdraw::EffectType fx,
                                              const vxdraw::EffectInspectorPanel::EffectStateSnapshot& snap)
    {
        const auto idx = static_cast<size_t> (fx);
        const auto coreType = fromInspectorEffect (fx);

        if (std::isnan (lastInspectorLevelsDb[idx]))
        {
            lastInspectorLevelsDb[idx] = snap.bottomValues[2];
        }
        else if (std::abs (snap.bottomValues[2] - lastInspectorLevelsDb[idx]) > 1e-4)
        {
            lastInspectorLevelsDb[idx] = snap.bottomValues[2];
            if (audioProcessor.getVocalBuffer().hasAudio())
            {
                const float levelNorm = juce::jlimit (0.0f, 1.0f,
                                                      static_cast<float> ((snap.bottomValues[2] + 24.0) / 36.0));
                audioProcessor.getRegionStore().setEffectMix (coreType, levelNorm);
                audioProcessor.getRegionStore().applyMixToRegionsOfType (coreType, levelNorm);
                for (auto& card : effectCards)
                    if (card.type == coreType)
                        card.mix = levelNorm;
            }
        }

        repaint();
    };

    addAndMakeVisible (hScrollBar);
    hScrollBar.setAutoHide (false);
    hScrollBar.addListener (this);

    selectEffect (toInspectorEffect (selectedEffect));

    setSize (1140, 680);
    syncScrollBarRange();
    refreshVisiblePeaks();
    updateLockState();
    startTimerHz (30);
}

VXDrawAudioProcessorEditor::~VXDrawAudioProcessorEditor()
{
    stopTimer();
    hScrollBar.removeListener (this);
}

void VXDrawAudioProcessorEditor::selectEffect (vxdraw::EffectType effect)
{
    effectInspector.setActiveEffect (effect);
    selectedEffect = fromInspectorEffect (effect);
    canvas.activeTool = selectedEffect;

    for (auto& card : effectCards)
        card.activeCard = (card.type == selectedEffect);

    repaint();
}

void VXDrawAudioProcessorEditor::pushUndoSnapshot()
{
    undoStack.push_back (audioProcessor.getRegionStore().snapshotAll());
    if (undoStack.size() > 32)
        undoStack.erase (undoStack.begin());
    redoStack.clear();
}

void VXDrawAudioProcessorEditor::undoRegions()
{
    if (undoStack.empty()) return;
    redoStack.push_back (audioProcessor.getRegionStore().snapshotAll());
    const auto snap = undoStack.back();
    undoStack.pop_back();

    auto& store = audioProcessor.getRegionStore();
    store.clear();
    for (int i = 0; i < RegionStore::kMaxRegions; ++i)
    {
        const auto& r = snap[static_cast<size_t> (i)];
        if (! r.active) continue;
        const int idx = store.add (r.startBeat, r.endBeat, r.type, canvas.loopBeats);
        if (idx >= 0)
            store.setEnvelope (idx, r.curveShape, r.curveAmount, r.fadeInBeats, r.fadeOutBeats, r.wetMix, r.layerWithDry);
    }
    repaint();
}

void VXDrawAudioProcessorEditor::redoRegions()
{
    if (redoStack.empty()) return;
    undoStack.push_back (audioProcessor.getRegionStore().snapshotAll());
    const auto snap = redoStack.back();
    redoStack.pop_back();

    auto& store = audioProcessor.getRegionStore();
    store.clear();
    for (int i = 0; i < RegionStore::kMaxRegions; ++i)
    {
        const auto& r = snap[static_cast<size_t> (i)];
        if (! r.active) continue;
        const int idx = store.add (r.startBeat, r.endBeat, r.type, canvas.loopBeats);
        if (idx >= 0)
            store.setEnvelope (idx, r.curveShape, r.curveAmount, r.fadeInBeats, r.fadeOutBeats, r.wetMix, r.layerWithDry);
    }
    repaint();
}

void VXDrawAudioProcessorEditor::bounceWetToDaw()
{
    auto& vb = audioProcessor.getVocalBuffer();
    if (! vb.hasAudio()) return;

    const auto outFile = juce::File::getSpecialLocation (juce::File::tempDirectory)
                             .getChildFile ("VXDraw_ToDAW_Wet.wav");
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> writer (
        wav.createWriterFor (new juce::FileOutputStream (outFile),
                             vb.getSampleRate(), 2, 24, {}, 0));
    if (writer == nullptr) return;

    const int64_t total = vb.getNumSamples();
    juce::AudioBuffer<float> block (2, 4096);
    for (int64_t pos = 0; pos < total; pos += 4096)
    {
        const int n = static_cast<int> (std::min<int64_t> (4096, total - pos));
        block.clear();
        writer->writeFromAudioSampleBuffer (block, 0, n);
    }
    outFile.revealToUser();
}

void VXDrawAudioProcessorEditor::openFileChooser()
{
    fileChooser = std::make_unique<juce::FileChooser> (
        "Select vocal audio file", juce::File {}, "*.wav;*.mp3;*.flac;*.aiff;*.aif");

    fileChooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [this] (const juce::FileChooser& fc)
    {
        if (fc.getResult().existsAsFile())
            loadVocalFile (fc.getResult());
    });
}

void VXDrawAudioProcessorEditor::loadVocalFile (const juce::File& file)
{
    if (audioProcessor.getVocalBuffer().loadFromFile (file, audioProcessor.getCurrentBpm()))
    {
        applyLoadedVocalViewport();
        repaint();
    }
}

void VXDrawAudioProcessorEditor::applyLoadedVocalViewport()
{
    const float total = std::max (1.0f, audioProcessor.getVocalBuffer().getDurationBeats());
    canvas.loopBeats = total;
    canvas.viewStartBeat = 0.0f;
    canvas.viewBeats = total;
    syncScrollBarRange();
    refreshVisiblePeaks();
    updateLockState();
}

void VXDrawAudioProcessorEditor::refreshVisiblePeaks()
{
    auto& vb = audioProcessor.getVocalBuffer();
    if (! vb.hasAudio()) { visiblePeaksCache.fill (0.0f); return; }

    vb.copyPeaksForRange (canvas.viewStartBeat, canvas.viewBeats, canvas.loopBeats, visiblePeaksCache);
}

void VXDrawAudioProcessorEditor::syncScrollBarRange()
{
    const double total = static_cast<double> (std::max (1.0f, canvas.loopBeats));
    const double span  = juce::jlimit (0.25, total, static_cast<double> (canvas.viewBeats));
    const double start = juce::jlimit (0.0, std::max (0.0, total - span), static_cast<double> (canvas.viewStartBeat));

    canvas.viewBeats = static_cast<float> (span);
    canvas.viewStartBeat = static_cast<float> (start);
    hScrollBar.setRangeLimits ({ 0.0, total });
    hScrollBar.setCurrentRange (start, span, juce::dontSendNotification);
}

void VXDrawAudioProcessorEditor::scrollBarMoved (juce::ScrollBar* sb, double newRangeStart)
{
    if (sb != &hScrollBar) return;
    const float total = std::max (1.0f, canvas.loopBeats);
    canvas.viewStartBeat = juce::jlimit (0.0f, std::max (0.0f, total - canvas.viewBeats),
                                         static_cast<float> (newRangeStart));
    refreshVisiblePeaks();
    canvas.repaint();
}

void VXDrawAudioProcessorEditor::updateLockState()
{
    const bool hasVocal = audioProcessor.getVocalBuffer().hasAudio();
    hScrollBar.setEnabled (hasVocal);
    effectInspector.setEnabled (hasVocal);
    canvas.setEnabled (hasVocal);
}

void VXDrawAudioProcessorEditor::timerCallback()
{
    wetSolo   = audioProcessor.getWetSolo();
    outGainDb = audioProcessor.getOutputGainDb();

    const bool hasVocal = audioProcessor.getVocalBuffer().hasAudio();
    auto& store = audioProcessor.getRegionStore();
    for (auto& card : effectCards)
        card.mix = hasVocal ? store.getEffectMix (card.type) : 0.0f;

    canvas.repaint();
}

void VXDrawAudioProcessorEditor::drawMiniArcDial (juce::Graphics& g, juce::Rectangle<float> area,
                                                  float norm, juce::Colour accent,
                                                  const juce::String& topText,
                                                  const juce::String& label)
{
    const float startAng = juce::MathConstants<float>::pi * 0.75f;
    const float endAng   = juce::MathConstants<float>::pi * 2.25f;
    const float radius   = std::min (area.getWidth(), area.getHeight()) * 0.42f;
    const auto centre    = area.getCentre().translated (0.0f, -6.0f);

    juce::Path track;
    track.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAng, endAng, true);
    g.setColour (juce::Colour (0xFF23252A));
    g.strokePath (track, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path active;
    active.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAng,
                          startAng + (endAng - startAng) * juce::jlimit (0.0f, 1.0f, norm), true);
    g.setColour (accent);
    g.strokePath (active, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (14.0f).withStyle ("Bold"));
    g.drawText (topText, juce::Rectangle<float> (centre.x - 60, centre.y - 10, 120, 32),
                juce::Justification::centred);

    g.setColour (juce::Colour (0xFF9AA0A6));
    g.setFont (juce::FontOptions (9.0f));
    g.drawText (label, juce::Rectangle<float> (centre.x - 60, centre.y + 8, 120, 18),
                juce::Justification::centred);
}

void VXDrawAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xFF141518));

    auto topBar = getLocalBounds().removeFromTop (54);
    g.setColour (juce::Colour (0xFF1A1B1F));
    g.fillRect (topBar);
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (19.0f).withStyle ("Bold"));
    g.drawText ("VXDraw", 24, 12, 160, 30, juce::Justification::centredLeft);

    g.setColour (juce::Colour (0xFF9AA0A6));
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("OUT", outSliderRect.getX() - 40, outSliderRect.getY() - 4, 34, 20, juce::Justification::centredRight);
    g.setColour (juce::Colour (0xFF2B2D33));
    g.fillRoundedRectangle (outSliderRect.toFloat(), 3.0f);

    const float outNorm = juce::jlimit (0.0f, 1.0f, (outGainDb + 24.0f) / 36.0f);
    g.setColour (juce::Colour (0xFFFFD54F));
    g.fillRoundedRectangle (outSliderRect.toFloat().withWidth (outSliderRect.getWidth() * outNorm), 3.0f);

    g.setColour (juce::Colours::white);
    g.drawText (juce::String (outGainDb, 1) + " dB",
                outSliderRect.getRight() + 10, outSliderRect.getY() - 4, 60, 20,
                juce::Justification::centredLeft);

    for (auto r : { saveBtnRect, moreBtnRect })
    {
        g.setColour (juce::Colour (0xFF26282E));
        g.fillRoundedRectangle (r.toFloat(), 6.0f);
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.drawText (r == moreBtnRect ? "..." : "S", r, juce::Justification::centred);
    }

    auto drawPill = [&] (juce::Rectangle<int> r, const juce::String& text, bool active)
    {
        g.setColour (active ? juce::Colour (0xFF2F2D22) : juce::Colour (0xFF202227));
        g.fillRoundedRectangle (r.toFloat(), 6.0f);
        g.setColour (active ? juce::Colour (0xFFFFD54F) : juce::Colour (0xFFD0D4DA));
        g.setFont (juce::FontOptions (11.0f).withStyle (active ? "Bold" : "Plain"));
        g.drawText (text, r, juce::Justification::centred);
    };

    drawPill (toolDrawRect,    "DRAW",    activeTool == CanvasTool::Draw);
    drawPill (toolLoadRect,    "LOAD",    activeTool == CanvasTool::Load);
    drawPill (toolCutRect,     "CUT",     activeTool == CanvasTool::Cut);
    drawPill (toolPipetteRect, "PIPETTE", activeTool == CanvasTool::Pipette);

    drawPill (clearRect, "CLEAR", false);
    drawPill (undoRect,  "UNDO",  ! undoStack.empty());
    drawPill (redoRect,  "REDO",  ! redoStack.empty());
    drawPill (playRect,  "PLAY",  false);
    drawPill (loopRect,  "LOOP",  false);
    drawPill (toDawRect, "TO DAW", false);
    drawPill (snapRect,  "SNAP",  snapEnabled);
    drawPill (shapeRect, "SHAPE", shapeMode);

    const bool hasVocal = audioProcessor.getVocalBuffer().hasAudio();
    const auto& regions = audioProcessor.getRegionStore().getAll();
    for (int i = 0; i < static_cast<int> (effectCards.size()); ++i)
    {
        const auto& card = effectCards[static_cast<size_t> (i)];
        const bool isSelected = (card.type == selectedEffect);

        g.setColour (juce::Colour (0xFF1A1B1F));
        g.fillRoundedRectangle (card.bounds.toFloat(), 10.0f);
        g.setColour (isSelected ? card.accent : juce::Colour (0xFF2C2F36));
        g.drawRoundedRectangle (card.bounds.toFloat(), 10.0f, isSelected ? 2.0f : 1.0f);

        int count = 0;
        for (const auto& r : regions)
            if (r.active && r.type == card.type) ++count;

        g.setColour (juce::Colours::white.withAlpha (hasVocal ? 1.0f : 0.45f));
        g.setFont (juce::FontOptions (11.0f).withStyle ("Bold"));
        g.drawText (card.label, card.bounds.getX() + 12, card.bounds.getY() + 10, 90, 16, juce::Justification::centredLeft);

        g.setColour (card.accent.withAlpha (hasVocal ? 1.0f : 0.35f));
        g.fillEllipse (static_cast<float> (card.bounds.getRight() - 26), static_cast<float> (card.bounds.getY() + 12), 11.0f, 11.0f);

        g.setColour (juce::Colour (0xFF8C929A));
        g.setFont (juce::FontOptions (9.5f));
        const juce::String statusText = ! hasVocal ? "DISABLED"
                                     : (count == 0 ? "OFF" : (juce::String (count) + (count == 1 ? " AREA" : " AREAS")));
        g.drawText (statusText, card.bounds.getX() + 12, card.bounds.getY() + 25, 90, 14, juce::Justification::centredLeft);

        drawMiniArcDial (g, card.mixKnobBounds.toFloat(), hasVocal ? card.mix : 0.0f,
                         card.accent.withAlpha (hasVocal ? 1.0f : 0.35f),
                         juce::String (static_cast<int> (std::round ((hasVocal ? card.mix : 0.0f) * 100.0f))) + "%",
                         "MIX");
    }
}

void VXDrawAudioProcessorEditor::resized()
{
    const int w = getWidth();
    const int h = getHeight();

    effectInspector.setBounds (w - kInspectorWidth, 66, kInspectorWidth - 16, h - 82);

    outSliderRect = { w - kInspectorWidth - 180, 18, 120, 14 };
    saveBtnRect   = { w - 76, 12, 30, 30 };
    moreBtnRect   = { w - 40, 12, 30, 30 };

    const int leftW = w - kInspectorWidth - 24;
    int tx = 16;
    const int ty = 68;
    toolDrawRect    = { tx, ty, 52, 28 }; tx += 56;
    toolLoadRect    = { tx, ty, 52, 28 }; tx += 56;
    toolCutRect     = { tx, ty, 46, 28 }; tx += 50;
    toolPipetteRect = { tx, ty, 66, 28 };

    int rx = 16 + leftW;
    shapeRect = { rx - 58, ty, 58, 28 }; rx -= 64;
    snapRect  = { rx - 56, ty, 56, 28 }; rx -= 62;
    toDawRect = { rx - 68, ty, 68, 28 }; rx -= 74;
    loopRect  = { rx - 54, ty, 54, 28 }; rx -= 60;
    playRect  = { rx - 54, ty, 54, 28 }; rx -= 60;
    redoRect  = { rx - 48, ty, 48, 28 }; rx -= 54;
    undoRect  = { rx - 48, ty, 48, 28 }; rx -= 54;
    clearRect = { rx - 60, ty, 60, 28 };

    const int cardsH = 128;
    const int scrollH = 18;
    auto workArea = juce::Rectangle<int> (16, 106, leftW, h - 122);
    auto cardsArea = workArea.removeFromBottom (cardsH);
    workArea.removeFromBottom (8);
    hScrollBar.setBounds (workArea.removeFromBottom (scrollH));
    workArea.removeFromBottom (6);
    canvas.setBounds (workArea);

    const int gap = 8;
    const int cardW = (cardsArea.getWidth() - gap * 5) / 6;
    for (int i = 0; i < 6; ++i)
    {
        auto b = juce::Rectangle<int> (cardsArea.getX() + i * (cardW + gap), cardsArea.getY(), cardW, cardsH);
        effectCards[static_cast<size_t> (i)].bounds = b;
        effectCards[static_cast<size_t> (i)].mixKnobBounds = b.withTrimmedTop (42).reduced (8, 4);
    }
    cardScrollRightRect = { cardsArea.getRight() - 28, cardsArea.getCentreY() - 16, 24, 32 };
}

void VXDrawAudioProcessorEditor::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.getPosition();

    if (toolLoadRect.contains (p))    { activeTool = CanvasTool::Load;    openFileChooser(); return; }

    const bool hasVocal = audioProcessor.getVocalBuffer().hasAudio();
    if (! hasVocal) return;

    if (toolDrawRect.contains (p))    { activeTool = CanvasTool::Draw;    canvas.activeTool = selectedEffect; repaint(); return; }
    if (toolCutRect.contains (p))     { activeTool = CanvasTool::Cut;     repaint(); return; }
    if (toolPipetteRect.contains (p)) { activeTool = CanvasTool::Pipette; repaint(); return; }

    if (clearRect.contains (p)) { pushUndoSnapshot(); audioProcessor.getRegionStore().clear(); repaint(); return; }
    if (undoRect.contains (p))  { undoRegions(); return; }
    if (redoRect.contains (p))  { redoRegions(); return; }
    if (toDawRect.contains (p)) { bounceWetToDaw(); return; }
    if (snapRect.contains (p))  { snapEnabled = ! snapEnabled; repaint(); return; }
    if (shapeRect.contains (p)) { shapeMode = ! shapeMode; repaint(); return; }

    for (int i = 0; i < static_cast<int> (effectCards.size()); ++i)
    {
        auto& c = effectCards[static_cast<size_t> (i)];
        if (c.mixKnobBounds.contains (p))
        {
            dragTarget = DragTarget::CardMix; dragCardIndex = i; dragStartY = p.y; dragStartVal = c.mix;
            return;
        }
        if (c.bounds.contains (p))
        {
            selectEffect (toInspectorEffect (c.type));
            return;
        }
    }

    if (outSliderRect.contains (p)) { dragTarget = DragTarget::OutGain; dragStartY = p.y; dragStartVal = outGainDb; return; }
}

void VXDrawAudioProcessorEditor::mouseDrag (const juce::MouseEvent& e)
{
    const float dy = static_cast<float> (dragStartY - e.getPosition().y) / 120.0f;

    switch (dragTarget)
    {
        case DragTarget::OutGain:
            outGainDb = juce::jlimit (-24.0f, 12.0f, dragStartVal + dy * 24.0f);
            audioProcessor.setOutputGainDb (outGainDb);
            repaint();
            break;
        case DragTarget::CardMix:
            if (dragCardIndex >= 0)
            {
                auto& card = effectCards[static_cast<size_t> (dragCardIndex)];
                card.mix = juce::jlimit (0.0f, 1.0f, dragStartVal + dy);
                audioProcessor.getRegionStore().setEffectMix (card.type, card.mix);
                audioProcessor.getRegionStore().applyMixToRegionsOfType (card.type, card.mix);
                repaint();
            }
            break;
        default:
            break;
    }
}

void VXDrawAudioProcessorEditor::mouseUp (const juce::MouseEvent&)
{
    dragTarget = DragTarget::None;
    dragCardIndex = -1;
}