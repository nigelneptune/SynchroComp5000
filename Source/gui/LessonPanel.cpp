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
    constexpr int viewY = 0, viewH = 24;
    constexpr int lessonsY = 48, lessonH = 30, lessonGap = 5;
    constexpr int listenLabelY = 120, listenY = 136, listenH = 30;
    constexpr int hintY = 174;
}

LessonPanel::LessonPanel (SynchroCompProcessor& p)
    : processor (p),
      listen (*p.apvts.getParameter (IDs::listen), Tables::listenNames, false, false, { 128, 82, 92 }, 6)
{
    for (auto* b : { &traceButton, &loopButton, &docsButton })
    {
        b->getProperties().set ("compact", true);
        b->getProperties().set ("fontSize", 7.5f);
        addAndMakeVisible (b);
    }
    traceButton.setTooltip ("Show the gain-reduction trace on the beat grid");
    loopButton.setTooltip ("Show the Loop Lab: load a loop, set L / R, see attack and release on every hit");
    docsButton.setTooltip ("Open the scrollable lesson notes");
    traceButton.onClick = [this] { setLabView (false); if (onViewChange) onViewChange (false); };
    loopButton.onClick  = [this] { setLabView (true);  if (onViewChange) onViewChange (true); };
    docsButton.onClick  = [this] { if (onOpenDocs) onOpenDocs (active); };

    for (int i = 0; i < Presets::numLessons; ++i)
    {
        auto* b = lessonButtons.add (new TextButton ("0" + String (i + 1) + " " + String (lessonPreset (i).name).toUpperCase()));
        b->getProperties().set ("fontSize", 7.5f);
        b->setTooltip ("Loads the lesson settings. Check the SIGNAL lamp: pull clip / pre-gain down if it shows HOT.");
        b->onClick = [this, i] { processor.applyLesson (i); setActiveLesson (i); };
        addAndMakeVisible (b);
    }

    listen.setFontSize (7.5f);
    addAndMakeVisible (listen);
}

void LessonPanel::setLabView (bool loopLab)
{
    traceButton.setToggleState (! loopLab, dontSendNotification);
    loopButton.setToggleState (loopLab, dontSendNotification);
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
    traceButton.setBounds (0, viewY, 84, viewH);
    loopButton.setBounds (88, viewY, 84, viewH);
    docsButton.setBounds (getWidth() - 110, viewY, 110, viewH);

    const int colW = (getWidth() - 6) / 2;
    for (int i = 0; i < lessonButtons.size(); ++i)
        lessonButtons[i]->setBounds ((i % 2) * (colW + 6), lessonsY + (i / 2) * (lessonH + lessonGap), colW, lessonH);

    listen.setBounds (0, listenY, getWidth(), listenH);
}

void LessonPanel::paint (Graphics& g)
{
    g.setColour (theme->inkDim);
    g.setFont (Fonts::mono (10.0f).withExtraKerningFactor (0.16f));
    g.drawText ("LESSONS", Rectangle<int> (0, lessonsY - 14, getWidth(), 12), Justification::centredLeft, false);
    g.drawText ("LISTEN  (DELTA = WHAT THE FET REMOVES)", Rectangle<int> (0, listenLabelY, getWidth(), 14), Justification::centredLeft, false);

    const String hint = isPositiveAndBelow (active, Presets::numLessons)
                            ? String (lessonPreset (active).hint)
                            : String ("Pick a lesson to load its settings, then watch the dip land on the beat grid. "
                                      "LESSON DOCS has the full notes.");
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
