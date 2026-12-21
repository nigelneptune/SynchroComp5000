#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_events/juce_events.h>
#include <atomic>
#include <memory>
#include <vector>

// Loop Lab: a WAV/AIFF loop or one-shot for Lecturer mode.
//
// Threading contract
//  - Files are read, resampled and analysed (peaks, onsets, BPM) on a background
//    ThreadPool job. Results are installed on the message thread.
//  - Installed LoopData is immutable. The audio thread only ever sees a raw
//    pointer published through an atomic; the old data is kept alive (shared_ptr
//    in a retire list) until the audio thread has finished at least two more
//    blocks, then released on the message thread. No locks, no allocation and no
//    file I/O ever happen on the audio thread.
struct LoopData
{
    juce::AudioBuffer<float> audio;          // resampled to the playback rate, 1 or 2 channels
    double rate = 48000.0;
    juce::File file;
    juce::String name;
    std::vector<int> onsets;                 // detected hits, in samples
    double rawBpm = 0.0;                     // whole-file estimate; 0 = one-shot / unknown
    std::vector<float> peakMin, peakMax;     // waveform overview (mono)
    static constexpr int numPeaks = 2048;

    int length() const noexcept { return audio.getNumSamples(); }
};

struct LearnResult
{
    float peakDb = -100.0f, rmsDb = -100.0f, suggestDb = 0.0f;
    bool valid = false;
};

class LoopLab : private juce::Timer
{
public:
    LoopLab();
    ~LoopLab() override;

    // ---------------- message thread
    void loadFile (const juce::File& file);
    void clear();
    std::shared_ptr<const LoopData> getData() const { return current; }
    bool isLoading() const noexcept { return loading.load() || restoreQueued.load(); }   // includes a queued session recall
    juce::String getStatus() const { return status; }

    void setLocators (double startFraction, double endFraction);
    double getStartFraction() const noexcept { return startFrac.load(); }
    double getEndFraction() const noexcept   { return endFrac.load(); }
    void resetLocators()                     { setLocators (0.0, 1.0); }
    void snapLocatorsToZeroCrossings();

    void setBarsOverride (int bars);         // 0 = Auto, else 1/2/4/8
    int getBarsOverride() const noexcept { return barsOverride; }
    void autoDetectBpm()                    { setBarsOverride (0); }
    double getRegionBpm() const noexcept    { return regionBpm.load(); }   // 0 = one-shot (follow host)
    int getRegionBeats() const noexcept     { return regionBeats; }

    void learn (std::function<void (LearnResult)> onDone);  // scans L..R off-thread

    // Session recall. Safe from any thread: picked up by the message-thread timer.
    void requestRestore (const juce::String& path, double start, double end, int bars);

    std::function<void()> onChange;          // data, locators or tempo changed

    // ---------------- any thread
    void setPlaybackRate (double sr) noexcept { playbackRate.store (sr); }

    // ---------------- audio thread
    const LoopData* acquireForAudio() const noexcept { return live.load (std::memory_order_acquire); }
    void audioBlockFinished() noexcept               { audioBlocks.fetch_add (1, std::memory_order_release); }
    std::atomic<int> playhead { -1 };        // written by the audio thread for the UI (-1 = stopped)

private:
    void timerCallback() override;
    void install (std::shared_ptr<const LoopData> data);
    void updateRegionTempo();
    static std::shared_ptr<LoopData> readAndAnalyse (const juce::File& file, double targetRate, juce::String& error);

    juce::ThreadPool pool { 1 };
    std::shared_ptr<const LoopData> current;
    std::atomic<const LoopData*> live { nullptr };
    std::vector<std::pair<std::shared_ptr<const LoopData>, juce::uint64>> retired;
    std::atomic<juce::uint64> audioBlocks { 0 };

    std::atomic<double> playbackRate { 48000.0 };
    std::atomic<double> startFrac { 0.0 }, endFrac { 1.0 };
    std::atomic<double> regionBpm { 0.0 };
    int regionBeats = 0, barsOverride = 0;

    std::atomic<bool> loading { false };
    std::atomic<int> loadGeneration { 0 };
    juce::String status;
    double reloadTriedRate = 0.0;

    juce::SpinLock restoreLock;              // never touched by the audio thread
    bool restorePending = false;
    std::atomic<bool> restoreQueued { false };
    juce::String restorePath;
    double restoreStart = 0.0, restoreEnd = 1.0;
    int restoreBars = 0;

    JUCE_DECLARE_WEAK_REFERENCEABLE (LoopLab)
    JUCE_DECLARE_NON_COPYABLE (LoopLab)
};
