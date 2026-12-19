#include "Faceplate.h"

using namespace juce;

Faceplate::Faceplate()
{
    setInterceptsMouseClicks (false, false);
    setBufferedToImage (true);
    setOpaque (true);
}

void Faceplate::paint (Graphics& g)
{
    g.fillAll (Colour (0xff0b0f1a));
    paintEar (g, { 0.0f, 0.0f, 30.0f, (float) Layout::height });
    paintEar (g, { 1230.0f, 0.0f, 30.0f, (float) Layout::height });
    paintPlate (g);
    paintHeader (g);

    paintPanel (g, Layout::dynamics,  "FET DYNAMICS");
    paintPanel (g, Layout::timing,    "TEMPO BALLISTICS");
    paintPanel (g, Layout::master,    "MASTER");
    paintPanel (g, Layout::sidechain, "SIDECHAIN");
    paintPanel (g, Layout::saturator, "SATURATOR");
    paintPanel (g, Layout::crusher,   "CRUSHER");

    // Display glass
    const auto glass = Layout::display.toFloat();
    g.setColour (Colours::white.withAlpha (0.14f));
    g.fillRoundedRectangle (glass.translated (0.0f, 1.0f).expanded (2.0f), 11.0f);
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (glass.expanded (2.0f), 11.0f);
    g.setGradientFill (ColourGradient (theme->glassTop, 0.0f, glass.getY(), theme->glassBottom, 0.0f, glass.getBottom(), false));
    g.fillRoundedRectangle (glass, 10.0f);
    for (int i = 0; i < 6; ++i)
    {
        g.setColour (Colours::black.withAlpha (0.12f));
        g.drawRoundedRectangle (glass.reduced ((float) i), 10.0f, 1.0f);
    }
}

void Faceplate::paintEar (Graphics& g, Rectangle<float> r)
{
    g.setGradientFill (ColourGradient (Colour (0xff121826), r.getX(), 0.0f, Colour (0xff121826), r.getRight(), 0.0f, false));
    g.fillRect (r);
    ColourGradient mid (Colours::transparentBlack, r.getX(), 0.0f, Colours::transparentBlack, r.getRight(), 0.0f, false);
    mid.addColour (0.5, Colour (0xff2a3347));
    g.setGradientFill (mid);
    g.fillRect (r);

    for (float y : { 52.0f, (float) Layout::height - 80.0f })
    {
        const auto slot = Rectangle<float> (12.0f, 28.0f).withCentre ({ r.getCentreX(), y + 14.0f });
        g.setColour (Colours::white.withAlpha (0.12f));
        g.fillRoundedRectangle (slot.translated (0.0f, 1.0f), 6.0f);
        g.setColour (Colour (0xff04060b));
        g.fillRoundedRectangle (slot, 6.0f);
    }
}

void Faceplate::paintPlate (Graphics& g)
{
    const auto& th = *theme;
    const auto plate = Layout::plate.toFloat();

    ColourGradient base (th.plateTop, 0.0f, plate.getY(), th.plateBottom, 0.0f, plate.getBottom(), false);
    base.addColour (0.28, th.plateMid);
    base.addColour (0.62, th.plateLow);
    g.setGradientFill (base);
    g.fillRect (plate);

    // Horizontal brushing: fine lines of random light/dark, then longer streaks
    Random rng (5000);
    for (int y = 0; y < Layout::height; ++y)
    {
        const bool light = rng.nextBool();
        g.setColour ((light ? Colours::white : Colours::black).withAlpha (rng.nextFloat() * (light ? 0.05f : 0.07f)));
        g.fillRect (plate.getX(), (float) y, plate.getWidth(), 1.0f);
    }
    for (int i = 0; i < 1600; ++i)
    {
        const float y = rng.nextFloat() * plate.getHeight();
        const float x = plate.getX() + rng.nextFloat() * plate.getWidth();
        const float len = 30.0f + rng.nextFloat() * 280.0f;
        g.setColour (Colours::white.withAlpha (rng.nextFloat() * 0.05f));
        g.fillRect (x, y, jmin (len, plate.getRight() - x), 0.6f);
    }

    // Diagonal sheen
    ColourGradient sheen (Colours::white.withAlpha (0.0f), 290.0f, 0.0f, Colours::white.withAlpha (0.0f), 940.0f, 300.0f, false);
    sheen.addColour (0.45, Colours::white.withAlpha (0.16f));
    g.setGradientFill (sheen);
    g.fillRect (plate);

    // Bevel edges
    g.setColour (Colours::white.withAlpha (0.35f));
    g.fillRect (plate.getX(), 0.0f, plate.getWidth(), 1.0f);
    g.setColour (Colours::black.withAlpha (0.4f));
    g.fillRect (plate.getX(), plate.getBottom() - 2.0f, plate.getWidth(), 2.0f);

    paintScrew (g, { 47.0f, 17.0f }, 0.5f);
    paintScrew (g, { 1213.0f, 17.0f }, -0.35f);
    paintScrew (g, { 47.0f, 773.0f }, 1.2f);
    paintScrew (g, { 1213.0f, 773.0f }, 0.1f);
}

