#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <cmath>

VXDrawAudioProcessorEditor::VXDrawAudioProcessorEditor (VXDrawAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    visiblePeaksCache.fill (0.0f);

    wetSolo   = audioProcessor.getWetSolo();
    outGainDb = audioProcessor.getOutputGainDb();

    auto& store = audioProcessor.getRegionStore();
    for (auto& card : effectCards)
    {
        store.setEffectMix (card.type, card.mix);
        card.mix = store.getEffectMix (card.type);
    }

    const float initialTotal = audioProcessor.getActiveLoopBeats();
    canvas.loopBeats     = initialTotal;
    canvas.viewStartBeat = 0.0f;
    canvas.viewBeats     = initialTotal;

    canvas.onRegionAdded = [this] (float start, float end, EffectType type)
    {
        pushUndoSnapshot();
        const float s = snapEnabled ? std::round (start * 4.0f) / 4.0f : start;
        const float e = snapEnabled ? std::round (end   * 4.0f) / 4.0f : end;
        audioProcessor.getRegionStore().add (s, e, type, canvas.loopBeats);
    };
    canvas.onRegionRemoved = [this] (float beat)
    {
        pushUndoSnapshot();
        audioProcessor.getRegionStore().removeAt (beat);
    };
    canvas.onRegionResized = [this] (int index, float newStart, float newEnd)
    {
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
    addAndMakeVisible (hScrollBar);
    hScrollBar.setAutoHide (false);
    hScrollBar.addListener (this);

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
    hScrollBar.setEnabled (audioProcessor.getVocalBuffer().hasAudio());
}

void VXDrawAudioProcessorEditor::timerCallback()
{
    wetSolo   = audioProcessor.getWetSolo();
    outGainDb = audioProcessor.getOutputGainDb();

    auto& store = audioProcessor.getRegionStore();
    for (auto& card : effectCards)
        card.mix = store.getEffectMix (card.type);

    canvas.repaint();
}

void VXDrawAudioProcessorEditor::drawArcDial (juce::Graphics& g, juce::Rectangle<float> area,
                                              float norm, juce::Colour accent,
                                              const juce::String& topText,
                                              const juce::String& label, bool largeDial)
{
    const float startAng = juce::MathConstants<float>::pi * 0.75f;
    const float endAng   = juce::MathConstants<float>::pi * 2.25f;
    const float radius   = std::min (area.getWidth(), area.getHeight()) * 0.42f;
    const auto centre    = area.getCentre().translated (0.0f, largeDial ? -10.0f : -6.0f);

    juce::Path track;
    track.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAng, endAng, true);
    g.setColour (juce::Colour (0xFF23252A));
    g.strokePath (track, juce::PathStrokeType (largeDial ? 8.0f : 4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path active;
    active.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAng,
                          startAng + (endAng - startAng) * juce::jlimit (0.0f, 1.0f, norm), true);
    g.setColour (accent);
    g.strokePath (active, juce::PathStrokeType (largeDial ? 8.0f : 4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (largeDial ? 28.0f : 14.0f).withStyle ("Bold"));
    g.drawText (topText, juce::Rectangle<float> (centre.x - 60, centre.y - (largeDial ? 18 : 10), 120, 32),
                juce::Justification::centred);

    g.setColour (juce::Colour (0xFF9AA0A6));
    g.setFont (juce::FontOptions (largeDial ? 10.0f : 9.0f));
    g.drawText (label, juce::Rectangle<float> (centre.x - 60, centre.y + (largeDial ? 10 : 8), 120, 18),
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

        g.setColour (juce::Colours::white);
        g.setFont (juce::FontOptions (11.0f).withStyle ("Bold"));
        g.drawText (card.label, card.bounds.getX() + 12, card.bounds.getY() + 10, 90, 16, juce::Justification::centredLeft);

        g.setColour (card.accent);
        g.fillEllipse (static_cast<float> (card.bounds.getRight() - 26), static_cast<float> (card.bounds.getY() + 12), 11.0f, 11.0f);

        g.setColour (juce::Colour (0xFF8C929A));
        g.setFont (juce::FontOptions (9.5f));
        g.drawText (count == 0 ? "OFF" : (juce::String (count) + (count == 1 ? " AREA" : " AREAS")),
                    card.bounds.getX() + 12, card.bounds.getY() + 25, 90, 14, juce::Justification::centredLeft);

        drawArcDial (g, card.mixKnobBounds.toFloat(), card.mix, card.accent,
                     juce::String (static_cast<int> (std::round (card.mix * 100.0f))) + "%",
                     "MIX", false);
    }

    auto inspector = juce::Rectangle<int> (getWidth() - 310, 66, 294, getHeight() - 82);
    g.setColour (juce::Colour (0xFF191A1E));
    g.fillRoundedRectangle (inspector.toFloat(), 12.0f);

    drawPill (tabPresetsRect, "PRESETS", activeTab == InspectorTab::Presets);
    drawPill (tabEditRect,    "EDIT",    activeTab == InspectorTab::Edit);
    drawPill (tabMoreRect,    "MORE",    activeTab == InspectorTab::More);

    juce::String activeName = "STUTTER";
    juce::Colour activeCol = juce::Colour (0xFFFFD54F);
    for (const auto& c : effectCards)
        if (c.type == selectedEffect) { activeName = c.label; activeCol = c.accent; }

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (15.0f).withStyle ("Bold"));
    g.drawText (activeName, inspector.getX() + 16, inspector.getY() + 68, 120, 24, juce::Justification::centredLeft);

    g.setColour (wetSolo ? activeCol : juce::Colour (0xFF2B2D33));
    g.fillRoundedRectangle (wetSoloToggleRect.toFloat(), 12.0f);
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (10.0f).withStyle ("Bold"));
    g.drawText (wetSolo ? "WET SOLO ON" : "WET SOLO", wetSoloToggleRect, juce::Justification::centred);

    const char* divs[5] = { "1/4", "1/8", "1/16", "1/32", "BUILD" };
    for (int i = 0; i < 5; ++i)
        drawPill (divPillRects[static_cast<size_t> (i)], divs[i], i == lengthDivIndex);

    drawArcDial (g, mainDialRect.toFloat(), lengthValue, activeCol, "1/2", "LENGTH", true);
    drawPill (minusBtnRect, "-", false);
    drawPill (plusBtnRect,  "+", false);

    const char* subLabels[3] = { "REPEATS", "RISE", "LEVEL" };
    const juce::String subVals[3] = {
        repeatsValue <= 0 ? "all" : juce::String (repeatsValue),
        juce::String (riseDb, 0) + " dB",
        juce::String (levelDb, 1) + " dB"
    };
    const float subNorms[3] = {
        repeatsValue <= 0 ? 1.0f : juce::jlimit (0.0f, 1.0f, repeatsValue / 16.0f),
        juce::jlimit (0.0f, 1.0f, (riseDb + 12.0f) / 24.0f),
        juce::jlimit (0.0f, 1.0f, (levelDb + 12.0f) / 24.0f)
    };
    for (int i = 0; i < 3; ++i)
        drawArcDial (g, subDialRects[static_cast<size_t> (i)].toFloat(), subNorms[i], activeCol, subVals[i], subLabels[i], false);
}

