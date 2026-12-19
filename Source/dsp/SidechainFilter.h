#pragma once

#include <cmath>
#include <array>
#include <juce_core/juce_core.h>

// Topology-preserving-transform state-variable filter (Simper/Zavalishin).
// Safe to modulate every sample, which is why it's used for all swept filters.
struct Svf
{
    float ic1 = 0.0f, ic2 = 0.0f;

    void reset() noexcept { ic1 = ic2 = 0.0f; }

    static float gFor (float hz, double fs) noexcept
    {
        const auto limited = juce::jlimit (5.0f, (float) (fs * 0.49), hz);
        return (float) std::tan (juce::MathConstants<double>::pi * limited / fs);
    }

    inline void process (float v0, float g, float k, float& lp, float& hp) noexcept
    {
        const float a1 = 1.0f / (1.0f + g * (g + k));
        const float a2 = g * a1;
        const float a3 = g * a2;
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        lp = v2;
        hp = v0 - k * v1 - v2;
    }

    inline float lowpass (float v0, float g, float k) noexcept  { float lp, hp; process (v0, g, k, lp, hp); return lp; }
    inline float highpass (float v0, float g, float k) noexcept { float lp, hp; process (v0, g, k, lp, hp); return hp; }
};

// One-pole helpers
struct OnePole
{
    float z = 0.0f;
    void reset() noexcept { z = 0.0f; }
    static float coef (float hz, double fs) noexcept { return 1.0f - (float) std::exp (-juce::MathConstants<double>::twoPi * hz / fs); }
    inline float lowpass (float x, float a) noexcept { z += a * (x - z); return z; }
};

// 12 dB/oct HPF + LPF in the detector path only. "Off" positions bypass each filter.
class SidechainFilter
{
public:
    void prepare (double sampleRate) { fs = sampleRate; reset(); }
    void reset() { for (auto& f : hp) f.reset(); for (auto& f : lp) f.reset(); }

    void setCutoffs (float hpHz, float lpHz) noexcept
    {
        hpOn = hpHz > 20.5f;
        lpOn = lpHz < 19990.0f;
        gHp = Svf::gFor (hpHz, fs);
        gLp = Svf::gFor (lpHz, fs);
    }

    inline float process (int ch, float x) noexcept
    {
        if (hpOn) x = hp[(size_t) ch].highpass (x, gHp, k);
        if (lpOn) x = lp[(size_t) ch].lowpass (x, gLp, k);
        return x;
    }

private:
    static constexpr float k = 1.41421356f; // Butterworth (Q = 0.707)
    double fs = 48000.0;
    float gHp = 0.0f, gLp = 1.0f;
    bool hpOn = false, lpOn = false;
    std::array<Svf, 2> hp, lp;
};
