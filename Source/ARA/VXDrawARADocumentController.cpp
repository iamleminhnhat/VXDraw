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

void VXDrawARADocumentController::didUpdateAudioSourceContent (ARA::PlugIn::AudioSource* audioSource,
                                                              ARA::ContentTimeRange const* range,
                                                              bool notifyListeners)
{
    auto* juceSource = dynamic_cast<juce::ARAAudioSource*> (audioSource);

    if (juceSource != nullptr && boundProcessor != nullptr)
        extractAndPushAudio (juceSource, boundProcessor, activeClipName);

    juce::ARADocumentControllerSpecialisation::didUpdateAudioSourceContent (audioSource, range, notifyListeners);
}

bool VXDrawARADocumentController::doRestoreObjectsFromStream (ARA::PlugIn::InputStream& /*input*/,
                                                              const ARA::PlugIn::RestoreObjectsFilter* /*filter*/) noexcept
{
    return true;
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

    // Đọc theo chunk để không đội RAM với file vocal dài
    constexpr ARA::ARASampleCount kChunk = 65536;

    std::vector<float> outL;
    std::vector<float> outR;
    const size_t reserveHint = static_cast<size_t> (
        std::min<ARA::ARASampleCount> (sampleCount, static_cast<ARA::ARASampleCount> (sampleRate * 120.0)));
    outL.reserve (reserveHint);
    outR.reserve (reserveHint);

    juce::ARAHostAudioReader reader (audioSource);
    juce::AudioBuffer<float> chunkBuffer (static_cast<int> (numChannels), static_cast<int> (kChunk));

    for (ARA::ARASampleCount pos = 0; pos < sampleCount; pos += kChunk)
    {
        const auto toRead = std::min (kChunk, sampleCount - pos);
        chunkBuffer.clear();

        if (! reader.readAudioSamples (pos, toRead, chunkBuffer.getArrayOfWritePointers()))
            return;

        const float* srcL = chunkBuffer.getReadPointer (0);
        const float* srcR = numChannels > 1 ? chunkBuffer.getReadPointer (1) : srcL;

        outL.insert (outL.end(), srcL, srcL + static_cast<size_t> (toRead));
        outR.insert (outR.end(), srcR, srcR + static_cast<size_t> (toRead));
    }

    if (outL.empty())
        return;

    processor->pushAraAudioBuffer (outL.data(),
                                   outR.data(),
                                   static_cast<int64_t> (outL.size()),
                                   sampleRate,
                                   clipName);
}
#endif