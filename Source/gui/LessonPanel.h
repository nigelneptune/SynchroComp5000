#pragma once

#include "Controls.h"

class SynchroCompProcessor;

// Lecturer mode: display view switch (GR trace / Loop Lab), lesson docs, 4 guided
// lessons and the Compressed / Dry / Delta listen buttons. Hot-source warnings live
// in the header SIGNAL lamp, so nothing here covers controls.
class LessonPanel : public juce::Component
{
public:
    explicit LessonPanel (SynchroCompProcessor&);
    void setTheme (const Theme& t) { theme = &t; repaint(); }
    void setActiveLesson (int index);
    void setLabView (bool loopLab);
    void paint (juce::Graphics&) override;
    void resized() override;

    std::function<void (bool loopLab)> onViewChange;
    std::function<void (int lesson)> onOpenDocs;

private:
    SynchroCompProcessor& processor;
    const Theme* theme = &Theme::lecturerTheme();
    juce::TextButton traceButton { "GR TRACE" }, loopButton { "LOOP LAB" }, docsButton { "LESSON DOCS" };
    juce::OwnedArray<juce::TextButton> lessonButtons;
    ChoiceGroup listen;
    int active = -1;
};

// Studio mode: large GR readout + key settings at a glance.
class StudioReadout : public juce::Component
{
public:
    struct Row { juce::String key, value; };

    StudioReadout() { setInterceptsMouseClicks (false, false); }
    void setTheme (const Theme& t) { theme = &t; repaint(); }
    void setValues (float grDb, std::array<Row, 4> newRows);
    void paint (juce::Graphics&) override;

private:
    const Theme* theme = &Theme::studio();
    float gr = 0.0f;
    std::array<Row, 4> rows;
};
