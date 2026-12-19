#pragma once

#include "Theme.h"
#include "../dsp/GrFifo.h"
#include <array>

// Gain-reduction trace over a 4-bar beat grid. The x position is the host's
// beat position (PPQ) modulo 4 bars, so dips line up with the rhythm; it wipes
// across like a scope. Lecturer mode makes the grid and bar labels bold.
class GrTraceView : public juce::Component
{
public:
    GrTraceView();
    void setTheme (const Theme& t) { theme = &t; repaint(); }
    void addPoints (const GrPoint* points, int count, int beatsPerBar, double bpm);
    void paint (juce::Graphics&) override;

private:
    static constexpr int cols = 720;
    static constexpr float plotX = 36.0f, plotY = 39.0f, plotH = 150.0f;

    const Theme* theme = &Theme::studio();
    std::array<float, cols> column;
    int lastCol = -1;
    int bars = 4, beatsInBar = 4;
    double tempo = 120.0;
};
