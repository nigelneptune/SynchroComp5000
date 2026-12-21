#include "Overlays.h"
#include "../presets/FactoryPresets.h"

using namespace juce;

void drawNeptuneEmblem (Graphics& g, Point<float> c, float radius, const Theme& th)
{
    // Planet body with a soft terminator and a highlight
    const auto body = Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (c);
    g.setGradientFill (ColourGradient (th.accent.brighter (0.4f), body.getX() + radius * 0.5f, body.getY() + radius * 0.4f,
                                       th.accent.darker (0.9f), body.getRight(), body.getBottom(), true));
    g.fillEllipse (body);

    // Banding
    {
        Graphics::ScopedSaveState s (g);
        Path clip; clip.addEllipse (body);
        g.reduceClipRegion (clip);
        g.setColour (Colours::white.withAlpha (0.12f));
        for (float y : { -0.35f, 0.05f, 0.4f })
            g.fillRect (Rectangle<float> (body.getX(), c.y + y * radius - radius * 0.06f, body.getWidth(), radius * 0.12f));
        g.setColour (Colours::white.withAlpha (0.55f));
        g.fillEllipse (Rectangle<float> (radius * 0.6f, radius * 0.6f).withCentre (c.translated (-radius * 0.35f, -radius * 0.35f)));
    }

    // Tilted ring, drawn over the planet
    Path ring;
    ring.addEllipse (-radius * 1.65f, -radius * 0.5f, radius * 3.3f, radius * 1.0f);
    g.setColour (th.ink);
    g.strokePath (ring, PathStrokeType (jmax (1.2f, radius * 0.11f)), AffineTransform::rotation (-0.31f).translated (c.x, c.y));
}

// ---------------------------------------------------------------- lesson docs

namespace
{
    struct DocSection { String heading, body; };

    std::vector<DocSection> buildDocs()
    {
        std::vector<DocSection> d;
        d.push_back ({ "BEFORE YOU START: EARS AND SPEAKERS",
            "Sample-pack loops and one-shots are often mastered very hot. Pull the source's clip gain / pre-gain "
            "down about 12 dB before loading a lesson - the track fader comes after the plugin, so it does not "
            "change how hard the compressor and saturator are driven. Watch the SIGNAL lamp in the top bar: "
            "HOT means the source peaks above -1 dBFS, CLIP means the output went over 0 dBFS. In the Loop Lab, "
            "use LEARN and the tick to set a safe Loop Gain automatically." });

        const auto& presets = getFactoryPresets();
        const char* extra[] = {
            "Delta plays only what the compressor removes. With a 20:1 ratio and a near-instant attack you hear "
            "the 'clamp' as clicks and the front edge of every hit. Switch to Compressed and Dry to hear the same "
            "moment from both sides. Turn Threshold down to hear more being removed.",
            "Attack is locked to 1/32 of the tempo. The first slice of each hit passes untouched, so drums get "
            "punchier, not flatter. Try 1/64 (snappier) and 1/16 (more snap and more body), and the T and D "
            "buttons to nudge the timing.",
            "The detector normally hears the kick first and pumps everything. The sidechain HPF at 150 Hz stops "
            "the lows driving the compressor; the lows still pass through the audio. Sweep SC HPF from Off upward "
            "and watch the gain reduction trace calm down.",
            "Hold keeps the gain reduction down for an 1/8 after each hit, then a 1-bar release lets it recover "
            "with the groove. In the Loop Lab, the tinted overlays show attack, hold and release on every hit.",
        };
        for (int i = 0; i < Presets::numLessons; ++i)
        {
            const auto& p = presets[(size_t) (Presets::firstLesson + i)];
            d.push_back ({ "LESSON 0" + String (i + 1) + " - " + String (p.name).toUpperCase(),
                           String (p.hint) + "\n\n" + extra[i] });
        }

        d.push_back ({ "LOOP LAB",
            "Switch the display to LOOP LAB, then LOAD a WAV or AIFF loop or one-shot (or drop the file on the "
            "waveform). Drag the L and R locators to choose the region. The tempo is detected from the region; "
            "use the BARS menu to force 1, 2, 4 or 8 bars if the guess is wrong. PLAY replaces the track input "
            "with the loop. LEARN scans the region and suggests a Loop Gain; press the tick to apply it, or UNDO.\n\n"
            "Amber bands show the attack, faint bands the hold, and blue bands the release, drawn from every "
            "detected hit in the region - in Free (ms) and Sync (STR / T / D) modes alike." });

        d.push_back ({ "DELTA AUDITION",
            "The LISTEN buttons switch between Compressed, Dry and Delta (the removed signal). Delta is "
            "level-referenced to the source, so it is never louder than the track itself." });
        return d;
    }
}

