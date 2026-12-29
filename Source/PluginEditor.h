#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "UI/WaveformCanvas.h"
#include <array>
#include <memory>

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
    void openFileChooser();
    void loadVocalFile (const juce::File& file);
    void updateLockState();

    VXDrawAudioProcessor& audioProcessor;
    WaveformCanvas canvas;

    std::array<float, WaveformCanvas::kPoints> loadedPeaksCache {};
    std::unique_ptr<juce::FileChooser> fileChooser;

    juce::TextButton phoneBtn   { "PHONE" };
    juce::TextButton stutterBtn { "STUTTER" };
    juce::TextButton reverseBtn { "REVERSE" };
    juce::TextButton throwBtn   { "THROW" };
    juce::TextButton loadBtn    { "LOAD VOCAL" };
    juce::TextButton clearBtn   { "CLEAR" };
    juce::TextButton bypassBtn  { "BYPASS" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VXDrawAudioProcessorEditor)
};