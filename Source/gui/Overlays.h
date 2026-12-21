#pragma once

#include "NeptuneLookAndFeel.h"

// Scrollable lesson documentation drawer. Opens over the display glass only,
// so the compressor controls stay visible and usable while reading.
class DocsDrawer : public juce::Component
{
public:
    DocsDrawer();
    void setTheme (const Theme& t);
    void showLesson (int lessonIndex);      // scrolls to that lesson's section (-1 = top)
    void paint (juce::Graphics&) override;
    void resized() override;

    std::function<void()> onClose;

private:
    const Theme* theme = &Theme::lecturerTheme();
    juce::TextEditor text;
    juce::TextButton closeButton { "CLOSE" };
    juce::Array<int> sectionStarts;
};

// Shared Neptune Precision AudioWare About panel
class AboutOverlay : public juce::Component
{
public:
    AboutOverlay();
    void setTheme (const Theme& t);
    void setDiagnostics (const juce::String& d) { diagnostics = d; repaint(); }
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;

    std::function<void()> onClose;

private:
    juce::Rectangle<int> card() const;
    const Theme* theme = &Theme::studio();
    juce::String diagnostics;
    juce::HyperlinkButton splitStems { "www.splitstems.com", juce::URL ("https://www.splitstems.com") };
    juce::HyperlinkButton scribeSim  { "www.scribesim.co.uk", juce::URL ("https://www.scribesim.co.uk") };
    juce::HyperlinkButton soundCloud { "soundcloud.com/nigelneptune", juce::URL ("https://soundcloud.com/nigelneptune") };
    juce::TextButton closeButton { "CLOSE" };
};

// Planet-with-ring emblem, tinted to the active skin (used in the header and About)
void drawNeptuneEmblem (juce::Graphics&, juce::Point<float> centre, float radius, const Theme&);
