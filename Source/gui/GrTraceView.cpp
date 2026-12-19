#include "GrTraceView.h"

using namespace juce;

GrTraceView::GrTraceView()
{
    setInterceptsMouseClicks (false, false);
    column.fill (-1.0f); // -1 = empty (wiped)
}

void GrTraceView::addPoints (const GrPoint* points, int count, int beatsPerBar, double bpm)
{
    beatsInBar = jmax (1, beatsPerBar);
    tempo = bpm;
    const double window = (double) (bars * beatsInBar);

    for (int i = 0; i < count; ++i)
    {
        double pos = std::fmod (points[i].ppq, window);
        if (pos < 0.0) pos += window;

        const int c = jlimit (0, cols - 1, (int) (pos / window * cols));
        const float v = points[i].grDb;

        if (lastCol >= 0)
        {
            int dist = c - lastCol;
            if (dist < 0) dist += cols;

            if (dist > 0 && dist < cols / 4)
                for (int k = 1; k <= dist; ++k)
                    column[(size_t) ((lastCol + k) % cols)] = v;
            else
                column[(size_t) c] = jmax (v, column[(size_t) c]);
        }
        else
        {
            column[(size_t) c] = v;
        }

        // Wipe a short gap ahead of the write head
        for (int k = 1; k <= 8; ++k)
            column[(size_t) ((c + k) % cols)] = -1.0f;

        lastCol = c;
    }

    if (count > 0)
        repaint();
}

void GrTraceView::paint (Graphics& g)
{
    const auto& th = *theme;
    const float w = (float) getWidth();

    // Header line
    g.setColour (th.inkDim);
    g.setFont (Fonts::mono (11.0f).withExtraKerningFactor (0.12f));
    g.drawText (th.lecturer ? "GR TRACE ON BEAT GRID" : "GAIN REDUCTION HISTORY", Rectangle<float> (0.0f, 0.0f, w * 0.6f, 14.0f), Justification::centredLeft, false);
    g.drawText (String (bars) + " BARS - " + String (tempo, 2) + " BPM - " + String (beatsInBar) + "/4",
                Rectangle<float> (w * 0.4f, 0.0f, w * 0.6f, 14.0f), Justification::centredRight, false);

    const float plotW = (float) cols;
    const float barW = plotW / (float) bars;
    const float beatW = barW / (float) beatsInBar;

    // Bar labels (and beat numbers in Lecturer mode)
    g.setColour (th.barInk);
    g.setFont (Fonts::mono (10.0f).withExtraKerningFactor (0.1f));
    for (int b = 0; b < bars; ++b)
    {
        g.drawText ("BAR " + String (b + 1), Rectangle<float> (plotX + b * barW + 4.0f, 20.0f, barW, 13.0f), Justification::centredLeft, false);
        if (th.lecturer)
            for (int beat = 2; beat <= beatsInBar; ++beat)
                g.drawText (String (beat), Rectangle<float> (plotX + b * barW + (beat - 1) * beatW + 3.0f, 20.0f, 20.0f, 13.0f), Justification::centredLeft, false);
    }

    // dB scale
    g.setColour (th.inkDim);
    g.setFont (Fonts::mono (9.5f));
    for (int k = 0; k <= 4; ++k)
    {
        const float y = plotY + 12.0f + k * 32.5f;
        g.drawText (k == 0 ? "0" : "-" + String (k * 5), Rectangle<float> (0.0f, y - 6.0f, 30.0f, 12.0f), Justification::centredRight, false);
        g.setColour (th.gridBeat);
        g.fillRect (plotX, y, plotW, 1.0f);
        g.setColour (th.inkDim);
    }

    // Beat and bar lines
    for (int j = 0; j <= bars * beatsInBar; ++j)
    {
        const float x = plotX + j * beatW;
        const bool isBar = j % beatsInBar == 0;
        g.setColour (isBar ? th.gridBar : th.gridBeat);
        const float lw = isBar ? th.barWidth : 1.0f;
        g.fillRect (x - lw * 0.5f, plotY, lw, plotH);
    }

    // Trace (segments separated by the wiped gap)
    auto yFor = [] (float gr) { return plotY + 12.0f + jlimit (0.0f, 20.0f, gr) * 6.5f; };
    Path line, fill;
    bool inSeg = false;
    float segStartX = 0.0f, lastX = 0.0f;

    auto closeFill = [&]
    {
        fill.lineTo (lastX, plotY + 12.0f);
        fill.lineTo (segStartX, plotY + 12.0f);
        fill.closeSubPath();
    };

    for (int c = 0; c < cols; ++c)
    {
        const float v = column[(size_t) c];
        const float x = plotX + (float) c;
        if (v < 0.0f)
        {
            if (inSeg) closeFill();
            inSeg = false;
            continue;
        }
        const float y = yFor (v);
        if (! inSeg)
        {
            line.startNewSubPath (x, y);
            fill.startNewSubPath (x, plotY + 12.0f);
            fill.lineTo (x, y);
            segStartX = x;
            inSeg = true;
        }
        else
        {
            line.lineTo (x, y);
            fill.lineTo (x, y);
        }
        lastX = x;
    }
    if (inSeg) closeFill();

    g.setColour (th.traceFill);
    g.fillPath (fill);
    g.setColour (th.trace.withAlpha (0.3f));
    g.strokePath (line, PathStrokeType (5.0f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (th.trace);
    g.strokePath (line, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));

    // Write head
    if (lastCol >= 0)
    {
        g.setColour (th.trace.withAlpha (0.5f));
        g.fillRect (plotX + (float) lastCol, plotY, 1.0f, plotH);
    }
}
