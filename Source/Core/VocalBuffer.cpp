#include "VocalBuffer.h"
#include <algorithm>
#include <cmath>

void VocalBuffer::prepare (double sampleRate, double maxSeconds)
{
    const double newRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    const double safeSeconds = std::clamp (maxSeconds, 30.0, 1800.0);
    const int newCapacity = std::max (1, static_cast<int> (newRate * safeSeconds));

    // Neu DAW goi lai prepare() cung sampleRate va da co buffer -> khong xoa vocal / khong ngat REC
    if (capacitySamples == newCapacity && ! samplesL.empty())
        return;

    sampleRateHz = newRate;
    capacitySamples = newCapacity;
    samplesL.assign (static_cast<size_t> (capacitySamples), 0.0f);
    samplesR.assign (static_cast<size_t> (capacitySamples), 0.0f);

    recording.store (false, std::memory_order_release);
    recordedCount.store (0, std::memory_order_release);
    wasPlaying = false;

    peaksA.fill (0.0f);
    peaksB.fill (0.0f);
    activePeakBuffer.store (0, std::memory_order_release);
}

void VocalBuffer::startRecording()
{
    recordedCount.store (0, std::memory_order_release);
    peaksA.fill (0.0f);
    peaksB.fill (0.0f);
    activePeakBuffer.store (0, std::memory_order_release);
    recording.store (true, std::memory_order_release);
}

void VocalBuffer::stopRecording()
{
    if (! recording.exchange (false, std::memory_order_acq_rel))
        return;

    recomputePeaksLocked();
}

void VocalBuffer::clear()
{
    recording.store (false, std::memory_order_release);
    recordedCount.store (0, std::memory_order_release);
    peaksA.fill (0.0f);
    peaksB.fill (0.0f);
    activePeakBuffer.store (0, std::memory_order_release);
}

void VocalBuffer::notifyTransportState (bool isPlaying, bool stopOnTransportStop)
{
    stopWhenTransportStops = stopOnTransportStop;

    // Chi tu dung khi da thu duoc it nhat ~0.5 giay audio de tranh dung nham luc moi bam REC
    const int minSamplesBeforeAutoStop = static_cast<int> (sampleRateHz * 0.5);
    if (stopWhenTransportStops
        && wasPlaying && ! isPlaying
        && isRecording()
        && recordedCount.load (std::memory_order_acquire) >= minSamplesBeforeAutoStop)
    {
        stopRecording();
    }

    wasPlaying = isPlaying;
}

float VocalBuffer::getFillRatio() const
{
    if (capacitySamples <= 0)
        return 0.0f;

    return static_cast<float> (recordedCount.load (std::memory_order_acquire))
         / static_cast<float> (capacitySamples);
}

void VocalBuffer::pushSample (float left, float right)
{
    if (! recording.load (std::memory_order_acquire))
        return;

    const int idx = recordedCount.load (std::memory_order_acquire);
    if (idx >= capacitySamples)
    {
        stopRecording();
        return;
    }

    samplesL[static_cast<size_t> (idx)] = left;
    samplesR[static_cast<size_t> (idx)] = right;

    const int nextCount = idx + 1;
    recordedCount.store (nextCount, std::memory_order_release);

    if ((nextCount % 4096) == 0 || nextCount == capacitySamples)
        recomputePeaksLocked();
}

void VocalBuffer::recomputePeaksLocked()
{
    const int count = std::min (recordedCount.load (std::memory_order_acquire), capacitySamples);
    auto& target = (activePeakBuffer.load (std::memory_order_acquire) == 0) ? peaksB : peaksA;
    target.fill (0.0f);

    if (count > 0)
    {
        for (int i = 0; i < count; ++i)
        {
            const int bucket = std::clamp ((i * kPeakPoints) / count, 0, kPeakPoints - 1);
            const float mag = std::max (std::abs (samplesL[static_cast<size_t> (i)]),
                                        std::abs (samplesR[static_cast<size_t> (i)]));
            target[static_cast<size_t> (bucket)] = std::max (target[static_cast<size_t> (bucket)], mag);
        }
    }

    activePeakBuffer.store ((activePeakBuffer.load (std::memory_order_acquire) == 0) ? 1 : 0,
                            std::memory_order_release);
    peakVersion.fetch_add (1, std::memory_order_release);
}

void VocalBuffer::copyPeaksTo (std::array<float, kPeakPoints>& dest) const
{
    const auto& src = (activePeakBuffer.load (std::memory_order_acquire) == 0) ? peaksA : peaksB;
    dest = src;
}