#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "UI/WaveformCanvas.h"

class VXDrawAudioProcessorEditor : public juce::AudioProcessorEditor,
                                   private juce::Timer
{
public:
    explicit VXDrawAudioProcessorEditor (VXDrawAudioProcessor&);
    ~VXDrawAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;

    VXDrawAudioProcessor& audioProcessor;
    WaveformCanvas canvas;

    juce::TextButton phoneBtn   { "PHONE" };
    juce::TextButton stutterBtn { "STUTTER" };
    juce::TextButton reverseBtn { "REVERSE" };
    juce::TextButton throwBtn   { "THROW" };
    juce::TextButton clearBtn   { "CLEAR" };
    juce::TextButton bypassBtn  { "BYPASS" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VXDrawAudioProcessorEditor)
};