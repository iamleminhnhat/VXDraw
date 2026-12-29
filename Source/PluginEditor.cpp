#include "PluginProcessor.h"
#include "PluginEditor.h"

VXDrawAudioProcessorEditor::VXDrawAudioProcessorEditor (VXDrawAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setSize (800, 400);
}

VXDrawAudioProcessorEditor::~VXDrawAudioProcessorEditor() {}

void VXDrawAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour::fromString ("FF141418"));
    g.setColour (juce::Colours::white);
    g.setFont (22.0f);
    g.drawFittedText ("VXDraw - Ready to Vibe Code!", getLocalBounds(), juce::Justification::centred, 1);
}

void VXDrawAudioProcessorEditor::resized() {}