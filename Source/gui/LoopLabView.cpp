#include "LoopLabView.h"
#include "../PluginProcessor.h"
#include "../dsp/Timing.h"

using namespace juce;

namespace
{
    const Colour attackTint (0xffffb020), releaseTint (0xff5ac8ff);
}

// ================================================================ wave view

LoopWaveView::LoopWaveView (SynchroCompProcessor& p) : proc (p)
{
    setRepaintsOnMouseActivity (false);
}

void LoopWaveView::renderWaveform()
{
    const auto data = proc.loopLab.getData();
    if (data == nullptr || getWidth() <= 0 || getHeight() <= 0)
        return;

    cache = Image (Image::ARGB, getWidth(), getHeight(), true);
    Graphics g (cache);
    const float mid = getHeight() * 0.5f, half = getHeight() * 0.46f;
    const int n = (int) data->peakMax.size();

    g.setColour (theme->ink.withAlpha (0.85f));
    for (int x = 0; x < getWidth(); ++x)
    {
        const int a = x * n / getWidth(), b = jmax (a + 1, (x + 1) * n / getWidth());
        float lo = 0.0f, hi = 0.0f;
        for (int i = a; i < jmin (b, n); ++i)
        {
            lo = jmin (lo, data->peakMin[(size_t) i]);
            hi = jmax (hi, data->peakMax[(size_t) i]);
        }
        g.fillRect ((float) x, mid - hi * half, 1.0f, jmax (1.0f, (hi - lo) * half));
    }
}

void LoopWaveView::tick()
{
    // Repaint when the playhead moves or anything that shapes the overlays changes
    const int ph = proc.loopLab.playhead.load();
    const auto in = proc.ballistics.read();
    const String key = String ((int) in.atkSync) + String (in.atkGrid) + String (in.atkFeel) + String (in.atkMs)
                     + String ((int) in.relSync) + String (in.relGrid) + String (in.relFeel) + String (in.relMs)
                     + String (in.holdDiv) + String (in.holdMs) + String (proc.getParamValue (IDs::ratio))
                     + String (proc.bpmNow.load(), 1);
    if (ph != lastPlayhead || key != lastTimingKey)
    {
        lastPlayhead = ph;
        lastTimingKey = key;
        repaint();
    }
}

