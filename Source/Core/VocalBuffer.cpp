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
    if (reader == nullptr || reader->lengthInSamples <= 0 || reader->sampleRate <= 0.0)
        return false;

    const int64_t totalFileSamples = reader->lengthInSamples;
    const int numChannels = static_cast<int> (std::max<unsigned int> (1, reader->numChannels));

    std::vector<float> tempL;
    std::vector<float> tempR;
    const size_t reserveHint = static_cast<size_t> (
        std::min<int64_t> (totalFileSamples, static_cast<int64_t> (reader->sampleRate * 120.0)));
    tempL.reserve (reserveHint);
    tempR.reserve (reserveHint);

    constexpr int kChunk = 65536;
    juce::AudioBuffer<float> chunkBuffer (numChannels, kChunk);

    for (int64_t pos = 0; pos < totalFileSamples; pos += kChunk)
    {
        const int toRead = static_cast<int> (std::min<int64_t> (kChunk, totalFileSamples - pos));
        chunkBuffer.clear();

        if (! reader->read (&chunkBuffer, 0, toRead, pos, true, numChannels > 1))
            return false;

        const float* srcL = chunkBuffer.getReadPointer (0);
        const float* srcR = numChannels > 1 ? chunkBuffer.getReadPointer (1) : srcL;

        tempL.insert (tempL.end(), srcL, srcL + toRead);
        tempR.insert (tempR.end(), srcR, srcR + toRead);
    }

    return loadFromSamples (tempL.data(), tempR.data(),
                            static_cast<int64_t> (tempL.size()),
                            reader->sampleRate, file.getFileName(), targetBpm);
}

bool VocalBuffer::loadFromSamples (const float* left, const float* right,
                                   int64_t numSamples, double sourceSampleRate,
                                   const juce::String& sourceName, double targetBpm)
{
    if (left == nullptr || numSamples <= 0 || sourceSampleRate <= 0.0)
        return false;

    const float* srcR = (right != nullptr) ? right : left;
    const size_t n = static_cast<size_t> (numSamples);

    samplesL.assign (left, left + n);
    samplesR.assign (srcR, srcR + n);

    fileSampleRate = sourceSampleRate;
    loadedFileName = sourceName.isNotEmpty() ? sourceName : "ARA Track Audio";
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
    const int64_t count = totalSamples.load (std::memory_order_acquire);
    if (count <= 0 || fileSampleRate <= 0.0)
        return 0.0;
    return static_cast<double> (count) / fileSampleRate;
}

void VocalBuffer::computePeaks()
{
    peaks.fill (0.0f);
    const size_t count = samplesL.size();
    if (count == 0)
        return;

    for (size_t i = 0; i < count; ++i)
    {
        const int bucket = std::clamp (static_cast<int> ((i * static_cast<size_t> (kPeakPoints)) / count),
                                       0, kPeakPoints - 1);
        const float mag = std::max (std::abs (samplesL[i]), std::abs (samplesR[i]));
        peaks[static_cast<size_t> (bucket)] = std::max (peaks[static_cast<size_t> (bucket)], mag);
    }
}

void VocalBuffer::copyPeaksTo (std::array<float, kPeakPoints>& dest) const
{
    dest = peaks;
}

void VocalBuffer::copyPeaksForRange (double startBeat, double spanBeats, double totalBeats,
                                      std::array<float, kPeakPoints>& dest) const
{
    dest.fill (0.0f);

    const size_t count = samplesL.size();
    if (count == 0 || totalBeats <= 0.0001)
        return;

    const double clampedSpan = std::clamp (spanBeats, 0.05, totalBeats);
    const double clampedStart = std::clamp (startBeat, 0.0, std::max (0.0, totalBeats - clampedSpan));

    const double startNorm = clampedStart / totalBeats;
    const double endNorm   = (clampedStart + clampedSpan) / totalBeats;

    const size_t startSample = static_cast<size_t> (std::clamp (startNorm * static_cast<double> (count),
                                                                 0.0, static_cast<double> (count)));
    const size_t endSample   = static_cast<size_t> (std::clamp (endNorm * static_cast<double> (count),
                                                                 static_cast<double> (startSample),
                                                                 static_cast<double> (count)));
    const size_t rangeLen = endSample - startSample;
    if (rangeLen == 0)
        return;

    for (size_t i = startSample; i < endSample; ++i)
    {
        const size_t localIdx = i - startSample;
        const int bucket = std::clamp (
            static_cast<int> ((localIdx * static_cast<size_t> (kPeakPoints)) / rangeLen),
            0, kPeakPoints - 1);

        const float mag = std::max (std::abs (samplesL[i]), std::abs (samplesR[i]));
        dest[static_cast<size_t> (bucket)] = std::max (dest[static_cast<size_t> (bucket)], mag);
    }
}