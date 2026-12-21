#pragma once

#include <juce_graphics/juce_graphics.h>

// Logical 1260 x 790 coordinate space (matches the approved mockup).
// The editor scales the whole content component, so all drawing uses these numbers.
namespace Layout
{
    inline constexpr int width = 1260, height = 790;

    inline const juce::Rectangle<int> plate     { 30, 0, 1200, 790 };
    inline const juce::Rectangle<int> header    { 70, 16, 1120, 60 };

    inline const juce::Rectangle<int> dynamics  { 70,  88, 520, 238 };
    inline const juce::Rectangle<int> timing    { 606, 88, 360, 238 };
    inline const juce::Rectangle<int> master    { 982, 88, 208, 238 };

    inline const juce::Rectangle<int> sidechain { 70,  338, 320, 176 };
    inline const juce::Rectangle<int> saturator { 406, 338, 376, 176 };
    inline const juce::Rectangle<int> crusher   { 798, 338, 392, 176 };

    inline const juce::Rectangle<int> display   { 70, 526, 1120, 248 };
    inline const juce::Rectangle<int> trace     { 84, 538, 756, 224 };
    inline const juce::Rectangle<int> sidePanel { 856, 538, 320, 224 };

    inline const juce::Rectangle<int> vu        { 212, 126, 184, 100 };   // glass FET meter (component adds a 6 px bezel)

    // Header (v0.1.2): branding | title + status line | SIGNAL lamp | A/B | preset | BPM | menu | lecturer
    inline const juce::Rectangle<int> titleArea { 300, 22, 276, 28 };
    inline const juce::Rectangle<int> subtitle  { 300, 52, 276, 14 };
    inline const juce::Rectangle<int> statusLed { 584, 30, 62, 34 };
    inline const juce::Rectangle<int> abCluster { 652, 34, 86, 30 };
    inline const juce::Rectangle<int> presetBox { 744, 34, 202, 32 };
    inline const juce::Rectangle<int> bpmLcd    { 954, 24, 104, 44 };
    inline const juce::Rectangle<int> menu      { 1064, 30, 28, 34 };
    inline const juce::Rectangle<int> lecturer  { 1098, 24, 92, 44 };
}
