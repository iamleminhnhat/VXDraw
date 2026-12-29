// PhoneEffect.h
#pragma once
#include <juce_dsp/juce_dsp.h>
#include <cstdint>

class PhoneEffect
{
public:
    void prepare (double sampleRate, int samplesPerBlock);
    void setParameters (double bandNorm, double drivePct, double noisePct,
                        double levelDb, bool bypassed) noexcept;
    void processSample (float& left, float& right, bool active);

private:
    juce::dsp::StateVariableTPTFilter<float> hpf, lpf;
    float bandNorm = 0.5f;
    float drive = 1.4f;
    float noiseAmt = 0.0f;
    float levelGain = 1.0f;
    bool bypassed = false;
    uint32_t rng = 0x51a7u;
};