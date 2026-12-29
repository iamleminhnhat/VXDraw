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

void VXDrawARADocumentController::didAddAudioSourceToDocument (juce::ARAAudioSource* audioSource)
{
    juce::ARADocumentControllerSpecialisation::didAddAudioSourceToDocument (audioSource);

    activeSource = audioSource;
    if (activeSource != nullptr)
    {
        const auto* docExt = activeSource->getDocumentController();
        juce::ignoreUnused (docExt);

        const juce::String name = activeSource->getName().isNotEmpty()
                                    ? activeSource->getName()
                                    : juce::String ("ARA Track Audio");

        if (boundProcessor != nullptr)
            extractAndPushAudio (activeSource, boundProcessor, name);
    }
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

    // Giới hạn độ dài đọc an toàn (tối đa 10 phút) để tránh treo UI/RAM khi host cấp clip lớn
    const int64_t maxSamples = static_cast<int64_t> (sampleRate * 600.0);
    const int numToRead = static_cast<int> (std::min<int64_t> (sampleCount, maxSamples));

    juce::ARAHostAudioReader reader (audioSource);
    juce::AudioBuffer<float> readBuffer (std::max (2, numChannels), numToRead);
    readBuffer.clear();

    // Tùy phiên bản JUCE ARA wrapper, đối chiếu chữ ký readAudioSamples trong juce_ARAHosting.h
    // nếu CI báo lỗi overload.
    std::vector<float*> channelPtrs (static_cast<size_t> (numChannels), nullptr);
    for (int ch = 0; ch < numChannels; ++ch)
        channelPtrs[static_cast<size_t> (ch)] = readBuffer.getWritePointer (ch);

    const bool ok = reader.readAudioSamples (0, numToRead,
                                             numChannels, channelPtrs.data(),
                                             0, numToRead);
    if (! ok)
        return;

    const float* left  = readBuffer.getReadPointer (0);
    const float* right = (numChannels > 1) ? readBuffer.getReadPointer (1) : left;

    processor->pushAraAudioBuffer (left, right, numToRead, sampleRate, clipName);
}

const ARA::ARAFactory* JUCE_CALLTYPE createARAFactory()
{
    return juce::ARADocumentControllerSpecialisation::createARAFactory<VXDrawARADocumentController>();
}
#endif