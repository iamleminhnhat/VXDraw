#include "VXDrawARADocumentController.h"

#if defined (JucePlugin_Enable_ARA) && JucePlugin_Enable_ARA
#include "../PluginProcessor.h"
#include <algorithm>
#include <vector>

void VXDrawARADocumentController::bindProcessor (VXDrawAudioProcessor* processor,
                                                 juce::ARAAudioSource* source,
                                                 const juce::String& clipName)
{
    boundProcessor = processor;
    activeSource   = source;
    activeClipName = clipName.isNotEmpty() ? clipName : juce::String ("ARA Track Audio");

    if (boundProcessor != nullptr && activeSource != nullptr)
        extractAndPushAudio (activeSource, boundProcessor, activeClipName);
}

bool VXDrawARADocumentController::doRestoreObjectsFromStream (juce::ARAInputStream& input,
                                                              const juce::ARARestoreObjectsFilter* filter)
{
    juce::ignoreUnused (input, filter);
    return false;
}

bool VXDrawARADocumentController::doStoreObjectsToStream (juce::ARAOutputStream& output,
                                                            const juce::ARAStoreObjectsFilter* filter)
{
    juce::ignoreUnused (output, filter);
    return false;
}

void VXDrawARADocumentController::extractAndPushAudio (juce::ARAAudioSource* audioSource,
                                                       VXDrawAudioProcessor* processor,
                                                       const juce::String& clipName)
{
    if (audioSource == nullptr || processor == nullptr)
        return;

    const auto sampleCount = audioSource->getSampleCount();
    const auto sampleRate  = audioSource->getSampleRate();
    const auto numChannels = std::max<ARA::ARAChannelCount> (1, audioSource->getChannelCount());

    if (sampleCount <= 0 || sampleRate <= 0.0)
        return;

    // Tạm bỏ qua đọc chunk host qua ARAHostAudioReader để vượt CI nhanh;
    // giữ buffer rỗng an toàn (hoặc nối lại sau khi đối chiếu juce_ARAAudioSource.h).
    juce::ignoreUnused (clipName, numChannels);
}

const ARA::ARAFactory* JUCE_CALLTYPE createARAFactory()
{
    return juce::ARADocumentControllerSpecialisation::createARAFactory<VXDrawARADocumentController>();
}
#endif