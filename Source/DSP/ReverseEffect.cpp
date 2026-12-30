#include "ReverseEffect.h"
#include <algorithm>
#include <cmath>

void ReverseEffect::prepare (double sampleRate)
{
    sr = sampleRate > 0.0 ? sampleRate : 44100.0;
    // Giữ buffer đủ dài (4 giây) để swell vocal không bị cụt
    size = std::max (1024, static_cast<int> (sr * 4.0));
    bufL.assign (static_cast<size_t> (size), 0.0f);
    bufR.assign (static_cast<size_t> (size), 0.0f);

    writePos = 0;
    captureAnchorPos = 0;
    readOffset = 0.0;
    swellLenSamples = sr * 0.75;
    swellProgress = 0.0;
    prevOutL = 0.0f;
    prevOutR = 0.0f;
    wasActive = false;
}

void ReverseEffect::setParameters (int divIdx, double lengthV, double fadePct,
                                   double pitchSt, double levelDb, bool isBypassed) noexcept
{
    divIndex   = std::clamp (divIdx, 0, 4);
    lengthVal  = static_cast<float> (lengthV);
    fade       = std::clamp (static_cast<float> (fadePct) * 0.01f, 0.02f, 0.50f);
    pitchSemis = std::clamp (static_cast<float> (pitchSt), -12.0f, 12.0f);
    levelGain  = std::pow (10.0f, std::clamp (static_cast<float> (levelDb), -24.0f, 12.0f) / 20.0f);
    bypassed   = isBypassed;
}

void ReverseEffect::pushSample (float left, float right)
{
    if (bufL.empty()) return;
    bufL[static_cast<size_t> (writePos)] = std::isfinite (left)  ? left  : 0.0f;
    bufR[static_cast<size_t> (writePos)] = std::isfinite (right) ? right : 0.0f;
    writePos = (writePos + 1) % size;
}

float ReverseEffect::sampleHermite (const std::vector<float>& buf, double wrappedPos) const noexcept
{
    const int n = static_cast<int> (buf.size());
    if (n <= 0) return 0.0f;

    double pos = std::fmod (wrappedPos, static_cast<double> (n));
    if (pos < 0.0) pos += static_cast<double> (n);

    const int i1 = static_cast<int> (pos) % n;
    const float frac = static_cast<float> (pos - static_cast<double> (i1));

    const int i0 = (i1 - 1 + n) % n;
    const int i2 = (i1 + 1) % n;
    const int i3 = (i1 + 2) % n;

    const float xm1 = buf[static_cast<size_t> (i0)];
    const float x0  = buf[static_cast<size_t> (i1)];
    const float x1  = buf[static_cast<size_t> (i2)];
    const float x2  = buf[static_cast<size_t> (i3)];

    const float c0 = x0;
    const float c1 = 0.5f * (x1 - xm1);
    const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
    const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);

    return ((c3 * frac + c2) * frac + c1) * frac + c0;
}

double ReverseEffect::computeSwellLengthSamples() const noexcept
{
    // Quy đổi divIndex / lengthVal sang độ dài swell (giây) cho cảm giác dâng vào chữ
    double seconds = 0.75;
    switch (divIndex)
    {
        case 0:  seconds = 1.50; break; // 1/4 dài hơn
        case 1:  seconds = 0.90; break; // 1/8
        case 2:  seconds = 0.55; break; // 1/16
        case 3:  seconds = 0.32; break; // 1/32
        case 4:
        default:
            // BUILD: cho phép lengthVal điều khiển độ dài swell linh hoạt
            seconds = std::clamp (0.25 + static_cast<double> (lengthVal) * 0.22, 0.20, 2.50);
            break;
    }

    const int maxLen = std::max (512, size - static_cast<int> (sr * 0.15));
    return std::clamp (seconds * sr, 512.0, static_cast<double> (maxLen));
}

void ReverseEffect::processSample (float& left, float& right, bool active)
{
    if (! active || bypassed || bufL.empty())
    {
        // Release ngắn để tránh click khi rời region
        if (wasActive)
        {
            left  = prevOutL * 0.85f;
            right = prevOutR * 0.85f;
            prevOutL = left;
            prevOutR = right;
            if (std::abs (prevOutL) < 1e-5f && std::abs (prevOutR) < 1e-5f)
                wasActive = false;
        }
        return;
    }

    const double targetLen = computeSwellLengthSamples();
    if (! wasActive)
    {
        // Neo tại mẫu vừa ghi gần nhất để đọc ngược phần vocal đã có trong buffer
        captureAnchorPos = (writePos - 1 + size) % size;
        readOffset = 0.0;
        swellLenSamples = targetLen;
        swellProgress = 0.0;
        wasActive = true;
    }

    const double pitchRatio = std::pow (2.0, static_cast<double> (pitchSemis) / 12.0);
    const double readPos = static_cast<double> (captureAnchorPos) - readOffset;

    const float rawL = sampleHermite (bufL, readPos);
    const float rawR = sampleHermite (bufR, readPos);

    // 1. Swell tăng dần (0 -> 1) để hút vào từ/âm tiết tiếp theo
    const double p = std::clamp (swellProgress, 0.0, 1.0);
    const float swellCurve = static_cast<float> (std::pow (p, 1.65));

    // 2. Fade-in siêu mượt ở đầu swell & release nhẹ ở cuối để không giật
    const double edgeSpan = std::clamp (static_cast<double> (fade) * 0.35, 0.02, 0.20);
    float edgeEnv = 1.0f;
    if (p < edgeSpan)
        edgeEnv = 0.5f - 0.5f * static_cast<float> (std::cos (3.14159265 * (p / edgeSpan)));
    else if (p > 1.0 - 0.04)
        edgeEnv = static_cast<float> ((1.0 - p) / 0.04);

    // 3. Khử dc/click nhẹ bằng one-pole smoothing khi đổi pitch lớn
    const float wetL = rawL * swellCurve * edgeEnv * levelGain;
    const float wetR = rawR * swellCurve * edgeEnv * levelGain;

    prevOutL = 0.85f * wetL + 0.15f * prevOutL;
    prevOutR = 0.85f * wetR + 0.15f * prevOutR;

    left  = std::clamp (prevOutL, -2.0f, 2.0f);
    right = std::clamp (prevOutR, -2.0f, 2.0f);

    // Tiến độ swell & con trỏ đọc ngược
    readOffset += pitchRatio;
    swellProgress += 1.0 / std::max (1.0, swellLenSamples);

    // Khi chạm đỉnh swell, làm mới anchor để có thể nối tiếp nếu region kéo dài
    if (swellProgress >= 1.0 || readOffset >= static_cast<double> (size) - sr * 0.05)
    {
        captureAnchorPos = (writePos - 1 + size) % size;
        readOffset = 0.0;
        swellLenSamples = targetLen;
        swellProgress = 0.0;
    }
}