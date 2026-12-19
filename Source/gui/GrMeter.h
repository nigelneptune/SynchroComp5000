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

// Vertical 14-segment LED meter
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
