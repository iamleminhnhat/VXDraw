#include "VocalBuffer.h"
#include <algorithm>
#include <cmath>

void VocalBuffer::prepare (double sampleRate, double maxSeconds)
{
    sampleRateHz = sampleRate > 0.0 ? sampleRate : 44100.0;
    const double safeSeconds = std::clamp (maxSeconds, 1.0, 120.0);
    capacitySamples = std::max (1, static_cast<int> (sampleRateHz * safeSeconds));

    samplesL.assign (static_cast<size_t> (capacitySamples), 0.0f);
    samplesR.assign (static_cast<size_t> (capacitySamples), 0.0f);

    recording.store (false, std::memory_order_release);
    recordedCount.store (0, std::memory_order_release);
    peaksA.fill (0.0f);
    peaksB.fill (0.0f);
    activePeakBuffer.store (0, std::memory_order_release);
    lastComputedCount = 0;
}

void VocalBuffer::startRecording()
{
    recordedCount.store (0, std::memory_order_release);
    lastComputedCount = 0;
    peaksA.fill (0.0f);
    peaksB.fill (0.0f);
    activePeakBuffer.store (0, std::memory_order_release);
    recording.store (true, std::memory_order_release);
}

void VocalBuffer::stopRecording()
{
    recording.store (false, std::memory_order_release);
    recomputePeaksLocked();
}

void VocalBuffer::clear()
{
    recording.store (false, std::memory_order_release);
    recordedCount.store (0, std::memory_order_release);
    lastComputedCount = 0;
    peaksA.fill (0.0f);
    peaksB.fill (0.0f);
    activePeakBuffer.store (0, std::memory_order_release);
}

void VocalBuffer::pushSample (float left, float right)
{
    if (! recording.load (std::memory_order_acquire))
        return;

    const int idx = recordedCount.load (std::memory_order_acquire);
    if (idx >= capacitySamples)
    {
        recording.store (false, std::memory_order_release);
        return;
    }

    samplesL[static_cast<size_t> (idx)] = left;
    samplesR[static_cast<size_t> (idx)] = right;
    const int nextCount = idx + 1;
    recordedCount.store (nextCount, std::memory_order_release);

    // Cap nhat peak snapshot moi 2048 sample de giam tai cho audio thread
    if ((nextCount % 2048) == 0 || nextCount == capacitySamples)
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
    lastComputedCount = count;
    peakVersion.fetch_add (1, std::memory_order_release);
}

void VocalBuffer::copyPeaksTo (std::array<float, kPeakPoints>& dest) const
{
    const auto& src = (activePeakBuffer.load (std::memory_order_acquire) == 0) ? peaksA : peaksB;
    dest = src;
}