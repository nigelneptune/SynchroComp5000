#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include "Parameters.h"
#include "dsp/TempoSync.h"
#include "dsp/SidechainFilter.h"
#include "dsp/FetEngine.h"
#include "dsp/Saturator.h"
#include "dsp/Crusher.h"
#include "dsp/LatencyDelay.h"
#include "dsp/GrFifo.h"
#include "dsp/Timing.h"
#include "loop/LoopLab.h"

class SynchroCompProcessor : public juce::AudioProcessor,
                             private juce::AsyncUpdater,
                             private juce::Timer,
                             private juce::AudioProcessorParameter::Listener
{
public:
    SynchroCompProcessor();
    ~SynchroCompProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }      // MIDI CC learn
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    // Program 0 = Init (all defaults), 1..10 = factory bank. Hosts see the same
    // list as the preset menu in the plugin header (VST3 program list / AU factory presets).
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram.load(); }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    // ---------------- UI-facing (message thread)
    bool isLecturerMode() const;
    void setLecturerMode (bool on);
    int getLessonSlot() const;
    void applyLesson (int lessonIndex);       // 0..3, same presets as factory programs 3..6
    void applyPreset (int programIndex);      // 0 = Init, 1..10 = factory bank
    void setParamValue (const juce::String& id, float realValue);
    float getParamValue (const juce::String& id) const;

    // A/B compare (snapshots live in the state tree, so they are saved with the project)
    int getActiveSlot() const;
    void switchToSlot (int slot);
    void copyActiveToOther();

    // MIDI learn: arm, move a control, then move a CC
    void armMidiLearn (bool armed);
    bool isMidiLearnArmed() const noexcept { return learnArmed.load(); }
    int getMappedCcCount() const noexcept;
    void clearMidiMappings();

    // Auto-Gain Trim: measures dry vs processed loudness for 3 s, then sets Output to match
    void startGainMatch();
    int getGainMatchState() const noexcept { return gainMatchState.load(); }   // 0 idle, 1 measuring
    juce::String getUtilityStatus() const { return utilityStatus; }
    void resetTrim();                          // Output 0 dB, Output Trim 0 dB

    void resetPeakHold() noexcept { grPeakHold.store (0.0f); inPeakHold.store (-100.0f); }

    juce::AudioProcessorValueTreeState apvts;
    BallisticParams ballistics;               // cached pointers, also used by the Loop Lab overlays
    GrFifo grFifo;
    LoopLab loopLab;

    // Meter values written by the audio thread, read by the editor timer.
    // Peaks are max-held until the UI reads them with takePeak(), so short
    // overs between two UI frames are never missed.
    std::atomic<float> grNow { 0.0f }, srcPeakDb { -100.0f }, outPeakDb { -100.0f }, fetInPeakDb { -100.0f };
    std::atomic<float> grPeakHold { 0.0f }, inPeakHold { -100.0f };   // until Reset Peak Hold
    std::atomic<float> bpmNow { 120.0f };
    std::atomic<int> tempoSource { 0 };       // 0 = internal 120, 1 = host, 2 = Loop Lab
    std::atomic<int> beatsPerBar { 4 };
    std::atomic<int> guardTrips { 0 };        // times the NaN/Inf guard had to reset the DSP

    static float takePeak (std::atomic<float>& a) noexcept { return a.exchange (-100.0f); }

