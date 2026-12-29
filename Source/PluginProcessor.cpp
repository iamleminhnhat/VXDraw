#include "PluginProcessor.h"
#include "PluginEditor.h"

VXDrawAudioProcessor::VXDrawAudioProcessor()
    : AudioProcessor (BusesProperties()
        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
}

VXDrawAudioProcessor::~VXDrawAudioProcessor() {}

void VXDrawAudioProcessor::prepareToPlay (double, int) {}
void VXDrawAudioProcessor::releaseResources() {}

bool VXDrawAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainOutputChannelSet() == layouts.getMainInputChannelSet();
}

void VXDrawAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    auto totalNumInputChannels  = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();

    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear (i, 0, buffer.getNumSamples());

    // DSP cua VXDraw se dat tai day (tranh cap phat bo nho trong audio thread)
}

juce::AudioProcessorEditor* VXDrawAudioProcessor::createEditor()
{
    return new VXDrawAudioProcessorEditor (*this);
}

void VXDrawAudioProcessor::getStateInformation (juce::MemoryBlock&) {}
void VXDrawAudioProcessor::setStateInformation (const void*, int) {}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VXDrawAudioProcessor();
}