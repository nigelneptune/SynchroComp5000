#include "PluginEditor.h"
#include "presets/FactoryPresets.h"

using namespace juce;

SynchroCompEditor::SynchroCompEditor (SynchroCompProcessor& p)
    : AudioProcessorEditor (p), proc (p),
      inputKnob   (p.apvts, "Input",     IDs::input,     84),
      outputKnob  (p.apvts, "Output",    IDs::output,    84),
      mixKnob     (p.apvts, "Dry / Wet", IDs::mix,       84),
      attackKnob  (p.apvts, "Attack",    IDs::atkMs,     58, IDs::atkGrid),
      holdKnob    (p.apvts, "Hold",      IDs::holdMs,    58, IDs::holdDiv),
      releaseKnob (p.apvts, "Release",   IDs::relMs,     58, IDs::relGrid),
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
      atkFeelGroup (*p.apvts.getParameter (IDs::atkFeel), Tables::feelShortNames, false, false, { 32, 22, 22 }, 2),
      relFeelGroup (*p.apvts.getParameter (IDs::relFeel), Tables::feelShortNames, false, false, { 32, 22, 22 }, 2),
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
    content.addAndMakeVisible (presetBox);

    // Factory preset menu: item id = program index + 1 (Init, then the 10-preset bank)
    for (int i = 0; i < proc.getNumPrograms(); ++i)
    {
        if (i == 1)
            presetBox.addSeparator();
        const auto& presets = getFactoryPresets();
        const bool lesson = i > 0 && presets[(size_t) (i - 1)].isLesson;
        const String number = i == 0 ? String() : String (i).paddedLeft ('0', 2) + "  ";
        presetBox.addItem (number + proc.getProgramName (i) + (lesson ? "  (Lesson)" : ""), i + 1);
    }
    presetBox.setTitle ("Factory preset");
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification);
    presetBox.onChange = [this]
    {
        const int program = presetBox.getSelectedId() - 1;
        if (program >= 0 && program != proc.getCurrentProgram())
            proc.setCurrentProgram (program);
        else if (program >= 0)
            proc.applyPreset (program);   // re-selecting the same preset reloads it
    };

    // Sync readouts show the feel: "1/16" -> "1/16 T"
    auto feelSuffix = [this] (const char* feelId)
    {
        return [this, feelId] (const String& s)
        {
            const int f = jlimit (0, 2, (int) proc.apvts.getRawParameterValue (feelId)->load());
            return s + Tables::feelSuffix[(size_t) f];
        };
    };
    attackKnob.altDecorate = feelSuffix (IDs::atkFeel);
    releaseKnob.altDecorate = feelSuffix (IDs::relFeel);

    for (auto* fg : { &atkFeelGroup, &relFeelGroup })
    {
        fg->setCompact (true);
        fg->setFontSize (7.0f);
        content.addAndMakeVisible (fg);
    }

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
    presetBox.setBounds (Layout::presetBox);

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
    atkSyncKey.setBounds (614, 230, 100, 26);
    relSyncKey.setBounds (742, 230, 156, 26);
    atkFeelGroup.setBounds (617, 262, 80, 24);    // STR / T / D under Attack
    relFeelGroup.setBounds (795, 262, 80, 24);    // STR / T / D under Release
    timingNote.setBounds (620, 296, 332, 14);

    // MASTER
    place (mixKnob, 996, 152);
    inMeter.setBounds (1120, 112, 28, 184);
    outMeter.setBounds (1152, 112, 28, 184);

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

    presetBox.sendLookAndFeelChange();   // pick up the theme's LCD text colour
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
    inMeter.setLevelDb (SynchroCompProcessor::takePeak (proc.srcPeakDb));
    outMeter.setLevelDb (SynchroCompProcessor::takePeak (proc.outPeakDb));
    bpmLcd.setTempo (proc.bpmNow.load(), proc.hostTempo.load());

    if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1)
        presetBox.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification);

    // Sync vs free knobs; the feel selectors dim when their section is free-running
    const bool atkSync = on (IDs::atkSync), relSync = on (IDs::relSync);
    attackKnob.setShowAlternate (atkSync);
    holdKnob.setShowAlternate (relSync);
    releaseKnob.setShowAlternate (relSync);
    atkFeelGroup.setAlpha (atkSync ? 1.0f : 0.4f);
    relFeelGroup.setAlpha (relSync ? 1.0f : 0.4f);

    auto feelOf = [&s] (const char* id) { return jlimit (0, 2, (int) s.getRawParameterValue (id)->load()); };
    const int atkFeel = feelOf (IDs::atkFeel), relFeel = feelOf (IDs::relFeel);
    if (atkFeel != atkFeelShown) { atkFeelShown = atkFeel; attackKnob.repaint(); }
    if (relFeel != relFeelShown) { relFeelShown = relFeel; releaseKnob.repaint(); }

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
            StudioReadout::Row { "ATTACK",     atkSync ? text (IDs::atkGrid) + Tables::feelSuffix[(size_t) atkFeel] : text (IDs::atkMs) },
            StudioReadout::Row { "HOLD / REL", text (relSync ? IDs::holdDiv : IDs::holdMs) + " / "
                                                 + (relSync ? text (IDs::relGrid) + Tables::feelSuffix[(size_t) relFeel] : text (IDs::relMs)) },
            StudioReadout::Row { "SATURATOR",  satMode + " - " + text (IDs::satMix) } });
    }
}
