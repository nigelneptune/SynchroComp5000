#include "PluginEditor.h"
#include "presets/FactoryPresets.h"

using namespace juce;

namespace
{
    const String subtitleText ("FEEDBACK FET DYNAMICS  -  TEMPO-LOCKED  -  V" + String (JucePlugin_VersionString) + " BETA");
}

SynchroCompEditor::SynchroCompEditor (SynchroCompProcessor& p)
    : AudioProcessorEditor (p), proc (p),
      inputKnob     (p.apvts, "Input",     IDs::input,     84),
      thresholdKnob (p.apvts, "Threshold", IDs::threshold, 58),
      outputKnob    (p.apvts, "Output",    IDs::output,    84),
      mixKnob       (p.apvts, "Parallel Inject\n(Mix)", IDs::mix, 84),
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
      ratioGroup   (*p.apvts.getParameter (IDs::ratio),   Tables::ratioButtons, false, true, { 40, 40, 44, 44, 44 }, 6),
      satModeGroup (*p.apvts.getParameter (IDs::satMode), Tables::satModeNames, true,  false, {}, 6),
      atkFeelGroup (*p.apvts.getParameter (IDs::atkFeel), Tables::feelShortNames, false, false, { 32, 22, 22 }, 2),
      relFeelGroup (*p.apvts.getParameter (IDs::relFeel), Tables::feelShortNames, false, false, { 32, 22, 22 }, 2),
      atkSyncKey  (p.apvts, IDs::atkSync,  "ATK SYNC"),
      relSyncKey  (p.apvts, IDs::relSync,  "REL / HOLD SYNC"),
      scListenKey (p.apvts, IDs::scListen, "SC\nLISTEN"),
      lessonPanel (p),
      loopLabPanel (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (content);
    content.onPopup = [this] { showUtilityMenu (nullptr); };

    content.addAndMakeVisible (faceplate);
    for (auto* c : std::initializer_list<Component*> { &bpmLcd, &statusLamp, &menuButton, &lecturerButton, &presetBox,
                                                       &slotA, &slotB, &copySlot, &subtitle })
        content.addAndMakeVisible (c);

    // ---- Factory preset menu: item id = program index + 1 (Init, then the 10-preset bank)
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

    // ---- A/B compare
    for (auto* b : { &slotA, &slotB, &copySlot })
    {
        b->getProperties().set ("compact", true);
        b->getProperties().set ("fontSize", 8.5f);
    }
    slotA.setTooltip ("Compare slot A");
    slotB.setTooltip ("Compare slot B");
    copySlot.setTooltip ("Copy the current settings to the other slot");
    slotA.onClick = [this] { proc.switchToSlot (0); };
    slotB.onClick = [this] { proc.switchToSlot (1); };
    copySlot.onClick = [this] { proc.copyActiveToOther(); };

    menuButton.onClick = [this] { showUtilityMenu (&menuButton); };

    subtitle.setJustificationType (Justification::centred);
    subtitle.setFont (Fonts::display (7.5f).withExtraKerningFactor (0.18f));
    subtitle.setInterceptsMouseClicks (false, false);

    // ---- Sync readouts show the feel: "1/16" -> "1/16 T"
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

    for (auto* k : { &inputKnob, &thresholdKnob, &outputKnob, &mixKnob, &attackKnob, &holdKnob, &releaseKnob, &detKnob,
                     &hpfKnob, &lpfKnob, &linkKnob, &driveKnob, &satMixKnob, &bitsKnob, &rateKnob, &toneKnob, &crushMixKnob })
        content.addAndMakeVisible (k);

    for (auto* c : std::initializer_list<Component*> { &ratioGroup, &satModeGroup, &atkSyncKey, &relSyncKey, &scListenKey,
                                                       &vu, &vuGrButton, &vuInButton, &inMeter, &outMeter, &trace,
                                                       &studioReadout, &lessonPanel, &loopLabPanel, &timingNote })
        content.addAndMakeVisible (c);

    inputKnob.setTooltip ("Input: drive into the FET and the saturator");
    thresholdKnob.setTooltip ("Threshold: where the detector starts compressing. Sets the depth of compression "
                              "independently of how hard Input drives the colour.");
    mixKnob.setTooltip ("Parallel Inject: blends the dry signal back under the compressed one (click-free)");
    hpfKnob.setTooltip ("Detector sidechain HPF: stops kicks and sub bass pumping the compressor");

    // ---- Glass meter: GR / IN modes, peak hold
    for (auto* b : { &vuGrButton, &vuInButton })
    {
        b->getProperties().set ("compact", true);
        b->getProperties().set ("fontSize", 7.5f);
    }
    vuGrButton.setTooltip ("Meter shows gain reduction");
    vuInButton.setTooltip ("Meter shows the drive into the FET, with the Threshold marker");
    vuGrButton.onClick = [this] { proc.apvts.state.setProperty (IDs::vuMode, 0, nullptr); };
    vuInButton.onClick = [this] { proc.apvts.state.setProperty (IDs::vuMode, 1, nullptr); };
    vu.setTooltip ("Double-click to reset the peak hold. Right-click for the meter menu.");
    vu.onResetPeak = [this] { proc.resetPeakHold(); };
    vu.onMenu = [this] { showUtilityMenu (nullptr); };

    ratioGroup.setFontSize (8.5f);
    satModeGroup.setFontSize (8.0f);
    scListenKey.getProperties().set ("fontSize", 7.5f);
    lecturerButton.getProperties().set ("fontSize", 8.0f);
    lecturerButton.setTitle ("Lecturer mode");
    lecturerButton.onClick = [this]
    {
        proc.setLecturerMode (! proc.isLecturerMode());
        applyTheme();
    };

    lessonPanel.onViewChange = [this] (bool lab)
    {
        proc.apvts.state.setProperty (IDs::labView, lab ? 1 : 0, nullptr);
        updateDisplayView();
    };
    lessonPanel.onOpenDocs = [this] (int lesson) { openDocs (lesson); };

    timingNote.setJustificationType (Justification::centred);
    timingNote.setFont (Fonts::display (7.5f).withExtraKerningFactor (0.18f));
    timingNote.setInterceptsMouseClicks (false, false);

    // Overlays sit above everything else
    content.addChildComponent (docs);
    docs.onClose = [this] { docs.setVisible (false); };
    content.addChildComponent (about);
    about.onClose = [this] { about.setVisible (false); };

    layoutContent();
    applyTheme();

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
    proc.armMidiLearn (false);
    setLookAndFeel (nullptr);
}

