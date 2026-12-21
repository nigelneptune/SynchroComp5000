#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "presets/FactoryPresets.h"

using namespace juce;

namespace
{
    const Identifier slotType ("ABSLOT"), slotProp ("slot"), snapParamType ("P"), snapId ("id"), snapValue ("v");

    // A/B snapshots compare compressor settings, not transport/monitoring switches
    bool excludedFromSnapshots (const String& id)
    {
        return id == IDs::bypass || id == IDs::listen || id == IDs::loopPlay || id == IDs::loopGain;
    }
}

SynchroCompProcessor::SynchroCompProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  AudioChannelSet::stereo(), true)
                          .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "SynchroComp5000", Params::createLayout())
{
    for (auto& c : ccMap)
        c.store (-1);

    auto raw = [this] (const char* id) { return apvts.getRawParameterValue (id); };

    pInput = raw (IDs::input);       pOutput = raw (IDs::output);   pRatio = raw (IDs::ratio);
    pDetFb = raw (IDs::detFb);       pLink = raw (IDs::link);       pThreshold = raw (IDs::threshold);
    pScHpf = raw (IDs::scHpf);       pScLpf = raw (IDs::scLpf);     pScListen = raw (IDs::scListen);
    pSatMode = raw (IDs::satMode);   pSatDrive = raw (IDs::satDrive); pSatMix = raw (IDs::satMix);
    pBits = raw (IDs::crushBits);    pRate = raw (IDs::crushRate);  pTone = raw (IDs::crushTone); pCrushMix = raw (IDs::crushMix);
    pMix = raw (IDs::mix);           pListen = raw (IDs::listen);   pBypass = raw (IDs::bypass);
    pOutTrim = raw (IDs::outTrim);   pLoopGain = raw (IDs::loopGain); pLoopPlay = raw (IDs::loopPlay);
    ballistics.init (apvts);

    bypassParam = dynamic_cast<AudioParameterBool*> (apvts.getParameter (IDs::bypass));

    apvts.state.setProperty (IDs::lecturerMode, false, nullptr);
    apvts.state.setProperty (IDs::lessonSlot, -1, nullptr);

    for (auto* p : getParameters())
        p->addListener (this);

    startTimerHz (30);
}

SynchroCompProcessor::~SynchroCompProcessor()
{
    stopTimer();
    cancelPendingUpdate();
    for (auto* p : getParameters())
        p->removeListener (this);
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
    loopLab.setPlaybackRate (fs);          // a loaded loop is resampled off-thread if the rate changed

    dryBuf.setSize (2, maxBlock);
    deltaBuf.setSize (2, maxBlock);
    scBuf.setSize (2, maxBlock);
    dryBuf.clear(); deltaBuf.clear(); scBuf.clear();
    colourBuf.assign ((size_t) maxBlock, 0.0f);

    for (auto* s : { &inGain, &outGain, &hpfHz, &lpfHz, &toneHz, &rateHz, &loopGain })
        s->reset (fs, 0.03);
    for (auto* s : { &detFb, &link, &mix, &crushMix, &bits, &loopMix })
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
    loopWasOn = false;
    loopPos = 0;

    // Start every smoother at its current target so nothing sweeps on load
    updateBlockSettings();
    for (auto* s : { &inGain, &outGain, &hpfHz, &lpfHz, &toneHz, &rateHz, &satDrive, &loopGain })
        s->setCurrentAndTargetValue (s->getTargetValue());
    for (auto* s : { &detFb, &link, &mix, &crushMix, &bits, &bypassAmt, &satMix })
        s->setCurrentAndTargetValue (s->getTargetValue());
    loopMix.setCurrentAndTargetValue (0.0f);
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
    const int trim = jlimit (0, 2, (int) pOutTrim->load());

    inGain.setTargetValue (Decibels::decibelsToGain (pInput->load()));
    outGain.setTargetValue (Decibels::decibelsToGain (pOutput->load() + Tables::outTrimDb[(size_t) trim]));
    detFb.setTargetValue (pDetFb->load() * 0.01f);
    link.setTargetValue (pLink->load() * 0.01f);
    mix.setTargetValue (pMix->load() * 0.01f);
    crushMix.setTargetValue (pCrushMix->load() * 0.01f);
    bits.setTargetValue (pBits->load());
    bypassAmt.setTargetValue (pBypass->load() > 0.5f ? 1.0f : 0.0f);
    hpfHz.setTargetValue (pScHpf->load());
    lpfHz.setTargetValue (pScLpf->load());
    toneHz.setTargetValue (jmin (pTone->load(), (float) fs * 0.45f));
    loopGain.setTargetValue (Decibels::decibelsToGain (pLoopGain->load()));

    // The Rate knob's top position means "no decimation" at every sample rate
    const float rate = pRate->load();
    rateHz.setTargetValue (rate >= 47999.0f ? (float) fs : jmin (rate, (float) fs));

    satDrive.setTargetValue (Decibels::decibelsToGain (pSatDrive->load()));
    satMix.setTargetValue (pSatMix->load() * 0.01f);

    fet.setRatioIndex ((int) pRatio->load());
    fet.setThreshold (pThreshold->load());
    saturator.setMode ((int) pSatMode->load());

    const auto t = computeBallistics (ballistics.read(), tempo.bpm, tempo.beatsPerBar);
    fet.setTimes (t.attack, t.hold, t.release);

    const int listenIndex = pScListen->load() > 0.5f ? 3 : (int) pListen->load();
    for (int k = 0; k < (int) listenW.size(); ++k)
        listenW[(size_t) k].setTargetValue (k == listenIndex ? 1.0f : 0.0f);
}

