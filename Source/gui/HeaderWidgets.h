#pragma once

#include "NeptuneLookAndFeel.h"

// Top-bar signal status LED. All hot-input / clip alerts live here (with a hover
// tooltip) instead of on panels, so nothing ever covers knobs or meters.
//   OK   - source below -1 dBFS and output below 0 dBFS
//   HOT  - the source itself peaks above -1 dBFS (pull clip gain / pre-gain down)
//   CLIP - the plugin's output went over 0 dBFS
// Alerts latch for ~2.5 s after the last over; click to clear.
class StatusLamp : public juce::Component, public juce::SettableTooltipClient
{
public:
    StatusLamp() { refreshTooltip(); }

    void setTheme (const Theme& t) { theme = &t; repaint(); }

    void setLevels (float sourceDb, float outputDb)
    {
        const int now = outputDb >= 0.0f ? 2 : sourceDb >= -1.0f ? 1 : 0;
        if (now > 0 && now >= state)
        {
            state = now;
            latch = 75;
        }
        else if (latch > 0 && --latch == 0)
        {
            state = 0;
        }
        if (state != shown)
        {
            shown = state;
            refreshTooltip();
            repaint();
        }
    }

    void mouseDown (const juce::MouseEvent&) override { state = 0; latch = 0; }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setColour (juce::Colours::white.withAlpha (0.16f));
        g.fillRoundedRectangle (r.translated (0.0f, 1.0f), 4.0f);
        g.setGradientFill (juce::ColourGradient (theme->glassTop, 0.0f, 0.0f, theme->glassBottom, 0.0f, r.getHeight(), false));
        g.fillRoundedRectangle (r.withTrimmedBottom (1.0f), 4.0f);

        const auto colour = shown == 2 ? juce::Colour (0xffff3b30) : shown == 1 ? juce::Colour (0xffffb020) : juce::Colour (0xff3ddc84);
        NeptuneLookAndFeel::drawLed (g, { 13.0f, r.getCentreY() }, 4.5f, true, colour);

        g.setColour (theme->inkDim);
        g.setFont (Fonts::display (6.5f).withExtraKerningFactor (0.2f));
        g.drawText ("SIGNAL", juce::Rectangle<float> (24.0f, 3.0f, r.getWidth() - 26.0f, 10.0f), juce::Justification::centredLeft, false);
        g.setColour (shown == 0 ? theme->accent : colour);
        g.setFont (Fonts::mono (13.0f));
        g.drawText (shown == 2 ? "CLIP" : shown == 1 ? "HOT" : "OK", juce::Rectangle<float> (24.0f, 12.0f, r.getWidth() - 26.0f, 16.0f),
                    juce::Justification::centredLeft, false);
    }

private:
    void refreshTooltip()
    {
        if (shown == 2)
            setTooltip ("CLIP: the output went over 0 dBFS. Lower Output, Output Trim or the drive. Click to clear.");
        else if (shown == 1)
            setTooltip ("HOT SOURCE: the audio arriving at the plugin peaks above -1 dBFS. Sample-pack loops are often "
                        "slammed hot - pull the clip gain / pre-gain down about 12 dB (not just the track fader) "
                        "before loading lessons, to protect your ears and speakers. Click to clear.");
        else
            setTooltip ("Signal OK: source below -1 dBFS and output below 0 dBFS.");
    }

    const Theme* theme = &Theme::studio();
    int state = 0, shown = 0, latch = 0;
};

// Three-line "hamburger" button that opens the utility menu
class MenuButton : public juce::Button
{
public:
    MenuButton() : juce::Button ("Menu") { setTooltip ("Utility menu (also: right-click the panel)"); }
    void setTheme (const Theme& t) { theme = &t; repaint(); }

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        const auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.16f));
        g.fillRoundedRectangle (r.translated (0.0f, 1.0f), 4.0f);
        g.setGradientFill (juce::ColourGradient (theme->glassTop, 0.0f, 0.0f, theme->glassBottom, 0.0f, r.getHeight(), false));
        g.fillRoundedRectangle (r, 4.0f);
        if (highlighted || down)
        {
            g.setColour (theme->accent.withAlpha (down ? 0.25f : 0.12f));
            g.fillRoundedRectangle (r, 4.0f);
        }
        g.setColour (theme->accent);
        for (int i = -1; i <= 1; ++i)
            g.fillRoundedRectangle (juce::Rectangle<float> (12.0f, 2.0f).withCentre (r.getCentre().translated (0.0f, i * 5.0f)), 1.0f);
    }

private:
    const Theme* theme = &Theme::studio();
};
