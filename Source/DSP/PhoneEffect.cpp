#include "PhoneEffect.h"
#include <algorithm>
#include <cmath>

void PhoneEffect::prepare (double sampleRate, int samplesPerBlock)
{
    const double sr = sampleRate > 0.0 ? sampleRate : 44100.0;
    const juce::uint32 block = static_cast<juce::uint32> (std::max (1, samplesPerBlock));
    juce::dsp::ProcessSpec spec { sr, block, 2 };
    hpf.prepare (spec);
    hpf.setType (juce::dsp::StateVariableTPTFilterType::highpass);
    hpf.setCutoffFrequency (300.0f);
    hpf.setResonance (0.75f);

    lpf.prepare (spec);
    lpf.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    lpf.setCutoffFrequency (3000.0f);
    lpf.setResonance (0.85f);
}

void PhoneEffect::reset() noexcept
{
    hpf.reset();
    lpf.reset();
}

void PhoneEffect::setParameters (double bandN, double drivePct, double noisePct,
                                 double levelDb, bool isBypassed) noexcept
{
    bandNorm = std::clamp (static_cast<float> (bandN), 0.0f, 1.0f);
    const float d01 = std::clamp (static_cast<float> (drivePct) * 0.01f, 0.0f, 1.0f);
    const int mode = std::clamp (modeIndex, 0, 2);

    const float modeDriveMult = (mode == 2) ? 1.45f : (mode == 1 ? 1.15f : 1.0f);
    drive     = (1.0f + std::pow (d01, 0.75f) * 11.0f) * modeDriveMult;

    const float modeNoiseMult = (mode == 1) ? 1.8f : (mode == 2 ? 0.5f : 1.0f);
    noiseAmt  = std::clamp (static_cast<float> (noisePct) * 0.01f, 0.0f, 1.0f) * 0.03f * modeNoiseMult;
    levelGain = std::pow (10.0f, std::clamp (static_cast<float> (levelDb), -24.0f, 12.0f) / 20.0f);
    bypassed  = isBypassed;

    float hpHz = 240.0f + bandNorm * 780.0f;
    float lpHz = 1850.0f + bandNorm * 2650.0f;
    float hpQ  = 0.75f;
    float lpQ  = 0.85f;

    if (mode == 1) // RADIO: hẹp dải hơn, có độ cộng hưởng nhẹ
    {
        hpHz = std::max (380.0f, hpHz * 1.15f);
        lpHz = std::min (3200.0f, lpHz * 0.82f);
        hpQ  = 1.05f;
        lpQ  = 1.25f;
    }
    else if (mode == 2) // MEGA: đẩy mid-high dồn lực
    {
        hpHz = std::max (450.0f, hpHz * 1.25f);
        lpHz = std::min (3900.0f, lpHz * 0.95f);
        hpQ  = 1.20f;
        lpQ  = 1.10f;
    }

    hpf.setCutoffFrequency (hpHz);
    hpf.setResonance (hpQ);
    lpf.setCutoffFrequency (lpHz);
    lpf.setResonance (lpQ);
}

void PhoneEffect::processSample (float& left, float& right, bool active)
{
    if (! active || bypassed)
        return;

    rng = rng * 1664525u + 1013904223u;
    const float hiss = ((static_cast<float> (rng & 0xffffu) / 32768.0f) - 1.0f) * noiseAmt;

    const float inL = std::isfinite (left)  ? left  : 0.0f;
    const float inR = std::isfinite (right) ? right : 0.0f;

    float l = lpf.processSample (0, hpf.processSample (0, inL)) + hiss;
    float r = lpf.processSample (1, hpf.processSample (1, inR)) - hiss * 0.7f;

    const float satL = std::tanh (l * drive);
    const float satR = std::tanh (r * drive);
    const float norm = std::max (0.25f, std::tanh (drive));
    const float comp = 1.0f / std::sqrt (std::max (1.0f, drive * 0.45f));

    left  = std::clamp ((satL / norm) * 1.35f * comp * levelGain, -2.0f, 2.0f);
    right = std::clamp ((satR / norm) * 1.35f * comp * levelGain, -2.0f, 2.0f);
}