void LoopWaveView::paint (Graphics& g)
{
    const auto& th = *theme;
    const auto r = getLocalBounds().toFloat();
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (r, 6.0f);

    const auto data = proc.loopLab.getData();
    if (data == nullptr)
    {
        g.setColour (th.inkDim);
        g.setFont (Fonts::mono (13.0f));
        const auto status = proc.loopLab.getStatus();
        g.drawFittedText (status.isNotEmpty() ? status
                                              : String ("Drop a WAV / AIFF loop or one-shot here, or press LOAD.\n"
                                                        "Pull its level down first - see the SIGNAL lamp and LEARN."),
                          getLocalBounds().reduced (20), Justification::centred, 3);
        return;
    }

    if (! cache.isValid() || cache.getWidth() != getWidth() || cache.getHeight() != getHeight())
        renderWaveform();

    const double sF = proc.loopLab.getStartFraction(), eF = proc.loopLab.getEndFraction();
    const float xL = xForFraction (sF), xR = xForFraction (eF);
    const int len = data->length();
    auto xForSample = [&] (double s) { return (float) (s / len * getWidth()); };

    // ---- Beat / bar grid across the region
    const int beats = proc.loopLab.getRegionBeats();
    if (beats > 0)
    {
        const int bpb = jmax (1, proc.beatsPerBar.load());
        for (int b = 0; b <= beats; ++b)
        {
            const float x = xL + (xR - xL) * (float) b / (float) beats;
            g.setColour ((b % bpb == 0) ? th.gridBar : th.gridBeat);
            g.fillRect (x, 0.0f, b % bpb == 0 ? 1.5f : 1.0f, r.getHeight());
        }
    }

    // ---- Attack / hold / release overlays, tiled on every hit in the region
    const double regionBpm = proc.loopLab.getRegionBpm();
    const double bpm = regionBpm > 0.0 ? regionBpm : (double) proc.bpmNow.load();
    auto times = computeBallistics (proc.ballistics.read(), bpm, proc.beatsPerBar.load());
    if ((int) proc.getParamValue (IDs::ratio) == Tables::ratioAllIn)
    {
        times.attack *= 0.5;
        times.release *= 1.5;
    }

    const int startS = (int) (sF * len), endS = (int) (eF * len);
    std::vector<int> hits;
    for (int o : data->onsets)
        if (o >= startS && o < endS)
            hits.push_back (o);
    if (hits.empty() && beats > 0)                       // pads / one-shots: tile on the beat
        for (int b = 0; b < beats; ++b)
            hits.push_back (startS + (int) ((double) (endS - startS) * b / beats));
    if (hits.empty())
        hits.push_back (startS);

    // Show the attack at least 2 px wide so 20 us FET attacks stay visible
    for (size_t h = 0; h < hits.size(); ++h)
    {
        const double next = h + 1 < hits.size() ? hits[h + 1] : (double) endS;
        const double a0 = hits[h];
        const double a1 = jmin (next, a0 + times.attack * data->rate);
        const double h1 = jmin (next, a1 + times.hold * data->rate);
        const double r1 = jmin (next, h1 + times.release * data->rate);

        const float xa0 = xForSample (a0), xa1 = jmax (xa0 + 2.0f, xForSample (a1));
        g.setColour (attackTint.withAlpha (0.45f));
        g.fillRect (xa0, 0.0f, xa1 - xa0, r.getHeight());
        if (h1 > a1)
        {
            g.setColour (Colours::white.withAlpha (0.08f));
            g.fillRect (xa1, 0.0f, xForSample (h1) - xa1, r.getHeight());
        }
        if (r1 > h1)
        {
            ColourGradient fade (releaseTint.withAlpha (0.35f), xForSample (h1), 0.0f, releaseTint.withAlpha (0.05f), xForSample (r1), 0.0f, false);
            g.setGradientFill (fade);
            g.fillRect (xForSample (h1), 0.0f, xForSample (r1) - xForSample (h1), r.getHeight());
        }
    }

    // ---- Waveform, with the region outside the locators dimmed
    g.drawImageAt (cache, 0, 0);
    g.setColour (Colours::black.withAlpha (0.55f));
    g.fillRect (0.0f, 0.0f, xL, r.getHeight());
    g.fillRect (xR, 0.0f, r.getWidth() - xR, r.getHeight());

    // ---- Locators
    for (auto [x, name] : { std::pair<float, const char*> { xL, "L" }, std::pair<float, const char*> { xR, "R" } })
    {
        g.setColour (th.accent);
        g.fillRect (x - 1.0f, 0.0f, 2.0f, r.getHeight());
        const auto flag = Rectangle<float> (16.0f, 14.0f).withPosition (name[0] == 'L' ? x : x - 16.0f, 0.0f);
        g.fillRect (flag);
        g.setColour (Colours::black);
        g.setFont (Fonts::display (8.0f));
        g.drawText (name, flag, Justification::centred, false);
    }

    // ---- Playhead
    if (lastPlayhead >= 0)
    {
        g.setColour (Colours::white);
        g.fillRect (xForSample (lastPlayhead), 0.0f, 1.5f, r.getHeight());
    }

    // ---- Legend
    g.setFont (Fonts::mono (10.5f));
    const auto legend = r.reduced (8.0f, 4.0f).removeFromBottom (14.0f);
    g.setColour (attackTint);
    g.drawText ("ATTACK " + String (times.attack * 1000.0, times.attack < 0.01 ? 2 : 1) + " ms", legend, Justification::bottomLeft, false);
    g.setColour (th.inkDim);
    g.drawText ("HOLD " + String (times.hold * 1000.0, 0) + " ms", legend.withTrimmedLeft (150.0f), Justification::bottomLeft, false);
    g.setColour (releaseTint);
    g.drawText ("RELEASE " + String (times.release * 1000.0, 0) + " ms", legend.withTrimmedLeft (270.0f), Justification::bottomLeft, false);
}

void LoopWaveView::mouseMove (const MouseEvent& e)
{
    const bool nearLocator = std::abs (e.position.x - xForFraction (proc.loopLab.getStartFraction())) < 7.0f
                          || std::abs (e.position.x - xForFraction (proc.loopLab.getEndFraction())) < 7.0f;
    setMouseCursor (nearLocator ? MouseCursor::LeftRightResizeCursor : MouseCursor::NormalCursor);
}

