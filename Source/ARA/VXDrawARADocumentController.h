#pragma once

#if defined (JucePlugin_Enable_ARA) && JucePlugin_Enable_ARA
#include <juce_audio_processors/juce_audio_processors.h>

class VXDrawAudioProcessor;

class VXDrawAudioSourceProxy : public juce::ARA::PlugIn::AudioSource
{
public:
    using AudioSource::AudioSource;

    void setOwnerProcessor (VXDrawAudioProcessor* proc) noexcept { ownerProcessor = proc; }
    VXDrawAudioProcessor* getOwnerProcessor() const noexcept { return ownerProcessor; }

private:
    VXDrawAudioProcessor* ownerProcessor = nullptr;
};

class VXDrawARADocumentController : public juce::ARA::PlugIn::DocumentController
{
public:
    using DocumentController::DocumentController;

    void bindProcessor (VXDrawAudioProcessor* processor,
                        juce::ARA::PlugIn::AudioSource* source,
                        const juce::String& clipName);

    void didUpdateAudioSourceContent (ARA::PlugIn::AudioSource* audioSource,
                                      ARA::ContentTimeRange const* range,
                                      bool notifyListeners) override;

protected:
    bool doRestoreObjectsFromStream (ARA::PlugIn::InputStream& input,
                                     const ARA::PlugIn::RestoreObjectsFilter* filter) noexcept override;

private:
    void extractAndPushAudio (ARA::PlugIn::AudioSource* audioSource,
                              VXDrawAudioProcessor* processor,
                              const juce::String& clipName);

    VXDrawAudioProcessor* boundProcessor = nullptr;
    ARA::PlugIn::AudioSource* activeSource = nullptr;
    juce::String activeClipName;
};
#endif