#include "FetEngine.h"
#include <cmath>

namespace
{
    // Knee widths tighten as the ratio rises: 4:1 is wide and soft, All-In is nearly hard.
    constexpr float ratios[] = { 4.0f, 8.0f, 12.0f, 20.0f, 40.0f };
    constexpr float knees[]  = { 12.0f, 8.0f, 6.0f, 3.0f, 1.0f };
}

void FetEngine::prepare (double sampleRate)
{
    fs = sampleRate;
    env.prepare (fs);
    env.prepareSustain();
    smoothCoef = 1.0f - (float) std::exp (-1.0 / (0.015 * fs));
    setTimes (lastAttack, lastHold, lastRelease);
    reset();
}

void FetEngine::reset()
{
    for (auto& s : state)
        s = {};
    ratio = targetRatio;
    knee = targetKnee;
    allIn = targetAllIn;
    thr = targetThr;
}

void FetEngine::sanitize() noexcept
{
    for (auto& s : state)
        if (! std::isfinite (s.grDb) || ! std::isfinite (s.sustain))
            s = {};
    if (! std::isfinite (ratio) || ! std::isfinite (knee) || ! std::isfinite (allIn) || ! std::isfinite (thr))
    {
        ratio = targetRatio; knee = targetKnee; allIn = targetAllIn; thr = targetThr;
    }
}

void FetEngine::setRatioIndex (int index) noexcept
{
    index = juce::jlimit (0, 4, index);
    const bool wasAllIn = targetAllIn > 0.5f;
    targetRatio = ratios[index];
    targetKnee  = knees[index];
    targetAllIn = index == 4 ? 1.0f : 0.0f;

    if (wasAllIn != (targetAllIn > 0.5f))
        setTimes (lastAttack, lastHold, lastRelease);
}

void FetEngine::setTimes (double attackSec, double holdSec, double releaseSec) noexcept
{
    lastAttack = attackSec;
    lastHold = holdSec;
    lastRelease = releaseSec;

    // All-In: snappier attack, slower recovery
    const bool nuke = targetAllIn > 0.5f;
    env.setTimes (attackSec * (nuke ? 0.5 : 1.0), holdSec, releaseSec * (nuke ? 1.5 : 1.0));
}

float FetEngine::staticCurve (float yDb, float s, float& deriv) const noexcept
{
    const float over = yDb - thr;
    const float halfKnee = knee * 0.5f;

    if (over <= -halfKnee) { deriv = 0.0f; return 0.0f; }
    if (over >=  halfKnee) { deriv = s;    return s * over; }

    const float t = over + halfKnee;
    deriv = s * t / knee;
    return s * t * t / (2.0f * knee);
}

float FetEngine::processFrame (const float* det, int numCh, float fbBlend, float link, float* gainOut) noexcept
{
    ratio += (targetRatio - ratio) * smoothCoef;
    knee  += (targetKnee  - knee)  * smoothCoef;
    allIn += (targetAllIn - allIn) * smoothCoef;
    thr   += (targetThr   - thr)   * smoothCoef;

    const float fb = juce::jlimit (0.0f, 1.0f, fbBlend);
    const float r = 1.0f - 1.0f / ratio;
    const float s = r / juce::jmax (0.02f, 1.0f - fb * r);

    float peak = 0.0f;
    for (int c = 0; c < numCh; ++c)
        peak = juce::jmax (peak, std::abs (det[c]));

    float maxGr = 0.0f;

    for (int c = 0; c < numCh; ++c)
    {
        auto& st = state[(size_t) c];
        const float lvl = link * peak + (1.0f - link) * std::abs (det[c]);
        // Non-finite detector input is treated as silence; level is capped at +60 dBFS
        const float x = std::isfinite (lvl) ? 20.0f * std::log10 (juce::jlimit (1.0e-6f, 1000.0f, lvl)) : -120.0f;

        float d = 0.0f;
        const float provisional = staticCurve (x - fb * st.grDb, s, d);
        const bool attacking = provisional > st.grDb;

        if (! attacking && st.holdLeft > 0)
        {
            --st.holdLeft;
        }
        else
        {
            const float a = attacking ? env.attack() : env.release (st);
            const float prev = st.grDb;
            float g = prev;

            // Solve g = a*prev + (1-a)*curve(x - fb*g) without a delay in the loop
            for (int it = 0; it < 3; ++it)
            {
                float der = 0.0f;
                const float gs = staticCurve (x - fb * g, s, der);
                const float f  = g - a * prev - (1.0f - a) * gs;
                const float fp = 1.0f + (1.0f - a) * fb * der;   // always >= 1, never divides by ~0
                g -= f / fp;
            }

            // Guardrail: the true root always lies in [a*prev, a*prev + (1-a)*curve(x)]
            // (the curve is >= 0 and feedback can only lower the detector level).
            // Clamping to that bracket means an unconverged Newton step can never
            // overshoot, ring or run away, at any ratio, drive or sample rate.
            float unused = 0.0f;
            const float lo = a * prev;
            const float hi = lo + (1.0f - a) * staticCurve (x, s, unused);
            g = std::isfinite (g) ? juce::jlimit (lo, juce::jmax (lo, hi), g) : prev;

            st.grDb = juce::jlimit (0.0f, maxGrDb, g);

            if (attacking)
                st.holdLeft = env.hold();
        }

        env.updateSustain (st);

        // All-In over-compression: past 10 dB of GR the output starts to dip
        const float applied = st.grDb + allIn * 0.15f * juce::jmax (0.0f, st.grDb - 10.0f);
        gainOut[c] = std::pow (10.0f, -applied / 20.0f);
        maxGr = juce::jmax (maxGr, applied);
    }

    return maxGr;
}