void SynchroCompProcessor::storeMax (std::atomic<float>& a, float v) noexcept
{
    float prev = a.load (std::memory_order_relaxed);
    while (v > prev && ! a.compare_exchange_weak (prev, v, std::memory_order_relaxed)) {}
}

void SynchroCompProcessor::handleMidi (const MidiBuffer& midi) noexcept
{
    // Raw byte parsing: no MidiMessage objects, no allocation
    for (const auto meta : midi)
    {
        if (meta.numBytes < 3 || (meta.data[0] & 0xF0) != 0xB0)
            continue;

        const int cc = meta.data[1] & 0x7F;
        const float value = (float) (meta.data[2] & 0x7F) / 127.0f;

        if (learnArmed.load())
        {
            const int target = learnTarget.load();
            if (target >= 0)
            {
                for (auto& m : ccMap)               // one CC per parameter
                    if (m.load() == target)
                        m.store (-1);
                ccMap[(size_t) cc].store (target);
                learnArmed.store (false);
                learnCompleted.store (true);
            }
        }

        const int param = ccMap[(size_t) cc].load();
        if (param >= 0)
        {
            int s1, n1, s2, n2;
            ccFifo.prepareToWrite (1, s1, n1, s2, n2);
            if (n1 > 0)      ccEvents[(size_t) s1] = { param, value };
            else if (n2 > 0) ccEvents[(size_t) s2] = { param, value };
            ccFifo.finishedWrite (n1 + n2);
        }
    }
}

void SynchroCompProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals;   // FTZ/DAZ on x86 (SSE) and arm64 (FPCR) for this block

    handleMidi (midi);
    midi.clear();                    // nothing is sent on

    const int total = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    for (int ch = numIn; ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, total);

    const int numCh = jmin (numPrepared, buffer.getNumChannels(), numIn);
    if (numCh <= 0 || total == 0 || oversampler == nullptr)
        return;

    // ---- Loop Lab source (immutable data published by the message thread)
    const LoopData* loop = loopLab.acquireForAudio();
    const bool loopUsable = loop != nullptr && loop->length() > 1 && std::abs (loop->rate - fs) < 0.5;
    const bool loopOn = loopUsable && lecturerOn.load() && pLoopPlay->load() > 0.5f;
    int loopStart = 0, loopEnd = 1;
    if (loopUsable)
    {
        const int len = loop->length();
        loopStart = jlimit (0, len - 1, (int) (loopLab.getStartFraction() * len));
        loopEnd = jlimit (loopStart + 1, len, (int) (loopLab.getEndFraction() * len));
        if (loopOn && ! loopWasOn)
            loopPos = loopStart;
        if (loopPos < loopStart || loopPos >= loopEnd)
            loopPos = loopStart;
    }
    loopWasOn = loopOn;
    loopMix.setTargetValue (loopOn ? 1.0f : 0.0f);

    // ---- Tempo: the host, or the loop's own tempo while the loop plays
    tempo.update (getPlayHead(), total);
    int source = tempo.hostHasTempo ? 1 : 0;
    const double loopBpm = loopLab.getRegionBpm();
    if (loopOn && loopBpm > 0.0)
    {
        tempo.bpm = loopBpm;
        tempo.ppqAtBlockStart = (loopPos - loopStart) * loopBpm / (60.0 * fs);
        source = 2;
    }
    bpmNow.store ((float) tempo.bpm);
    tempoSource.store (source);
    beatsPerBar.store (tempo.beatsPerBar);
    ppq = tempo.ppqAtBlockStart;
    ppqStep = tempo.beatsPerSample();

    updateBlockSettings();

    chunkSrcPeak = 0.0f;
    chunkFetPeak = 0.0f;
    float grMax = 0.0f;
    for (int start = 0; start < total; start += maxBlock)
    {
        const int n = jmin (maxBlock, total - start);
        processChunk (buffer, start, n, numCh, loopUsable ? loop : nullptr);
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
    storeMax (grPeakHold, grMax);
    const float srcDb = Decibels::gainToDecibels (chunkSrcPeak, -100.0f);
    const float fetDb = Decibels::gainToDecibels (chunkFetPeak, -100.0f);
    storeMax (srcPeakDb, srcDb);
    storeMax (fetInPeakDb, fetDb);
    storeMax (inPeakHold, fetDb);
    storeMax (outPeakDb, Decibels::gainToDecibels (buffer.getMagnitude (0, total), -100.0f));

    if (gainMatchState.load (std::memory_order_acquire) == 1 && gmCount >= gmTarget)
        gainMatchState.store (2, std::memory_order_release);

    loopLab.playhead.store (loopOn ? loopPos : -1);
    loopLab.audioBlockFinished();
}

void SynchroCompProcessor::processChunk (AudioBuffer<float>& buffer, int start, int n, int numCh, const LoopData* loop)
{
    float* data[2] = { buffer.getWritePointer (0), numCh > 1 ? buffer.getWritePointer (1) : nullptr };
    float* dryW[2] = { dryBuf.getWritePointer (0), dryBuf.getWritePointer (1) };
    float* delW[2] = { deltaBuf.getWritePointer (0), deltaBuf.getWritePointer (1) };
    float* scW[2]  = { scBuf.getWritePointer (0), scBuf.getWritePointer (1) };

    const float colourFromInput = 0.35f * jmax (0.0f, pInput->load()) / 36.0f;
    const float colourScale = fet.isAllIn() ? 2.0f : 1.0f;
    float chunkGr = 0.0f;

    // Loop Lab read positions (loop data is immutable; reads only)
    int loopStart = 0, loopEnd = 1, loopCh = 0;
    const float* loopRd[2] = { nullptr, nullptr };
    if (loop != nullptr)
    {
        const int len = loop->length();
        loopStart = jlimit (0, len - 1, (int) (loopLab.getStartFraction() * len));
        loopEnd = jlimit (loopStart + 1, len, (int) (loopLab.getEndFraction() * len));
        loopCh = loop->audio.getNumChannels();
        loopRd[0] = loop->audio.getReadPointer (0);
        loopRd[1] = loop->audio.getReadPointer (jmin (1, loopCh - 1));
    }

    // ---- [0] Loop Lab injection  [1] Input gain  [2] FET engine  [3] apply gain, tap Delta ---- (base rate)
    for (int i = 0; i < n; ++i)
    {
        const float hp = hpfHz.getNextValue(), lp = lpfHz.getNextValue();
        if ((i & 15) == 0)
            scFilter.setCutoffs (hp, lp);

        const float g = inGain.getNextValue();
        const float fb = detFb.getNextValue();
        const float lk = link.getNextValue();
        const float lm = loopMix.getNextValue();     // 20 ms crossfade between track input and loop
        const float lg = loopGain.getNextValue();

        float loopS[2] {};
        if (loopRd[0] != nullptr && lm > 0.0f)
        {
            if (loopPos < loopStart || loopPos >= loopEnd)
                loopPos = loopStart;
            loopS[0] = loopRd[0][loopPos] * lg;
            loopS[1] = loopRd[1][loopPos] * lg;
            ++loopPos;
        }

        float x[2] {}, det[2] {}, gains[2] { 1.0f, 1.0f };
        for (int ch = 0; ch < numCh; ++ch)
        {
            float in = data[ch][start + i];
            if (! std::isfinite (in))   // never let a host NaN/Inf into the filters
            {
                in = 0.0f;
                nonFiniteSeen = true;
            }
            in += lm * (loopS[ch] - in);
            chunkSrcPeak = jmax (chunkSrcPeak, std::abs (in));

            dryW[ch][i] = in;
            x[ch] = in * g;
            chunkFetPeak = jmax (chunkFetPeak, std::abs (x[ch]));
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

    // ---- [5] Crusher  [6] Output  [7] Parallel Inject  [8] Listen + bypass  [9] safety ---- (base rate)
    const bool measuring = gainMatchState.load (std::memory_order_acquire) == 1;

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

            y = jlimit (-safetyCeiling, safetyCeiling, y);
            data[ch][start + i] = y;

            if (measuring)
            {
                gmDry += (double) dryD * dryD;
                gmWet += (double) y * y;
            }
        }

        if (measuring)
            ++gmCount;

        dryDelay.advance();
        deltaDelay.advance();
        scDelay.advance();
    }
}

