#pragma once

#include "SidechainFilter.h"
#include <array>
#include <cmath>

// Bit-depth + sample-rate reduction (zero-order hold) with a post tone LPF.
// Bits are continuous (float), so sweeping never steps or clicks.
// Runs at the base rate: its aliasing is the effect, tamed by the tone filter.
// The processor passes rateHz >= fs for "full rate" (the knob's top position),
// so 88.2/96 kHz sessions are not silently decimated to 48 kHz.
class Crusher
{
public:
    void prepare (double sampleRate) { fs = sampleRate; reset(); }

    void reset()
    {
        phase = 1.0;
        held.fill (0.0f);
        for (auto& f : tone) f.reset();
    }

    void sanitize() noexcept
    {
        for (auto& f : tone) f.sanitize();
        for (auto& h : held) if (! std::isfinite (h)) h = 0.0f;
    }

    void processFrame (float* xs, int numCh, float bits, float rateHz, float toneHz, float mix) noexcept
    {
        if (mix <= 0.0001f)
        {
            phase = 1.0; // keep the hold in step so turning it up starts cleanly
            return;
        }

        const float step = std::pow (2.0f, 1.0f - bits);
        const bool fullRate = rateHz >= (float) fs * 0.999f;

        phase += rateHz / fs;
        const bool sampleNow = fullRate || phase >= 1.0;
        if (phase >= 1.0)
            phase -= std::floor (phase);

        const float g = Svf::gFor (toneHz, fs);

        for (int ch = 0; ch < numCh; ++ch)
        {
            const auto c = (size_t) ch;
            if (sampleNow)
                held[c] = bits >= 15.99f ? xs[ch] : step * std::floor (xs[ch] / step + 0.5f);

            const float crushed = tone[c].lowpass (held[c], g, 1.41421356f);
            xs[ch] += mix * (crushed - xs[ch]);
        }
    }

private:
    double fs = 48000.0;
    double phase = 1.0;
    std::array<float, 2> held {};
    std::array<Svf, 2> tone;
};
