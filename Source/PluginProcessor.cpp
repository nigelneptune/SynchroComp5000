#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "presets/FactoryPresets.h"

using namespace juce;

SynchroCompProcessor::SynchroCompProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  AudioChannelSet::stereo(), true)
                          .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SynchroComp5000", Params::createLayout())
{
    auto raw = [this] (const char* id) { return apvts.getRawParameterValue (id); };

    pInput = raw (IDs::input);       pOutput = raw (IDs::output);   pRatio = raw (IDs::ratio);
    pDetFb = raw (IDs::detFb);       pLink = raw (IDs::link);
    pAtkSync = raw (IDs::atkSync);   pAtkGrid = raw (IDs::atkGrid); pAtkFeel = raw (IDs::atkFeel); pAtkMs = raw (IDs::atkMs);
    pRelSync = raw (IDs::relSync);   pRelGrid = raw (IDs::relGrid); pRelFeel = raw (IDs::relFeel); pRelMs = raw (IDs::relMs);
    pHoldDiv = raw (IDs::holdDiv);   pHoldMs = raw (IDs::holdMs);
    pScHpf = raw (IDs::scHpf);       pScLpf = raw (IDs::scLpf);     pScListen = raw (IDs::scListen);
    pSatMode = raw (IDs::satMode);   pSatDrive = raw (IDs::satDrive); pSatMix = raw (IDs::satMix);
    pBits = raw (IDs::crushBits);    pRate = raw (IDs::crushRate);  pTone = raw (IDs::crushTone); pCrushMix = raw (IDs::crushMix);
    pMix = raw (IDs::mix);           pListen = raw (IDs::listen);   pBypass = raw (IDs::bypass);

    bypassParam = dynamic_cast<AudioParameterBool*> (apvts.getParameter (IDs::bypass));

    apvts.state.setProperty (IDs::lecturerMode, false, nullptr);
    apvts.state.setProperty (IDs::lessonSlot, -1, nullptr);
}

bool SynchroCompProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void SynchroCompProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    fs = sampleRate;
    maxBlock = jmax (1, samplesPerBlock);
    numPrepared = jlimit (1, 2, getTotalNumOutputChannels());

    // 2x linear-phase FIR half-band around the nonlinear stages only.
    // Integer latency so Dry, Delta and SC Listen can be delayed by exactly the same amount.
    oversampler = std::make_unique<dsp::Oversampling<float>> ((size_t) numPrepared, 1,
                      dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
    oversampler->initProcessing ((size_t) maxBlock);
    latency = (int) std::lround (oversampler->getLatencyInSamples());
    setLatencySamples (latency);

    tempo.prepare (fs);
    scFilter.prepare (fs);
    fet.prepare (fs);
    saturator.prepare (fs * 2.0);
    crusher.prepare (fs);
    dryDelay.prepare (latency);
    deltaDelay.prepare (latency);
    scDelay.prepare (latency);
    dcCoef = OnePole::coef (5.0f, fs);
    for (auto& d : dcBlock) d.reset();
    colourCoef = OnePole::coef (16.0f, fs);
    colourSmooth.reset();

    dryBuf.setSize (2, maxBlock);
    deltaBuf.setSize (2, maxBlock);
    scBuf.setSize (2, maxBlock);
    dryBuf.clear(); deltaBuf.clear(); scBuf.clear();
    colourBuf.assign ((size_t) maxBlock, 0.0f);

    for (auto* s : { &inGain, &outGain, &hpfHz, &lpfHz, &toneHz, &rateHz })
        s->reset (fs, 0.03);
    for (auto* s : { &detFb, &link, &mix, &crushMix, &bits })
        s->reset (fs, 0.02);
    bypassAmt.reset (fs, 0.015);
    satDrive.reset (fs * 2.0, 0.02);
    satMix.reset (fs * 2.0, 0.02);
    for (auto& w : listenW)
        w.reset (fs, 0.01);

    traceInterval = jmax (16, (int) (fs / 750.0));
    traceCounter = 0;
    traceMax = 0.0f;
    nonFiniteSeen = false;

    // Start every smoother at its current target so nothing sweeps on load
    updateBlockSettings();
    for (auto* s : { &inGain, &outGain, &hpfHz, &lpfHz, &toneHz, &rateHz, &satDrive })
        s->setCurrentAndTargetValue (s->getTargetValue());
    for (auto* s : { &detFb, &link, &mix, &crushMix, &bits, &bypassAmt, &satMix })
        s->setCurrentAndTargetValue (s->getTargetValue());
    for (auto& w : listenW)
        w.setCurrentAndTargetValue (w.getTargetValue());
}