// ---------------------------------------------------------------- message-thread housekeeping

void SynchroCompProcessor::timerCallback()
{
    lecturerOn.store (isLecturerMode());

    // MIDI CC values -> parameters (host is notified, so automation write works)
    {
        int s1, n1, s2, n2;
        ccFifo.prepareToRead (ccFifo.getNumReady(), s1, n1, s2, n2);
        const auto& params = getParameters();
        auto apply = [&params, this] (int start, int count)
        {
            for (int i = 0; i < count; ++i)
            {
                const auto& e = ccEvents[(size_t) (start + i)];
                if (isPositiveAndBelow (e.param, params.size()))
                    params[e.param]->setValueNotifyingHost (e.value);
            }
        };
        apply (s1, n1);
        apply (s2, n2);
        ccFifo.finishedRead (n1 + n2);
    }

    if (learnCompleted.exchange (false))
    {
        saveCcMapToState();
        const int target = learnTarget.load();
        if (isPositiveAndBelow (target, getParameters().size()))
        {
            utilityStatus = "MIDI learned: " + getParameters()[target]->getName (32);
            utilityStatusTime = Time::getMillisecondCounter();
        }
        learnTarget.store (-1);
    }

    if (gainMatchState.load (std::memory_order_acquire) == 2)
    {
        const double perSample = gmDry / (double) jmax ((int64) 1, gmCount);
        if (perSample < 1.0e-9)
        {
            utilityStatus = "Gain match: no signal";
        }
        else
        {
            const double delta = 10.0 * std::log10 (gmDry / jmax (1.0e-20, gmWet));
            const float newOut = jlimit (-24.0f, 24.0f, getParamValue (IDs::output) + (float) delta);
            setParamValue (IDs::output, newOut);
            utilityStatus = "Gain matched: Output " + String (newOut, 1) + " dB";
        }
        utilityStatusTime = Time::getMillisecondCounter();
        gainMatchState.store (0);
    }

    if (utilityStatus.isNotEmpty() && gainMatchState.load() == 0 && ! learnArmed.load()
        && Time::getMillisecondCounter() - utilityStatusTime > 4000)
        utilityStatus = {};

    // Mirror the Loop Lab file and locators for getStateInformation (any thread)
    // (while loading, or if a recalled file is missing, keep the saved path)
    if (auto d = loopLab.getData(); d != nullptr || (! loopLab.isLoading() && loopLab.getStatus().isEmpty()))
    {
        const SpinLock::ScopedLockType sl (loopInfoLock);
        loopInfo.path = d != nullptr ? d->file.getFullPathName() : String();
        loopInfo.start = loopLab.getStartFraction();
        loopInfo.end = loopLab.getEndFraction();
        loopInfo.bars = loopLab.getBarsOverride();
    }
}

