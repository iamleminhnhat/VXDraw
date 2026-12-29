#include "PluginProcessor.h"
#include "PluginEditor.h"

VXDrawAudioProcessorEditor::VXDrawAudioProcessorEditor (VXDrawAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    // Ket noi WaveformCanvas voi RegionStore va Processor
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
    canvas.getPlayheadBeat = [this]()
    {
        return audioProcessor.getCurrentPlayheadBeat();
    };
    addAndMakeVisible (canvas);

    auto setupBtn = [this] (juce::TextButton& btn, EffectType type, juce::Colour col)
    {
        addAndMakeVisible (btn);
        btn.setColour (juce::TextButton::buttonColourId, col.withAlpha (0.28f));
        btn.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
        btn.onClick = [this, type] { canvas.activeTool = type; };
    };

    setupBtn (phoneBtn,   EffectType::Phone,   juce::Colour::fromString ("FFFF8A00"));
    setupBtn (stutterBtn, EffectType::Stutter, juce::Colour::fromString ("FF29B6F6"));
    setupBtn (reverseBtn, EffectType::Reverse, juce::Colour::fromString ("FFAB47BC"));
    setupBtn (throwBtn,   EffectType::Throw,   juce::Colour::fromString ("FF66BB6A"));

    addAndMakeVisible (clearBtn);
    clearBtn.setColour (juce::TextButton::buttonColourId, juce::Colour::fromString ("FF2B2B36"));
    clearBtn.onClick = [this] { audioProcessor.getRegionStore().clear(); canvas.repaint(); };

    addAndMakeVisible (bypassBtn);
    bypassBtn.setClickingTogglesState (true);
    bypassBtn.setColour (juce::TextButton::buttonColourId, juce::Colour::fromString ("FF2B2B36"));
    bypassBtn.setColour (juce::TextButton::buttonOnColourId, juce::Colours::red.withAlpha (0.7f));
    bypassBtn.onClick = [this] { audioProcessor.setBypassed (bypassBtn.getToggleState()); };

    setSize (880, 420);
    startTimerHz (30);
}

VXDrawAudioProcessorEditor::~VXDrawAudioProcessorEditor()
{
    stopTimer();
}

void VXDrawAudioProcessorEditor::timerCallback()
{
    canvas.repaint();
}

void VXDrawAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour::fromString ("FF121216"));
    g.setColour (juce::Colours::white);
    g.setFont (juce::Font (20.0f, juce::Font::bold));
    g.drawText ("VXDraw", 20, 14, 150, 30, juce::Justification::centredLeft);

    g.setColour (juce::Colours::grey);
    g.setFont (12.0f);
    g.drawText ("Left-drag to paint effect  |  Right-click region to delete", 130, 18, 420, 22, juce::Justification::centredLeft);
}

void VXDrawAudioProcessorEditor::resized()
{
    bypassBtn.setBounds (getWidth() - 104, 14, 88, 28);
    canvas.setBounds (getLocalBounds().withTrimmedTop (56).withTrimmedBottom (64).reduced (16, 4));

    auto bar = getLocalBounds().removeFromBottom (52).reduced (16, 10);
    int w = 96;
    phoneBtn.setBounds   (bar.removeFromLeft (w)); bar.removeFromLeft (8);
    stutterBtn.setBounds (bar.removeFromLeft (w)); bar.removeFromLeft (8);
    reverseBtn.setBounds (bar.removeFromLeft (w)); bar.removeFromLeft (8);
    throwBtn.setBounds   (bar.removeFromLeft (w)); bar.removeFromLeft (8);
    clearBtn.setBounds   (bar.removeFromRight (88));
}