void SynchroCompProcessor::resetDsp()
{
    // Allocation-free: every reset here only zeroes memory sized in prepareToPlay
    scFilter.reset();
    fet.reset();
    saturator.reset();
    crusher.reset();
    if (oversampler != nullptr)
        oversampler->reset();
    dryDelay.reset();
    deltaDelay.reset();
    scDelay.reset();
    for (auto& d : dcBlock) d.reset();
    colourSmooth.reset();
}

void SynchroCompProcessor::updateBlockSettings()
{
    inGain.setTargetValue (Decibels::decibelsToGain (pInput->load()));
    outGain.setTargetValue (Decibels::decibelsToGain (pOutput->load()));
    detFb.setTargetValue (pDetFb->load() * 0.01f);
    link.setTargetValue (pLink->load() * 0.01f);
    mix.setTargetValue (pMix->load() * 0.01f);
    crushMix.setTargetValue (pCrushMix->load() * 0.01f);
    bits.setTargetValue (pBits->load());
    bypassAmt.setTargetValue (pBypass->load() > 0.5f ? 1.0f : 0.0f);
    hpfHz.setTargetValue (pScHpf->load());
    lpfHz.setTargetValue (pScLpf->load());
    toneHz.setTargetValue (jmin (pTone->load(), (float) fs * 0.45f));

    // The Rate knob's top position means "no decimation" at every sample rate
    const float rate = pRate->load();
    rateHz.setTargetValue (rate >= 47999.0f ? (float) fs : jmin (rate, (float) fs));

    satDrive.setTargetValue (Decibels::decibelsToGain (pSatDrive->load()));
    satMix.setTargetValue (pSatMix->load() * 0.01f);

    fet.setRatioIndex ((int) pRatio->load());
    saturator.setMode ((int) pSatMode->load());

    // Grid x feel. "Bar" grids follow the host's time signature.
    auto barScaled = [this] (double beats) { return beats >= 4.0 ? beats * tempo.beatsPerBar / 4.0 : beats; };
    auto pick = [] (const auto& table, float index) { return table[(size_t) jlimit (0, (int) table.size() - 1, (int) index)]; };

    const double attackSec = pAtkSync->load() > 0.5f
        ? tempo.beatsToSeconds (pick (Tables::attackGridBeats, pAtkGrid->load()) * pick (Tables::feelFactor, pAtkFeel->load()))
        : pAtkMs->load() * 0.001;

    const bool relSynced = pRelSync->load() > 0.5f;
    const double holdSec = relSynced ? tempo.beatsToSeconds (barScaled (pick (Tables::holdBeats, pHoldDiv->load())))
                                     : pHoldMs->load() * 0.001;
    const double releaseSec = relSynced
        ? tempo.beatsToSeconds (barScaled (pick (Tables::releaseGridBeats, pRelGrid->load())) * pick (Tables::feelFactor, pRelFeel->load()))
        : pRelMs->load() * 0.001;

    fet.setTimes (attackSec, holdSec, releaseSec);

    const int listenIndex = pScListen->load() > 0.5f ? 3 : (int) pListen->load();
    for (int k = 0; k < (int) listenW.size(); ++k)
        listenW[(size_t) k].setTargetValue (k == listenIndex ? 1.0f : 0.0f);
}

void SynchroCompProcessor::storeMax (std::atomic<float>& a, float v) noexcept
{
    float prev = a.load (std::memory_order_relaxed);
    while (v > prev && ! a.compare_exchange_weak (prev, v, std::memory_order_relaxed)) {}
}

void SynchroCompProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;   // FTZ/DAZ on x86 (SSE) and arm64 (FPCR) for this block

    const int total = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    for (int ch = numIn; ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, total);

    const int numCh = jmin (numPrepared, buffer.getNumChannels(), numIn);
    if (numCh <= 0 || total == 0 || oversampler == nullptr)
        return;

    tempo.update (getPlayHead(), total);
    bpmNow.store ((float) tempo.bpm);
    hostTempo.store (tempo.hostHasTempo);
    beatsPerBar.store (tempo.beatsPerBar);
    ppq = tempo.ppqAtBlockStart;
    ppqStep = tempo.beatsPerSample();

    updateBlockSettings();

    // Source level before the Input knob: this is what the HOT light reports
    storeMax (srcPeakDb, Decibels::gainToDecibels (buffer.getMagnitude (0, total), -100.0f));

    float grMax = 0.0f;
    for (int start = 0; start < total; start += maxBlock)
    {
        const int n = jmin (maxBlock, total - start);
        processChunk (buffer, start, n, numCh);
        grMax = jmax (grMax, grNow.load());
    }

    // NaN/Inf guard: a poisoned sample anywhere resets every filter/oversampler
    // state (allocation-free) so the plugin recovers instead of staying silent or
    // spraying garbage down the bus. Cheap per-module checks run every block too.
    if (nonFiniteSeen)
    {
        resetDsp();
        guardTrips.fetch_add (1);
        nonFiniteSeen = false;
    }
    else
    {
        scFilter.sanitize();
        fet.sanitize();
        saturator.sanitize();
        crusher.sanitize();
        for (auto& d : dcBlock) d.sanitize();
        colourSmooth.sanitize();
    }

    grNow.store (grMax);
    storeMax (outPeakDb, Decibels::gainToDecibels (buffer.getMagnitude (0, total), -100.0f));
}

