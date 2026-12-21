#pragma once

#include "Theme.h"
#include "Layout.h"

// Everything static: rack ears, brushed plate, screws, header branding, panel
// recesses and engraved titles, the display glass. Rendered once into a cached
// image (setBufferedToImage) and only redrawn on theme change or resize.
class Faceplate : public juce::Component
{
public:
    Faceplate();
    void setTheme (const Theme& t) { theme = &t; repaint(); }
    void paint (juce::Graphics&) override;

private:
    void paintEar (juce::Graphics&, juce::Rectangle<float>);
    void paintPlate (juce::Graphics&);
    void paintHeader (juce::Graphics&);
    void paintPanel (juce::Graphics&, juce::Rectangle<int>, const juce::String& title);
    void paintScrew (juce::Graphics&, juce::Point<float>, float rotation);

    const Theme* theme = &Theme::studio();
};

// Dark-glass BPM readout in the header
class BpmLcd : public juce::Component
{
public:
    void setTheme (const Theme& t) { theme = &t; repaint(); }
    void setTempo (float newBpm, int tempoSource);   // 0 internal, 1 host, 2 Loop Lab
    void paint (juce::Graphics&) override;

private:
    const Theme* theme = &Theme::studio();
    float bpm = 120.0f;
    int source = 0;
};