private:
    void handleAsyncUpdate() override;
    void timerCallback() override;
    void parameterValueChanged (int, float) override {}
    void parameterGestureChanged (int parameterIndex, bool gestureIsStarting) override;

    void updateBlockSettings();
    void processChunk (juce::AudioBuffer<float>& buffer, int start, int n, int numCh, const LoopData* loop);
    void handleMidi (const juce::MidiBuffer& midi) noexcept;
    void resetDsp();
    static void storeMax (std::atomic<float>& a, float v) noexcept;
    void migrateState (juce::ValueTree& state);
    void captureSlot (int slot);
    void applySlot (int slot);
    void saveCcMapToState();
    void loadCcMapFromState();

    static constexpr float safetyCeiling = 8.0f;  // +18 dBFS hard stop: only reached by a runaway, never in normal use

    std::atomic<int> currentProgram { 0 }, pendingProgram { -1 };
    std::atomic<bool> lecturerOn { false };       // mirror of the state property for the audio thread

    // Parameter handles
    std::atomic<float>* pInput {};  std::atomic<float>* pOutput {}; std::atomic<float>* pRatio {};
    std::atomic<float>* pDetFb {};  std::atomic<float>* pLink {};   std::atomic<float>* pThreshold {};
    std::atomic<float>* pScHpf {};  std::atomic<float>* pScLpf {}; std::atomic<float>* pScListen {};
    std::atomic<float>* pSatMode {}; std::atomic<float>* pSatDrive {}; std::atomic<float>* pSatMix {};
    std::atomic<float>* pBits {};   std::atomic<float>* pRate {}; std::atomic<float>* pTone {}; std::atomic<float>* pCrushMix {};
    std::atomic<float>* pMix {};    std::atomic<float>* pListen {}; std::atomic<float>* pBypass {};
    std::atomic<float>* pOutTrim {}; std::atomic<float>* pLoopGain {}; std::atomic<float>* pLoopPlay {};
    juce::AudioParameterBool* bypassParam = nullptr;

    // DSP
    TempoSync tempo;
    SidechainFilter scFilter;
    FetEngine fet;
    Saturator saturator;
    Crusher crusher;
    LatencyDelay dryDelay, deltaDelay, scDelay;   // every tap that bypasses the oversampler is delayed by its latency
    std::array<OnePole, 2> dcBlock;
    float dcCoef = 0.0f;
    OnePole colourSmooth;                         // ~10 ms: FET colour never steps on input / All-In jumps
    float colourCoef = 1.0f;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;

    // Smoothing (zipper-free)
    using Mult = juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative>;
    using Lin  = juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>;
    Mult inGain, outGain, hpfHz, lpfHz, toneHz, rateHz, loopGain;
    Lin detFb, link, mix, crushMix, bits, bypassAmt, loopMix;
    Mult satDrive; Lin satMix;                     // run at the oversampled rate
    std::array<Lin, 4> listenW;                     // Compressed, Dry, Delta, SC Listen

    // Scratch buffers (allocated in prepareToPlay)
    juce::AudioBuffer<float> dryBuf, deltaBuf, scBuf;
    std::vector<float> colourBuf;

    double fs = 48000.0;
    int maxBlock = 512;
    int numPrepared = 2;
    int latency = 0;

    // GR trace decimation
    int traceCounter = 0, traceInterval = 64;
    float traceMax = 0.0f;
    double ppq = 0.0, ppqStep = 0.0;
    bool nonFiniteSeen = false;

    // Loop Lab playback (audio thread)
    int loopPos = 0;
    bool loopWasOn = false;
    float chunkSrcPeak = 0.0f, chunkFetPeak = 0.0f;

    // MIDI CC map: CC number -> parameter index (-1 = none). Written on the message
    // thread, read lock-free on the audio thread.
    std::array<std::atomic<int>, 128> ccMap;
    std::atomic<bool> learnArmed { false }, learnCompleted { false };
    std::atomic<int> learnTarget { -1 };
    struct CcEvent { int param; float value; };
    juce::AbstractFifo ccFifo { 256 };
    std::array<CcEvent, 256> ccEvents {};

    // Gain match (audio thread accumulates while state == 1)
    std::atomic<int> gainMatchState { 0 };        // 0 idle, 1 measuring, 2 done
    double gmDry = 0.0, gmWet = 0.0;
    juce::int64 gmCount = 0, gmTarget = 0;
    juce::String utilityStatus;
    juce::uint32 utilityStatusTime = 0;

    // Loop Lab file + locators, mirrored on the message thread for getStateInformation
    struct LoopInfo { juce::String path; double start = 0.0, end = 1.0; int bars = 0; };
    juce::SpinLock loopInfoLock;
    LoopInfo loopInfo;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SynchroCompProcessor)
};
