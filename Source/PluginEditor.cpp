#include "PluginEditor.h"

using namespace juce;

SynchroCompEditor::SynchroCompEditor (SynchroCompProcessor& p)
    : AudioProcessorEditor (p), proc (p),
      inputKnob   (p.apvts, "Input",     IDs::input,     84),
      outputKnob  (p.apvts, "Output",    IDs::output,    84),
      mixKnob     (p.apvts, "Dry / Wet", IDs::mix,       84),
      attackKnob  (p.apvts, "Attack",    IDs::atkMs,     58, IDs::atkDiv),
      holdKnob    (p.apvts, "Hold",      IDs::holdMs,    58, IDs::holdDiv),
      releaseKnob (p.apvts, "Release",   IDs::relMs,     58, IDs::relDiv),
      detKnob     (p.apvts, "FB / FF",   IDs::detFb,     50),
      hpfKnob     (p.apvts, "SC HPF",    IDs::scHpf,     52),
      lpfKnob     (p.apvts, "SC LPF",    IDs::scLpf,     52),
      linkKnob    (p.apvts, "Link",      IDs::link,      52),
      driveKnob   (p.apvts, "Drive",     IDs::satDrive,  58),
      satMixKnob  (p.apvts, "Sat Mix",   IDs::satMix,    58),
      bitsKnob    (p.apvts, "Bits",      IDs::crushBits, 52),
      rateKnob    (p.apvts, "Rate",      IDs::crushRate, 52),
      toneKnob    (p.apvts, "Tone",      IDs::crushTone, 52),
      crushMixKnob(p.apvts, "Crush Mix", IDs::crushMix,  52),
      ratioGroup   (*p.apvts.getParameter (IDs::ratio),   Tables::ratioNames,   false, true, { 40, 40, 40, 40, 60 }, 6),
      satModeGroup (*p.apvts.getParameter (IDs::satMode), Tables::satModeNames, true,  false, {}, 6),
      atkSyncKey  (p.apvts, IDs::atkSync,  "ATK SYNC"),
      relSyncKey  (p.apvts, IDs::relSync,  "REL / HOLD SYNC"),
      scListenKey (p.apvts, IDs::scListen, "SC\nLISTEN"),
      lessonPanel (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);

    content.addAndMakeVisible (faceplate);
    content.addAndMakeVisible (bpmLcd);
    content.addAndMakeVisible (lecturerButton);

    for (auto* k : { &inputKnob, &outputKnob, &mixKnob, &attackKnob, &holdKnob, &releaseKnob, &detKnob,
                     &hpfKnob, &lpfKnob, &linkKnob, &driveKnob, &satMixKnob, &bitsKnob, &rateKnob, &toneKnob, &crushMixKnob })
        content.addAndMakeVisible (k);

    for (auto* c : std::initializer_list<Component*> { &ratioGroup, &satModeGroup, &atkSyncKey, &relSyncKey, &scListenKey,
                                                       &vu, &inMeter, &outMeter, &trace, &studioReadout, &lessonPanel, &timingNote })
        content.addAndMakeVisible (c);

    ratioGroup.setFontSize (8.5f);
    satModeGroup.setFontSize (8.0f);
    scListenKey.getProperties().set ("fontSize", 7.5f);
    lecturerButton.getProperties().set ("fontSize", 8.5f);
    lecturerButton.setTitle ("Lecturer mode");
    lecturerButton.onClick = [this]
    {
        proc.setLecturerMode (! proc.isLecturerMode());
        applyTheme (proc.isLecturerMode());
    };

    timingNote.setJustificationType (Justification::centred);
    timingNote.setFont (Fonts::display (7.5f).withExtraKerningFactor (0.18f));
    timingNote.setInterceptsMouseClicks (false, false);

    layoutContent();
    applyTheme (proc.isLecturerMode());

    setResizable (true, true);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) Layout::width / Layout::height);
    setResizeLimits (Layout::width * 6 / 10, Layout::height * 6 / 10, Layout::width * 3 / 2, Layout::height * 3 / 2);

    const double scale = (double) proc.apvts.state.getProperty (IDs::uiScale, 1.0);
    setSize (roundToInt (Layout::width * scale), roundToInt (Layout::height * scale));

    startTimerHz (30);
}

SynchroCompEditor::~SynchroCompEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void SynchroCompEditor::resized()
{
    const float scale = (float) getWidth() / (float) Layout::width;
    content.setBounds (0, 0, Layout::width, Layout::height);
    content.setTransform (AffineTransform::scale (scale));
    proc.apvts.state.setProperty (IDs::uiScale, scale, nullptr);
}