void SynchroCompProcessor::processChunk (AudioBuffer<float>& buffer, int start, int n, int numCh)
{
    float* data[2] = { buffer.getWritePointer (0), numCh > 1 ? buffer.getWritePointer (1) : nullptr };
    float* dryW[2] = { dryBuf.getWritePointer (0), dryBuf.getWritePointer (1) };
    float* delW[2] = { deltaBuf.getWritePointer (0), deltaBuf.getWritePointer (1) };
    float* scW[2]  = { scBuf.getWritePointer (0), scBuf.getWritePointer (1) };

    const float colourFromInput = 0.35f * jmax (0.0f, pInput->load()) / 36.0f;
    const float colourScale = fet.isAllIn() ? 2.0f : 1.0f;
    float chunkGr = 0.0f;

    // ---- [1] Input gain  [2] FET engine  [3] apply gain, tap Delta ---- (base rate)
    for (int i = 0; i < n; ++i)
    {
        const float hp = hpfHz.getNextValue(), lp = lpfHz.getNextValue();
        if ((i & 15) == 0)
            scFilter.setCutoffs (hp, lp);

        const float g = inGain.getNextValue();
        const float fb = detFb.getNextValue();
        const float lk = link.getNextValue();

        float x[2] {}, det[2] {}, gains[2] { 1.0f, 1.0f };
        for (int ch = 0; ch < numCh; ++ch)
        {
            float in = data[ch][start + i];
            if (! std::isfinite (in))   // never let a host NaN/Inf into the filters
            {
                in = 0.0f;
                nonFiniteSeen = true;
            }
            dryW[ch][i] = in;
            x[ch] = in * g;
            det[ch] = scFilter.process (ch, x[ch]);
        }

        const float gr = fet.processFrame (det, numCh, fb, lk, gains);

        for (int ch = 0; ch < numCh; ++ch)
        {
            const float v = x[ch] * gains[ch];
            // Listen taps are referenced to the source level (before the Input knob),
            // so soloing Delta or SC is never up to +36 dB louder than the track.
            delW[ch][i] = dryW[ch][i] * (1.0f - gains[ch]);   // exactly what the gain reduction removed
            scW[ch][i] = det[ch] / g;
            data[ch][start + i] = v;
        }

        const float colourTarget = jlimit (0.0f, 1.0f, (0.12f + colourFromInput + gr / 30.0f) * colourScale);
        colourBuf[(size_t) i] = colourSmooth.lowpass (colourTarget, colourCoef);
        chunkGr = jmax (chunkGr, gr);

        traceMax = jmax (traceMax, gr);
        if (++traceCounter >= traceInterval)
        {
            grFifo.push ({ ppq + (start + i) * ppqStep, traceMax });
            traceCounter = 0;
            traceMax = 0.0f;
        }
    }

    grNow.store (chunkGr);

    // ---- [4] 2x oversampled: FET colour, transformer, saturator ----
    {
        dsp::AudioBlock<float> block (buffer);
        auto sub = block.getSubsetChannelBlock (0, (size_t) numCh).getSubBlock ((size_t) start, (size_t) n);
        auto up = oversampler->processSamplesUp (sub);

        const int upN = (int) up.getNumSamples();
        float* u[2] = { up.getChannelPointer (0), numCh > 1 ? up.getChannelPointer (1) : nullptr };

        for (int j = 0; j < upN; ++j)
        {
            float frame[2] {};
            for (int ch = 0; ch < numCh; ++ch)
                frame[ch] = u[ch][j];

            saturator.processFrame (frame, numCh, satDrive.getNextValue(),
                                    colourBuf[(size_t) jmin (n - 1, j / 2)], satMix.getNextValue());

            for (int ch = 0; ch < numCh; ++ch)
                u[ch][j] = frame[ch];
        }

        oversampler->processSamplesDown (sub);
    }

    // ---- [5] Crusher  [6] Output  [7] Dry/Wet  [8] Listen + bypass  [9] safety ---- (base rate)
    for (int i = 0; i < n; ++i)
    {
        const float b = bits.getNextValue(), r = rateHz.getNextValue(), t = toneHz.getNextValue(), cm = crushMix.getNextValue();
        const float og = outGain.getNextValue(), mx = mix.getNextValue(), byp = bypassAmt.getNextValue();
        const float wComp = listenW[0].getNextValue(), wDry = listenW[1].getNextValue();
        const float wDelta = listenW[2].getNextValue(), wSc = listenW[3].getNextValue();

        float frame[2] {};
        for (int ch = 0; ch < numCh; ++ch)
        {
            const float s = data[ch][start + i];
            frame[ch] = s - dcBlock[(size_t) ch].lowpass (s, dcCoef); // remove DC from even harmonics
        }

        crusher.processFrame (frame, numCh, b, r, t, cm);

        for (int ch = 0; ch < numCh; ++ch)
        {
            const float dryD = dryDelay.process (ch, dryW[ch][i]);
            const float delD = deltaDelay.process (ch, delW[ch][i]);
            const float scD  = scDelay.process (ch, scW[ch][i]);

            const float wet = frame[ch] * og;
            const float blended = wet * mx + dryD * (1.0f - mx);
            float y = wComp * blended + wDry * dryD + wDelta * delD + wSc * scD;
            y += byp * (dryD - y);

            if (! std::isfinite (y))
            {
                y = 0.0f;
                nonFiniteSeen = true;
            }

            data[ch][start + i] = jlimit (-safetyCeiling, safetyCeiling, y);
        }

        dryDelay.advance();
        deltaDelay.advance();
        scDelay.advance();
    }
}

