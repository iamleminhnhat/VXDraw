#include "PluginProcessor.h"
#include "PluginEditor.h"

VXDrawAudioProcessorEditor::VXDrawAudioProcessorEditor (VXDrawAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    loadedPeaksCache.fill (0.0f);

    canvas.loopBeats = VXDrawAudioProcessor::kLoopBeats;
    canvas.onRegionAdded = [this] (float start, float end, EffectType type)
    {
        audioProcessor.getRegionStore().add (start, end, type, canvas.loopBeats);
    };
    canvas.onRegionRemoved = [this] (float beat)
    {
        audioProcessor.getRegionStore().removeAt (beat);
    };
    canvas.onFileDropped = [this] (const juce::File& file)
    {
        loadVocalFile (file);
    };
    canvas.getRegions = [this]() -> const std::array<EffectRegion, RegionStore::kMaxRegions>&
    {
        return audioProcessor.getRegionStore().getAll();
    };
    canvas.hasLoadedVocal = [this]() -> bool
    {
        return audioProcessor.getVocalBuffer().hasAudio();
    };
    canvas.getLoadedPeaks = [this]() -> const std::array<float, WaveformCanvas::kPoints>&
    {
        return loadedPeaksCache;
    };
    canvas.getPlayheadBeat = [this]() -> float
    {
        return audioProcessor.getCurrentPlayheadBeat();
    };
    addAndMakeVisible (canvas);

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

    addAndMakeVisible (loadBtn);
    loadBtn.setColour (juce::TextButton::buttonColourId, juce::Colour::fromString ("FF1E88E5"));
    loadBtn.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    loadBtn.onClick = [this] { openFileChooser(); };

    addAndMakeVisible (clearBtn);
    clearBtn.setColour (juce::TextButton::buttonColourId, juce::Colour::fromString ("FF2B2B36"));
    clearBtn.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    clearBtn.onClick = [this]
    {
        audioProcessor.getVocalBuffer().clear();
        audioProcessor.getRegionStore().clear();
        loadedPeaksCache.fill (0.0f);
        canvas.loopBeats = VXDrawAudioProcessor::kLoopBeats;
        updateLockState();
        canvas.repaint();
    };

    addAndMakeVisible (bypassBtn);
    bypassBtn.setClickingTogglesState (true);
    bypassBtn.setColour (juce::TextButton::buttonColourId, juce::Colour::fromString ("FF2B2B36"));
    bypassBtn.setColour (juce::TextButton::buttonOnColourId, juce::Colours::red.withAlpha (0.7f));
    bypassBtn.onClick = [this] { audioProcessor.setBypassed (bypassBtn.getToggleState()); };

    setSize (920, 420);
    updateLockState();
    startTimerHz (30);
}

VXDrawAudioProcessorEditor::~VXDrawAudioProcessorEditor()
{
    stopTimer();
}

void VXDrawAudioProcessorEditor::openFileChooser()
{
    fileChooser = std::make_unique<juce::FileChooser> (
        "Select vocal audio file",
        juce::File {},
        "*.wav;*.mp3;*.flac;*.aiff;*.aif");

    const auto flags = juce::FileBrowserComponent::openMode
                     | juce::FileBrowserComponent::canSelectFiles;

    fileChooser->launchAsync (flags, [this] (const juce::FileChooser& fc)
    {
        const auto file = fc.getResult();
        if (file.existsAsFile())
            loadVocalFile (file);
    });
}

void VXDrawAudioProcessorEditor::loadVocalFile (const juce::File& file)
{
    auto& vb = audioProcessor.getVocalBuffer();
    if (vb.loadFromFile (file, 120.0))
    {
        vb.copyPeaksTo (loadedPeaksCache);
        canvas.loopBeats = vb.getDurationBeats();
        updateLockState();
        repaint();
    }
}

void VXDrawAudioProcessorEditor::updateLockState()
{
    const bool unlocked = audioProcessor.getVocalBuffer().canUseEffects();
    const float alpha = unlocked ? 1.0f : 0.35f;

    for (auto* b : { &phoneBtn, &stutterBtn, &reverseBtn, &throwBtn, &bypassBtn, &clearBtn })
    {
        b->setEnabled (unlocked);
        b->setAlpha (alpha);
    }
}

void VXDrawAudioProcessorEditor::timerCallback()
{
    canvas.repaint();
}

void VXDrawAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour::fromString ("FF121216"));
    g.setColour (juce::Colours::white);
    g.setFont (juce::Font (juce::FontOptions (20.0f).withStyle ("Bold")));
    g.drawText ("VXDraw", 20, 14, 120, 30, juce::Justification::centredLeft);

    const auto& vb = audioProcessor.getVocalBuffer();
    const juce::String info = vb.hasAudio()
        ? ("Loaded: " + vb.getFileName() + "  (" + juce::String (vb.getDurationSeconds(), 1) + "s)  |  Left-drag to paint")
        : "Load vocal file (or drag & drop) to unlock tools";

    g.setColour (juce::Colours::grey);
    g.setFont (juce::Font (juce::FontOptions (12.0f)));
    g.drawText (info, 125, 18, 560, 22, juce::Justification::centredLeft, true);
}

void VXDrawAudioProcessorEditor::resized()
{
    bypassBtn.setBounds (getWidth() - 104, 14, 88, 28);
    canvas.setBounds (getLocalBounds().withTrimmedTop (56).withTrimmedBottom (64).reduced (16, 4));

    auto bar = getLocalBounds().removeFromBottom (52).reduced (16, 10);
    const int w = 92;
    phoneBtn.setBounds   (bar.removeFromLeft (w)); bar.removeFromLeft (8);
    stutterBtn.setBounds (bar.removeFromLeft (w)); bar.removeFromLeft (8);
    reverseBtn.setBounds (bar.removeFromLeft (w)); bar.removeFromLeft (8);
    throwBtn.setBounds   (bar.removeFromLeft (w)); bar.removeFromLeft (8);

    clearBtn.setBounds (bar.removeFromRight (88));
    bar.removeFromRight (8);
    loadBtn.setBounds (bar.removeFromRight (112));
}