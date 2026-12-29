// VXDrawARADocumentController.h
#pragma once

#if defined (JucePlugin_Enable_ARA) && JucePlugin_Enable_ARA
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>

class VXDrawAudioProcessor;

class VXDrawARADocumentController : public juce::ARADocumentControllerSpecialisation
{
public:
    using juce::ARADocumentControllerSpecialisation::ARADocumentControllerSpecialisation;

    void bindProcessor (VXDrawAudioProcessor* processor,
                        juce::ARAAudioSource* source,
                        const juce::String& clipName);

    void notifyAudioSourceAdded (juce::ARAAudioSource* audioSource);
    void clearBoundSource (const juce::ARAAudioSource* sourceToClear = nullptr);

    void didAddAudioSourceToDocument (juce::ARAAudioSource* audioSource) override;
    void didAddPlaybackRegionToAudioModification (juce::ARAPlaybackRegion* playbackRegion) override;

    bool doRestoreObjectsFromStream (juce::ARAInputStream& input,
                                     const juce::ARARestoreObjectsFilter* filter) override;
    bool doStoreObjectsToStream (juce::ARAOutputStream& output,
                                   const juce::ARAStoreObjectsFilter* filter) override;

protected:
    juce::ARAPlaybackRenderer* doCreatePlaybackRenderer() noexcept override;

private:
    void extractAndPushAudio (juce::ARAAudioSource* audioSource,
                              VXDrawAudioProcessor* processor,
                              const juce::String& clipName);

    std::atomic<VXDrawAudioProcessor*> boundProcessor { nullptr };
    std::atomic<juce::ARAAudioSource*> activeSource { nullptr };
    juce::String activeClipName;
};
#endif