void Faceplate::paintScrew (Graphics& g, Point<float> c, float rotation)
{
    const auto r = Rectangle<float> (14.0f, 14.0f).withCentre (c);
    g.setColour (Colours::black.withAlpha (0.5f));
    g.fillEllipse (r.translated (0.0f, 1.0f));
    g.setGradientFill (ColourGradient (Colour (0xfff4f6fa), r.getX() + 4.0f, r.getY() + 4.0f, Colour (0xff4f5769), r.getRight(), r.getBottom(), true));
    g.fillEllipse (r);
    Path slot;
    slot.addRectangle (-5.0f, -1.0f, 10.0f, 2.0f);
    g.setColour (Colour (0xff3a4152));
    g.fillPath (slot, AffineTransform::rotation (rotation).translated (c.x, c.y));
}

void Faceplate::paintHeader (Graphics& g)
{
    const auto& th = *theme;

    // Logo: a planet with a tilted ring
    const Point<float> lc (90.0f, 46.0f);
    g.setColour (th.accent.withAlpha (0.9f));
    g.fillEllipse (Rectangle<float> (24.0f, 24.0f).withCentre (lc));
    g.setColour (Colours::white.withAlpha (0.55f));
    g.fillEllipse (Rectangle<float> (8.0f, 8.0f).withCentre (lc.translated (-4.0f, -4.0f)));
    Path ring;
    ring.addEllipse (-19.0f, -6.0f, 38.0f, 12.0f);
    g.setColour (th.ink);
    g.strokePath (ring, PathStrokeType (1.6f), AffineTransform::rotation (-0.31f).translated (lc.x, lc.y));

    g.setColour (th.ink);
    Fonts::drawTracked (g, "NEPTUNE", { 122.0f, 32.0f, 200.0f, 14.0f }, Fonts::display (12.0f), 0.24f, Justification::centredLeft);
    g.setColour (th.inkDim);
    Fonts::drawTracked (g, "PRECISION AUDIOWARE", { 122.0f, 49.0f, 200.0f, 11.0f }, Fonts::display (8.0f), 0.26f, Justification::centredLeft);

    // Embossed title
    const auto titleArea = Layout::titleArea.toFloat();
    const auto titleFont = Fonts::display (26.0f);
    g.setColour (Colours::black.withAlpha (0.5f));
    Fonts::drawTracked (g, "SYNCHROCOMP 5000", titleArea.translated (0.0f, -1.0f), titleFont, 0.12f, Justification::centred);
    g.setColour (Colours::white.withAlpha (0.3f));
    Fonts::drawTracked (g, "SYNCHROCOMP 5000", titleArea.translated (0.0f, 1.0f), titleFont, 0.12f, Justification::centred);
    g.setColour (th.title);
    Fonts::drawTracked (g, "SYNCHROCOMP 5000", titleArea, titleFont, 0.12f, Justification::centred);

    g.setColour (th.inkDim);
    Fonts::drawTracked (g, "FEEDBACK FET DYNAMICS  -  TEMPO-LOCKED  -  V0.1.1 BETA",
                        Rectangle<float> (titleArea.getCentreX() - 240.0f, 58.0f, 480.0f, 12.0f),
                        Fonts::display (8.0f), 0.2f, Justification::centred);

    // Label over the preset LCD
    const auto preset = Layout::presetBox.toFloat();
    Fonts::drawTracked (g, "FACTORY PRESET", { preset.getX() + 2.0f, preset.getY() - 13.0f, preset.getWidth(), 10.0f },
                        Fonts::display (7.0f), 0.24f, Justification::centredLeft);
}

