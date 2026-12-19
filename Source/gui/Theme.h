#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#if SC5K_EMBED_FONTS
 #include <BinaryData.h>
#endif

// Brushed royal-blue Studio theme and high-contrast Red Lecturer theme.
struct Theme
{
    juce::Colour plateTop, plateMid, plateLow, plateBottom;
    juce::Colour panelTint;
    juce::Colour ink, inkDim, title, rule, accent;
    juce::Colour glassTop, glassBottom;
    juce::Colour vuCentre, vuMid, vuEdge, vuInk, vuRed;
    juce::Colour gridBeat, gridBar, barInk, trace, traceFill;
    float barWidth = 1.0f;
    bool lecturer = false;

    static const Theme& studio()
    {
        static const Theme t {
            juce::Colour (0xff4069dc), juce::Colour (0xff2a52c6), juce::Colour (0xff1f41aa), juce::Colour (0xff172f86),
            juce::Colour (0x6b061240),
            juce::Colour (0xffeef3ff), juce::Colour (0xffc3d2f7), juce::Colour (0xfff4f7ff), juce::Colour (0x59c3d2f7), juce::Colour (0xff7fe0ff),
            juce::Colour (0xff030a1f), juce::Colour (0xff0a1838),
            juce::Colour (0xffffffff), juce::Colour (0xffdcebff), juce::Colour (0xffa9c6ef), juce::Colour (0xff0d1d4a), juce::Colour (0xffd23a3a),
            juce::Colour (0x1a7fe0ff), juce::Colour (0x527fe0ff), juce::Colour (0xff8fb3e8), juce::Colour (0xff7fe0ff), juce::Colour (0x247fe0ff),
            1.0f, false };
        return t;
    }

    static const Theme& lecturerTheme()
    {
        static const Theme t {
            juce::Colour (0xffe2363e), juce::Colour (0xffc81f28), juce::Colour (0xffa5131c), juce::Colour (0xff7c0a11),
            juce::Colour (0x6b320004),
            juce::Colour (0xfffff5f2), juce::Colour (0xffffd7cf), juce::Colour (0xffffffff), juce::Colour (0x66ffd7cf), juce::Colour (0xffffd24a),
            juce::Colour (0xff140103), juce::Colour (0xff2a070b),
            juce::Colour (0xfffff4cf), juce::Colour (0xffffd77a), juce::Colour (0xffe9a33a), juce::Colour (0xff2a0a04), juce::Colour (0xffa3121b),
            juce::Colour (0x52ffd24a), juce::Colour (0xccffffff), juce::Colour (0xffffffff), juce::Colour (0xffffd24a), juce::Colour (0x38ffd24a),
            2.0f, true };
        return t;
    }
};

// Eurostile-style display face + monospace readouts.
// Drop OFL Michroma / Share Tech Mono TTFs into Resources/Fonts and set
// SC5K_EMBED_FONTS=ON in CMake to embed them; otherwise a widened bold sans is used.
namespace Fonts
{
    inline juce::Font display (float height)
    {
       #if SC5K_EMBED_FONTS
        static auto tf = juce::Typeface::createSystemTypefaceFor (BinaryData::MichromaRegular_ttf, BinaryData::MichromaRegular_ttfSize);
        return juce::Font (juce::FontOptions (tf).withHeight (height));
       #else
        return juce::Font (juce::FontOptions (height, juce::Font::bold)).withHorizontalScale (1.18f);
       #endif
    }

    inline juce::Font mono (float height)
    {
       #if SC5K_EMBED_FONTS
        static auto tf = juce::Typeface::createSystemTypefaceFor (BinaryData::ShareTechMonoRegular_ttf, BinaryData::ShareTechMonoRegular_ttfSize);
        return juce::Font (juce::FontOptions (tf).withHeight (height));
       #else
        return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), height, juce::Font::plain));
       #endif
    }

    // Draws text with letter-spacing (tracking), centred/left/right in the area.
    inline void drawTracked (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area,
                             const juce::Font& font, float tracking, juce::Justification just)
    {
        g.setFont (font.withExtraKerningFactor (tracking));
        g.drawText (text, area, just, false);
    }
}
