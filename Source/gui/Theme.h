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

    static const Theme& graphite()
    {
        static const Theme t {
            juce::Colour (0xff6a7280), juce::Colour (0xff4d5462), juce::Colour (0xff3a404c), juce::Colour (0xff262a33),
            juce::Colour (0x6b0a0c12),
            juce::Colour (0xfff1f3f6), juce::Colour (0xffbcc3ce), juce::Colour (0xffffffff), juce::Colour (0x55bcc3ce), juce::Colour (0xffffb347),
            juce::Colour (0xff07080b), juce::Colour (0xff15171d),
            juce::Colour (0xfffff6e6), juce::Colour (0xffffe2b8), juce::Colour (0xffe6b979), juce::Colour (0xff1d1408), juce::Colour (0xffc8361f),
            juce::Colour (0x1affb347), juce::Colour (0x52ffb347), juce::Colour (0xffd5b48a), juce::Colour (0xffffb347), juce::Colour (0x24ffb347),
            1.0f, false };
        return t;
    }

    static const Theme& emerald()
    {
        static const Theme t {
            juce::Colour (0xff2aa07c), juce::Colour (0xff1a8264), juce::Colour (0xff12664e), juce::Colour (0xff0b4636),
            juce::Colour (0x6b021a12),
            juce::Colour (0xffeefff8), juce::Colour (0xffbfe9d9), juce::Colour (0xfff4fffb), juce::Colour (0x59bfe9d9), juce::Colour (0xff7dffcf),
            juce::Colour (0xff020f0a), juce::Colour (0xff082219),
            juce::Colour (0xfff7fffc), juce::Colour (0xffd6f7ea), juce::Colour (0xff9fdcc4), juce::Colour (0xff062a1d), juce::Colour (0xffd23a3a),
            juce::Colour (0x1a7dffcf), juce::Colour (0x527dffcf), juce::Colour (0xff8fd9bd), juce::Colour (0xff7dffcf), juce::Colour (0x247dffcf),
            1.0f, false };
        return t;
    }

    // Studio skins (index = Tables::skinNames). Lecturer mode always uses the red theme.
    static const Theme& forSkin (int index)
    {
        switch (index)
        {
            case 1:  return graphite();
            case 2:  return emerald();
            default: return studio();
        }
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
