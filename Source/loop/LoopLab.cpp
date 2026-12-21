#include "LoopLab.h"
#include <cmath>
#include <numeric>

using namespace juce;

namespace
{
    constexpr double maxSeconds = 120.0;        // loops and one-shots; longer files are truncated

    // ---------------------------------------------------------------- analysis helpers (background thread)

    std::vector<float> monoOf (const AudioBuffer<float>& b)
    {
        std::vector<float> m ((size_t) b.getNumSamples(), 0.0f);
        const float scale = 1.0f / (float) jmax (1, b.getNumChannels());
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
        {
            const float* s = b.getReadPointer (ch);
            for (size_t i = 0; i < m.size(); ++i)
                m[i] += s[i] * scale;
        }
        return m;
    }

    void buildPeaks (const std::vector<float>& mono, LoopData& d)
    {
        d.peakMin.assign (LoopData::numPeaks, 0.0f);
        d.peakMax.assign (LoopData::numPeaks, 0.0f);
        const double per = (double) mono.size() / LoopData::numPeaks;
        for (int p = 0; p < LoopData::numPeaks; ++p)
        {
            const auto a = (size_t) (p * per), b = jmin (mono.size(), (size_t) ((p + 1) * per) + 1);
            float lo = 0.0f, hi = 0.0f;
            for (size_t i = a; i < b; ++i) { lo = jmin (lo, mono[i]); hi = jmax (hi, mono[i]); }
            d.peakMin[(size_t) p] = lo;
            d.peakMax[(size_t) p] = hi;
        }
    }

    // Onset strength: rise in log energy of the first difference (emphasises
    // drum attacks over sustained bass), on a ~10 ms hop.
    std::vector<float> onsetStrength (const std::vector<float>& mono, int hop)
    {
        const size_t frames = mono.size() / (size_t) hop;
        std::vector<float> flux (frames, 0.0f);
        float prevLog = -100.0f, prevSample = 0.0f;
        for (size_t f = 0; f < frames; ++f)
        {
            double e = 0.0;
            for (int i = 0; i < hop; ++i)
            {
                const float x = mono[f * (size_t) hop + (size_t) i];
                const float d = x - prevSample;
                prevSample = x;
                e += (double) d * d;
            }
            const float lg = 10.0f * (float) std::log10 (e / hop + 1.0e-10);
            flux[f] = jmax (0.0f, lg - prevLog);
            prevLog = lg;
        }
        return flux;
    }

    std::vector<int> pickOnsets (const std::vector<float>& flux, int hop, double rate)
    {
        std::vector<int> onsets;
        if (flux.size() < 3)
            return onsets;

        const double mean = std::accumulate (flux.begin(), flux.end(), 0.0) / (double) flux.size();
        double var = 0.0;
        for (auto f : flux) var += (f - mean) * (f - mean);
        const float thresh = (float) jmax (3.0, mean + 1.2 * std::sqrt (var / (double) flux.size()));
        const int minGapFrames = jmax (1, (int) (0.08 * rate / hop));   // 80 ms

        int last = -minGapFrames;
        for (int f = 1; f + 1 < (int) flux.size(); ++f)
        {
            const float v = flux[(size_t) f];
            if (v >= thresh && v >= flux[(size_t) f - 1] && v >= flux[(size_t) f + 1] && f - last >= minGapFrames)
            {
                onsets.push_back (f * hop);
                last = f;
            }
        }
        return onsets;
    }

    // Beat period from the autocorrelation of the onset strength, 70..180 BPM
    double estimateBpm (const std::vector<float>& flux, int hop, double rate)
    {
        const double hopSec = hop / rate;
        if (flux.size() * hopSec < 1.5)
            return 0.0;                                             // one-shot

        const int minLag = jmax (1, (int) std::floor (60.0 / 180.0 / hopSec));
        const int maxLag = (int) std::ceil (60.0 / 70.0 / hopSec);
        if (maxLag * 2 >= (int) flux.size())
            return 0.0;

        auto ac = [&flux] (int lag)
        {
            double s = 0.0;
            for (size_t i = (size_t) lag; i < flux.size(); ++i)
                s += (double) flux[i] * flux[i - (size_t) lag];
            return s / (double) (flux.size() - (size_t) lag);
        };

        double best = 0.0; int bestLag = 0;
        for (int lag = minLag; lag <= maxLag; ++lag)
        {
            const double score = ac (lag) + 0.5 * ac (lag * 2);     // reward a consistent pulse
            if (score > best) { best = score; bestLag = lag; }
        }
        return bestLag > 0 ? 60.0 / (bestLag * hopSec) : 0.0;
    }
}

// ---------------------------------------------------------------- LoopLab

LoopLab::LoopLab()
{
    startTimerHz (10);
}

LoopLab::~LoopLab()
{
    stopTimer();
    ++loadGeneration;
    pool.removeAllJobs (true, 10000);
    live.store (nullptr);
}

