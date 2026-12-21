#include "GrMeter.h"
#include <iterator>

using namespace juce;

namespace
{
    // Drawn in a 240 x 130 face space; the pivot sits below the window
    constexpr float pivotX = 120.0f, pivotY = 150.0f, arcR = 112.0f;

    const float grMajor[] = { 0.0f, 1.0f, 2.0f, 3.0f, 5.0f, 7.0f, 10.0f, 15.0f, 20.0f };
    const float grMinor[] = { 0.5f, 1.5f, 2.5f, 4.0f, 6.0f, 8.0f, 9.0f, 12.5f, 17.5f };
    const float inMajor[] = { -30.0f, -20.0f, -10.0f, -5.0f, 0.0f, 3.0f, 6.0f };
    const float inMinor[] = { -25.0f, -15.0f, -7.5f, -2.5f, 1.5f, 4.5f };
}

float GrMeter::angleFor (float v) const
{
    if (mode == grMode)
    {
        const float norm = std::sqrt (jlimit (0.0f, 20.0f, v) / 20.0f);
        return 40.0f - 80.0f * norm;
    }
    const float norm = (jlimit (-30.0f, 6.0f, v) + 30.0f) / 36.0f;
    return -40.0f + 80.0f * norm;
}

void GrMeter::update (float grDb, float inputDb, float thresholdDb, float grPeak, float inPeak)
{
    // Fast-ish rise, slower fall, like a real meter movement
    auto ballistic = [] (float shown, float target, bool risingIsUp)
    {
        const bool rising = risingIsUp ? target > shown : target < shown;
        return shown + (target - shown) * (rising ? 0.45f : 0.18f);
    };

    const float nextGr = ballistic (shownGr, grDb, true);
    const float nextIn = ballistic (shownIn, jmax (-60.0f, inputDb), true);

    const bool changed = std::abs (nextGr - shownGr) > 0.01f || std::abs (nextIn - shownIn) > 0.01f
                      || thresholdDb != thr || grPeak != peakGr || inPeak != peakIn;
    shownGr = nextGr;
    shownIn = nextIn;
    thr = thresholdDb;
    peakGr = grPeak;
    peakIn = inPeak;
    if (changed)
        repaint();
}

