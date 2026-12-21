#pragma once

#include "PluginProcessor.h"
#include "gui/Controls.h"
#include "gui/Faceplate.h"
#include "gui/GrMeter.h"
#include "gui/GrTraceView.h"
#include "gui/LessonPanel.h"
#include "gui/LoopLabView.h"
#include "gui/HeaderWidgets.h"
#include "gui/Overlays.h"
#include "gui/Layout.h"

class SynchroCompEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SynchroCompEditor (SynchroCompProcessor&);
    ~SynchroCompEditor() override;

    void paint (juce::Graphics&) override {}
    void resized() override;

private:
    // The panel background: right-click anywhere on the plate opens the utility menu
    struct Content : public juce::Component
    {
        std::function<void()> onPopup;
        void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu() && onPopup) onPopup(); }
    };

    void timerCallback() override;
    void applyTheme();
    void layoutContent();
    void showUtilityMenu (juce::Component* target);
    void showAbout();
    void openDocs (int lesson);
    void setUiScale (double scale);
    void updateDisplayView();
    int currentSkin() const;

    SynchroCompProcessor& proc;
    NeptuneLookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 500 };

    // Everything is laid out in the 1260 x 790 logical space inside `content`,
    // which is scaled as a whole when the window is resized.
    Content content;
    Faceplate faceplate;
    BpmLcd bpmLcd;
    StatusLamp statusLamp;
    MenuButton menuButton;
    juce::TextButton lecturerButton { "LECTURER\nMODE" };
    juce::TextButton slotA { "A" }, slotB { "B" }, copySlot { "A>B" };
    juce::Label subtitle;

    Knob inputKnob, thresholdKnob, outputKnob, mixKnob;
    Knob attackKnob, holdKnob, releaseKnob, detKnob;
    Knob hpfKnob, lpfKnob, linkKnob;
    Knob driveKnob, satMixKnob;
    Knob bitsKnob, rateKnob, toneKnob, crushMixKnob;

    ChoiceGroup ratioGroup, satModeGroup;
    ChoiceGroup atkFeelGroup, relFeelGroup;       // Straight / Triplet / Dotted, separate from the grid knob
    ToggleKey atkSyncKey, relSyncKey, scListenKey;
    juce::ComboBox presetBox;
    juce::TextButton vuGrButton { "GR" }, vuInButton { "IN" };

    GrMeter vu;
    LedMeter inMeter { "SRC" }, outMeter { "OUT" };
    GrTraceView trace;
    StudioReadout studioReadout;
    LessonPanel lessonPanel;
    LoopLabPanel loopLabPanel;
    juce::Label timingNote;

    DocsDrawer docs;
    AboutOverlay about;

    bool lecturerShown = false;
    int skinShown = -1;
    int atkFeelShown = -1, relFeelShown = -1;
    std::array<GrPoint, 1024> pointScratch;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SynchroCompEditor)
};
