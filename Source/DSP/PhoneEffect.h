// Source/DSP/PhoneEffect.h
#pragma once
#include <juce_dsp/juce_dsp.h>

class PhoneEffect
{
public:
    void prepare (double sampleRate, int samplesPerBlock);
    void processSample (float& left, float& right, bool active);
private:
    juce::dsp::StateVariableTPTFilter<float> hpf, lpf;
};