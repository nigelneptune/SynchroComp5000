#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// Snapshot of the host transport, with a free-running fallback when the host
// gives no tempo or position (standalone, some offline renders).
struct TempoSync
{
    double bpm = 120.0;
    double ppqAtBlockStart = 0.0;
    int beatsPerBar = 4;
    bool hostHasTempo = false;
    bool playing = false;

    void prepare (double sampleRate) { fs = sampleRate; freePpq = 0.0; }

    void update (juce::AudioPlayHead* playHead, int numSamples)
    {
        hostHasTempo = false;
        bool hostPosition = false;

        if (playHead != nullptr)
        {
            if (auto pos = playHead->getPosition())
            {
                if (auto b = pos->getBpm(); b.hasValue() && std::isfinite (*b) && *b > 1.0)
                {
                    bpm = juce::jlimit (20.0, 999.0, *b);
                    hostHasTempo = true;
                }

                if (auto ts = pos->getTimeSignature())
                    beatsPerBar = juce::jmax (1, ts->numerator * 4 / juce::jmax (1, ts->denominator));

                playing = pos->getIsPlaying();

                if (auto ppq = pos->getPpqPosition(); ppq.hasValue() && std::isfinite (*ppq) && playing)
                {
                    ppqAtBlockStart = *ppq;
                    hostPosition = true;
                }
            }
        }

        if (! hostHasTempo)
            bpm = 120.0;

        if (! hostPosition)
            ppqAtBlockStart = freePpq;

        freePpq = ppqAtBlockStart + beatsPerSample() * numSamples;
    }

    double beatsPerSample() const noexcept     { return bpm / (60.0 * fs); }
    double beatsToSeconds (double beats) const { return beats * 60.0 / bpm; }

private:
    double fs = 48000.0;
    double freePpq = 0.0;
};
