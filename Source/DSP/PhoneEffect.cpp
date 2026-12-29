// Source/DSP/PhoneEffect.cpp
#include "PhoneEffect.h"

void PhoneEffect::prepare (double sampleRate, int samplesPerBlock)
{
    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, 2 };
    hpf.prepare (spec); hpf.setType (juce::dsp::StateVariableTPTFilterType::highpass); hpf.setCutoffFrequency (300.0f);
    lpf.prepare (spec); lpf.setType (juce::dsp::StateVariableTPTFilterType::lowpass);  lpf.setCutoffFrequency (3000.0f);
}

void PhoneEffect::processSample (float& left, float& right, bool active)
{
    if (! active) return;
    left  = lpf.processSample (0, hpf.processSample (0, left))  * 1.4f;
    right = lpf.processSample (1, hpf.processSample (1, right)) * 1.4f;
}