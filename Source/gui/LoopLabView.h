#pragma once

#include "Controls.h"
#include "../loop/LoopLab.h"

class SynchroCompProcessor;

// Waveform with L/R locators and tinted attack / hold / release overlays tiled on
// every detected hit in the region (falls back to the beat grid for pads).
class LoopWaveView : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    explicit LoopWaveView (SynchroCompProcessor&);
    void setTheme (const Theme& t) { theme = &t; cache = {}; repaint(); }
    void dataChanged() { cache = {}; repaint(); }
    void tick();                               // UI timer: playhead + overlays follow the knobs

    void paint (juce::Graphics&) override;
    void resized() override { cache = {}; }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = none; }
    void mouseMove (const juce::MouseEvent&) override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;

private:
    enum Drag { none, left, right };
    float xForFraction (double f) const { return (float) (f * getWidth()); }
    void renderWaveform();

    SynchroCompProcessor& proc;
    const Theme* theme = &Theme::lecturerTheme();
    juce::Image cache;
    Drag dragging = none;
    int lastPlayhead = -2;
    juce::String lastTimingKey;
};

// Controls row + waveform + Loop Gain fader
class LoopLabPanel : public juce::Component
{
public:
    explicit LoopLabPanel (SynchroCompProcessor&);
    ~LoopLabPanel() override;
    void setTheme (const Theme& t);
    void tick();
    void paint (juce::Graphics&) override;
    void resized() override;

    void chooseFile();

private:
    void refreshFromLab();

    SynchroCompProcessor& proc;
    const Theme* theme = &Theme::lecturerTheme();
    LoopWaveView wave;

    juce::TextButton loadButton { "LOAD" }, learnButton { "LEARN" }, applyButton { "OK" }, undoButton { "UNDO" };
    ToggleKey playKey;
    juce::ComboBox barsBox;
    juce::Slider gainFader;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> gainAttachment;
    std::unique_ptr<juce::FileChooser> chooser;

    juce::String tempoText, learnText;
    float suggestion = 0.0f, previousGain = 0.0f;
    bool hasSuggestion = false, canUndo = false;
};