void LoopWaveView::mouseDown (const MouseEvent& e)
{
    if (proc.loopLab.getData() == nullptr || e.mods.isPopupMenu())
        return;

    const float dl = std::abs (e.position.x - xForFraction (proc.loopLab.getStartFraction()));
    const float dr = std::abs (e.position.x - xForFraction (proc.loopLab.getEndFraction()));
    dragging = dl <= dr ? left : right;           // grab the nearer locator
    mouseDrag (e);
}

void LoopWaveView::mouseDrag (const MouseEvent& e)
{
    if (dragging == none || getWidth() <= 0)
        return;
    const double f = jlimit (0.0, 1.0, (double) e.position.x / getWidth());
    if (dragging == left)
        proc.loopLab.setLocators (jmin (f, proc.loopLab.getEndFraction() - 0.002), proc.loopLab.getEndFraction());
    else
        proc.loopLab.setLocators (proc.loopLab.getStartFraction(), jmax (f, proc.loopLab.getStartFraction() + 0.002));
}

bool LoopWaveView::isInterestedInFileDrag (const StringArray& files)
{
    for (auto& f : files)
        if (File (f).hasFileExtension ("wav;aif;aiff"))
            return true;
    return false;
}

void LoopWaveView::filesDropped (const StringArray& files, int, int)
{
    for (auto& f : files)
        if (File (f).hasFileExtension ("wav;aif;aiff"))
        {
            proc.loopLab.loadFile (File (f));
            return;
        }
}

// ================================================================ panel

LoopLabPanel::LoopLabPanel (SynchroCompProcessor& p)
    : proc (p), wave (p), playKey (p.apvts, IDs::loopPlay, "PLAY")
{
    addAndMakeVisible (wave);

    for (auto* b : { &loadButton, &learnButton, &applyButton, &undoButton })
    {
        b->getProperties().set ("compact", true);
        b->getProperties().set ("fontSize", 8.0f);
        addAndMakeVisible (b);
    }
    playKey.getProperties().set ("fontSize", 8.0f);
    addAndMakeVisible (playKey);

    loadButton.setTooltip ("Load a WAV or AIFF loop or one-shot (read in the background)");
    learnButton.setTooltip ("Scan the L-R region and suggest a safe Loop Gain");
    applyButton.setTooltip ("Apply the suggested Loop Gain");
    undoButton.setTooltip ("Put Loop Gain back to where it was");
    playKey.setTooltip ("Replace the track input with the loop (Lecturer mode only)");

    loadButton.onClick = [this] { chooseFile(); };

    learnButton.onClick = [this]
    {
        learnText = "Scanning...";
        hasSuggestion = false;
        repaint();
        proc.loopLab.learn ([safe = Component::SafePointer<LoopLabPanel> (this)] (LearnResult r)
        {
            if (auto* self = safe.getComponent())
            {
                self->hasSuggestion = r.valid;
                self->suggestion = r.suggestDb;
                self->learnText = r.valid ? "Suggest " + String (r.suggestDb >= 0.0f ? "+" : "") + String (r.suggestDb, 1) + " dB"
                                          : String ("No signal in region");
                self->applyButton.setEnabled (r.valid);
                self->repaint();
            }
        });
    };

    applyButton.setEnabled (false);
    applyButton.onClick = [this]
    {
        if (! hasSuggestion) return;
        previousGain = proc.getParamValue (IDs::loopGain);
        proc.setParamValue (IDs::loopGain, suggestion);
        canUndo = true;
        undoButton.setEnabled (true);
        learnText = "Applied " + String (suggestion, 1) + " dB";
        hasSuggestion = false;
        applyButton.setEnabled (false);
        repaint();
    };

    undoButton.setEnabled (false);
    undoButton.onClick = [this]
    {
        if (! canUndo) return;
        proc.setParamValue (IDs::loopGain, previousGain);
        canUndo = false;
        undoButton.setEnabled (false);
        learnText = "Undone";
        repaint();
    };

    barsBox.addItem ("AUTO BARS", 1);
    barsBox.addItem ("1 BAR", 2);
    barsBox.addItem ("2 BARS", 3);
    barsBox.addItem ("4 BARS", 4);
    barsBox.addItem ("8 BARS", 5);
    barsBox.setTooltip ("Loop length override for tempo detection");
    barsBox.onChange = [this]
    {
        const int idx = barsBox.getSelectedId() - 1;
        proc.loopLab.setBarsOverride (Tables::loopBarChoices[(size_t) jlimit (0, 4, idx)]);
    };
    addAndMakeVisible (barsBox);

    gainFader.setSliderStyle (Slider::LinearHorizontal);
    gainFader.setTextBoxStyle (Slider::TextBoxRight, false, 70, 20);
    gainFader.setTitle ("Loop Gain");
    gainAttachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.apvts, IDs::loopGain, gainFader);
    addAndMakeVisible (gainFader);

    proc.loopLab.onChange = [safe = Component::SafePointer<LoopLabPanel> (this)]
    {
        if (auto* self = safe.getComponent())
            self->refreshFromLab();
    };
    refreshFromLab();
}

