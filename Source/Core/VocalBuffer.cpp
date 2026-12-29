#include "VocalBuffer.h"
#include <algorithm>
#include <cmath>
#include <memory>

VocalBuffer::VocalBuffer()
{
    formatManager.registerBasicFormats();
    peaks.fill (0.0f);
}

void VocalBuffer::prepare (double sampleRate)
{
    hostSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
}

bool VocalBuffer::loadFromFile (const juce::File& file, double targetBpm)
{
    if (! file.existsAsFile())
        return false;

    std::unique_ptr<juce::AudioFormatReader> reader (formatManager.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples <= 0)
        return false;

    const int numSamples = static_cast<int> (reader->lengthInSamples);
    const int numChannels = static_cast<int> (std::max<unsigned int> (1, reader->numChannels));

    juce::AudioBuffer<float> tempBuffer (numChannels, numSamples);
    if (! reader->read (&tempBuffer, 0, numSamples, 0, true, numChannels > 1))
        return false;

    samplesL.resize (static_cast<size_t> (numSamples));
    samplesR.resize (static_cast<size_t> (numSamples));

    const float* srcL = tempBuffer.getReadPointer (0);
    const float* srcR = numChannels > 1 ? tempBuffer.getReadPointer (1) : srcL;

    std::copy (srcL, srcL + numSamples, samplesL.begin());
    std::copy (srcR, srcR + numSamples, samplesR.begin());

    fileSampleRate = reader->sampleRate > 0.0 ? reader->sampleRate : hostSampleRate;
    loadedFileName = file.getFileName();
    totalSamples.store (numSamples, std::memory_order_release);

    const double safeBpm = targetBpm > 1.0 ? targetBpm : 120.0;
    const double seconds = static_cast<double> (numSamples) / fileSampleRate;
    durationBeats.store (std::max (1.0f, static_cast<float> (seconds * (safeBpm / 60.0))),
                         std::memory_order_release);

    computePeaks();
    loaded.store (true, std::memory_order_release);
    return true;
}

void VocalBuffer::clear()
{
    loaded.store (false, std::memory_order_release);
    totalSamples.store (0, std::memory_order_release);
    durationBeats.store (16.0f, std::memory_order_release);
    loadedFileName.clear();
    samplesL.clear();
    samplesR.clear();
    peaks.fill (0.0f);
}

double VocalBuffer::getDurationSeconds() const
{
    const int count = totalSamples.load (std::memory_order_acquire);
    if (count <= 0 || fileSampleRate <= 0.0)
        return 0.0;
    return static_cast<double> (count) / fileSampleRate;
}

void VocalBuffer::computePeaks()
{
    peaks.fill (0.0f);
    const int count = static_cast<int> (samplesL.size());
    if (count <= 0)
        return;

    for (int i = 0; i < count; ++i)
    {
        const int bucket = std::clamp ((i * kPeakPoints) / count, 0, kPeakPoints - 1);
        const float mag = std::max (std::abs (samplesL[static_cast<size_t> (i)]),
                                    std::abs (samplesR[static_cast<size_t> (i)]));
        peaks[static_cast<size_t> (bucket)] = std::max (peaks[static_cast<size_t> (bucket)], mag);
    }
}

void VocalBuffer::copyPeaksTo (std::array<float, kPeakPoints>& dest) const
{
    dest = peaks;
}