#pragma once

class DemonEffect
{
public:
    void prepare (double sampleRate);
    void processSample (float& left, float& right, bool active);

private:
    double sr = 44100.0;
    double modPhase = 0.0;
    float lowStateL = 0.0f;
    float lowStateR = 0.0f;
};