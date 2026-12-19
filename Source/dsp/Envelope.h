#pragma once

#include <cmath>
#include <juce_core/juce_core.h>

// Attack / Hold / two-stage program-dependent Release ballistics (dB domain).
// A time "t" means the time to cover ~90% of the move: tau = t / ln(10).
// The release blends a fast stage (tau) and a slow stage (4 tau) by how long
// gain reduction has been sustained, giving the FET-style log-ish recovery.
class Envelope
{
public:
    struct State
    {
        float grDb = 0.0f;   // current gain reduction (positive dB)
        int holdLeft = 0;    // samples of hold remaining
        float sustain = 0.0f;// 0..1, how long GR has been held down
    };

    void prepare (double sampleRate) { fs = sampleRate; setTimes (0.0002, 0.0, 0.3); }

    // Changing times only changes coefficients; the GR state itself is continuous,
    // so switching sync divisions or feels mid-note cannot step the gain.
    void setTimes (double attackSec, double holdSec, double releaseSec) noexcept
    {
        // Bounds keep every coefficient sane even with odd host tempos (e.g. 999 BPM or 5 BPM)
        attackSec  = juce::jlimit (1.0e-5, 2.0, attackSec);
        releaseSec = juce::jlimit (0.005, 30.0, releaseSec);
        holdSec    = juce::jlimit (0.0, 60.0, holdSec);

        attackCoef  = coefFor (attackSec);
        releaseFast = coefFor (releaseSec);
        releaseSlow = coefFor (releaseSec * 4.0);
        holdSamples = (int) std::lround (holdSec * fs);
    }

    float attack() const noexcept                       { return attackCoef; }
    float release (const State& s) const noexcept       { return releaseFast + (releaseSlow - releaseFast) * s.sustain * 0.8f; }
    int hold() const noexcept                           { return holdSamples; }

    void updateSustain (State& s) const noexcept
    {
        const float target = s.grDb > 3.0f ? 1.0f : 0.0f;
        s.sustain += (target - s.sustain) * sustainRate;
    }

    void prepareSustain() noexcept { sustainRate = 1.0f - coefFor (0.8); }

private:
    float coefFor (double seconds) const noexcept
    {
        const double tau = juce::jmax (1.0e-6, seconds / std::log (10.0));
        return (float) std::exp (-1.0 / (tau * fs));
    }

    double fs = 48000.0;
    float attackCoef = 0.0f, releaseFast = 0.99f, releaseSlow = 0.999f;
    float sustainRate = 0.0001f;
    int holdSamples = 0;
};
