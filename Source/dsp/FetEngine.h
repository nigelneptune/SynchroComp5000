#pragma once

#include "Envelope.h"
#include <array>

// Feedback-style FET gain engine.
//
// The detector "reads after the gain element": its level is (input level - GR).
// Instead of a one-sample-delayed loop (which oscillates at fast attack and high
// ratio), each sample solves the loop implicitly (zero-delay feedback, 3 Newton
// steps). The detector slope s is calibrated so the labelled ratio is the true
// static ratio at every FB/FF blend:  s = r / (1 - fb * r),  r = 1 - 1/R.
class FetEngine
{
public:
    void prepare (double sampleRate);
    void reset();
    void sanitize() noexcept;                              // clears any non-finite state

    void setRatioIndex (int index) noexcept;              // 0..4 (4 = All-In)
    void setTimes (double attackSec, double holdSec, double releaseSec) noexcept;
    void setThreshold (float dB) noexcept { targetThr = juce::jlimit (-60.0f, 6.0f, dB); }   // smoothed ~15 ms

    // det: sidechain-filtered detector signal per channel (linear).
    // Writes the linear gain per channel and returns the largest GR in dB.
    float processFrame (const float* det, int numCh, float fbBlend, float link, float* gainOut) noexcept;

    bool isAllIn() const noexcept { return targetAllIn > 0.5f; }

    static constexpr float maxGrDb = 60.0f;

private:
    float staticCurve (float yDb, float s, float& deriv) const noexcept;

    double fs = 48000.0;
    Envelope env;
    std::array<Envelope::State, 2> state;

    // Ratio switching is smoothed (~15 ms) so changes never click
    float targetRatio = 4.0f, targetKnee = 12.0f, targetAllIn = 0.0f;
    float ratio = 4.0f, knee = 12.0f, allIn = 0.0f;
    float targetThr = -18.0f, thr = -18.0f;
    float smoothCoef = 0.001f;

    double lastAttack = 0.0002, lastHold = 0.0, lastRelease = 0.3;
};
