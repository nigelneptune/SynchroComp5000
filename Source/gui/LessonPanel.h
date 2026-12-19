#pragma once

#include "Controls.h"

class SynchroCompProcessor;

// Lecturer mode: 4 guided lessons, Compressed / Dry / Delta listen buttons,
// and a standing ear/speaker-safety warning about hot sample-pack sources.
class LessonPanel : public juce::Component
{
public:
    explicit LessonPanel (SynchroCompProcessor&);
    void setTheme (const Theme& t) { theme = &t; repaint(); }
    void setActiveLesson (int index);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    SynchroCompProcessor& processor;
    const Theme* theme = &Theme::lecturerTheme();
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