DocsDrawer::DocsDrawer()
{
    text.setMultiLine (true, true);
    text.setReadOnly (true);
    text.setScrollbarsShown (true);
    text.setCaretVisible (false);
    text.setPopupMenuEnabled (false);
    text.setFont (Fonts::mono (13.5f));
    text.setColour (TextEditor::backgroundColourId, Colours::transparentBlack);
    text.setColour (TextEditor::outlineColourId, Colours::transparentBlack);
    text.setColour (TextEditor::focusedOutlineColourId, Colours::transparentBlack);
    addAndMakeVisible (text);

    String all;
    for (const auto& s : buildDocs())
    {
        sectionStarts.add (all.length());
        all << s.heading << "\n" << s.body << "\n\n";
    }
    text.setText (all, false);

    closeButton.getProperties().set ("compact", true);
    closeButton.getProperties().set ("fontSize", 8.0f);
    closeButton.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (closeButton);
}

void DocsDrawer::setTheme (const Theme& t)
{
    theme = &t;
    text.setColour (TextEditor::textColourId, t.ink);
    text.applyColourToAllText (t.ink);
    repaint();
}

void DocsDrawer::showLesson (int lessonIndex)
{
    // Section 0 is the safety note; lessons follow
    const int section = lessonIndex >= 0 ? lessonIndex + 1 : 0;
    text.moveCaretToEnd();                                    // scroll so the section lands at the top
    text.setCaretPosition (sectionStarts[jlimit (0, sectionStarts.size() - 1, section)]);
}

void DocsDrawer::resized()
{
    auto r = getLocalBounds().reduced (16, 10);
    auto top = r.removeFromTop (26);
    closeButton.setBounds (top.removeFromRight (70).reduced (0, 2));
    text.setBounds (r.withTrimmedTop (4));
}

void DocsDrawer::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (Colours::black.withAlpha (0.4f));
    g.fillRoundedRectangle (r.translated (0.0f, 3.0f), 10.0f);
    g.setGradientFill (ColourGradient (theme->glassTop.withAlpha (0.97f), 0.0f, 0.0f, theme->glassBottom.withAlpha (0.97f), 0.0f, r.getHeight(), false));
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (theme->accent.withAlpha (0.6f));
    g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.0f);

    g.setColour (theme->accent);
    Fonts::drawTracked (g, "LESSON DOCS", { 16.0f, 10.0f, 300.0f, 26.0f }, Fonts::display (10.0f), 0.24f, Justification::centredLeft);
    g.setColour (theme->inkDim);
    g.setFont (Fonts::mono (11.0f));
    g.drawText ("scroll for more", Rectangle<float> (0.0f, 10.0f, r.getWidth() - 100.0f, 26.0f), Justification::centredRight, false);
}

// ---------------------------------------------------------------- About

AboutOverlay::AboutOverlay()
{
    for (auto* link : { &splitStems, &scribeSim, &soundCloud })
    {
        link->setFont (Fonts::mono (15.0f), false, Justification::centredLeft);
        addAndMakeVisible (link);
    }
    closeButton.getProperties().set ("compact", true);
    closeButton.getProperties().set ("fontSize", 8.0f);
    closeButton.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (closeButton);
}