void SynchroCompProcessor::parameterGestureChanged (int parameterIndex, bool gestureIsStarting)
{
    if (gestureIsStarting && learnArmed.load())
        learnTarget.store (parameterIndex);
}

void SynchroCompProcessor::armMidiLearn (bool armed)
{
    learnTarget.store (-1);
    learnArmed.store (armed);
    utilityStatus = armed ? "MIDI LEARN: move a control, then a MIDI CC" : String();
    utilityStatusTime = Time::getMillisecondCounter();
}

int SynchroCompProcessor::getMappedCcCount() const noexcept
{
    int count = 0;
    for (auto& m : ccMap)
        count += m.load() >= 0 ? 1 : 0;
    return count;
}

void SynchroCompProcessor::clearMidiMappings()
{
    for (auto& m : ccMap)
        m.store (-1);
    saveCcMapToState();
    utilityStatus = "MIDI mappings cleared";
    utilityStatusTime = Time::getMillisecondCounter();
}

void SynchroCompProcessor::saveCcMapToState()
{
    StringArray entries;
    const auto& params = getParameters();
    for (int cc = 0; cc < 128; ++cc)
    {
        const int p = ccMap[(size_t) cc].load();
        if (auto* rp = isPositiveAndBelow (p, params.size()) ? dynamic_cast<RangedAudioParameter*> (params[p]) : nullptr)
            entries.add (String (cc) + "=" + rp->paramID);
    }
    apvts.state.setProperty (IDs::ccMap, entries.joinIntoString (";"), nullptr);
}

void SynchroCompProcessor::loadCcMapFromState()
{
    for (auto& m : ccMap)
        m.store (-1);

    const auto entries = StringArray::fromTokens (apvts.state.getProperty (IDs::ccMap).toString(), ";", "");
    const auto& params = getParameters();
    for (const auto& e : entries)
    {
        const int cc = e.upToFirstOccurrenceOf ("=", false, false).getIntValue();
        const auto id = e.fromFirstOccurrenceOf ("=", false, false);
        if (! isPositiveAndBelow (cc, 128))
            continue;
        for (int i = 0; i < params.size(); ++i)
            if (auto* rp = dynamic_cast<RangedAudioParameter*> (params[i]); rp != nullptr && rp->paramID == id)
                ccMap[(size_t) cc].store (i);
    }
}

void SynchroCompProcessor::startGainMatch()
{
    if (gainMatchState.load() != 0)
        return;
    gmDry = gmWet = 0.0;
    gmCount = 0;
    gmTarget = (int64) (3.0 * fs);
    utilityStatus = "Gain match: measuring 3 s - keep the music playing";
    utilityStatusTime = Time::getMillisecondCounter();
    gainMatchState.store (1, std::memory_order_release);
}

void SynchroCompProcessor::resetTrim()
{
    setParamValue (IDs::output, 0.0f);
    setParamValue (IDs::outTrim, 0.0f);
    utilityStatus = "Output back to unity (0 dB)";
    utilityStatusTime = Time::getMillisecondCounter();
}

// ---------------------------------------------------------------- A/B compare

int SynchroCompProcessor::getActiveSlot() const
{
    return jlimit (0, 1, (int) apvts.state.getProperty (IDs::activeSlot, 0));
}

void SynchroCompProcessor::captureSlot (int slot)
{
    ValueTree snap (slotType);
    snap.setProperty (slotProp, slot, nullptr);
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*> (p); rp != nullptr && ! excludedFromSnapshots (rp->paramID))
        {
            ValueTree v (snapParamType);
            v.setProperty (snapId, rp->paramID, nullptr);
            v.setProperty (snapValue, rp->getValue(), nullptr);
            snap.appendChild (v, nullptr);
        }

    for (int i = apvts.state.getNumChildren(); --i >= 0;)
        if (auto c = apvts.state.getChild (i); c.hasType (slotType) && (int) c.getProperty (slotProp) == slot)
            apvts.state.removeChild (i, nullptr);
    apvts.state.appendChild (snap, nullptr);
}

void SynchroCompProcessor::applySlot (int slot)
{
    for (auto c : apvts.state)
        if (c.hasType (slotType) && (int) c.getProperty (slotProp) == slot)
            for (auto v : c)
                if (auto* p = apvts.getParameter (v.getProperty (snapId).toString()))
                {
                    p->beginChangeGesture();
                    p->setValueNotifyingHost ((float) v.getProperty (snapValue));
                    p->endChangeGesture();
                }
}

