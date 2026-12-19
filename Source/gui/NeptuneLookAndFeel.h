#pragma once

#include "Theme.h"

// Machined-aluminium knobs with a glowing value arc, and silver hardware
// push-buttons with LEDs. Set a button's "ledAbove" property to put its LED
// above the cap (ratio buttons) instead of at the left.
class NeptuneLookAndFeel : public juce::LookAndFeel_V4
{
public:
    NeptuneLookAndFeel();

    void setTheme (const Theme& t);
    const Theme& getTheme() const  { return *theme; }

    // Preset selector: an LCD window like the BPM readout
    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getPopupMenuFont() override;

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool isHighlighted, bool isDown) override;

    void drawButtonText (juce::Graphics&, juce::TextButton&, bool isHighlighted, bool isDown) override;

    static void drawLed (juce::Graphics&, juce::Point<float> centre, float radius, bool on, juce::Colour accent);

private:
    const Theme* theme = &Theme::studio();
};