std::shared_ptr<LoopData> LoopLab::readAndAnalyse (const File& file, double targetRate, String& error)
{
    AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr)
    {
        error = "Can't read " + file.getFileName() + " (WAV or AIFF only)";
        return nullptr;
    }

    const int numCh = (int) jlimit<unsigned int> (1, 2, reader->numChannels);
    const auto srcLen = (int) jmin<int64> (reader->lengthInSamples, (int64) (maxSeconds * reader->sampleRate));
    if (srcLen < 64)
    {
        error = file.getFileName() + " is too short";
        return nullptr;
    }

    AudioBuffer<float> src (numCh, srcLen);
    reader->read (&src, 0, srcLen, 0, true, numCh > 1);

    auto d = std::make_shared<LoopData>();
    d->file = file;
    d->name = file.getFileNameWithoutExtension();
    d->rate = targetRate;

    // Resample once here so the audio thread just reads samples
    const double ratio = reader->sampleRate / targetRate;
    if (std::abs (ratio - 1.0) < 1.0e-9)
    {
        d->audio = std::move (src);
    }
    else
    {
        const int outLen = jmax (1, (int) std::floor (srcLen / ratio) - 4);
        d->audio.setSize (numCh, outLen);
        for (int ch = 0; ch < numCh; ++ch)
        {
            LagrangeInterpolator interp;
            interp.process (ratio, src.getReadPointer (ch), d->audio.getWritePointer (ch), outLen);
        }
    }

    // Sanitise: a broken file must never put NaN/Inf into the compressor
    for (int ch = 0; ch < d->audio.getNumChannels(); ++ch)
    {
        float* s = d->audio.getWritePointer (ch);
        for (int i = 0; i < d->audio.getNumSamples(); ++i)
            if (! std::isfinite (s[i])) s[i] = 0.0f;
    }

    const auto mono = monoOf (d->audio);
    buildPeaks (mono, *d);
    const int hop = jmax (64, (int) (targetRate * 0.01));
    const auto flux = onsetStrength (mono, hop);
    d->onsets = pickOnsets (flux, hop, targetRate);
    d->rawBpm = estimateBpm (flux, hop, targetRate);
    return d;
}

void LoopLab::loadFile (const File& file)
{
    const int generation = ++loadGeneration;
    const double rate = playbackRate.load();
    loading = true;
    status = "Loading " + file.getFileName() + "...";
    if (onChange) onChange();

    WeakReference<LoopLab> weak (this);
    pool.addJob ([weak, file, rate, generation]
    {
        String error;
        auto data = readAndAnalyse (file, rate, error);

        MessageManager::callAsync ([weak, data, error, generation]
        {
            auto* self = weak.get();
            if (self == nullptr || generation != self->loadGeneration.load())
                return;                                            // superseded or closed

            self->loading = false;
            if (data == nullptr)
            {
                self->status = error;
                if (self->onChange) self->onChange();
                return;
            }
            self->status = {};
            self->install (data);
        });
    });
}

void LoopLab::install (std::shared_ptr<const LoopData> data)
{
    if (current != nullptr)
        retired.emplace_back (current, audioBlocks.load (std::memory_order_acquire));

    current = std::move (data);
    live.store (current.get(), std::memory_order_release);
    updateRegionTempo();
    if (onChange) onChange();
}

void LoopLab::clear()
{
    ++loadGeneration;
    loading = false;
    status = {};
    if (current != nullptr)
        retired.emplace_back (current, audioBlocks.load (std::memory_order_acquire));
    current.reset();
    live.store (nullptr, std::memory_order_release);
    startFrac = 0.0;
    endFrac = 1.0;
    updateRegionTempo();
    if (onChange) onChange();
}

void LoopLab::timerCallback()
{
    // Release retired loops once the audio thread has moved on
    const auto now = audioBlocks.load (std::memory_order_acquire);
    retired.erase (std::remove_if (retired.begin(), retired.end(),
                                   [now] (const auto& r) { return now >= r.second + 2; }),
                   retired.end());

    // Session recall requested from the host's thread
    {
        String path; double s = 0.0, e = 1.0; int bars = 0; bool pending = false;
        {
            const SpinLock::ScopedLockType sl (restoreLock);
            if (restorePending)
            {
                pending = true; restorePending = false;
                path = restorePath; s = restoreStart; e = restoreEnd; bars = restoreBars;
            }
        }
        if (pending)
        {
            barsOverride = bars;
            startFrac = jlimit (0.0, 1.0, s);
            endFrac = jlimit (startFrac.load() + 0.001, 1.0, e);
            if (path.isNotEmpty() && File (path).existsAsFile())
                loadFile (File (path));   // sets loading before the queued flag clears
            else if (path.isNotEmpty())
            {
                status = "Loop file not found: " + File (path).getFileName();
                if (onChange) onChange();
            }
            else if (current != nullptr)
            {
                clear();                  // the recalled project had no loop
            }
            restoreQueued = false;
        }
    }

    // The host changed sample rate: resample from the original file again
    const double rateNow = playbackRate.load();
    if (current != nullptr && ! loading && std::abs (current->rate - rateNow) > 0.5 && rateNow != reloadTriedRate)
    {
        reloadTriedRate = rateNow;   // try once per rate change, so a missing file doesn't retry forever
        loadFile (current->file);
    }
}

