#include "NeptuneLookAndFeel.h"

using namespace juce;

NeptuneLookAndFeel::NeptuneLookAndFeel()
{
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
}

void NeptuneLookAndFeel::drawLed (Graphics& g, Point<float> c, float r, bool on, Colour accent)
{
    if (on)
    {
        for (int i = 3; i >= 1; --i)
        {
            g.setColour (accent.withAlpha (0.12f));
            g.fillEllipse (Rectangle<float> (r * 2.0f + i * 3.0f, r * 2.0f + i * 3.0f).withCentre (c));
        }
        g.setColour (accent);
        g.fillEllipse (Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c));
        g.setColour (Colours::white.withAlpha (0.6f));
        g.fillEllipse (Rectangle<float> (r * 0.8f, r * 0.8f).withCentre (c.translated (-r * 0.3f, -r * 0.3f)));
    }
    else
    {
        g.setColour (Colour (0xff262c3a));
        g.fillEllipse (Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c));
        g.setColour (Colours::black.withAlpha (0.6f));
        g.drawEllipse (Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c), 1.0f);
    }
}

void NeptuneLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int width, int height, float pos,
                                           float startAngle, float endAngle, Slider&)
{
    const auto& th = *theme;
    const float size = (float) jmin (width, height);
    const auto bounds = Rectangle<float> (size, size).withCentre (Rectangle<int> (x, y, width, height).toFloat().getCentre());
    const auto c = bounds.getCentre();
    const float unit = size / 100.0f;               // the mockup's 0..100 knob space
    const float angle = startAngle + pos * (endAngle - startAngle);

    auto pointAt = [c] (float radius, float a) { return c.getPointOnCircumference (radius, a); };

    // Tick marks
    g.setColour (th.ink.withAlpha (0.6f));
    for (int i = 0; i <= 10; ++i)
    {
        const float a = startAngle + (endAngle - startAngle) * (float) i / 10.0f;
        g.drawLine (Line<float> (pointAt (48.0f * unit, a), pointAt ((i % 5 == 0 ? 53.0f : 51.0f) * unit, a)), 1.8f * unit);
    }

    // Track + glowing value arc
    const float ringR = 42.0f * unit, stroke = 6.0f * unit;
    Path track;
    track.addCentredArc (c.x, c.y, ringR, ringR, 0.0f, startAngle, endAngle, true);
    g.setColour (Colours::black.withAlpha (0.45f));
    g.strokePath (track, PathStrokeType (stroke, PathStrokeType::curved, PathStrokeType::rounded));

    if (pos > 0.002f)
    {
        Path arc;
        arc.addCentredArc (c.x, c.y, ringR, ringR, 0.0f, startAngle, angle, true);
        g.setColour (th.accent.withAlpha (0.25f));
        g.strokePath (arc, PathStrokeType (stroke * 2.0f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (th.accent);
        g.strokePath (arc, PathStrokeType (stroke, PathStrokeType::curved, PathStrokeType::rounded));
    }

    // Drop shadow under the cap
    const float capR = 29.0f * unit;
    for (int i = 4; i >= 1; --i)
    {
        g.setColour (Colours::black.withAlpha (0.10f));
        g.fillEllipse (Rectangle<float> ((capR + i * 1.5f) * 2.0f, (capR + i * 1.5f) * 2.0f).withCentre (c.translated (0.0f, 3.0f * unit)));
    }

    // Machined aluminium cap: base gradient plus radial "lathe" highlights
    const auto cap = Rectangle<float> (capR * 2.0f, capR * 2.0f).withCentre (c);
    g.setGradientFill (ColourGradient (Colour (0xffeef1f6), cap.getX(), cap.getY(), Colour (0xff8d96a8), cap.getRight(), cap.getBottom(), false));
    g.fillEllipse (cap);

    for (int i = 0; i < 90; ++i)
    {
        const float a = MathConstants<float>::twoPi * (float) i / 90.0f;
        const float lobe = std::pow (std::cos (2.0f * (a - 0.35f)), 2.0f);
        g.setColour (Colours::white.withAlpha (0.04f + 0.16f * lobe));
        g.drawLine (Line<float> (c, pointAt (capR, a)), 1.6f * unit);
    }

    g.setColour (Colours::black.withAlpha (0.35f));
    g.drawEllipse (cap, 1.5f * unit);

    // Inner dish
    const auto dish = cap.reduced (capR * 0.34f);
    g.setGradientFill (ColourGradient (Colour (0xfffbfcfe), dish.getX() + dish.getWidth() * 0.35f, dish.getY() + dish.getHeight() * 0.3f,
                                       Colour (0xff98a0b0), dish.getRight(), dish.getBottom(), true));
    g.fillEllipse (dish);
    g.setColour (Colours::white.withAlpha (0.7f));
    g.drawEllipse (dish.translated (0.0f, 0.5f), 0.8f);

    // Pointer
    const float pr0 = capR * 0.38f, pr1 = capR * 0.9f;
    g.setColour (Colour (0xff161b27));
    g.drawLine (Line<float> (pointAt (pr0, angle), pointAt (pr1, angle)), 3.0f * unit * 1.1f);
}

void NeptuneLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool isHighlighted, bool isDown)
{
    const bool ledAbove = (bool) b.getProperties()["ledAbove"];
    const bool on = b.getToggleState();
    auto r = b.getLocalBounds().toFloat();
    auto body = ledAbove ? r.withTrimmedTop (13.0f) : r;
    body = body.withTrimmedBottom (2.0f);

    const bool pressed = on || isDown;

    if (! pressed)
    {
        g.setColour (Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (body.translated (0.0f, 3.0f).expanded (0.5f), 4.0f);
        g.setColour (Colour (0xff4c5466));
        g.fillRoundedRectangle (body.translated (0.0f, 2.0f), 4.0f);
    }

    const auto top = pressed ? Colour (0xffc3c9d5) : Colour (0xfff4f6fa);
    const auto bottom = pressed ? Colour (0xffe8ebf1) : Colour (0xffb5bccb);
    g.setGradientFill (ColourGradient (top, 0.0f, body.getY(), bottom, 0.0f, body.getBottom(), false));
    g.fillRoundedRectangle (body, 4.0f);

    if (pressed)
    {
        g.setColour (Colours::black.withAlpha (0.25f));
        g.drawRoundedRectangle (body.reduced (0.5f), 4.0f, 1.0f);
    }
    else
    {
        g.setColour (Colours::white.withAlpha (0.8f));
        g.drawLine (body.getX() + 3.0f, body.getY() + 0.8f, body.getRight() - 3.0f, body.getY() + 0.8f, 1.0f);
    }

    if (isHighlighted && ! isDown)
    {
        g.setColour (Colours::white.withAlpha (0.15f));
        g.fillRoundedRectangle (body, 4.0f);
    }

    if (b.hasKeyboardFocus (true))
    {
        g.setColour (Colours::white);
        g.drawRoundedRectangle (body.expanded (2.0f), 5.0f, 1.5f);
    }

    const auto ledCentre = ledAbove ? Point<float> (r.getCentreX(), 5.0f)
                                    : Point<float> (body.getX() + 13.0f, body.getCentreY());
    drawLed (g, ledCentre, 4.0f, on, theme->accent);
}

void NeptuneLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    const bool ledAbove = (bool) b.getProperties()["ledAbove"];
    auto r = b.getLocalBounds().toFloat();
    auto body = (ledAbove ? r.withTrimmedTop (13.0f) : r.withTrimmedLeft (22.0f)).withTrimmedBottom (2.0f).reduced (3.0f, 1.0f);

    const float fontSize = (float) b.getProperties().getWithDefault ("fontSize", 8.5f);
    g.setColour (Colour (0xff141a2b));
    g.setFont (Fonts::display (fontSize).withExtraKerningFactor (0.06f));
    g.drawFittedText (b.getButtonText(), body.toNearestInt(), ledAbove ? Justification::centred : Justification::centredLeft, 2, 0.9f);
}
