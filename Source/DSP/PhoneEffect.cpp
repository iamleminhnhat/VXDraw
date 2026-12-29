// PhoneEffect.cpp
#include "PhoneEffect.h"
#include <algorithm>
#include <cmath>

void PhoneEffect::prepare (double sampleRate, int samplesPerBlock)
{
    juce::dsp::ProcessSpec spec { sampleRate, static_cast<juce::uint32> (samplesPerBlock), 2 };
    hpf.prepare (spec); hpf.setType (juce::dsp::StateVariableTPTFilterType::highpass); hpf.setCutoffFrequency (300.0f);
    lpf.prepare (spec); lpf.setType (juce::dsp::StateVariableTPTFilterType::lowpass);  lpf.setCutoffFrequency (3000.0f);
}

void PhoneEffect::setParameters (double bandN, double drivePct, double noisePct,
                                 double levelDb, bool isBypassed) noexcept
{
    bandNorm  = std::clamp (static_cast<float> (bandN), 0.0f, 1.0f);
    drive     = 1.0f + std::clamp (static_cast<float> (drivePct) * 0.01f, 0.0f, 1.0f) * 4.0f;
    noiseAmt  = std::clamp (static_cast<float> (noisePct) * 0.01f, 0.0f, 1.0f) * 0.02f;
    levelGain = std::pow (10.0f, std::clamp (static_cast<float> (levelDb), -24.0f, 12.0f) / 20.0f);
    bypassed  = isBypassed;

    const float hpHz = 220.0f + bandNorm * 650.0f;
    const float lpHz = 2200.0f + bandNorm * 2400.0f;
    hpf.setCutoffFrequency (hpHz);
    lpf.setCutoffFrequency (lpHz);
}

void PhoneEffect::processSample (float& left, float& right, bool active)
{
    if (! active || bypassed)
        return;

    rng = rng * 1664525u + 1013904223u;
    const float hiss = ((static_cast<float> (rng & 0xffffu) / 32768.0f) - 1.0f) * noiseAmt;

    float l = lpf.processSample (0, hpf.processSample (0, left)) + hiss;
    float r = lpf.processSample (1, hpf.processSample (1, right)) - hiss * 0.7f;

    l = std::tanh (l * drive) / std::tanh (drive);
    r = std::tanh (r * drive) / std::tanh (drive);

    left  = l * 1.4f * levelGain;
    right = r * 1.4f * levelGain;
}