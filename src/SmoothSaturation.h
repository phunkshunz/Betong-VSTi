#pragma once
#include <array>
#include <algorithm>
#include <cmath>

namespace betong
{
// First-order antiderivative antialiasing (ADAA) on the nonlinear branch.
// A small static differentiable table of log(cosh(x)) avoids log/exp per sample
// on older CPUs. Linear/pass-through paths still have no added delay.
struct LogCoshTable
{
    static constexpr int bins = 1024;
    static constexpr double extent = 12.0, spacing = extent / bins;
    std::array<double, bins + 1> integral {}, derivative {};
    LogCoshTable() noexcept
    {
        constexpr double ln2 = 0.6931471805599453094;
        for (int i = 0; i <= bins; ++i)
        {
            const double x = i * spacing;
            integral[(size_t)i] = x + std::log1p (std::exp (-2.0 * x)) - ln2;
            derivative[(size_t)i] = std::tanh(x);
        }
    }
    double at (double x) const noexcept
    {
        x = std::abs (x);
        if (x >= extent) return x - 0.6931471805599453094;
        const double bin = x / spacing;
        const auto i = (size_t)bin;
        const double t = bin - i, t2 = t*t, t3 = t2*t;
        // Cubic Hermite: exact derivative at both ends, unlike linear interpolation.
        return (2*t3-3*t2+1)*integral[i] + (t3-2*t2+t)*spacing*derivative[i]
             + (-2*t3+3*t2)*integral[i+1] + (t3-t2)*spacing*derivative[i+1];
    }
};
inline const LogCoshTable logCoshTable;

struct SmoothSaturation
{
    float previous = 0.0f;
    bool ready = false;
    void reset() noexcept { ready = false; previous = 0.0f; }
    void track (float x) noexcept { previous = x; ready = true; }

    float tanhShape (float x, float drive, float bias = 0.0f) noexcept
    {
        if (! ready) track(x);
        const double a = (double)previous * drive + bias;
        const double b = (double)x * drive + bias;
        const double delta = b-a;
        track(x);
        // Use the current drive/bias for both endpoints. No stale integrals
        // when a control changes; the equal/nearby limit is analytic.
        const double y = std::abs(delta) < 0.002 ? std::tanh (0.5*(a+b))
                       : (logCoshTable.at(b) - logCoshTable.at(a)) / delta;
        return (float)(y-(bias == 0.0f ? 0.0 : std::tanh((double)bias)));
    }

    // Soft knee with a unity dry path below the knee. ADAA smooths only the
    // nonlinear region; lookahead is not required. Final bounded safety is
    // provided when a residual would otherwise cross the ceiling.
    float softKnee (float x, float knee, float headroom) noexcept
    {
        if (! ready) track(x);
        const double a = previous, b = x, delta = b - a;
        track(x);
        if (std::max(std::abs(a), std::abs(b)) <= knee) return x;
        const auto primitive = [=] (double v)
        {
            const double av = std::abs(v);
            if (av <= knee) return 0.5*av*av;
            const double t = av - knee;
            return 0.5*knee*knee + knee*t + headroom*headroom * logCoshTable.at(t/headroom);
        };
        const auto direct = [=] (double v)
        {
            const auto av = std::abs(v);
            return av <= knee ? v : std::copysign(knee + headroom*std::tanh((av-knee)/headroom), v);
        };
        const double value = std::abs(delta) < 0.0001 ? direct(0.5*(a+b)) : (primitive(b)-primitive(a))/delta;
        // The very first unclipped sample after a loud peak should remain
        // untouched instead of inheriting a full sample of compressor delay.
        const double edgeBlend = std::clamp ((std::abs(b)-knee) / (double)(headroom*0.25f), 0.0, 1.0);
        return (float)std::clamp(b + (value-b)*edgeBlend, -(double)(knee+headroom), (double)(knee+headroom));
    }
};

// Reference compensation for a shaper: compare sinusoidal RMS at the actual
// source RMS before applying the drive. This preserves perceived levels much
// better than a fixed power-of-drive attenuator, without per-voice AGC/pumping.
inline float driveCompensation (float drive, float rms, float bias = 0.0f) noexcept
{
    rms = std::clamp(rms, 0.015f, 1.2f);
    const float peak = rms * 1.41421356f;
    constexpr float points[] = { 0.38268343f, 0.70710678f, 0.92387953f, 1.0f };
    constexpr float weights[] = { 2, 2, 2, 1 };
    double shapeEnergy = 0.0;
    const double dc = std::tanh((double)bias);
    for (int i = 0; i < 4; ++i)
    {
        const auto x = peak * drive * points[i];
        const auto p = std::tanh((double)x+bias)-dc, n = std::tanh(-(double)x+bias)-dc;
        shapeEnergy += weights[i]*(p*p+n*n);
    }
    const float actual = (float)std::sqrt(shapeEnergy/16.0);
    return std::clamp(rms/std::max(actual, 1.0e-5f), 0.85f/std::max(1.0f,drive), 1.25f);
}

// Stereo-linked, slow (no per-hit pumping), bounded stage matching. Upward
// compensation is disabled in silence and never exceeds +2 dB. Downward
// correction can reach -6 dB for resonant/boosted stages.
struct StageMatch
{
    float pre2 = 0, post2 = 0, gain = 1, target = 1;
    float detectorCoeff = 0.0001f, gainCoeff = 0.0001f;
    int count = 0;
    void prepare(double rate) noexcept
    {
        detectorCoeff = (float)(1.0-std::exp(-1.0/(0.18*rate)));
        gainCoeff = (float)(1.0-std::exp(-1.0/(0.11*rate)));
        pre2=post2=0;gain=target=1;count=0;
    }
    float apply(float a, float b, float c, float d, bool active) noexcept
    {
        pre2 += (0.5f*(a*a+b*b)-pre2)*detectorCoeff;
        post2 += (0.5f*(c*c+d*d)-post2)*detectorCoeff;
        if (!active) { gain=target=1; return 1; }
        if ((++count & 63)==0 && pre2 > 0.00001f && post2 > 0.00001f)
        {
            target = std::clamp (std::sqrt(pre2/post2), 0.501187f, 1.258925f);
        }
        gain += (target-gain)*gainCoeff;
        return gain;
    }
};
}
