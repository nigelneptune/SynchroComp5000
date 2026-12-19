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

class SynchroCompProcessor : public juce::AudioProcessor
{
public:
    SynchroCompProcessor();
    ~SynchroCompProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override { return bypassParam; }

    // --- UI-facing (message thread)
    bool isLecturerMode() const;
    void setLecturerMode (bool on);
    int getLessonSlot() const;
    void applyLesson (int index);
    void setParamValue (const juce::String& id, float realValue);

    juce::AudioProcessorValueTreeState apvts;
    GrFifo grFifo;

    // Meter values written by the audio thread, read by the editor timer
    std::atomic<float> grNow { 0.0f }, inPeakDb { -100.0f }, outPeakDb { -100.0f };
    std::atomic<float> bpmNow { 120.0f };
    std::atomic<bool> hostTempo { false };
    std::atomic<int> beatsPerBar { 4 };

private:
    void updateBlockSettings();
    void processChunk (juce::AudioBuffer<float>& buffer, int start, int n, int numCh);

    // Parameter handles
    std::atomic<float>* pInput {};  std::atomic<float>* pOutput {}; std::atomic<float>* pRatio {};
    std::atomic<float>* pDetFb {};  std::atomic<float>* pLink {};
    std::atomic<float>* pAtkSync {}; std::atomic<float>* pAtkDiv {}; std::atomic<float>* pAtkMs {};
    std::atomic<float>* pRelSync {}; std::atomic<float>* pRelDiv {}; std::atomic<float>* pRelMs {};
    std::atomic<float>* pHoldDiv {}; std::atomic<float>* pHoldMs {};
    std::atomic<float>* pScHpf {};  std::atomic<float>* pScLpf {}; std::atomic<float>* pScListen {};
    std::atomic<float>* pSatMode {}; std::atomic<float>* pSatDrive {}; std::atomic<float>* pSatMix {};
    std::atomic<float>* pBits {};   std::atomic<float>* pRate {}; std::atomic<float>* pTone {}; std::atomic<float>* pCrushMix {};
    std::atomic<float>* pMix {};    std::atomic<float>* pListen {}; std::atomic<float>* pBypass {};
    juce::AudioParameterBool* bypassParam = nullptr;

    // DSP
    TempoSync tempo;
    SidechainFilter scFilter;
    FetEngine fet;
    Saturator saturator;
    Crusher crusher;
    LatencyDelay dryDelay, deltaDelay;
    std::array<OnePole, 2> dcBlock;
    float dcCoef = 0.0f;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;

    // Smoothing (zipper-free)
    using Mult = juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative>;
    using Lin  = juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>;
    Mult inGain, outGain, hpfHz, lpfHz, toneHz, rateHz;
    Lin detFb, link, mix, crushMix, bits, bypassAmt;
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
    float inDbForColour = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SynchroCompProcessor)
};
