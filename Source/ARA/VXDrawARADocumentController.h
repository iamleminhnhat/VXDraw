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

    void didAddAudioModificationToDocument (juce::ARAAudioModification* audioModification,
                                           ARA::PlugIn::Modification性的State /*ignored*/) {}

    void didAddAudioSourceToDocument (juce::ARAAudioSource* audioSource) override;

    bool doRestoreObjectsFromStream (juce::ARAInputStream& input,
                                     const juce::ARARestoreObjectsFilter* filter) override;
    bool doStoreObjectsToStream (juce::ARAOutputStream& output,
                                   const juce::ARAStoreObjectsFilter* filter) override;

private:
    void extractAndPushAudio (juce::ARAAudioSource* audioSource,
                              VXDrawAudioProcessor* processor,
                              const juce::String& clipName);

    VXDrawAudioProcessor* boundProcessor = nullptr;
    juce::ARAAudioSource* activeSource = nullptr;
    juce::String activeClipName;
};
#endif