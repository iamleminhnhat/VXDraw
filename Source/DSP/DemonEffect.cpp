#pragma once

class DemonEffect
{
public:
    void prepare (double sampleRate);
    void processSample (float& left, float& right, bool active);

private:
    double sr = 44100.0;
    double subPhase = 0.0;
    double ringPhase = 0.0;
    float prevL = 0.0f;
    float prevR = 0.0f;
    float lpL = 0.0f;
    float lpR = 0.0f;
    int flipL = 1;
    int flipR = 1;
};