void SynchroCompEditor::resized()
{
    const float scale = (float) getWidth() / (float) Layout::width;
    content.setBounds (0, 0, Layout::width, Layout::height);
    content.setTransform (AffineTransform::scale (scale));
    proc.apvts.state.setProperty (IDs::uiScale, scale, nullptr);
}

void SynchroCompEditor::setUiScale (double scale)
{
    setSize (roundToInt (Layout::width * scale), roundToInt (Layout::height * scale));
}

void SynchroCompEditor::layoutContent()
{
    auto place = [] (Knob& k, int x, int y) { k.setBounds (x, y, k.getBoxWidth(), k.getBoxHeight()); };

    faceplate.setBounds (0, 0, Layout::width, Layout::height);
    subtitle.setBounds (Layout::subtitle);
    statusLamp.setBounds (Layout::statusLed);
    const auto ab = Layout::abCluster;
    slotA.setBounds (ab.getX(), ab.getY(), 24, ab.getHeight());
    slotB.setBounds (ab.getX() + 27, ab.getY(), 24, ab.getHeight());
    copySlot.setBounds (ab.getX() + 54, ab.getY(), ab.getWidth() - 54, ab.getHeight());
    presetBox.setBounds (Layout::presetBox);
    bpmLcd.setBounds (Layout::bpmLcd);
    menuButton.setBounds (Layout::menu);
    lecturerButton.setBounds (Layout::lecturer);

    // FET DYNAMICS: Input | glass meter | Threshold | Output
    place (inputKnob, 84, 152);
    vu.setBounds (Layout::vu.expanded (6));
    vuGrButton.setBounds (Layout::vu.getX() + 2, Layout::vu.getBottom() + 9, 34, 18);
    vuInButton.setBounds (Layout::vu.getX() + 40, Layout::vu.getBottom() + 9, 34, 18);
    place (thresholdKnob, 404, 148);
    place (outputKnob, Layout::dynamics.getRight() - 10 - outputKnob.getBoxWidth(), 152);
    ratioGroup.setBounds (212, 266, 238, 40);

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
    place (mixKnob, 988, 142);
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
    loopLabPanel.setBounds (Layout::trace);
    studioReadout.setBounds (Layout::sidePanel);
    lessonPanel.setBounds (Layout::sidePanel);
    docs.setBounds (Layout::trace.withTrimmedLeft (-4).withTrimmedRight (-4));
    about.setBounds (0, 0, Layout::width, Layout::height);
}

