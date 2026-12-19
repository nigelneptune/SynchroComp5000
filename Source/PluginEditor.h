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
    ChoiceGroup atkFeelGroup, relFeelGroup;       // Straight / Triplet / Dotted, separate from the grid knob
    ToggleKey atkSyncKey, relSyncKey, scListenKey;
    juce::ComboBox presetBox;

    GrMeter vu;
    LedMeter inMeter  { "SRC", "HOT", -1.0f },    // source peak before the Input knob
             outMeter { "OUT", "CLIP", 0.0f };
    GrTraceView trace;
    StudioReadout studioReadout;
    LessonPanel lessonPanel;
    juce::Label timingNote;

    bool lecturerShown = false;
    int atkFeelShown = -1, relFeelShown = -1;
    std::array<GrPoint, 1024> pointScratch;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SynchroCompEditor)
};