// ---------------------------------------------------------------- programs / presets

int SynchroCompProcessor::getNumPrograms()
{
    return 1 + (int) getFactoryPresets().size();
}

const String SynchroCompProcessor::getProgramName (int index)
{
    const auto& presets = getFactoryPresets();
    if (index == 0)
        return "Init";
    if (isPositiveAndBelow (index - 1, (int) presets.size()))
        return presets[(size_t) (index - 1)].name;
    return {};
}

void SynchroCompProcessor::setCurrentProgram (int index)
{
    if (! isPositiveAndBelow (index, getNumPrograms()))
        return;

    // Hosts may switch programs from a non-message thread; parameter gestures
    // belong on the message thread, so hop over if needed.
    if (MessageManager::existsAndIsCurrentThread())
    {
        applyPreset (index);
    }
    else
    {
        pendingProgram.store (index);
        triggerAsyncUpdate();
    }
}

void SynchroCompProcessor::handleAsyncUpdate()
{
    const int p = pendingProgram.exchange (-1);
    if (p >= 0)
        applyPreset (p);
}

void SynchroCompProcessor::applyPreset (int index)
{
    const auto& presets = getFactoryPresets();
    if (! isPositiveAndBelow (index, getNumPrograms()))
        return;

    // 1) Everything (except Bypass) back to default, so presets are deterministic
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*> (p); rp != nullptr && rp->paramID != IDs::bypass)
        {
            rp->beginChangeGesture();
            rp->setValueNotifyingHost (rp->getDefaultValue());
            rp->endChangeGesture();
        }

    // 2) The preset's own values. The audio thread's smoothers ramp every jump.
    int lesson = -1;
    if (index > 0)
    {
        const auto& preset = presets[(size_t) (index - 1)];
        for (const auto& [id, value] : preset.values)
            setParamValue (id, value);

        if (preset.isLesson)
            lesson = index - 1 - Presets::firstLesson;
    }

    currentProgram.store (index);
    apvts.state.setProperty (IDs::presetIndex, index, nullptr);
    apvts.state.setProperty (IDs::lessonSlot, lesson, nullptr);

    // Lessons use the Listen buttons, which only exist in Lecturer mode
    if (lesson >= 0)
        apvts.state.setProperty (IDs::lecturerMode, true, nullptr);

    updateHostDisplay (ChangeDetails().withProgramChanged (true));
}

void SynchroCompProcessor::applyLesson (int lessonIndex)
{
    if (isPositiveAndBelow (lessonIndex, Presets::numLessons))
        applyPreset (1 + Presets::firstLesson + lessonIndex);
}

