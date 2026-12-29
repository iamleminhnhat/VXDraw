#include "VXDrawARADocumentController.h"

#if defined (JucePlugin_Enable_ARA) && JucePlugin_Enable_ARA
#include "../PluginProcessor.h"

#if __has_include (<ARA_Library/Utilities/ARAAudioReader.h>)
    #include <ARA_Library/Utilities/ARAAudioReader.h>
    #define VXDRAW_HAS_ARA_AUDIO_READER 1
#elif __has_include ("ARA_Library/Utilities/ARAAudioReader.h")
    #include "ARA_Library/Utilities/ARAAudioReader.h"
    #define VXDRAW_HAS_ARA_AUDIO_READER 1
#else
    #define VXDRAW_HAS_ARA_AUDIO_READER 0
#endif

#include <algorithm>
#include <vector>

namespace
{
juce::String extractAudioSourceName (juce::ARAAudioSource* audioSource)
{
    if (audioSource == nullptr)
        return juce::String ("ARA Track Audio");

    const auto& nameProp = audioSource->getName();
    if (nameProp.ivisValid() || (nameProp.get() != nullptr && nameProp.get()[0] != '\0'))
        return juce::String::fromUTF8 (nameProp.get());

    return juce::String ("ARA Track Audio");
}
} // namespace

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

void VXDrawARADocumentController::notifyAudioSourceAdded (juce::ARAAudioSource* audioSource)
{
    activeSource = audioSource;
    if (activeSource == nullptr)
        return;

    activeClipName = extractAudioSourceName (activeSource);

    if (boundProcessor != nullptr)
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
    const int numChannels  = std::max (1, static_cast<int> (audioSource->getChannelCount()));

    if (sampleCount <= 0 || sampleRate <= 0.0)
        return;

#if VXDRAW_HAS_ARA_AUDIO_READER
    const int64_t maxSamples = static_cast<int64_t> (sampleRate * 600.0);
    const int numToRead = static_cast<int> (std::min<int64_t> (sampleCount, maxSamples));

    ARA::PlugIn::HostAudioReader reader (audioSource->getAudioSource());
    juce::AudioBuffer<float> readBuffer (std::max (2, numChannels), numToRead);
    readBuffer.clear();

    std::vector<float*> channelPtrs (static_cast<size_t> (numChannels), nullptr);
    for (int ch = 0; ch < numChannels; ++ch)
        channelPtrs[static_cast<size_t> (ch)] = readBuffer.getWritePointer (ch);

    reader.readAudioSamples (0, static_cast<ARA::ARASampleCount> (numToRead), channelPtrs.data());

    const float* left  = readBuffer.getReadPointer (0);
    const float* right = (numChannels > 1) ? readBuffer.getReadPointer (1) : left;

    processor->pushAraAudioBuffer (left, right, numToRead, sampleRate, clipName);
#else
    juce::ignoreUnused (clipName, numChannels);
#endif
}

const ARA::ARAFactory* JUCE_CALLTYPE createARAFactory()
{
    return juce::ARADocumentControllerSpecialisation::createARAFactory<VXDrawARADocumentController>();
}
#endif