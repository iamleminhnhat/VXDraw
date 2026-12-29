#include "PluginProcessor.h"
#include "PluginEditor.h"

VXDrawAudioProcessorEditor::VXDrawAudioProcessorEditor (VXDrawAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    recordedPeaksCache.fill (0.0f);

    canvas.loopBeats = VXDrawAudioProcessor::kLoopBeats;
    canvas.onRegionAdded = [this] (float start, float end, EffectType type)
    {
        audioProcessor.getRegionStore().add (start, end, type, VXDrawAudioProcessor::kLoopBeats);
    };
    canvas.onRegionRemoved = [this] (float beat)
    {
        audioProcessor.getRegionStore().removeAt (beat);
    };
    canvas.getRegions = [this]() -> const std::array<EffectRegion, RegionStore::kMaxRegions>&
    {
        return audioProcessor.getRegionStore().getAll();
    };
    canvas.getWaveform = [this]() -> const std::array<float, WaveformCanvas::kPoints>&
    {
        return audioProcessor.getWaveform();
    };
    canvas.hasRecordedVocal = [this]() -> bool
    {
        return audioProcessor.getVocalBuffer().hasAudio();
    };
    canvas.getRecordedPeaks = [this]() -> const std::array<float, WaveformCanvas::kPoints>&
    {
        return recordedPeaksCache;
    };
    canvas.isRecordingVocal = [this]() -> bool
    {
        return audioProcessor.getVocalBuffer().isRecording();
    };
    canvas.getPlayheadBeat = [this]() -> float
    {
        return audioProcessor.getCurrentPlayheadBeat();
    };
    canvas.isSessionUnlocked = [this]() -> bool
    {
        return audioProcessor.getVocalBuffer().canUseEffects();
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

    addAndMakeVisible (recBtn);
    recBtn.setClickingTogglesState (true);
    recBtn.setColour (juce::TextButton::buttonColourId, juce::Colour::fromString ("FF3A1D24"));
    recBtn.setColour (juce::TextButton::buttonOnColourId, juce::Colours::red.withAlpha (0.85f));
    recBtn.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    recBtn.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    recBtn.onClick = [this]
    {
        auto& vb = audioProcessor.getVocalBuffer();
        if (recBtn.getToggleState())
            vb.startRecording();
        else
            vb.stopRecording();

        vb.copyPeaksTo (recordedPeaksCache);
        canvas.repaint();
    };

    addAndMakeVisible (clearBtn);
    clearBtn.setColour (juce::TextButton::buttonColourId, juce::Colour::fromString ("FF2B2B36"));
    clearBtn.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    clearBtn.onClick = [this]
    {
        recBtn.setToggleState (false, juce::dontSendNotification);
        audioProcessor.getVocalBuffer().clear();
        audioProcessor.getRegionStore().clear();
        recordedPeaksCache.fill (0.0f);
        canvas.repaint();
    };

    addAndMakeVisible (bypassBtn);
    bypassBtn.setClickingTogglesState (true);
    bypassBtn.setColour (juce::TextButton::buttonColourId, juce::Colour::fromString ("FF2B2B36"));
    bypassBtn.setColour (juce::TextButton::buttonOnColourId, juce::Colours::red.withAlpha (0.7f));
    bypassBtn.onClick = [this] { audioProcessor.setBypassed (bypassBtn.getToggleState()); };

    setSize (920, 420);
    startTimerHz (30);
}

VXDrawAudioProcessorEditor::~VXDrawAudioProcessorEditor()
{
    stopTimer();
}

void VXDrawAudioProcessorEditor::timerCallback()
{
    auto& vb = audioProcessor.getVocalBuffer();
    vb.copyPeaksTo (recordedPeaksCache);

    const bool actualRec = vb.isRecording();
    if (recBtn.getToggleState() != actualRec)
        recBtn.setToggleState (actualRec, juce::dontSendNotification);

    canvas.repaint();

    void VXDrawAudioProcessorEditor::timerCallback()
{
    auto& vb = audioProcessor.getVocalBuffer();
    vb.copyPeaksTo (recordedPeaksCache);

    const bool actualRec = vb.isRecording();
    if (recBtn.getToggleState() != actualRec)
        recBtn.setToggleState (actualRec, juce::dontSendNotification);

    // Disable toan bo cong cu khi DAW khong co ARA 2 va chua thu vocal xong
    const bool unlocked = vb.canUseEffects();
    phoneBtn.setEnabled (unlocked);
    stutterBtn.setEnabled (unlocked);
    reverseBtn.setEnabled (unlocked);
    throwBtn.setEnabled (unlocked);
    bypassBtn.setEnabled (unlocked);

    // Lam mo nut khi bi khoa de nhin ro trang thai
    const float alpha = unlocked ? 1.0f : 0.35f;
    phoneBtn.setAlpha (alpha);
    stutterBtn.setAlpha (alpha);
    reverseBtn.setAlpha (alpha);
    throwBtn.setAlpha (alpha);
    bypassBtn.setAlpha (alpha);

    canvas.repaint();
}
}

void VXDrawAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour::fromString ("FF121216"));
    g.setColour (juce::Colours::white);
    g.setFont (juce::Font (20.0f, juce::Font::bold));
    g.drawText ("VXDraw", 20, 14, 120, 30, juce::Justification::centredLeft);

    g.setColour (juce::Colours::grey);
    g.setFont (12.0f);
    g.drawText ("REC vocal  |  Left-drag to paint  |  Right-click to delete", 125, 18, 460, 22, juce::Justification::centredLeft);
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
    recBtn.setBounds (bar.removeFromRight (88));
}