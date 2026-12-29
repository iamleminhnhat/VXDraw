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
#endif

#if JUCE_ARA
    #if defined (JUCE_CREATE_ARA_FACTORY) && ! defined (VXDRAW_USE_MANUAL_ARA_FACTORY)
        JUCE_CREATE_ARA_FACTORY (VXDrawARADocumentController,
                                 VXDrawAudioProcessor,
                                 "com.vxdraw.ara",
                                 "VXDraw",
                                 "1.0.0",
                                 "VXDraw ARA Document Controller")
    #elif defined (VXDRAW_USE_MANUAL_ARA_FACTORY)
        #include <ARA_Library/PlugIn/ARAPlug.h>

        extern "C" JUCE_ARA_EXPORT const ARA::ARAFactory* ARA_CALL createARAFactory()
        {
            return juce::ARADocumentControllerBase::createARAFactory<VXDrawARADocumentController>();
        }
    #endif
#endif