#pragma once

#if defined (JucePlugin_Enable_ARA) && JucePlugin_Enable_ARA
#include <juce_audio_processors/juce_audio_processors.h>

class VXDrawAudioProcessor;

class VXDrawAudioSourceProxy : public juce::ARAAudioSource
{
public:
    using juce::ARAAudioSource::ARAAudioSource;

    void setOwnerProcessor (VXDrawAudioProcessor* proc) noexcept { ownerProcessor = proc; }
    VXDrawAudioProcessor* getOwnerProcessor() const noexcept { return ownerProcessor; }

private:
    VXDrawAudioProcessor* ownerProcessor = nullptr;
};

class VXDrawARADocumentController : public juce::ARADocumentControllerSpecialisation
{
public:
    using juce::ARADocumentControllerSpecialisation::ARADocumentControllerSpecialisation;

    void bindProcessor (VXDrawAudioProcessor* processor,
                        juce::ARAAudioSource* source,
                        const juce::String& clipName);

    void didUpdateAudioSourceContent (ARA::PlugIn::AudioSource* audioSource,
                                      ARA::ContentTimeRange const* range,
                                      bool notifyListeners) override;

protected:
    bool doRestoreObjectsFromStream (ARA::PlugIn::InputStream& input,
                                     const ARA::PlugIn::RestoreObjectsFilter* filter) noexcept override;

private:
    void extractAndPushAudio (juce::ARAAudioSource* audioSource,
                              VXDrawAudioProcessor* processor,
                              const juce::String& clipName);

    VXDrawAudioProcessor* boundProcessor = nullptr;
    juce::ARAAudioSource* activeSource = nullptr;
    juce::String activeClipName;
};
#endif