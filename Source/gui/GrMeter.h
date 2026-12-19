#pragma once

#include "Theme.h"

// Backlit needle gain-reduction meter (rests at 0 on the right, swings left).
class GrMeter : public juce::Component
{
public:
    GrMeter() { setInterceptsMouseClicks (false, false); }
    void setTheme (const Theme& t) { theme = &t; repaint(); }
    void setGainReduction (float grDb);           // call from the UI timer; applies needle ballistics
    void paint (juce::Graphics&) override;

private:
    static float angleFor (float grDb);
    const Theme* theme = &Theme::studio();
    float shown = 0.0f;
};

// Vertical 14-segment LED meter (-40..+6 dB) with a latching alert lamp on top:
// IN shows "HOT" when the source itself peaks near full scale (pull clip gain down),
// OUT shows "CLIP" when the plugin's output goes over 0 dBFS. Click to clear.
class LedMeter : public juce::Component
{
public:
    LedMeter (juce::String text, juce::String alertText, float alertThresholdDb)
        : label (std::move (text)), alert (std::move (alertText)), alertDb (alertThresholdDb)
    {
        setRepaintsOnMouseActivity (false);
    }

    void setTheme (const Theme& t) { theme = &t; repaint(); }
    void setLevelDb (float db);                   // call at the UI frame rate
    void mouseDown (const juce::MouseEvent&) override { latchFrames = 0; repaint(); }
    void paint (juce::Graphics&) override;

    bool isAlerting() const noexcept { return latchFrames > 0; }

private:
    const Theme* theme = &Theme::studio();
    juce::String label, alert;
    float alertDb;
    int lit = 0;
    float held = -100.0f;
    int latchFrames = 0;                          // ~2.5 s at 30 Hz after the last over
};
