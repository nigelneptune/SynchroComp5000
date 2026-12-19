#include "Saturator.h"
#include <cmath>

namespace
{
    // Antiderivative of the hard clip, for ADAA
    inline float clipF1 (float u) noexcept
    {
        const float a = std::abs (u);
        return a <= 1.0f ? 0.5f * u * u : a - 0.5f;
    }

    inline float hardClip (float u) noexcept { return juce::jlimit (-1.0f, 1.0f, u); }
}

void Saturator::prepare (double oversampledRate)
{
    fs = oversampledRate;
    lfCoef   = OnePole::coef (110.0f, fs);
    hfCoef   = OnePole::coef (17000.0f, fs);
    tapeCoef = OnePole::coef (11000.0f, fs);
    fadeLength = juce::jmax (1, (int) (0.02 * fs));
    reset();
}

void Saturator::reset()
{
    for (auto* arr : { &lfState, &hfState, &tapeState })
        for (auto& s : *arr)
            s.reset();

    adaaPrev.fill (0.0f);
    adaaPrevF.fill (0.0f);
    biteState.fill (0.0f);
    fadeLeft = 0;
    prevMode = mode;
}

void Saturator::sanitize() noexcept
{
    for (auto* arr : { &lfState, &hfState, &tapeState })
        for (auto& s : *arr)
            s.sanitize();

    for (auto* arr : { &adaaPrev, &adaaPrevF, &biteState })
        for (auto& v : *arr)
            if (! std::isfinite (v))
                v = 0.0f;
}

void Saturator::setMode (int newMode) noexcept
{
    newMode = juce::jlimit (0, 2, newMode);
    if (newMode == mode)
        return;

    prevMode = mode;
    mode = newMode;
    fadeLeft = fadeLength;
}

float Saturator::shape (int m, int ch, float u) noexcept
{
    const auto c = (size_t) ch;

    switch (m)
    {
        case 0: // Warm / Tape: soft symmetric-ish curve, slight bias for even harmonics, HF roll-off
        {
            constexpr float bias = 0.08f;
            const float y = std::tanh (u + bias) - std::tanh (bias);
            return tapeState[c].lowpass (y, tapeCoef);
        }

        case 1: // Tube / Drive: asymmetric - the negative half clips later and softer
        {
            constexpr float bias = 0.2f;
            auto f = [] (float v) { return v >= 0.0f ? std::tanh (v) : std::tanh (0.6f * v) / 0.6f; };
            return f (u + bias) - f (bias);
        }

        default: // Hard / Iron: transformer "bite" (HF emphasis) into an ADAA hard clipper
        {
            const float bite = u - biteState[c];
            biteState[c] = u;
            const float v = 1.4f * u + 0.35f * bite;

            const float prev = adaaPrev[c];
            const float fNow = clipF1 (v);
            const float diff = v - prev;
            const float y = std::abs (diff) > 1.0e-5f ? (fNow - adaaPrevF[c]) / diff
                                                       : hardClip (0.5f * (v + prev));
            adaaPrev[c] = v;
            adaaPrevF[c] = fNow;
            return y;
        }
    }
}

void Saturator::processFrame (float* xs, int numCh, float driveLin, float colour, float mix) noexcept
{
    const float makeup = 1.0f / std::pow (driveLin, 0.7f);
    const float c2 = 0.06f * colour, c3 = 0.04f * colour;

    float fade = 1.0f;
    if (fadeLeft > 0)
        fade = 1.0f - (float) fadeLeft-- / (float) fadeLength;

    for (int ch = 0; ch < numCh; ++ch)
    {
        const auto c = (size_t) ch;
        float x = xs[ch];

        // FET colour: 2nd (x^2) and 3rd (x^3) order terms; DC is removed after downsampling
        const float xc = juce::jlimit (-1.0f, 1.0f, x);
        x += c2 * xc * xc - c3 * xc * xc * xc;

        // Transformer weight and HF rounding
        const float low = lfState[c].lowpass (x, lfCoef);
        const float rounded = hfState[c].lowpass (x, hfCoef);
        x += 0.18f * colour * low;
        x += 0.25f * colour * (rounded - x);

        // Saturator, crossfading between modes when switched
        const float u = x * driveLin;
        float sat = shape (mode, ch, u);
        if (fade < 1.0f)
            sat = fade * sat + (1.0f - fade) * shape (prevMode, ch, u);
        sat *= makeup;

        xs[ch] = x + mix * (sat - x);
    }
}
