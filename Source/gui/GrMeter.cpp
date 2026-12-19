#include "GrMeter.h"

using namespace juce;

namespace
{
    // Drawn in the mockup's 240 x 130 face space; pivot sits below the window
    constexpr float pivotX = 120.0f, pivotY = 150.0f;
    const float marks[] = { 0.0f, 1.0f, 2.0f, 3.0f, 5.0f, 7.0f, 10.0f, 15.0f, 20.0f };
}

float GrMeter::angleFor (float grDb)
{
    const float norm = std::sqrt (jlimit (0.0f, 20.0f, grDb) / 20.0f);
    return degreesToRadians (40.0f - 80.0f * norm);
}

void GrMeter::setGainReduction (float grDb)
{
    // Fast-ish rise, slower fall, like a real meter movement
    const float coef = grDb > shown ? 0.45f : 0.18f;
    const float next = shown + (grDb - shown) * coef;
    if (std::abs (next - shown) > 0.01f)
    {
        shown = next;
        repaint();
    }
}

void GrMeter::paint (Graphics& g)
{
    const auto& th = *theme;
    // Component bounds include a 6 px margin for the bezel and its shadow
    const auto r = getLocalBounds().toFloat().reduced (6.0f);
    const float sx = r.getWidth() / 240.0f, sy = r.getHeight() / 130.0f;
    const auto tf = AffineTransform::scale (sx, sy).translated (r.getX(), r.getY());

    // Bezel
    g.setColour (Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (r.expanded (4.0f).translated (0.0f, 4.0f), 10.0f);
    g.setColour (Colour (0xffc9cfdb));
    g.fillRoundedRectangle (r.expanded (3.0f), 10.0f);
    g.setColour (Colours::black.withAlpha (0.5f));
    g.drawRoundedRectangle (r.expanded (3.5f), 10.0f, 1.0f);

    // Backlit face
    Graphics::ScopedSaveState save (g);
    Path clip;
    clip.addRoundedRectangle (r, 8.0f);
    g.reduceClipRegion (clip);

    ColourGradient face (th.vuCentre, r.getCentreX(), r.getBottom() + 13.0f * sy, th.vuEdge, r.getCentreX(), r.getY() - 40.0f * sy, true);
    face.addColour (0.45, th.vuMid);
    g.setGradientFill (face);
    g.fillRect (r);

    auto polar = [&] (float radius, float deg)
    {
        const float a = degreesToRadians (deg);
        return Point<float> (pivotX + radius * std::sin (a), pivotY - radius * std::cos (a)).transformedBy (tf);
    };

    // Scale arc + red zone (GR beyond 10 dB)
    Path arc, red;
    arc.addCentredArc (pivotX, pivotY, 112.0f, 112.0f, 0.0f, degreesToRadians (-40.0f), degreesToRadians (40.0f), true);
    red.addCentredArc (pivotX, pivotY, 112.0f, 112.0f, 0.0f, degreesToRadians (-40.0f), angleFor (10.0f), true);
    g.setColour (th.vuInk);
    g.strokePath (arc, PathStrokeType (1.5f), tf);
    g.setColour (th.vuRed);
    g.strokePath (red, PathStrokeType (5.0f), tf);

    g.setFont (Fonts::mono (10.0f * sy));
    for (auto m : marks)
    {
        const float deg = radiansToDegrees (angleFor (m));
        g.setColour (th.vuInk);
        g.drawLine (Line<float> (polar (108.0f, deg), polar (116.0f, deg)), 1.6f);
        const auto p = polar (97.0f, deg);
        g.drawText (String ((int) m), Rectangle<float> (24.0f, 12.0f).withCentre (p), Justification::centred, false);
    }

    g.setColour (th.vuInk);
    Fonts::drawTracked (g, "GAIN REDUCTION dB", Rectangle<float> (r.getX(), r.getY() + 84.0f * sy, r.getWidth(), 12.0f), Fonts::display (7.0f), 0.25f, Justification::centred);

    // Needle
    const float deg = radiansToDegrees (angleFor (shown));
    g.setColour (Colours::black.withAlpha (0.2f));
    g.drawLine (Line<float> (polar (0.0f, deg).translated (2.0f, 2.0f), polar (110.0f, deg).translated (2.0f, 2.0f)), 1.8f);
    g.setColour (Colour (0xff14161c));
    g.drawLine (Line<float> (polar (0.0f, deg), polar (110.0f, deg)), 1.8f);

    // Hub cover
    const auto hub = Rectangle<float> (76.0f, 76.0f).withCentre ({ pivotX, pivotY }).transformedBy (tf);
    g.setColour (Colour (0xff14161c));
    g.fillEllipse (hub);
    g.setColour (Colour (0xffc9cfdb));
    Fonts::drawTracked (g, "NPA - FET", Rectangle<float> (r.getX(), r.getY() + 116.0f * sy, r.getWidth(), 10.0f), Fonts::display (6.5f), 0.2f, Justification::centred);

    // Glass sheen
    ColourGradient sheen (Colours::white.withAlpha (0.5f), r.getX(), r.getY(), Colours::white.withAlpha (0.0f),
                          r.getX() + r.getWidth() * 0.35f, r.getY() + r.getHeight() * 0.9f, false);
    g.setGradientFill (sheen);
    g.fillRect (r);
}

// ---------------------------------------------------------------- LED meter

void LedMeter::setLevelDb (float db)
{
    held = db > held ? db : held - 1.5f;   // simple decay
    const int newLit = jlimit (0, 14, roundToInt (14.0f * (held + 40.0f) / 46.0f));

    const bool wasAlerting = latchFrames > 0;
    if (db >= alertDb)
        latchFrames = 75;
    else if (latchFrames > 0)
        --latchFrames;

    if (newLit != lit || wasAlerting != (latchFrames > 0))
    {
        lit = newLit;
        repaint();
    }
}

void LedMeter::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat();

    // Alert lamp (HOT / CLIP)
    const auto lamp = r.withHeight (14.0f).reduced (1.0f, 0.0f);
    const bool on = latchFrames > 0;
    const auto red = Colour (0xffff3b30);
    if (on)
    {
        g.setColour (red.withAlpha (0.35f));
        g.fillRoundedRectangle (lamp.expanded (2.0f), 4.0f);
    }
    g.setColour (on ? red : Colour (0xff2a1416));
    g.fillRoundedRectangle (lamp, 3.0f);
    g.setColour (on ? Colours::white : Colour (0xff6b3a3e));
    g.setFont (Fonts::display (6.5f).withExtraKerningFactor (0.08f));
    g.drawText (alert, lamp, Justification::centred, false);

    const auto body = r.withTrimmedTop (18.0f);
    const auto well = body.withTrimmedBottom (18.0f).withSizeKeepingCentre (20.0f, body.getHeight() - 18.0f);
    g.setColour (Colour (0xff05070d));
    g.fillRoundedRectangle (well, 3.0f);

    const float segH = (well.getHeight() - 8.0f - 13.0f * 2.0f) / 14.0f;
    for (int i = 0; i < 14; ++i)
    {
        const auto seg = Rectangle<float> (12.0f, segH).withCentre ({ well.getCentreX(), well.getBottom() - 4.0f - segH * 0.5f - i * (segH + 2.0f) });
        const bool segOn = i < lit;
        const auto c = i >= 12 ? Colour (0xffff5a4a) : i >= 10 ? Colour (0xffffd24a) : theme->accent;
        if (segOn)
        {
            g.setColour (c.withAlpha (0.3f));
            g.fillRoundedRectangle (seg.expanded (2.0f), 2.0f);
        }
        g.setColour (segOn ? c : Colour (0xff1a1f2c));
        g.fillRoundedRectangle (seg, 1.0f);
    }

    g.setColour (theme->inkDim);
    Fonts::drawTracked (g, label, r.withTop (r.getBottom() - 12.0f), Fonts::display (8.0f), 0.14f, Justification::centred);
}