void AboutOverlay::setTheme (const Theme& t)
{
    theme = &t;
    for (auto* link : { &splitStems, &scribeSim, &soundCloud })
        link->setColour (HyperlinkButton::textColourId, t.accent);
    repaint();
}

Rectangle<int> AboutOverlay::card() const
{
    return getLocalBounds().withSizeKeepingCentre (600, 430);
}

void AboutOverlay::resized()
{
    const auto c = card();
    int y = c.getY() + 262;
    for (auto* link : { &splitStems, &scribeSim, &soundCloud })
    {
        link->setBounds (c.getX() + 40, y, 300, 22);
        y += 24;
    }
    closeButton.setBounds (c.getRight() - 96, c.getY() + 18, 76, 26);
}

void AboutOverlay::mouseDown (const MouseEvent& e)
{
    if (! card().contains (e.getPosition()) && onClose)
        onClose();
}

void AboutOverlay::paint (Graphics& g)
{
    const auto& th = *theme;
    g.fillAll (Colours::black.withAlpha (0.55f));

    const auto c = card().toFloat();
    g.setColour (Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (c.translated (0.0f, 6.0f), 14.0f);
    g.setGradientFill (ColourGradient (th.plateTop, 0.0f, c.getY(), th.plateBottom, 0.0f, c.getBottom(), false));
    g.fillRoundedRectangle (c, 14.0f);
    g.setColour (Colours::white.withAlpha (0.25f));
    g.drawRoundedRectangle (c.reduced (0.5f), 14.0f, 1.0f);

    drawNeptuneEmblem (g, { c.getX() + 78.0f, c.getY() + 86.0f }, 30.0f, th);

    g.setColour (th.title);
    Fonts::drawTracked (g, "NEPTUNE PRECISION AUDIOWARE", { c.getX() + 140.0f, c.getY() + 58.0f, 440.0f, 22.0f },
                        Fonts::display (15.0f), 0.14f, Justification::centredLeft);
    g.setColour (th.inkDim);
    Fonts::drawTracked (g, "PLANET NEPTUNE ENTERPRISES", { c.getX() + 140.0f, c.getY() + 84.0f, 440.0f, 14.0f },
                        Fonts::display (8.5f), 0.26f, Justification::centredLeft);
    g.setColour (th.ink);
    g.setFont (Fonts::mono (14.0f));
    g.drawText ("SynchroComp 5000  -  version " + String (JucePlugin_VersionString) + " beta",
                Rectangle<float> (c.getX() + 140.0f, c.getY() + 102.0f, 440.0f, 18.0f), Justification::centredLeft, false);

    g.setColour (th.ink);
    g.setFont (Fonts::mono (13.5f));
    g.drawFittedText ("Neptune Precision AudioWare is the independent studio label of an app builder and author "
                      "with more than 25 years behind the desk in music production and mastering. "
                      "SynchroComp 5000 brings that ear for tempo, punch and translation to a feedback-FET "
                      "compressor built to teach as well as to mix.",
                      Rectangle<float> (c.getX() + 40.0f, c.getY() + 146.0f, c.getWidth() - 80.0f, 100.0f).toNearestInt(),
                      Justification::topLeft, 6, 1.0f);

    // Diagnostics strip
    const auto strip = Rectangle<float> (c.getX() + 20.0f, c.getBottom() - 52.0f, c.getWidth() - 40.0f, 34.0f);
    g.setGradientFill (ColourGradient (th.glassTop, 0.0f, strip.getY(), th.glassBottom, 0.0f, strip.getBottom(), false));
    g.fillRoundedRectangle (strip, 6.0f);
    g.setColour (th.accent);
    g.setFont (Fonts::mono (12.5f));
    g.drawText (diagnostics, strip.reduced (12.0f, 0.0f), Justification::centredLeft, true);
}
