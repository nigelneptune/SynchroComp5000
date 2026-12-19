#pragma once

#include "SidechainFilter.h"
#include <array>

// Runs inside the 2x oversampled block.
//   1. FET colour: 2nd/3rd harmonics that grow with GR and input drive
//   2. Transformer: gentle LF weight + soft HF rounding, also scaled by colour
//   3. Saturator (Warm/Tape, Tube/Drive, Hard/Iron) blended in by Sat Mix
// Mode changes crossfade over 20 ms. The hard clipper uses 1st-order ADAA.
class Saturator
{
public:
    void prepare (double oversampledRate);
    void reset();
    void sanitize() noexcept;
    void setMode (int newMode) noexcept;

    // xs: one frame (one sample per channel). driveLin: saturator drive gain.
    // colour: 0..1 FET/transformer amount. mix: 0..1 parallel inject.
    void processFrame (float* xs, int numCh, float driveLin, float colour, float mix) noexcept;

private:
    float shape (int mode, int ch, float u) noexcept;

    double fs = 96000.0;
    int mode = 0, prevMode = 0;
    int fadeLeft = 0, fadeLength = 1;

    float lfCoef = 0.0f, hfCoef = 1.0f, tapeCoef = 1.0f;
    std::array<OnePole, 2> lfState, hfState, tapeState;
    std::array<float, 2> adaaPrev {}, adaaPrevF {}, biteState {};
};
