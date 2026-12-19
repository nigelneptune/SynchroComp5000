#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "presets/LessonPresets.h"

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
    pAtkSync = raw (IDs::atkSync);   pAtkDiv = raw (IDs::atkDiv);   pAtkMs = raw (IDs::atkMs);
    pRelSync = raw (IDs::relSync);   pRelDiv = raw (IDs::relDiv);   pRelMs = raw (IDs::relMs);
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
    // Integer latency so Dry and Delta can be delayed by exactly the same amount.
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
    dcCoef = OnePole::coef (5.0f, fs);
    for (auto& d : dcBlock) d.reset();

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

    // Start every smoother at its current target so nothing sweeps on load
    updateBlockSettings();
    for (auto* s : { &inGain, &outGain, &hpfHz, &lpfHz, &toneHz, &rateHz, &satDrive })
        s->setCurrentAndTargetValue (s->getTargetValue());
    for (auto* s : { &detFb, &link, &mix, &crushMix, &bits, &bypassAmt, &satMix })
        s->setCurrentAndTargetValue (s->getTargetValue());
    for (auto& w : listenW)
        w.setCurrentAndTargetValue (w.getTargetValue());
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
    rateHz.setTargetValue (jmin (pRate->load(), (float) fs));
    satDrive.setTargetValue (Decibels::decibelsToGain (pSatDrive->load()));
    satMix.setTargetValue (pSatMix->load() * 0.01f);

    fet.setRatioIndex ((int) pRatio->load());
    saturator.setMode ((int) pSatMode->load());

    // "Bar" divisions follow the host's time signature
    auto barScaled = [this] (double beats) { return beats >= 4.0 ? beats * tempo.beatsPerBar / 4.0 : beats; };
    auto pick = [] (const auto& table, float index) { return table[(size_t) jlimit (0, (int) table.size() - 1, (int) index)]; };

    const double attackSec = pAtkSync->load() > 0.5f
        ? tempo.beatsToSeconds (pick (Tables::attackBeats, pAtkDiv->load()))
        : pAtkMs->load() * 0.001;

    const bool relSynced = pRelSync->load() > 0.5f;
    const double holdSec = relSynced ? tempo.beatsToSeconds (barScaled (pick (Tables::holdBeats, pHoldDiv->load())))
                                     : pHoldMs->load() * 0.001;
    const double releaseSec = relSynced ? tempo.beatsToSeconds (barScaled (pick (Tables::releaseBeats, pRelDiv->load())))
                                        : pRelMs->load() * 0.001;

    fet.setTimes (attackSec, holdSec, releaseSec);

    const int listenIndex = pScListen->load() > 0.5f ? 3 : (int) pListen->load();
    for (int k = 0; k < (int) listenW.size(); ++k)
        listenW[(size_t) k].setTargetValue (k == listenIndex ? 1.0f : 0.0f);
}

void SynchroCompProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;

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
    inDbForColour = pInput->load();

    const float inMag = buffer.getMagnitude (0, total);
    float grMax = 0.0f;

    for (int start = 0; start < total; start += maxBlock)
    {
        const int n = jmin (maxBlock, total - start);
        processChunk (buffer, start, n, numCh);
        grMax = jmax (grMax, grNow.load());
    }

    grNow.store (grMax);
    inPeakDb.store (Decibels::gainToDecibels (inMag, -100.0f) + pInput->load());
    outPeakDb.store (Decibels::gainToDecibels (buffer.getMagnitude (0, total), -100.0f));
}

void SynchroCompProcessor::processChunk (AudioBuffer<float>& buffer, int start, int n, int numCh)
{
    float* data[2] = { buffer.getWritePointer (0), numCh > 1 ? buffer.getWritePointer (1) : nullptr };
    float* dryW[2] = { dryBuf.getWritePointer (0), dryBuf.getWritePointer (1) };
    float* delW[2] = { deltaBuf.getWritePointer (0), deltaBuf.getWritePointer (1) };
    float* scW[2]  = { scBuf.getWritePointer (0), scBuf.getWritePointer (1) };

    const float colourFromInput = 0.35f * jmax (0.0f, inDbForColour) / 36.0f;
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
            const float in = data[ch][start + i];
            dryW[ch][i] = in;
            x[ch] = in * g;
            det[ch] = scFilter.process (ch, x[ch]);
        }

        const float gr = fet.processFrame (det, numCh, fb, lk, gains);

        for (int ch = 0; ch < numCh; ++ch)
        {
            const float v = x[ch] * gains[ch];
            delW[ch][i] = x[ch] - v;      // exactly what the gain reduction removed
            scW[ch][i] = det[ch];
            data[ch][start + i] = v;
        }

        colourBuf[(size_t) i] = jlimit (0.0f, 1.0f, (0.12f + colourFromInput + gr / 30.0f) * colourScale);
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

    // ---- [5] Crusher  [6] Output  [7] Dry/Wet  [8] Listen + bypass ---- (base rate)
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

            const float wet = frame[ch] * og;
            const float blended = wet * mx + dryD * (1.0f - mx);
            float y = wComp * blended + wDry * dryD + wDelta * delD + wSc * scW[ch][i];
            y += byp * (dryD - y);

            data[ch][start + i] = y;
        }

        dryDelay.advance();
        deltaDelay.advance();
    }
}

// ---------------------------------------------------------------- state & UI helpers

void SynchroCompProcessor::getStateInformation (MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void SynchroCompProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (ValueTree::fromXml (*xml));
}

bool SynchroCompProcessor::isLecturerMode() const
{
    return (bool) apvts.state.getProperty (IDs::lecturerMode, false);
}

void SynchroCompProcessor::setLecturerMode (bool on)
{
    apvts.state.setProperty (IDs::lecturerMode, on, nullptr);

    // Listen buttons only exist in Lecturer mode, so leaving it returns to the normal output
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

void SynchroCompProcessor::applyLesson (int index)
{
    const auto& lessons = getLessons();
    if (! isPositiveAndBelow (index, (int) lessons.size()))
        return;

    for (const auto& [id, value] : lessons[(size_t) index].values)
        setParamValue (id, value);

    apvts.state.setProperty (IDs::lessonSlot, index, nullptr);
}

AudioProcessorEditor* SynchroCompProcessor::createEditor()
{
    return new SynchroCompEditor (*this);
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SynchroCompProcessor();
}