void LoopLab::requestRestore (const String& path, double start, double end, int bars)
{
    const SpinLock::ScopedLockType sl (restoreLock);
    restorePending = true;
    restorePath = path;
    restoreStart = start;
    restoreEnd = end;
    restoreBars = bars;
    restoreQueued = true;
}

void LoopLab::setLocators (double s, double e)
{
    s = jlimit (0.0, 0.999, s);
    e = jlimit (s + 0.001, 1.0, e);
    startFrac = s;
    endFrac = e;
    updateRegionTempo();
    if (onChange) onChange();
}

void LoopLab::setBarsOverride (int bars)
{
    barsOverride = (bars == 1 || bars == 2 || bars == 4 || bars == 8) ? bars : 0;
    updateRegionTempo();
    if (onChange) onChange();
}

void LoopLab::updateRegionTempo()
{
    regionBeats = 0;
    regionBpm = 0.0;
    if (current == nullptr)
        return;

    const double regionSec = (endFrac.load() - startFrac.load()) * current->length() / current->rate;
    if (regionSec <= 0.05)
        return;

    int beats = 0;
    if (barsOverride > 0)
    {
        beats = barsOverride * 4;
    }
    else if (current->rawBpm > 0.0)
    {
        beats = (int) std::lround (regionSec * current->rawBpm / 60.0);
        const int toBar = (int) std::lround (beats / 4.0) * 4;
        if (toBar >= 4 && std::abs (beats - toBar) <= 1)
            beats = toBar;                                         // loops are almost always whole bars
        beats = jmax (1, beats);
    }

    if (beats > 0)
    {
        regionBeats = beats;
        regionBpm = jlimit (20.0, 999.0, beats * 60.0 / regionSec);
    }
}

void LoopLab::snapLocatorsToZeroCrossings()
{
    if (current == nullptr)
        return;

    const auto& a = current->audio;
    const int len = a.getNumSamples();
    const int window = (int) (current->rate * 0.01);   // search +/- 10 ms

    auto sampleAt = [&a] (int i)
    {
        float s = 0.0f;
        for (int ch = 0; ch < a.getNumChannels(); ++ch) s += a.getSample (ch, i);
        return s;
    };

    auto snap = [&] (int pos)
    {
        for (int d = 0; d <= window; ++d)
            for (int sign : { 1, -1 })
            {
                const int i = pos + sign * d;
                if (i > 0 && i < len && sampleAt (i - 1) <= 0.0f && sampleAt (i) > 0.0f)
                    return i;
            }
        return pos;
    };

    const int s = snap ((int) (startFrac.load() * len));
    const int e = snap ((int) (endFrac.load() * len));
    if (e > s)
        setLocators ((double) s / len, (double) e / len);
}

void LoopLab::learn (std::function<void (LearnResult)> onDone)
{
    auto data = current;
    if (data == nullptr)
    {
        onDone ({});
        return;
    }

    const double s = startFrac.load(), e = endFrac.load();
    WeakReference<LoopLab> weak (this);
    pool.addJob ([weak, data, s, e, onDone]
    {
        LearnResult r;
        const int len = data->length();
        const int a = (int) (s * len), b = jmax (a + 1, (int) (e * len));
        double sumSq = 0.0; float peak = 0.0f;
        for (int ch = 0; ch < data->audio.getNumChannels(); ++ch)
        {
            const float* x = data->audio.getReadPointer (ch);
            for (int i = a; i < b; ++i)
            {
                peak = jmax (peak, std::abs (x[i]));
                sumSq += (double) x[i] * x[i];
            }
        }
        const double n = (double) (b - a) * data->audio.getNumChannels();
        r.peakDb = Decibels::gainToDecibels (peak, -100.0f);
        r.rmsDb = Decibels::gainToDecibels ((float) std::sqrt (sumSq / jmax (1.0, n)), -100.0f);

        // Aim the loop at lesson-safe levels: peaks at -12 dBFS, average near -20 dBFS.
        // The more cautious of the two wins.
        const float suggest = jmin (-12.0f - r.peakDb, -20.0f - r.rmsDb);
        r.suggestDb = jlimit (-36.0f, 12.0f, std::round (suggest * 2.0f) / 2.0f);
        r.valid = peak > 0.0f;

        MessageManager::callAsync ([weak, onDone, r]
        {
            if (weak.get() != nullptr)
                onDone (r);
        });
    });
}
