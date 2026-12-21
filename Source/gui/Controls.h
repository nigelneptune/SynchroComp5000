#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "NeptuneLookAndFeel.h"

// Labelled rotary knob with an LCD readout underneath.
// An optional alternate parameter shares the same spot (sync division vs free ms);
// setShowAlternate() swaps which one is visible and editable.
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& state, const juce::String& labelText, const juce::String& paramId,
          int knobSize, const juce::String& altParamId = {})
        : label (labelText.toUpperCase()), size (knobSize)
    {
        setup (main);
        mainAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, paramId, main);

        if (altParamId.isNotEmpty())
        {
            setup (alt);
            altAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, altParamId, alt);
            alt.setVisible (false);
        }
    }

    void setShowAlternate (bool shouldShow)
    {
        if (altAttachment == nullptr || shouldShow == showingAlt)
            return;
        showingAlt = shouldShow;
        main.setVisible (! showingAlt);
        alt.setVisible (showingAlt);
        repaint();
    }

    void setTooltip (const juce::String& tip) { main.setTooltip (tip); alt.setTooltip (tip); }

    // Optional: rewrites the alternate (sync) readout, e.g. "1/16" -> "1/16 T"
    std::function<juce::String (const juce::String&)> altDecorate;

    int getBoxWidth() const
    {
        int longest = 0;
        for (auto& line : juce::StringArray::fromLines (label))
            longest = juce::jmax (longest, line.length());
        return juce::jmax (size + 12, 64, (int) std::ceil (longest * 8.6f));
    }
    int extraLabelHeight() const { return label.containsChar ('\n') ? 11 : 0; }   // two-line labels
    int getBoxHeight() const { return size + 46 + extraLabelHeight(); }

    void resized() override
    {
        auto knobArea = juce::Rectangle<int> (size, size).withCentre ({ getWidth() / 2, 15 + extraLabelHeight() + size / 2 });
        main.setBounds (knobArea);
        alt.setBounds (knobArea);
    }

    void paint (juce::Graphics& g) override
    {
        auto* lnf = dynamic_cast<NeptuneLookAndFeel*> (&getLookAndFeel());
        const auto& th = lnf != nullptr ? lnf->getTheme() : Theme::studio();

        g.setColour (th.ink);
        const auto lines = juce::StringArray::fromLines (label);
        for (int i = 0; i < lines.size(); ++i)
            Fonts::drawTracked (g, lines[i], { 0.0f, 11.0f * (float) i, (float) getWidth(), 11.0f }, Fonts::display (8.5f), 0.1f, juce::Justification::centred);

        auto& active = showingAlt ? alt : main;
        auto text = active.getTextFromValue (active.getValue());
        if (showingAlt && altDecorate != nullptr)
            text = altDecorate (text);
        auto box = juce::Rectangle<float> (juce::jmax (54.0f, (float) getWidth() - 8.0f), 18.0f)
                       .withCentre ({ getWidth() * 0.5f, (float) (21 + extraLabelHeight() + size + 9) });
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (box, 3.0f);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawRoundedRectangle (box.reduced (0.5f), 3.0f, 1.0f);
        g.setColour (th.accent);
        g.setFont (Fonts::mono (12.5f));
        g.drawText (text, box, juce::Justification::centred, false);
    }

private:
    void setup (juce::Slider& s)
    {
        s.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        s.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        s.setMouseDragSensitivity (220);
        s.setPopupDisplayEnabled (false, false, nullptr);
        s.setTitle (label);
        s.onValueChange = [this] { repaint(); };
        addAndMakeVisible (s);
    }

    juce::String label;
    int size;
    juce::Slider main, alt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mainAttachment, altAttachment;
    bool showingAlt = false;
};

// Radio row/column of hardware buttons bound to a choice parameter.
class ChoiceGroup : public juce::Component
{
public:
    ChoiceGroup (juce::RangedAudioParameter& param, const juce::StringArray& labels, bool vertical, bool ledAbove,
                 std::vector<int> widths = {}, int gapPx = 6)
        : isVertical (vertical), itemWidths (std::move (widths)), gap (gapPx),
          attachment (param, [this] (float v) { setSelected ((int) std::lround (v)); })
    {
        for (int i = 0; i < labels.size(); ++i)
        {
            auto* b = buttons.add (new juce::TextButton (labels[i].toUpperCase()));
            b->getProperties().set ("ledAbove", ledAbove);
            b->setTitle (param.getName (64) + ": " + labels[i]);
            b->onClick = [this, i] { attachment.setValueAsCompleteGesture ((float) i); };
            addAndMakeVisible (b);
        }
        attachment.sendInitialUpdate();
    }

    void setFontSize (float s)
    {
        for (auto* b : buttons)
            b->getProperties().set ("fontSize", s);
    }

    // Small segmented buttons with no LED (the selected one glows instead)
    void setCompact (bool c)
    {
        for (auto* b : buttons)
            b->getProperties().set ("compact", c);
        repaint();
    }

    void resized() override
    {
        const int n = buttons.size();
        int pos = 0;
        for (int i = 0; i < n; ++i)
        {
            if (isVertical)
            {
                const int h = (getHeight() - gap * (n - 1)) / n;
                buttons[i]->setBounds (0, pos, getWidth(), h);
                pos += h + gap;
            }
            else
            {
                const int w = i < (int) itemWidths.size() ? itemWidths[(size_t) i] : (getWidth() - gap * (n - 1)) / n;
                buttons[i]->setBounds (pos, 0, w, getHeight());
                pos += w + gap;
            }
        }
    }

private:
    void setSelected (int index)
    {
        for (int i = 0; i < buttons.size(); ++i)
            buttons[i]->setToggleState (i == index, juce::dontSendNotification);
    }

    bool isVertical;
    std::vector<int> itemWidths;
    int gap;
    juce::OwnedArray<juce::TextButton> buttons;
    juce::ParameterAttachment attachment;
};

// Bool parameter as a latching hardware button
class ToggleKey : public juce::TextButton
{
public:
    ToggleKey (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& text)
        : juce::TextButton (text)
    {
        setClickingTogglesState (true);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, paramId, *this);
    }

private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};