int SynchroCompEditor::currentSkin() const
{
    return jlimit (0, Tables::skinNames.size() - 1, (int) proc.apvts.state.getProperty (IDs::skin, 0));
}

void SynchroCompEditor::applyTheme()
{
    const bool lecturer = proc.isLecturerMode();
    lecturerShown = lecturer;
    skinShown = currentSkin();
    const Theme& th = lecturer ? Theme::lecturerTheme() : Theme::forSkin (skinShown);

    lnf.setTheme (th);
    faceplate.setTheme (th);
    bpmLcd.setTheme (th);
    statusLamp.setTheme (th);
    menuButton.setTheme (th);
    vu.setTheme (th);
    inMeter.setTheme (th);
    outMeter.setTheme (th);
    trace.setTheme (th);
    studioReadout.setTheme (th);
    lessonPanel.setTheme (th);
    loopLabPanel.setTheme (th);
    docs.setTheme (th);
    about.setTheme (th);

    presetBox.sendLookAndFeelChange();   // pick up the theme's LCD text colour
    lecturerButton.setToggleState (lecturer, dontSendNotification);
    lessonPanel.setVisible (lecturer);
    studioReadout.setVisible (! lecturer);
    if (! lecturer)
        docs.setVisible (false);
    timingNote.setColour (Label::textColourId, th.inkDim);
    updateDisplayView();

    content.repaint();
}

void SynchroCompEditor::updateDisplayView()
{
    const bool lab = lecturerShown && (int) proc.apvts.state.getProperty (IDs::labView, 0) == 1;
    lessonPanel.setLabView (lab);
    loopLabPanel.setVisible (lab);
    trace.setVisible (! lab);
}

void SynchroCompEditor::openDocs (int lesson)
{
    docs.setVisible (true);
    docs.toFront (false);
    docs.showLesson (lesson);
}

void SynchroCompEditor::showAbout()
{
    const String diag = "SR " + String (proc.getSampleRate() / 1000.0, 1) + " kHz   BUF " + String (proc.getBlockSize())
                      + "   SKIN " + Tables::skinNames[currentSkin()].toUpperCase()
                      + "   V" + String (JucePlugin_VersionString)
                      + "   MIDI CC " + String (proc.getMappedCcCount())
                      + "   LATENCY " + String (proc.getLatencySamples()) + " smp";
    about.setDiagnostics (diag);
    about.setVisible (true);
    about.toFront (true);
}