void GrMeter::paint (Graphics& g)
{
    const auto& th = *theme;
    // Component bounds include a 6 px margin for the bezel and its shadow
    const auto r = getLocalBounds().toFloat().reduced (6.0f);
    const float sx = r.getWidth() / 240.0f, sy = r.getHeight() / 130.0f;
    const auto tf = AffineTransform::scale (sx, sy).translated (r.getX(), r.getY());

    // ---- Bezel: machined ring with a bright top lip
    g.setColour (Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (r.expanded (4.0f).translated (0.0f, 4.0f), 10.0f);
    g.setGradientFill (ColourGradient (Colour (0xffeef1f6), 0.0f, r.getY() - 4.0f, Colour (0xff7d8596), 0.0f, r.getBottom() + 4.0f, false));
    g.fillRoundedRectangle (r.expanded (4.0f), 10.0f);
    g.setColour (Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (r.expanded (0.5f), 8.5f, 1.2f);

    Graphics::ScopedSaveState save (g);
    Path clip;
    clip.addRoundedRectangle (r, 8.0f);
    g.reduceClipRegion (clip);

    // ---- Backlit face
    ColourGradient face (th.vuCentre, r.getCentreX(), r.getBottom() + 13.0f * sy, th.vuEdge, r.getCentreX(), r.getY() - 40.0f * sy, true);
    face.addColour (0.45, th.vuMid);
    g.setGradientFill (face);
    g.fillRect (r);

    auto polar = [&] (float radius, float deg)
    {
        const float a = degreesToRadians (deg);
        return Point<float> (pivotX + radius * std::sin (a), pivotY - radius * std::cos (a)).transformedBy (tf);
    };

    // ---- Scale: arc, red zone, crisp major + minor ticks
    const bool gr = mode == grMode;
    Path arc, red;
    arc.addCentredArc (pivotX, pivotY, arcR, arcR, 0.0f, degreesToRadians (-40.0f), degreesToRadians (40.0f), true);
    if (gr) red.addCentredArc (pivotX, pivotY, arcR, arcR, 0.0f, degreesToRadians (-40.0f), degreesToRadians (angleFor (10.0f)), true);
    else    red.addCentredArc (pivotX, pivotY, arcR, arcR, 0.0f, degreesToRadians (angleFor (0.0f)), degreesToRadians (40.0f), true);

    g.setColour (th.vuInk);
    g.strokePath (arc, PathStrokeType (1.2f), tf);
    g.setColour (th.vuRed);
    g.strokePath (red, PathStrokeType (4.5f, PathStrokeType::curved, PathStrokeType::butt), tf);

    g.setColour (th.vuInk.withAlpha (0.8f));
    const float* minor = gr ? grMinor : inMinor;
    const size_t numMinor = gr ? std::size (grMinor) : std::size (inMinor);
    const float* major = gr ? grMajor : inMajor;
    const size_t numMajor = gr ? std::size (grMajor) : std::size (inMajor);

    for (size_t k = 0; k < numMinor; ++k)
        g.drawLine (Line<float> (polar (arcR - 3.0f, angleFor (minor[k])), polar (arcR + 3.0f, angleFor (minor[k]))), 0.9f);

    g.setFont (Fonts::mono (10.5f * sy).boldened());
    for (size_t k = 0; k < numMajor; ++k)
    {
        const float m = major[k];
        const float deg = angleFor (m);
        g.setColour (! gr && m > 0.0f ? th.vuRed : th.vuInk);
        g.drawLine (Line<float> (polar (arcR - 5.0f, deg), polar (arcR + 5.0f, deg)), 1.5f);
        const String txt = gr ? String ((int) m) : (m > 0.0f ? "+" : "") + String ((int) m);
        g.drawText (txt, Rectangle<float> (26.0f, 12.0f).withCentre (polar (97.0f, deg)), Justification::centred, false);
    }

    // Threshold marker (IN mode): where compression starts
    if (! gr && thr >= -30.0f && thr <= 6.0f)
    {
        const float deg = angleFor (thr);
        Path tri;
        const auto tip = polar (arcR + 1.0f, deg), base = polar (arcR + 10.0f, deg);
        const auto side = Point<float> (base.y - tip.y, tip.x - base.x) * 0.45f;
        tri.addTriangle (tip, base + side, base - side);
        g.setColour (th.vuRed);
        g.fillPath (tri);
    }

    g.setColour (th.vuInk);
    Fonts::drawTracked (g, gr ? "GAIN REDUCTION dB" : "INPUT DRIVE dBFS  -  THR",
                        Rectangle<float> (r.getX(), r.getY() + 82.0f * sy, r.getWidth(), 12.0f),
                        Fonts::display (6.8f), 0.22f, Justification::centred);

    // ---- Peak hold tick
    {
        const float peak = gr ? peakGr : peakIn;
        if ((gr && peak > 0.05f) || (! gr && peak > -30.0f))
        {
            g.setColour (th.vuRed.withAlpha (0.9f));
            g.drawLine (Line<float> (polar (arcR - 18.0f, angleFor (peak)), polar (arcR - 6.0f, angleFor (peak))), 2.0f);
        }
    }

    // ---- Needle with a soft shadow
    const float deg = angleFor (gr ? shownGr : shownIn);
    g.setColour (Colours::black.withAlpha (0.22f));
    g.drawLine (Line<float> (polar (0.0f, deg).translated (2.0f, 2.0f), polar (110.0f, deg).translated (2.0f, 2.0f)), 1.8f);
    g.setColour (Colour (0xff0d0f14));
    g.drawLine (Line<float> (polar (0.0f, deg), polar (110.0f, deg)), 1.6f);

    // Hub cover
    const auto hub = Rectangle<float> (76.0f, 76.0f).withCentre ({ pivotX, pivotY }).transformedBy (tf);
    g.setGradientFill (ColourGradient (Colour (0xff2a2f3a), hub.getCentreX(), hub.getY(), Colour (0xff0b0d12), hub.getCentreX(), hub.getBottom(), false));
    g.fillEllipse (hub);
    g.setColour (Colour (0xffc9cfdb));
    Fonts::drawTracked (g, gr ? "NPA - FET  GR" : "NPA - FET  IN", Rectangle<float> (r.getX(), r.getY() + 116.0f * sy, r.getWidth(), 10.0f),
                        Fonts::display (6.5f), 0.2f, Justification::centred);

    // ---- Glass: inner shadow, curved top reflection, faint diagonal sheen
    ColourGradient inner (Colours::black.withAlpha (0.35f), 0.0f, r.getY(), Colours::transparentBlack, 0.0f, r.getY() + 14.0f, false);
    g.setGradientFill (inner);
    g.fillRect (r.withHeight (14.0f));

    Path reflection;
    reflection.startNewSubPath (r.getX(), r.getY());
    reflection.lineTo (r.getRight(), r.getY());
    reflection.lineTo (r.getRight(), r.getY() + r.getHeight() * 0.18f);
    reflection.quadraticTo (r.getCentreX(), r.getY() + r.getHeight() * 0.46f, r.getX(), r.getY() + r.getHeight() * 0.30f);
    reflection.closeSubPath();
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.30f), 0.0f, r.getY(),
                                       Colours::white.withAlpha (0.04f), 0.0f, r.getY() + r.getHeight() * 0.4f, false));
    g.fillPath (reflection);

    ColourGradient sheen (Colours::white.withAlpha (0.0f), r.getX() + r.getWidth() * 0.55f, r.getY(),
                          Colours::white.withAlpha (0.10f), r.getRight(), r.getBottom(), false);
    g.setGradientFill (sheen);
    g.fillRect (r);
}

// ---------------------------------------------------------------- LED meter

void LedMeter::setLevelDb (float db)
{
    held = db > held ? db : held - 1.5f;   // simple decay
    const int newLit = jlimit (0, 14, roundToInt (14.0f * (held + 40.0f) / 46.0f));
    if (newLit != lit)
    {
        lit = newLit;
        repaint();
    }
}

void LedMeter::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const auto well = r.withTrimmedBottom (18.0f).withSizeKeepingCentre (20.0f, r.getHeight() - 18.0f);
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
