#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>

VXDrawAudioProcessorEditor::VXDrawAudioProcessorEditor (VXDrawAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    visiblePeaksCache.fill (0.0f);

    const float initialTotal = audioProcessor.getActiveLoopBeats();
    canvas.loopBeats     = initialTotal;
    canvas.viewStartBeat = 0.0f;
    canvas.viewBeats     = initialTotal;

    canvas.onRegionAdded = [this] (float start, float end, EffectType type)
    {
        audioProcessor.getRegionStore().add (start, end, type, canvas.loopBeats);
    };
    canvas.onRegionRemoved = [this] (float beat)
    {
        audioProcessor.getRegionStore().removeAt (beat);
    };
    canvas.onRegionResized = [this] (int index, float newStart, float newEnd)
    {
        audioProcessor.getRegionStore().updateBounds (index, newStart, newEnd, canvas.loopBeats);
    };
    canvas.onFileDropped = [this] (const juce::File& file)
    {
        loadVocalFile (file);
    };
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
    canvas.hasLoadedVocal = [this]() -> bool
    {
        return audioProcessor.getVocalBuffer().hasAudio();
    };
    canvas.getVisiblePeaks = [this]() -> const std::array<float, WaveformCanvas::kPoints>&
    {
        return visiblePeaksCache;
    };
    canvas.getPlayheadBeat = [this]() -> float
    {
        return audioProcessor.getCurrentPlayheadBeat();
    };
    addAndMakeVisible (canvas);

    addAndMakeVisible (hScrollBar);
    hScrollBar.setAutoHide (false);
    hScrollBar.addListener (this);

    auto setupEffectBtn = [this] (juce::TextButton& btn, EffectType type, juce::Colour col)
    {
        addAndMakeVisible (btn);
        btn.setColour (juce::TextButton::buttonColourId, col.withAlpha (0.28f));
        btn.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
        btn.onClick = [this, type] { canvas.activeTool = type; };
    };

    setupEffectBtn (phoneBtn,   EffectType::Phone,   juce::Colour::fromString ("FFFF8A00"));
    setupEffectBtn (stutterBtn, EffectType::Stutter, juce::Colour::fromString ("FF29B6F6"));
    setupEffectBtn (reverseBtn, EffectType::Reverse, juce::Colour::fromString ("FFAB47BC"));
    setupEffectBtn (throwBtn,   EffectType::Throw,   juce::Colour::fromString ("FF66BB6A"));

    for (auto* zb : { &zoomInBtn, &zoomOutBtn, &fitBtn })
    {
        addAndMakeVisible (*zb);
        zb->setColour (juce::TextButton::buttonColourId, juce::Colour::fromString ("FF252530"));
        zb->setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    }

    zoomInBtn.onClick  = [this] { setZoomSpan (canvas.viewBeats * 0.65f); };
    zoomOutBtn.onClick = [this] { setZoomSpan (canvas.viewBeats * 1.45f); };
    fitBtn.onClick     = [this] { setZoomSpan (canvas.loopBeats); };

    addAndMakeVisible (loadBtn);
    loadBtn.setColour (juce::TextButton::buttonColourId, juce::Colour::fromString ("FF1E88E5"));
    loadBtn.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    loadBtn.onClick = [this]
    {
        if (audioProcessor.tryLoadFromAraTrack())
        {
            applyLoadedVocalViewport();
            repaint();
            return;
        }

        openFileChooser();
    };

    addAndMakeVisible (clearBtn);
    clearBtn.setColour (juce::TextButton::buttonColourId, juce::Colour::fromString ("FF2B2B36"));
    clearBtn.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    clearBtn.onClick = [this]
    {
        audioProcessor.getVocalBuffer().clear();
        audioProcessor.getRegionStore().clear();
        visiblePeaksCache.fill (0.0f);

        const float defBeats = VXDrawAudioProcessor::kLoopBeats;
        canvas.loopBeats     = defBeats;
        canvas.viewStartBeat = 0.0f;
        canvas.viewBeats     = defBeats;

        syncScrollBarRange();
        updateLockState();
        repaint();
    };

    addAndMakeVisible (bypassBtn);
    bypassBtn.setClickingTogglesState (true);
    bypassBtn.setColour (juce::TextButton::buttonColourId, juce::Colour::fromString ("FF2B2B36"));
    bypassBtn.setColour (juce::TextButton::buttonOnColourId, juce::Colours::red.withAlpha (0.7f));
    bypassBtn.onClick = [this] { audioProcessor.setBypassed (bypassBtn.getToggleState()); };

    setSize (920, 448);

    audioProcessor.consumeAraAudioDirty();
    if (audioProcessor.tryLoadFromAraTrack())
        applyLoadedVocalViewport();
    else
    {
        syncScrollBarRange();
        refreshVisiblePeaks();
        updateLockState();
    }

    startTimerHz (30);
}