void VXDrawAudioProcessorEditor::resized()
{
    const int w = getWidth();
    const int h = getHeight();
    const int inspW = 310;

    outSliderRect = { w - inspW - 180, 18, 120, 14 };
    saveBtnRect   = { w - 76, 12, 30, 30 };
    moreBtnRect   = { w - 40, 12, 30, 30 };

    const int leftW = w - inspW - 24;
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

    auto insp = juce::Rectangle<int> (w - inspW + 8, 66, inspW - 24, h - 82);
    const int tabW = (insp.getWidth() - 32) / 3;
    tabPresetsRect = { insp.getX() + 12, insp.getY() + 12, tabW, 34 };
    tabEditRect    = { tabPresetsRect.getRight() + 4, insp.getY() + 12, tabW, 34 };
    tabMoreRect    = { tabEditRect.getRight() + 4, insp.getY() + 12, tabW, 34 };

    wetSoloToggleRect = { insp.getRight() - 104, insp.getY() + 68, 90, 24 };

    const int pillW = (insp.getWidth() - 36) / 5;
    for (int i = 0; i < 5; ++i)
        divPillRects[static_cast<size_t> (i)] = { insp.getX() + 12 + i * (pillW + 2), insp.getY() + 106, pillW, 28 };

    mainDialRect = { insp.getX() + 24, insp.getY() + 148, insp.getWidth() - 48, 220 };
    minusBtnRect = { mainDialRect.getCentreX() - 44, mainDialRect.getBottom() - 36, 36, 28 };
    plusBtnRect  = { mainDialRect.getCentreX() + 8,  mainDialRect.getBottom() - 36, 36, 28 };

    const int subW = (insp.getWidth() - 36) / 3;
    for (int i = 0; i < 3; ++i)
        subDialRects[static_cast<size_t> (i)] = { insp.getX() + 12 + i * (subW + 6), insp.getBottom() - 122, subW, 108 };
}

