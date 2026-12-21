#pragma once

#include "../Parameters.h"

// One place that turns the ballistics parameters into seconds, used by the
// audio thread (FET envelope) and by the Loop Lab overlays, so what learners
// see is exactly what the engine does. Pure arithmetic: no allocation.
struct BallisticTimes
{
    double attack = 0.0002, hold = 0.0, release = 0.3;
};

struct BallisticInputs
{
    bool atkSync = false, relSync = true;
    int atkGrid = 2, atkFeel = 0, relGrid = 4, relFeel = 0, holdDiv = 0;
    float atkMs = 0.2f, relMs = 300.0f, holdMs = 0.0f;

};

// Cached parameter pointers: look them up once (string lookups allocate), then
// read() is a handful of atomic loads, safe on the audio thread.
struct BallisticParams
{
    std::atomic<float>* atkSync {}; std::atomic<float>* atkGrid {}; std::atomic<float>* atkFeel {}; std::atomic<float>* atkMs {};
    std::atomic<float>* relSync {}; std::atomic<float>* relGrid {}; std::atomic<float>* relFeel {}; std::atomic<float>* relMs {};
    std::atomic<float>* holdDiv {}; std::atomic<float>* holdMs {};

    void init (juce::AudioProcessorValueTreeState& s)
    {
        auto r = [&s] (const char* id) { return s.getRawParameterValue (id); };
        atkSync = r (IDs::atkSync); atkGrid = r (IDs::atkGrid); atkFeel = r (IDs::atkFeel); atkMs = r (IDs::atkMs);
        relSync = r (IDs::relSync); relGrid = r (IDs::relGrid); relFeel = r (IDs::relFeel); relMs = r (IDs::relMs);
        holdDiv = r (IDs::holdDiv); holdMs = r (IDs::holdMs);
    }

    BallisticInputs read() const noexcept
    {
        BallisticInputs b;
        b.atkSync = atkSync->load() > 0.5f;
        b.relSync = relSync->load() > 0.5f;
        b.atkGrid = (int) atkGrid->load();  b.atkFeel = (int) atkFeel->load();
        b.relGrid = (int) relGrid->load();  b.relFeel = (int) relFeel->load();
        b.holdDiv = (int) holdDiv->load();
        b.atkMs = atkMs->load();  b.relMs = relMs->load();  b.holdMs = holdMs->load();
        return b;
    }
};

inline BallisticTimes computeBallistics (const BallisticInputs& in, double bpm, int beatsPerBar) noexcept
{
    bpm = juce::jlimit (20.0, 999.0, bpm);
    auto toSec = [bpm] (double beats) { return beats * 60.0 / bpm; };
    auto barScaled = [beatsPerBar] (double beats) { return beats >= 4.0 ? beats * beatsPerBar / 4.0 : beats; };
    auto pick = [] (const auto& table, int index) { return table[(size_t) juce::jlimit (0, (int) table.size() - 1, index)]; };

    BallisticTimes t;
    t.attack = in.atkSync ? toSec (pick (Tables::attackGridBeats, in.atkGrid) * pick (Tables::feelFactor, in.atkFeel))
                          : in.atkMs * 0.001;
    t.hold = in.relSync ? toSec (barScaled (pick (Tables::holdBeats, in.holdDiv)))
                        : in.holdMs * 0.001;
    t.release = in.relSync ? toSec (barScaled (pick (Tables::releaseGridBeats, in.relGrid)) * pick (Tables::feelFactor, in.relFeel))
                           : in.relMs * 0.001;
    return t;
}