void SynchroCompEditor::showUtilityMenu (Component* target)
{
    PopupMenu menu;
    auto& s = proc.apvts.state;

    // ---- Output
    {
        PopupMenu trim;
        const int current = (int) proc.getParamValue (IDs::outTrim);
        for (int i = 0; i < Tables::outTrimNames.size(); ++i)
            trim.addItem (Tables::outTrimNames[i] + (i == 0 ? " (Default)" : ""), true, i == current,
                          [this, i] { proc.setParamValue (IDs::outTrim, (float) i); });
        menu.addSubMenu ("Output Trim", trim);
    }
    menu.addItem (proc.getGainMatchState() != 0 ? "Auto-Gain Trim (measuring...)" : "Auto-Gain Trim (match dry level, 3 s)",
                  proc.getGainMatchState() == 0, false, [this] { proc.startGainMatch(); });
    menu.addItem ("Gain Match / Trim Reset (unity)", [this] { proc.resetTrim(); });

    // ---- Detector
    {
        PopupMenu hpf;
        const float current = proc.getParamValue (IDs::scHpf);
        const float choices[] = { 20.0f, 60.0f, 90.0f, 120.0f, 150.0f, 200.0f };
        for (float hz : choices)
            hpf.addItem (hz <= 20.5f ? String ("Off") : String ((int) hz) + " Hz", true, std::abs (current - hz) < 1.0f,
                         [this, hz] { proc.setParamValue (IDs::scHpf, hz); });
        menu.addSubMenu ("Detector Sidechain HPF", hpf);
    }

    // ---- Meter
    {
        PopupMenu meter;
        const int mode = (int) s.getProperty (IDs::vuMode, 0);
        meter.addItem ("Gain Reduction", true, mode == 0, [this] { proc.apvts.state.setProperty (IDs::vuMode, 0, nullptr); });
        meter.addItem ("Input Drive", true, mode == 1, [this] { proc.apvts.state.setProperty (IDs::vuMode, 1, nullptr); });
        meter.addSeparator();
        meter.addItem ("Reset Peak Hold", [this] { proc.resetPeakHold(); });
        menu.addSubMenu ("Meter", meter);
    }

    // ---- Compare
    {
        PopupMenu ab;
        const int active = proc.getActiveSlot();
        ab.addItem ("Slot A", true, active == 0, [this] { proc.switchToSlot (0); });
        ab.addItem ("Slot B", true, active == 1, [this] { proc.switchToSlot (1); });
        ab.addSeparator();
        ab.addItem (active == 0 ? "Copy Current State to B (A > B)" : "Copy Current State to A (B > A)",
                    [this] { proc.copyActiveToOther(); });
        menu.addSubMenu ("A / B Compare", ab);
    }

    menu.addSeparator();

    // ---- View
    {
        PopupMenu scale;
        const double current = (double) getWidth() / Layout::width;
        for (int pct : { 75, 100, 125, 150 })
            scale.addItem (String (pct) + "%", true, std::abs (current * 100.0 - pct) < 1.0,
                           [this, pct] { setUiScale (pct / 100.0); });
        menu.addSubMenu ("UI Scale", scale);

        PopupMenu skins;
        for (int i = 0; i < Tables::skinNames.size(); ++i)
            skins.addItem (Tables::skinNames[i], true, i == currentSkin(), [this, i]
            {
                proc.apvts.state.setProperty (IDs::skin, i, nullptr);
                applyTheme();
            });
        if (lecturerShown)
            skins.addItem ("(Lecturer mode always uses the red skin)", false, false, nullptr);
        menu.addSubMenu ("Skin", skins);
    }

    menu.addSeparator();

    // ---- Control
    menu.addItem (proc.isMidiLearnArmed() ? "MIDI Learn (armed - click to cancel)" : "MIDI Learn",
                  true, proc.isMidiLearnArmed(), [this] { proc.armMidiLearn (! proc.isMidiLearnArmed()); });
    const int ccCount = proc.getMappedCcCount();
    menu.addItem ("Clear MIDI Mappings (" + String (ccCount) + ")", ccCount > 0, false, [this] { proc.clearMidiMappings(); });
    menu.addItem ("Init Controls", [this] { proc.applyPreset (0); });

    // ---- Loop Lab (Lecturer mode only)
    if (lecturerShown)
    {
        const bool hasLoop = proc.loopLab.getData() != nullptr;
        PopupMenu lab;
        lab.addItem ("Load Audio Loop...", [this]
        {
            proc.apvts.state.setProperty (IDs::labView, 1, nullptr);
            updateDisplayView();
            loopLabPanel.chooseFile();
        });
        lab.addItem ("Snap Locators to Zero-Crossings", hasLoop, false, [this] { proc.loopLab.snapLocatorsToZeroCrossings(); });
        lab.addItem ("Auto-Detect Loop BPM", hasLoop, false, [this] { proc.loopLab.autoDetectBpm(); });
        lab.addItem ("Reset Loop Trim (0 dB)", [this] { proc.setParamValue (IDs::loopGain, 0.0f); });
        lab.addItem ("Reset Locators", hasLoop, false, [this] { proc.loopLab.resetLocators(); });
        lab.addItem ("Clear Audio Loop", hasLoop, false, [this]
        {
            proc.setParamValue (IDs::loopPlay, 0.0f);
            proc.loopLab.clear();
        });
        menu.addSeparator();
        menu.addSubMenu ("Loop Lab", lab);
        menu.addItem ("Open Lesson Docs", [this] { openDocs (proc.getLessonSlot()); });
    }

    menu.addSeparator();
    menu.addItem ("About SynchroComp 5000...", [this] { showAbout(); });

    auto options = PopupMenu::Options().withParentComponent (this);
    options = target != nullptr ? options.withTargetComponent (target) : options.withMousePosition();
    menu.showMenuAsync (options);
}