void SynchroCompEditor::layoutContent()
{
    auto place = [] (Knob& k, int x, int y) { k.setBounds (x, y, k.getBoxWidth(), k.getBoxHeight()); };

    faceplate.setBounds (0, 0, Layout::width, Layout::height);
    bpmLcd.setBounds (Layout::bpmLcd);
    lecturerButton.setBounds (Layout::lecturer);

    // FET DYNAMICS
    place (inputKnob, 84, 152);
    place (outputKnob, Layout::dynamics.getRight() - 14 - outputKnob.getBoxWidth(), 152);
    vu.setBounds (Layout::vu.expanded (6));
    ratioGroup.setBounds (208, 266, 244, 40);

    // TEMPO BALLISTICS
    place (attackKnob, 620, 122);
    place (holdKnob, 709, 122);
    place (releaseKnob, 798, 122);
    place (detKnob, 887, 122);
    atkSyncKey.setBounds (636, 238, 120, 30);
    relSyncKey.setBounds (766, 238, 170, 30);
    timingNote.setBounds (620, 278, 332, 16);

    // MASTER
    place (mixKnob, 996, 152);
    inMeter.setBounds (1124, 120, 24, 170);
    outMeter.setBounds (1152, 120, 24, 170);

    // SIDECHAIN
    place (hpfKnob, 84, 387);
    place (lpfKnob, 160, 387);
    place (linkKnob, 236, 387);
    scListenKey.setBounds (312, 402, 64, 52);

    // SATURATOR
    satModeGroup.setBounds (420, 385, 128, 102);
    place (driveKnob, 588, 384);
    place (satMixKnob, 698, 384);

    // CRUSHER
    place (bitsKnob, 812, 387);
    place (rateKnob, 907, 387);
    place (toneKnob, 1002, 387);
    place (crushMixKnob, 1097, 387);

    // Display
    trace.setBounds (Layout::trace);
    studioReadout.setBounds (Layout::sidePanel);
    lessonPanel.setBounds (Layout::sidePanel);
}

void SynchroCompEditor::applyTheme (bool lecturer)
{
    lecturerShown = lecturer;
    const Theme& th = lecturer ? Theme::lecturerTheme() : Theme::studio();

    lnf.setTheme (th);
    faceplate.setTheme (th);
    bpmLcd.setTheme (th);
    vu.setTheme (th);
    inMeter.setTheme (th);
    outMeter.setTheme (th);
    trace.setTheme (th);
    studioReadout.setTheme (th);
    lessonPanel.setTheme (th);

    lecturerButton.setToggleState (lecturer, dontSendNotification);
    lessonPanel.setVisible (lecturer);
    studioReadout.setVisible (! lecturer);
    timingNote.setColour (Label::textColourId, th.inkDim);

    content.repaint();
}

void SynchroCompEditor::timerCallback()
{
    auto& s = proc.apvts;
    auto text = [&s] (const char* id) { return s.getParameter (id)->getCurrentValueAsText(); };
    auto on   = [&s] (const char* id) { return s.getRawParameterValue (id)->load() > 0.5f; };

    // Trace + meters
    const int n = proc.grFifo.pull (pointScratch.data(), (int) pointScratch.size());
    trace.addPoints (pointScratch.data(), n, proc.beatsPerBar.load(), proc.bpmNow.load());

    const float gr = proc.grNow.load();
    vu.setGainReduction (gr);
    inMeter.setLevelDb (proc.inPeakDb.load());
    outMeter.setLevelDb (proc.outPeakDb.load());
    bpmLcd.setTempo (proc.bpmNow.load(), proc.hostTempo.load());

    // Sync vs free knobs
    const bool atkSync = on (IDs::atkSync), relSync = on (IDs::relSync);
    attackKnob.setShowAlternate (atkSync);
    holdKnob.setShowAlternate (relSync);
    releaseKnob.setShowAlternate (relSync);

    const String note = String (atkSync ? "ATTACK LOCKED TO GRID" : "ATTACK FREE - FET")
                      + "  -  " + (relSync ? "RELEASE LOCKED" : "RELEASE FREE");
    if (timingNote.getText() != note)
        timingNote.setText (note, dontSendNotification);

    // Theme can also change from state recall
    if (proc.isLecturerMode() != lecturerShown)
        applyTheme (proc.isLecturerMode());

    if (lecturerShown)
    {
        lessonPanel.setActiveLesson (proc.getLessonSlot());
    }
    else
    {
        const bool feedback = s.getRawParameterValue (IDs::detFb)->load() > 99.5f;
        const String satMode = text (IDs::satMode).upToFirstOccurrenceOf (" ", false, false).toUpperCase();
        studioReadout.setValues (gr, {
            StudioReadout::Row { "RATIO",      text (IDs::ratio).toUpperCase() + (feedback ? " - FEEDBACK" : " - BLEND") },
            StudioReadout::Row { "ATTACK",     text (atkSync ? IDs::atkDiv : IDs::atkMs) },
            StudioReadout::Row { "HOLD / REL", text (relSync ? IDs::holdDiv : IDs::holdMs) + " / " + text (relSync ? IDs::relDiv : IDs::relMs) },
            StudioReadout::Row { "SATURATOR",  satMode + " - " + text (IDs::satMix) } });
    }
}
