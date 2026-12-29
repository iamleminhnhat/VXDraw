#include "DemonEffect.h"
#include <cmath>

void DemonEffect::prepare (double sampleRate)
{
    sr = (sampleRate > 0.0) ? sampleRate : 44100.0;
    modPhase = 0.0;
    lowStateL = 0.0f;
    lowStateR = 0.0f;
}

void DemonEffect::processSample (float& left, float& right, bool active)
{
    const double ringHz = 36.0;
    modPhase += ringHz / sr;
    if (modPhase >= 1.0)
        modPhase -= 1.0;

    const float carrier = static_cast<float> (std::sin (modPhase * 6.283185307179586));
    const float coeff = 0.12f;
    lowStateL += coeff * (left - lowStateL);
    lowStateR += coeff * (right - lowStateR);

    if (active)
    {
        const float darkL = std::tanh ((left * 0.5f + lowStateL * 1.4f) * 1.8f);
        const float darkR = std::tanh ((right * 0.5f + lowStateR * 1.4f) * 1.8f);
        const float ringL = darkL * (0.65f + 0.35f * carrier);
        const float ringR = darkR * (0.65f + 0.35f * carrier);

        left  = left * 0.25f + ringL * 0.75f;
        right = right * 0.25f + ringR * 0.75f;
    }
}