// ---------------------------------------------------------------- state & migration

void SynchroCompProcessor::getStateInformation (MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty (IDs::stateVersion, 2, nullptr);
    state.setProperty (IDs::presetIndex, currentProgram.load(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void SynchroCompProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = ValueTree::fromXml (*xml);
            migrateState (tree);
            currentProgram.store (jlimit (0, getNumPrograms() - 1, (int) tree.getProperty (IDs::presetIndex, 0)));
            apvts.replaceState (tree);
        }
}

void SynchroCompProcessor::migrateState (ValueTree& state)
{
    static const Identifier paramType ("PARAM"), idProp ("id"), valueProp ("value");

    auto findParam = [&state] (const char* id)
    {
        for (auto child : state)
            if (child.hasType (paramType) && child.getProperty (idProp).toString() == id)
                return child;
        return ValueTree();
    };

    auto addParam = [&state] (const char* id, float value)
    {
        ValueTree child (paramType);
        child.setProperty (idProp, id, nullptr);
        child.setProperty (valueProp, value, nullptr);
        state.appendChild (child, nullptr);
    };

    // v0.1.0 atk_div: 1/64T 1/64 1/32T 1/32 1/16T 1/16 1/8T 1/8 1/4T 1/4 1/2
    //  -> atk_grid (1/128 1/64 1/32 1/16 1/8 1/4 1/2) + atk_feel (Straight Triplet Dotted)
    constexpr int atkGridMap[] = { 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6 };
    constexpr int atkFeelMap[] = { 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 0 };

    // v0.1.0 rel_div: 1/16 1/8T 1/16D 1/8 1/4T 1/8D 1/4 1/4D 1/2 1Bar 2Bars 4Bars
    //  -> rel_grid (1/128 1/64 1/32 1/16 1/8 1/4 1/2 1Bar 2Bars 4Bars) + rel_feel
    constexpr int relGridMap[] = { 3, 4, 3, 4, 5, 4, 5, 5, 6, 7, 8, 9 };
    constexpr int relFeelMap[] = { 0, 1, 2, 0, 1, 2, 0, 2, 0, 0, 0, 0 };

    if (auto old = findParam (IDs::legacyAtkDiv); old.isValid())
    {
        if (! findParam (IDs::atkGrid).isValid())
        {
            const int i = jlimit (0, 10, roundToInt ((float) old.getProperty (valueProp)));
            addParam (IDs::atkGrid, (float) atkGridMap[i]);
            addParam (IDs::atkFeel, (float) atkFeelMap[i]);
        }
        state.removeChild (old, nullptr);
    }

    if (auto old = findParam (IDs::legacyRelDiv); old.isValid())
    {
        if (! findParam (IDs::relGrid).isValid())
        {
            const int i = jlimit (0, 11, roundToInt ((float) old.getProperty (valueProp)));
            addParam (IDs::relGrid, (float) relGridMap[i]);
            addParam (IDs::relFeel, (float) relFeelMap[i]);
        }
        state.removeChild (old, nullptr);
    }

    // Any parameter missing from an older session gets its default. (Otherwise
    // APVTS keeps whatever value was live before the load, so recall would
    // depend on what the user had been doing.)
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*> (p))
            if (! findParam (rp->paramID.toRawUTF8()).isValid())
                addParam (rp->paramID.toRawUTF8(), rp->convertFrom0to1 (rp->getDefaultValue()));

    state.setProperty (IDs::stateVersion, 2, nullptr);
}

// ---------------------------------------------------------------- UI helpers

bool SynchroCompProcessor::isLecturerMode() const
{
    return (bool) apvts.state.getProperty (IDs::lecturerMode, false);
}

void SynchroCompProcessor::setLecturerMode (bool on)
{
    apvts.state.setProperty (IDs::lecturerMode, on, nullptr);

    // Listen buttons only exist in Lecturer mode, so leaving it returns to the normal output
    // (the 10 ms listen crossfade makes this click-free)
    if (! on)
        setParamValue (IDs::listen, (float) Tables::listenCompressed);
}

int SynchroCompProcessor::getLessonSlot() const
{
    return (int) apvts.state.getProperty (IDs::lessonSlot, -1);
}

void SynchroCompProcessor::setParamValue (const String& id, float realValue)
{
    if (auto* p = apvts.getParameter (id))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (realValue));
        p->endChangeGesture();
    }
}

AudioProcessorEditor* SynchroCompProcessor::createEditor()
{
    return new SynchroCompEditor (*this);
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SynchroCompProcessor();
}
