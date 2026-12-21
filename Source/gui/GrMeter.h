#pragma once

#include "Theme.h"

// Backlit glass FET meter.
//  - GR mode: gain reduction, rests at 0 on the right and swings left.
//  - IN mode: drive level into the FET (after the Input knob), -30..+6 dBFS, with
//    a marker showing where the Threshold sits.
// A thin red tick holds the peak until "Reset Peak Hold" (menu or double-click).
class GrMeter : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum Mode { grMode = 0, inputMode = 1 };

    GrMeter() = default;
    void setTheme (const Theme& t) { theme = &t; repaint(); }
    void setMode (int m)            { if (m != mode) { mode = m; repaint(); } }
    int getMode() const noexcept    { return mode; }

    // Call from the UI timer; applies needle ballistics
    void update (float grDb, float inputDb, float thresholdDb, float grPeak, float inPeak);

    void paint (juce::Graphics&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override { if (onResetPeak) onResetPeak(); }
    void mouseDown (const juce::MouseEvent& e) override       { if (e.mods.isPopupMenu() && onMenu) onMenu(); }

    std::function<void()> onResetPeak, onMenu;

private:
    float angleFor (float value) const;     // degrees, -40 (left) .. +40 (right)
    const Theme* theme = &Theme::studio();
    int mode = grMode;
    float shownGr = 0.0f, shownIn = -60.0f, thr = -18.0f, peakGr = 0.0f, peakIn = -100.0f;
};

// Vertical 14-segment LED meter (-40..+6 dB). Peaks arrive max-held from the
// audio thread, so short overs between UI frames still light the top segments.
class LedMeter : public juce::Component
{
public:
    explicit LedMeter (juce::String text) : label (std::move (text)) { setInterceptsMouseClicks (false, false); }
    void setTheme (const Theme& t) { theme = &t; repaint(); }
    void setLevelDb (float db);
    void paint (juce::Graphics&) override;

private:
    const Theme* theme = &Theme::studio();
    juce::String label;
    int lit = 0;
    float held = -100.0f;
};