VXDrawAudioProcessorEditor::~VXDrawAudioProcessorEditor()
{
    stopTimer();
    hScrollBar.removeListener (this);
}

void VXDrawAudioProcessorEditor::openFileChooser()
{
    fileChooser = std::make_unique<juce::FileChooser> (
        "Select vocal audio file",
        juce::File {},
        "*.wav;*.mp3;*.flac;*.aiff;*.aif");

    const auto chooserFlags = juce::FileBrowserComponent::openMode
                            | juce::FileBrowserComponent::canSelectFiles;

    fileChooser->launchAsync (chooserFlags, [this] (const juce::FileChooser& fc)
    {
        const auto file = fc.getResult();
        if (file.existsAsFile())
            loadVocalFile (file);
    });
}

void VXDrawAudioProcessorEditor::loadVocalFile (const juce::File& file)
{
    auto& vb = audioProcessor.getVocalBuffer();
    const double bpm = audioProcessor.getCurrentBpm();

    if (vb.loadFromFile (file, bpm))
    {
        applyLoadedVocalViewport();
        repaint();
    }
}

void VXDrawAudioProcessorEditor::applyLoadedVocalViewport()
{
    const float total = std::max (1.0f, audioProcessor.getVocalBuffer().getDurationBeats());
    canvas.loopBeats     = total;
    canvas.viewStartBeat = 0.0f;
    canvas.viewBeats     = total;

    syncScrollBarRange();
    refreshVisiblePeaks();
    updateLockState();
}

void VXDrawAudioProcessorEditor::refreshVisiblePeaks()
{
    auto& vb = audioProcessor.getVocalBuffer();
    if (! vb.hasAudio())
    {
        visiblePeaksCache.fill (0.0f);
        return;
    }

    vb.copyPeaksForRange (static_cast<double> (canvas.viewStartBeat),
                          static_cast<double> (canvas.viewBeats),
                          static_cast<double> (canvas.loopBeats),
                          visiblePeaksCache);
}

void VXDrawAudioProcessorEditor::syncScrollBarRange()
{
    const double total = static_cast<double> (std::max (1.0f, canvas.loopBeats));
    const double span  = juce::jlimit (0.25, total, static_cast<double> (canvas.viewBeats));
    const double start = juce::jlimit (0.0, std::max (0.0, total - span),
                                       static_cast<double> (canvas.viewStartBeat));

    canvas.viewBeats     = static_cast<float> (span);
    canvas.viewStartBeat = static_cast<float> (start);

    hScrollBar.setRangeLimits ({ 0.0, total });
    hScrollBar.setCurrentRange (start, span, juce::dontSendNotification);
}

void VXDrawAudioProcessorEditor::setZoomSpan (float newSpanBeats)
{
    const float total = std::max (1.0f, canvas.loopBeats);
    const float minSpan = std::min (total, 8.0f);
    canvas.viewBeats = juce::jlimit (minSpan, total, newSpanBeats);
    canvas.viewStartBeat = juce::jlimit (0.0f, std::max (0.0f, total - canvas.viewBeats),
                                         canvas.viewStartBeat);
    syncScrollBarRange();
    refreshVisiblePeaks();
    canvas.repaint();
}