void SynchroCompEditor::timerCallback()
{
    auto& s = proc.apvts;
    auto text = [&s] (const char* id) { return s.getParameter (id)->getCurrentValueAsText(); };
    auto on   = [&s] (const char* id) { return s.getRawParameterValue (id)->load() > 0.5f; };

    // Theme can also change from state recall
    if (proc.isLecturerMode() != lecturerShown || (! lecturerShown && currentSkin() != skinShown))
        applyTheme();

    // ---- Trace + meters
    const int n = proc.grFifo.pull (pointScratch.data(), (int) pointScratch.size());
    trace.addPoints (pointScratch.data(), n, proc.beatsPerBar.load(), proc.bpmNow.load());

    const float gr = proc.grNow.load();
    const float srcDb = SynchroCompProcessor::takePeak (proc.srcPeakDb);
    const float outDb = SynchroCompProcessor::takePeak (proc.outPeakDb);
    const float fetDb = SynchroCompProcessor::takePeak (proc.fetInPeakDb);

    const int vuMode = (int) s.state.getProperty (IDs::vuMode, 0);
    vu.setMode (vuMode);
    vuGrButton.setToggleState (vuMode == 0, dontSendNotification);
    vuInButton.setToggleState (vuMode == 1, dontSendNotification);
    vu.update (gr, fetDb, proc.getParamValue (IDs::threshold), proc.grPeakHold.load(), proc.inPeakHold.load());

    inMeter.setLevelDb (srcDb);
    outMeter.setLevelDb (outDb);
    statusLamp.setLevels (srcDb, outDb);
    bpmLcd.setTempo (proc.bpmNow.load(), proc.tempoSource.load());

    if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1)
        presetBox.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification);

    // ---- A/B
    const int slot = proc.getActiveSlot();
    slotA.setToggleState (slot == 0, dontSendNotification);
    slotB.setToggleState (slot == 1, dontSendNotification);
    const String copyText = slot == 0 ? "A>B" : "B>A";
    if (copySlot.getButtonText() != copyText)
        copySlot.setButtonText (copyText);

    // ---- Status line under the title: utility messages, then the normal subtitle
    const String status = proc.getUtilityStatus();
    const String line = status.isNotEmpty() ? status.toUpperCase() : subtitleText;
    if (subtitle.getText() != line)
    {
        subtitle.setText (line, dontSendNotification);
        const auto& th = lnf.getTheme();
        subtitle.setColour (Label::textColourId, status.isNotEmpty() ? th.accent : th.inkDim);
    }
    menuButton.setToggleState (proc.isMidiLearnArmed(), dontSendNotification);

    // ---- Sync vs free knobs; the feel selectors dim when their section is free-running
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

    if (lecturerShown)
    {
        lessonPanel.setActiveLesson (proc.getLessonSlot());
        updateDisplayView();
        if (loopLabPanel.isVisible())
            loopLabPanel.tick();
    }
    else
    {
        const bool feedback = s.getRawParameterValue (IDs::detFb)->load() > 99.5f;
        const String satMode = text (IDs::satMode).upToFirstOccurrenceOf (" ", false, false).toUpperCase();
        studioReadout.setValues (gr, {
            StudioReadout::Row { "RATIO / THR", text (IDs::ratio).toUpperCase() + (feedback ? " FB" : " BLEND") + " / " + text (IDs::threshold) },
            StudioReadout::Row { "ATTACK",      atkSync ? text (IDs::atkGrid) + Tables::feelSuffix[(size_t) atkFeel] : text (IDs::atkMs) },
            StudioReadout::Row { "HOLD / REL",  text (relSync ? IDs::holdDiv : IDs::holdMs) + " / "
                                                  + (relSync ? text (IDs::relGrid) + Tables::feelSuffix[(size_t) relFeel] : text (IDs::relMs)) },
            StudioReadout::Row { "SATURATOR",   satMode + " - " + text (IDs::satMix) } });
    }
}
