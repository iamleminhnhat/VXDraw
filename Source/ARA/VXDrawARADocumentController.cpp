// VXDrawARADocumentController.cpp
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
#include <limits>
#include <vector>

namespace
{
juce::String extractAudioSourceName (juce::ARAAudioSource* audioSource)
{
    if (audioSource == nullptr)
        return juce::String ("ARA Track Audio");

    if (const auto* name = audioSource->getName())
        if (name[0] != '\0')
            return juce::String::fromUTF8 (name);

    return juce::String ("ARA Track Audio");
}
} // namespace

void VXDrawARADocumentController::bindProcessor (VXDrawAudioProcessor* processor,
                                                 juce::ARAAudioSource* source,
                                                 const juce::String& clipName)
{
    boundProcessor.store (processor, std::memory_order_release);
    activeSource.store (source, std::memory_order_release);
    activeClipName = clipName.isNotEmpty() ? clipName : juce::String ("ARA Track Audio");

    auto* proc = boundProcessor.load (std::memory_order_acquire);
    auto* src  = activeSource.load (std::memory_order_acquire);

    if (proc != nullptr && src != nullptr)
        extractAndPushAudio (src, proc, activeClipName);
}

void VXDrawARADocumentController::notifyAudioSourceAdded (juce::ARAAudioSource* audioSource)
{
    activeSource.store (audioSource, std::memory_order_release);
    if (audioSource == nullptr)
        return;

    activeClipName = extractAudioSourceName (audioSource);

    if (auto* proc = boundProcessor.load (std::memory_order_acquire))
        extractAndPushAudio (audioSource, proc, activeClipName);
}

void VXDrawARADocumentController::clearBoundSource (const juce::ARAAudioSource* sourceToClear)
{
    auto* current = activeSource.load (std::memory_order_acquire);
    if (sourceToClear == nullptr || current == sourceToClear)
        activeSource.store (nullptr, std::memory_order_release);
}

void VXDrawARADocumentController::didAddAudioSourceToDocument (juce::ARAAudioSource* audioSource)
{
    juce::ARADocumentControllerSpecialisation::didAddAudioSourceToDocument (audioSource);
    notifyAudioSourceAdded (audioSource);
}

void VXDrawARADocumentController::didAddPlaybackRegionToAudioModification (juce::ARAPlaybackRegion* playbackRegion)
{
    juce::ARADocumentControllerSpecialisation::didAddPlaybackRegionToAudioModification (playbackRegion);

    if (playbackRegion == nullptr)
        return;

    if (auto* mod = playbackRegion->getAudioModification())
        if (auto* src = mod->getAudioSource())
            notifyAudioSourceAdded (src);
}

juce::ARAPlaybackRenderer* VXDrawARADocumentController::doCreatePlaybackRenderer() noexcept
{
    auto* proc = boundProcessor.load (std::memory_order_acquire);
    if (proc == nullptr)
        return nullptr;

    return new VXDrawARAPlaybackRenderer (getPlaybackRendererHostProxy(), *proc);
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
    const int numChannels  = std::clamp (static_cast<int> (audioSource->getChannelCount()), 1, 8);

    if (sampleCount <= 0 || sampleRate <= 0.0)
        return;

#if VXDRAW_HAS_ARA_AUDIO_READER
    auto* hostAudioSource = audioSource->getAudioSource();
    if (hostAudioSource == nullptr)
        return;

    const int64_t maxSamples = static_cast<int64_t> (sampleRate * 600.0);
    const int64_t clampedCount = std::min<int64_t> (
        { sampleCount, maxSamples, static_cast<int64_t> (std::numeric_limits<int>::max()) });

    if (clampedCount <= 0)
        return;

    const int numToRead = static_cast<int> (clampedCount);
    const int bufferChannels = std::max (2, numChannels);

    ARA::PlugIn::HostAudioReader reader (hostAudioSource);
    juce::AudioBuffer<float> readBuffer (bufferChannels, numToRead);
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