void VXDrawAudioProcessorEditor::scrollBarMoved (juce::ScrollBar* scrollBarThatHasMoved,
                                                 double newRangeStart)
{
    if (scrollBarThatHasMoved != &hScrollBar)
        return;

    const float total = std::max (1.0f, canvas.loopBeats);
    const float maxStart = std::max (0.0f, total - canvas.viewBeats);
    canvas.viewStartBeat = juce::jlimit (0.0f, maxStart, static_cast<float> (newRangeStart));
    refreshVisiblePeaks();
    canvas.repaint();
}

void VXDrawAudioProcessorEditor::updateLockState()
{
    // Giữ các nút FX realtime luôn bật để hoạt động kiểu Auto-Tune ngay cả khi chưa có vocal buffer
    for (auto* b : { &phoneBtn, &stutterBtn, &reverseBtn, &throwBtn, &bypassBtn })
    {
        b->setEnabled (true);
        b->setAlpha (1.0f);
    }

    const bool hasAudio = audioProcessor.getVocalBuffer().hasAudio();
    const float alpha = hasAudio ? 1.0f : 0.45f;
    for (auto* b : { &zoomInBtn, &zoomOutBtn, &fitBtn, &clearBtn })
    {
        b->setEnabled (hasAudio);
        b->setAlpha (alpha);
    }
    hScrollBar.setEnabled (hasAudio);
}

void VXDrawAudioProcessorEditor::timerCallback()
{
    if (audioProcessor.consumeAraAudioDirty() && audioProcessor.tryLoadFromAraTrack())
        applyLoadedVocalViewport();

    canvas.repaint();
}

void VXDrawAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour::fromString ("FF121216"));
    g.setColour (juce::Colours::white);
    g.setFont (juce::Font (juce::FontOptions (20.0f).withStyle ("Bold")));
    g.drawText ("VXDraw", 20, 14, 120, 30, juce::Justification::centredLeft);

    const auto& vb = audioProcessor.getVocalBuffer();
    juce::String info;
    if (vb.hasAudio())
    {
        info = "Loaded: " + vb.getFileName() + "  (" + juce::String (vb.getDurationSeconds(), 1)
             + "s)  |  Scroll/Drag bar  |  Ctrl+Wheel zoom";
    }
    else if (audioProcessor.isAraActive())
    {
        info = "ARA active: realtime FX ready (attach plugin to item/take in REAPER to auto-load)";
    }
    else
    {
        info = "Realtime FX ready (load/drop vocal for waveform editing)";
    }

    g.setColour (juce::Colours::grey);
    g.setFont (juce::Font (juce::FontOptions (12.0f)));
    g.drawText (info, 125, 18, 650, 22, juce::Justification::centredLeft, true);
}

void VXDrawAudioProcessorEditor::resized()
{
    bypassBtn.setBounds (getWidth() - 104, 14, 88, 28);

    const int scrollH = 16;
    auto canvasArea = getLocalBounds().withTrimmedTop (56).withTrimmedBottom (64).reduced (16, 4);
    hScrollBar.setBounds (canvasArea.removeFromBottom (scrollH));
    canvasArea.removeFromBottom (4);
    canvas.setBounds (canvasArea);

    auto bar = getLocalBounds().removeFromBottom (52).reduced (16, 10);
    const int w = 84;
    phoneBtn.setBounds   (bar.removeFromLeft (w)); bar.removeFromLeft (6);
    stutterBtn.setBounds (bar.removeFromLeft (w)); bar.removeFromLeft (6);
    reverseBtn.setBounds (bar.removeFromLeft (w)); bar.removeFromLeft (6);
    throwBtn.setBounds   (bar.removeFromLeft (w)); bar.removeFromLeft (12);

    zoomOutBtn.setBounds (bar.removeFromLeft (32)); bar.removeFromLeft (4);
    zoomInBtn.setBounds  (bar.removeFromLeft (32)); bar.removeFromLeft (4);
    fitBtn.setBounds     (bar.removeFromLeft (46));

    clearBtn.setBounds (bar.removeFromRight (82));
    bar.removeFromRight (6);
    loadBtn.setBounds (bar.removeFromRight (108));
}