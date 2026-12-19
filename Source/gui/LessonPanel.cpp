#include "LessonPanel.h"
#include "../PluginProcessor.h"
#include "../presets/FactoryPresets.h"

using namespace juce;

namespace
{
    const FactoryPreset& lessonPreset (int lesson)
    {
        return getFactoryPresets()[(size_t) (Presets::firstLesson + lesson)];
    }

    // Panel layout (320 x 224)
    constexpr int warnY = 0, warnH = 44;
    constexpr int lessonsY = 50, lessonH = 30, lessonGap = 5;
    constexpr int listenLabelY = 122, listenY = 138, listenH = 30;
    constexpr int hintY = 176;
}

LessonPanel::LessonPanel (SynchroCompProcessor& p)
    : processor (p),
      listen (*p.apvts.getParameter (IDs::listen), Tables::listenNames, false, false, { 128, 82, 92 }, 6)
{
    for (int i = 0; i < Presets::numLessons; ++i)
    {
        auto* b = lessonButtons.add (new TextButton ("0" + String (i + 1) + " " + String (lessonPreset (i).name).toUpperCase()));
        b->getProperties().set ("fontSize", 7.5f);
        b->setTooltip ("Pull your clip / pre-gain down before loading a lesson.");
        b->onClick = [this, i] { processor.applyLesson (i); setActiveLesson (i); };
        addAndMakeVisible (b);
    }

    listen.setFontSize (7.5f);
    addAndMakeVisible (listen);
}

void LessonPanel::setActiveLesson (int index)
{
    if (index == active)
        return;
    active = index;
    for (int i = 0; i < lessonButtons.size(); ++i)
        lessonButtons[i]->setToggleState (i == active, dontSendNotification);
    repaint();
}

void LessonPanel::resized()
{
    const int colW = (getWidth() - 6) / 2;
    for (int i = 0; i < lessonButtons.size(); ++i)
        lessonButtons[i]->setBounds ((i % 2) * (colW + 6), lessonsY + (i / 2) * (lessonH + lessonGap), colW, lessonH);

    listen.setBounds (0, listenY, getWidth(), listenH);
}

void LessonPanel::paint (Graphics& g)
{
    // ---- Ear / speaker safety banner (always visible in Lecturer mode)
    const auto warn = Rectangle<float> (0.0f, (float) warnY, (float) getWidth(), (float) warnH);
    const auto amber = Colour (0xffffb020);
    g.setColour (Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (warn, 5.0f);
    g.setColour (amber);
    g.drawRoundedRectangle (warn.reduced (0.5f), 5.0f, 1.2f);

    // Warning triangle
    const float tx = warn.getX() + 18.0f, ty = warn.getCentreY();
    Path tri;
    tri.addTriangle (tx, ty - 11.0f, tx - 12.0f, ty + 9.0f, tx + 12.0f, ty + 9.0f);
    g.setColour (amber);
    g.fillPath (tri);
    g.setColour (Colours::black);
    g.setFont (Fonts::display (12.0f));
    g.drawText ("!", Rectangle<float> (tx - 6.0f, ty - 6.0f, 12.0f, 14.0f), Justification::centred, false);

    const auto textArea = warn.withTrimmedLeft (36.0f).reduced (4.0f, 3.0f);
    g.setColour (amber);
    g.setFont (Fonts::display (7.5f).withExtraKerningFactor (0.1f));
    g.drawText ("PROTECT EARS + SPEAKERS", textArea.withHeight (12.0f), Justification::centredLeft, false);
    g.setColour (theme->ink);
    g.setFont (Fonts::mono (10.5f));
    g.drawFittedText ("Sample-pack loops are often slammed hot. Pull CLIP / PRE-GAIN down ~12 dB (not just the fader) before loading a lesson.",
                      textArea.withTrimmedTop (12.0f).toNearestInt(), Justification::topLeft, 2, 1.0f);

    // ---- Section labels
    g.setColour (theme->inkDim);
    g.setFont (Fonts::mono (10.0f).withExtraKerningFactor (0.16f));
    g.drawText ("LESSONS", Rectangle<int> (0, lessonsY - 14, getWidth(), 12), Justification::centredLeft, false);
    g.drawText ("LISTEN", Rectangle<int> (0, listenLabelY, getWidth(), 14), Justification::centredLeft, false);

    // ---- Hint for the active lesson
    const String hint = isPositiveAndBelow (active, Presets::numLessons)
                            ? String (lessonPreset (active).hint)
                            : String ("Pick a lesson to load its settings, then watch the dip land on the beat grid. Watch the IN meter's HOT light.");
    g.setColour (theme->ink);
    g.setFont (Fonts::mono (11.0f));
    g.drawFittedText (hint, Rectangle<int> (0, hintY, getWidth(), getHeight() - hintY), Justification::topLeft, 4, 1.0f);
}

// ---------------------------------------------------------------- Studio readout

void StudioReadout::setValues (float grDb, std::array<Row, 4> newRows)
{
    const bool changed = std::abs (grDb - gr) > 0.05f
                      || std::any_of (rows.begin(), rows.end(), [&, i = 0] (const Row& r) mutable
                         { const auto& n = newRows[(size_t) i++]; return r.key != n.key || r.value != n.value; });
    gr = grDb;
    rows = std::move (newRows);
    if (changed)
        repaint();
}

void StudioReadout::paint (Graphics& g)
{
    const auto& th = *theme;
    g.setColour (th.inkDim);
    g.setFont (Fonts::mono (10.0f).withExtraKerningFactor (0.16f));
    g.drawText ("GAIN REDUCTION", Rectangle<int> (0, 0, getWidth(), 14), Justification::centredLeft, false);

    const String grText = (gr > 0.05f ? "-" : "") + String (gr, 1) + " dB";
    g.setFont (Fonts::mono (42.0f));
    g.setColour (th.accent.withAlpha (0.25f));
    g.drawText (grText, Rectangle<int> (1, 21, getWidth(), 46), Justification::centredLeft, false);
    g.setColour (th.accent);
    g.drawText (grText, Rectangle<int> (0, 20, getWidth(), 46), Justification::centredLeft, false);

    const int colW = (getWidth() - 12) / 2;
    for (int i = 0; i < 4; ++i)
    {
        const int x = (i % 2) * (colW + 12);
        const int y = 84 + (i / 2) * 42;
        g.setColour (th.inkDim);
        g.setFont (Fonts::mono (9.5f).withExtraKerningFactor (0.16f));
        g.drawText (rows[(size_t) i].key, Rectangle<int> (x, y, colW, 12), Justification::centredLeft, false);
        g.setColour (th.ink);
        g.setFont (Fonts::mono (12.5f));
        g.drawText (rows[(size_t) i].value, Rectangle<int> (x, y + 15, colW, 16), Justification::centredLeft, true);
    }
}
