#pragma once

#include "PluginProcessor.h"
#include "gui/Controls.h"
#include "gui/Faceplate.h"
#include "gui/GrMeter.h"
#include "gui/GrTraceView.h"
#include "gui/LessonPanel.h"
#include "gui/Layout.h"

class SynchroCompEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SynchroCompEditor (SynchroCompProcessor&);
    ~SynchroCompEditor() override;

    void paint (juce::Graphics&) override {}
    void resized() override;

private:
    void timerCallback() override;
    void applyTheme (bool lecturer);
    void layoutContent();

    SynchroCompProcessor& proc;
    NeptuneLookAndFeel lnf;

    // Everything is laid out in the 1260 x 790 logical space inside `content`,
    // which is scaled as a whole when the window is resized.
    juce::Component content;
    Faceplate faceplate;
    BpmLcd bpmLcd;
    juce::TextButton lecturerButton { "LECTURER\nMODE" };

    Knob inputKnob, outputKnob, mixKnob;
    Knob attackKnob, holdKnob, releaseKnob, detKnob;
    Knob hpfKnob, lpfKnob, linkKnob;
    Knob driveKnob, satMixKnob;
    Knob bitsKnob, rateKnob, toneKnob, crushMixKnob;

    ChoiceGroup ratioGroup, satModeGroup;
    ToggleKey atkSyncKey, relSyncKey, scListenKey;

    GrMeter vu;
    LedMeter inMeter { "IN" }, outMeter { "OUT" };
    GrTraceView trace;
    StudioReadout studioReadout;
    LessonPanel lessonPanel;
    juce::Label timingNote;

    bool lecturerShown = false;
    std::array<GrPoint, 1024> pointScratch;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SynchroCompEditor)
};