void Faceplate::paintPanel (Graphics& g, Rectangle<int> area, const String& title)
{
    const auto& th = *theme;
    const auto r = area.toFloat();

    g.setColour (Colours::white.withAlpha (0.14f));
    g.fillRoundedRectangle (r.translated (0.0f, 1.0f), 10.0f);
    g.setGradientFill (ColourGradient (th.panelTint, 0.0f, r.getY(), th.panelTint.withMultipliedAlpha (0.6f), 0.0f, r.getBottom(), false));
    g.fillRoundedRectangle (r, 10.0f);

    // Inner shadow along the top edge
    ColourGradient inner (Colours::black.withAlpha (0.35f), 0.0f, r.getY(), Colours::black.withAlpha (0.0f), 0.0f, r.getY() + 10.0f, false);
    g.setGradientFill (inner);
    g.fillRoundedRectangle (r.withHeight (12.0f), 10.0f);
    g.setColour (Colours::black.withAlpha (0.25f));
    g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.0f);

    // Engraved title with rules either side
    const auto font = Fonts::display (9.0f).withExtraKerningFactor (0.26f);
    const float textW = GlyphArrangement::getStringWidth (font, title) + 8.0f;
    const float cy = r.getY() + 16.0f;
    const float cx = r.getCentreX();

    g.setColour (th.rule);
    g.fillRect (r.getX() + 14.0f, cy, cx - textW * 0.5f - 10.0f - (r.getX() + 14.0f), 1.0f);
    g.fillRect (cx + textW * 0.5f + 10.0f, cy, r.getRight() - 14.0f - (cx + textW * 0.5f + 10.0f), 1.0f);

    g.setFont (font);
    g.setColour (Colours::black.withAlpha (0.35f));
    g.drawText (title, Rectangle<float> (textW + 20.0f, 14.0f).withCentre ({ cx, cy + 1.5f }), Justification::centred, false);
    g.setColour (th.inkDim);
    g.drawText (title, Rectangle<float> (textW + 20.0f, 14.0f).withCentre ({ cx, cy + 0.5f }), Justification::centred, false);
}

// ---------------------------------------------------------------- BPM LCD

void BpmLcd::setTempo (float newBpm, bool fromHost)
{
    if (std::abs (newBpm - bpm) > 0.005f || fromHost != host)
    {
        bpm = newBpm;
        host = fromHost;
        repaint();
    }
}

void BpmLcd::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    g.setColour (Colours::white.withAlpha (0.18f));
    g.fillRoundedRectangle (r.translated (0.0f, 1.0f), 4.0f);
    g.setGradientFill (ColourGradient (theme->glassTop, 0.0f, 0.0f, theme->glassBottom, 0.0f, r.getHeight(), false));
    g.fillRoundedRectangle (r.withTrimmedBottom (1.0f), 4.0f);

    g.setColour (theme->accent);
    g.setFont (Fonts::mono (21.0f));
    g.drawText (String (bpm, 2), r.reduced (10.0f, 4.0f).withHeight (22.0f), Justification::centredRight, false);

    g.setColour (theme->inkDim);
    g.setFont (Fonts::mono (9.5f));
    g.drawText (host ? "BPM - HOST SYNC" : "BPM - NO HOST", r.reduced (10.0f, 4.0f).withTrimmedTop (24.0f), Justification::centredRight, false);
}