void VXDrawAudioProcessorEditor::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.getPosition();

    if (toolDrawRect.contains (p))    { activeTool = CanvasTool::Draw;    canvas.activeTool = selectedEffect; repaint(); return; }
    if (toolLoadRect.contains (p))    { activeTool = CanvasTool::Load;    openFileChooser(); return; }
    if (toolCutRect.contains (p))     { activeTool = CanvasTool::Cut;     repaint(); return; }
    if (toolPipetteRect.contains (p)) { activeTool = CanvasTool::Pipette; repaint(); return; }

    if (clearRect.contains (p)) { pushUndoSnapshot(); audioProcessor.getRegionStore().clear(); repaint(); return; }
    if (undoRect.contains (p))  { undoRegions(); return; }
    if (redoRect.contains (p))  { redoRegions(); return; }
    if (toDawRect.contains (p)) { bounceWetToDaw(); return; }
    if (snapRect.contains (p))  { snapEnabled = ! snapEnabled; repaint(); return; }
    if (shapeRect.contains (p)) { shapeMode = ! shapeMode; repaint(); return; }

    if (tabPresetsRect.contains (p)) { activeTab = InspectorTab::Presets; repaint(); return; }
    if (tabEditRect.contains (p))    { activeTab = InspectorTab::Edit;    repaint(); return; }
    if (tabMoreRect.contains (p))    { activeTab = InspectorTab::More;    repaint(); return; }
    if (wetSoloToggleRect.contains (p))
    {
        wetSolo = ! wetSolo;
        audioProcessor.setWetSolo (wetSolo);
        repaint();
        return;
    }

    for (int i = 0; i < 5; ++i)
        if (divPillRects[static_cast<size_t> (i)].contains (p)) { lengthDivIndex = i; repaint(); return; }

    if (minusBtnRect.contains (p)) { lengthDivIndex = std::max (0, lengthDivIndex - 1); repaint(); return; }
    if (plusBtnRect.contains (p))  { lengthDivIndex = std::min (4, lengthDivIndex + 1); repaint(); return; }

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
            selectedEffect = c.type;
            canvas.activeTool = c.type;
            repaint();
            return;
        }
    }

    if (outSliderRect.contains (p))   { dragTarget = DragTarget::OutGain;    dragStartY = p.y; dragStartVal = outGainDb; return; }
    if (mainDialRect.contains (p))    { dragTarget = DragTarget::MainDial;   dragStartY = p.y; dragStartVal = lengthValue; return; }
    if (subDialRects[0].contains (p)) { dragTarget = DragTarget::SubRepeats; dragStartY = p.y; dragStartVal = static_cast<float> (repeatsValue); return; }
    if (subDialRects[1].contains (p)) { dragTarget = DragTarget::SubRise;    dragStartY = p.y; dragStartVal = riseDb; return; }
    if (subDialRects[2].contains (p)) { dragTarget = DragTarget::SubLevel;   dragStartY = p.y; dragStartVal = levelDb; return; }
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
                audioProcessor.getRegionStore().applyMixToRegionsOfType (card.type, card.mix);
                repaint();
            }
            break;
        case DragTarget::MainDial:
            lengthValue = juce::jlimit (0.0f, 1.0f, dragStartVal + dy);
            repaint();
            break;
        case DragTarget::SubRepeats:
            repeatsValue = static_cast<int> (std::round (juce::jlimit (0.0f, 16.0f, dragStartVal + dy * 16.0f)));
            repaint();
            break;
        case DragTarget::SubRise:
            riseDb = juce::jlimit (-12.0f, 12.0f, dragStartVal + dy * 24.0f);
            repaint();
            break;
        case DragTarget::SubLevel:
            levelDb = juce::jlimit (-12.0f, 12.0f, dragStartVal + dy * 24.0f);
            repaint();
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