void SynchroCompProcessor::switchToSlot (int slot)
{
    slot = jlimit (0, 1, slot);
    const int active = getActiveSlot();
    if (slot == active)
        return;

    captureSlot (active);
    bool exists = false;
    for (auto c : apvts.state)
        exists = exists || (c.hasType (slotType) && (int) c.getProperty (slotProp) == slot);

    if (exists)
        applySlot (slot);
    else
        captureSlot (slot);       // first visit: B starts as a copy of A

    apvts.state.setProperty (IDs::activeSlot, slot, nullptr);
}

void SynchroCompProcessor::copyActiveToOther()
{
    const int active = getActiveSlot();
    captureSlot (1 - active);
    utilityStatus = active == 0 ? "Copied A -> B" : "Copied B -> A";
    utilityStatusTime = Time::getMillisecondCounter();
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

    // 1) Everything (except Bypass and the Loop Lab transport) back to default
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*> (p);
            rp != nullptr && rp->paramID != IDs::bypass && rp->paramID != IDs::loopPlay && rp->paramID != IDs::loopGain)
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
    {
        apvts.state.setProperty (IDs::lecturerMode, true, nullptr);
        lecturerOn.store (true);
    }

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
    state.setProperty (IDs::stateVersion, 3, nullptr);
    state.setProperty (IDs::presetIndex, currentProgram.load(), nullptr);
    {
        // The Loop Lab saves only the file path and locators; audio is reloaded on recall
        const SpinLock::ScopedLockType sl (loopInfoLock);
        state.setProperty (IDs::loopFile, loopInfo.path, nullptr);
        state.setProperty (IDs::loopStart, loopInfo.start, nullptr);
        state.setProperty (IDs::loopEnd, loopInfo.end, nullptr);
        state.setProperty (IDs::loopBars, loopInfo.bars, nullptr);
    }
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

            lecturerOn.store ((bool) tree.getProperty (IDs::lecturerMode, false));
            loadCcMapFromState();

            LoopInfo info;
            info.path  = tree.getProperty (IDs::loopFile).toString();
            info.start = (double) tree.getProperty (IDs::loopStart, 0.0);
            info.end   = (double) tree.getProperty (IDs::loopEnd, 1.0);
            info.bars  = (int) tree.getProperty (IDs::loopBars, 0);
            {
                const SpinLock::ScopedLockType sl (loopInfoLock);
                loopInfo = info;
            }
            loopLab.requestRestore (info.path, info.start, info.end, info.bars);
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

    // Any parameter missing from an older project gets its default. For v0.1.2's
    // new ones that means Threshold -18 dBFS (the old fixed value), Output Trim 0 dB,
    // Loop Gain 0 dB, Loop Play off: older projects sound exactly as they did.
    for (auto* p : getParameters())
        if (auto* rp = dynamic_cast<RangedAudioParameter*> (p))
            if (! findParam (rp->paramID.toRawUTF8()).isValid())
                addParam (rp->paramID.toRawUTF8(), rp->convertFrom0to1 (rp->getDefaultValue()));

    state.setProperty (IDs::stateVersion, 3, nullptr);
}

// ---------------------------------------------------------------- UI helpers

bool SynchroCompProcessor::isLecturerMode() const
{
    return (bool) apvts.state.getProperty (IDs::lecturerMode, false);
}

void SynchroCompProcessor::setLecturerMode (bool on)
{
    apvts.state.setProperty (IDs::lecturerMode, on, nullptr);
    lecturerOn.store (on);

    // Listen buttons and the Loop Lab only exist in Lecturer mode, so leaving it returns
    // to the normal output (the listen/loop crossfades make this click-free)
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

float SynchroCompProcessor::getParamValue (const String& id) const
{
    if (auto* p = apvts.getParameter (id))
        return p->convertFrom0to1 (p->getValue());
    return 0.0f;
}

AudioProcessorEditor* SynchroCompProcessor::createEditor()
{
    return new SynchroCompEditor (*this);
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SynchroCompProcessor();
}