LoopLabPanel::~LoopLabPanel()
{
    proc.loopLab.onChange = nullptr;
}

void LoopLabPanel::chooseFile()
{
    chooser = std::make_unique<FileChooser> ("Load a loop or one-shot", File(), "*.wav;*.aif;*.aiff");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                          [this] (const FileChooser& fc)
                          {
                              const auto f = fc.getResult();
                              if (f.existsAsFile())
                                  proc.loopLab.loadFile (f);
                          });
}

void LoopLabPanel::refreshFromLab()
{
    const auto data = proc.loopLab.getData();
    const int bars = proc.loopLab.getBarsOverride();
    const int barsIndex = bars == 1 ? 1 : bars == 2 ? 2 : bars == 4 ? 3 : bars == 8 ? 4 : 0;
    barsBox.setSelectedId (barsIndex + 1, dontSendNotification);

    if (proc.loopLab.isLoading())
        tempoText = "Loading...";
    else if (data == nullptr)
        tempoText = "No loop";
    else if (proc.loopLab.getRegionBpm() > 0.0)
        tempoText = String (proc.loopLab.getRegionBpm(), 1) + " BPM  " + String (proc.loopLab.getRegionBeats()) + " beats";
    else
        tempoText = "One-shot: host tempo";

    hasSuggestion = false;
    applyButton.setEnabled (false);
    wave.dataChanged();
    repaint();
}

void LoopLabPanel::setTheme (const Theme& t)
{
    theme = &t;
    wave.setTheme (t);
    gainFader.setColour (Slider::trackColourId, t.accent);
    gainFader.setColour (Slider::thumbColourId, Colour (0xffe8ebf1));
    gainFader.setColour (Slider::backgroundColourId, Colours::black.withAlpha (0.5f));
    gainFader.setColour (Slider::textBoxTextColourId, t.accent);
    gainFader.setColour (Slider::textBoxBackgroundColourId, Colours::black.withAlpha (0.4f));
    gainFader.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    barsBox.sendLookAndFeelChange();
    repaint();
}

void LoopLabPanel::tick()
{
    wave.tick();
}

void LoopLabPanel::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop (26);
    loadButton.setBounds (top.removeFromLeft (58));
    top.removeFromLeft (6);
    playKey.setBounds (top.removeFromLeft (70));
    top.removeFromLeft (6);
    barsBox.setBounds (top.removeFromLeft (104));
    undoButton.setBounds (top.removeFromRight (54));
    top.removeFromRight (4);
    applyButton.setBounds (top.removeFromRight (34));
    top.removeFromRight (124);                 // suggestion text
    learnButton.setBounds (top.removeFromRight (62));

    auto bottom = r.removeFromBottom (24);
    bottom.removeFromLeft (80);                // "LOOP GAIN" label
    gainFader.setBounds (bottom.removeFromLeft (300));

    wave.setBounds (r.reduced (0, 6));
}

void LoopLabPanel::paint (Graphics& g)
{
    const auto& th = *theme;
    g.setFont (Fonts::mono (12.0f));
    g.setColour (th.accent);
    g.drawText (tempoText, Rectangle<int> (254, 0, 200, 26), Justification::centredLeft, true);
    g.drawText (learnText, Rectangle<int> (getWidth() - 54 - 4 - 34 - 124, 0, 120, 26), Justification::centredRight, true);

    g.setColour (th.inkDim);
    Fonts::drawTracked (g, "LOOP GAIN", Rectangle<float> (0.0f, (float) getHeight() - 24.0f, 78.0f, 24.0f),
                        Fonts::display (7.5f), 0.2f, Justification::centredLeft);
    g.setFont (Fonts::mono (10.5f));
    g.drawText ("drag L / R  -  drop files here", Rectangle<int> (getWidth() - 260, getHeight() - 24, 260, 24), Justification::centredRight, false);
}
