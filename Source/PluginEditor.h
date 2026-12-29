#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "UI/WaveformCanvas.h"
#include <array>
#include <memory>

class VXDrawAudioProcessorEditor : public juce::AudioProcessorEditor,
                                   private juce::Timer,
                                   private juce::ScrollBar::Listener
{
public:
    explicit VXDrawAudioProcessorEditor (VXDrawAudioProcessor&);
    ~VXDrawAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void scrollBarMoved (juce::ScrollBar* scrollBarThatHasMoved, double newRangeStart) override;

    void openFileChooser();
    void loadVocalFile (const juce::File& file);
    void applyLoadedVocalViewport();
    void refreshVisiblePeaks();
    void syncScrollBarRange();
    void setZoomSpan (float newSpanBeats);
    void updateLockState();

    VXDrawAudioProcessor& audioProcessor;
    WaveformCanvas canvas;
    juce::ScrollBar hScrollBar { false };

    std::array<float, WaveformCanvas::kPoints> visiblePeaksCache {};
    std::unique_ptr<juce::FileChooser> fileChooser;

    juce::TextButton phoneBtn   { "PHONE" };
    juce::TextButton stutterBtn { "STUTTER" };
    juce::TextButton reverseBtn { "REVERSE" };
    juce::TextButton throwBtn   { "THROW" };
    juce::TextButton zoomInBtn  { "+" };
    juce::TextButton zoomOutBtn { "-" };
    juce::TextButton fitBtn     { "FIT" };
    juce::TextButton loadBtn    { "LOAD VOCAL" };
    juce::TextButton clearBtn   { "CLEAR" };
    juce::TextButton bypassBtn  { "BYPASS" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VXDrawAudioProcessorEditor)
};