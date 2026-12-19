#include "LessonPanel.h"
#include "../PluginProcessor.h"
#include "../presets/LessonPresets.h"

using namespace juce;

LessonPanel::LessonPanel (SynchroCompProcessor& p)
    : processor (p),
      listen (*p.apvts.getParameter (IDs::listen), Tables::listenNames, false, false, { 128, 82, 92 }, 6)
{
    const auto& lessons = getLessons();
    for (int i = 0; i < (int) lessons.size(); ++i)
    {
        auto* b = lessonButtons.add (new TextButton ("0" + String (i + 1) + " " + String (lessons[(size_t) i].name).toUpperCase()));
        b->getProperties().set ("fontSize", 7.5f);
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
        lessonButtons[i]->setBounds ((i % 2) * (colW + 6), 20 + (i / 2) * 46, colW, 40);

    listen.setBounds (0, 136, getWidth(), 32);
}

void LessonPanel::paint (Graphics& g)
{
    g.setColour (theme->inkDim);
    g.setFont (Fonts::mono (10.0f).withExtraKerningFactor (0.16f));
    g.drawText ("LESSONS", Rectangle<int> (0, 0, getWidth(), 14), Justification::centredLeft, false);
    g.drawText ("LISTEN", Rectangle<int> (0, 116, getWidth(), 14), Justification::centredLeft, false);

    const auto& lessons = getLessons();
    const String hint = isPositiveAndBelow (active, (int) lessons.size())
                            ? String (lessons[(size_t) active].hint)
                            : String ("Pick a lesson to load its settings, then watch the dip land on the beat grid.");
    g.setColour (theme->ink);
    g.setFont (Fonts::mono (11.5f));
    g.drawFittedText (hint, Rectangle<int> (0, 176, getWidth(), 46), Justification::topLeft, 3, 1.0f);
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
