#pragma once

#include "../Parameters.h"
#include <vector>
#include <utility>

// Factory bank. Values are real units (dB, ms, Hz, %), the index for choice
// parameters and 0/1 for switches. Loading a preset first resets every
// parameter (except Bypass) to its default, then applies these values, so a
// preset sounds the same no matter what was loaded before, in VST3 or AU.
//
// Gain staging: input drive is deliberately conservative. These assume a
// source peaking near 0 dBFS; quieter sources simply compress less.
struct FactoryPreset
{
    const char* name;
    const char* hint;     // shown in the Lecturer panel
    bool isLesson;
    std::vector<std::pair<const char*, float>> values;
};

namespace Presets
{
    inline constexpr int firstLesson = 2, numLessons = 4;
}

inline const std::vector<FactoryPreset>& getFactoryPresets()
{
    static const std::vector<FactoryPreset> presets {
        { "Neptune Groove",
          "BPM-locked glue: 1/16 attack, 1/8 release, SC HPF at 90 Hz, a touch of tape.",
          false,
          { { IDs::ratio, 0 }, { IDs::input, 4.0f }, { IDs::output, -1.0f },
            { IDs::atkSync, 1 }, { IDs::atkGrid, 3 }, { IDs::atkFeel, 0 },
            { IDs::relSync, 1 }, { IDs::relGrid, 4 }, { IDs::relFeel, 0 }, { IDs::holdDiv, 0 },
            { IDs::scHpf, 90.0f }, { IDs::satMode, 0 }, { IDs::satDrive, 4.0f }, { IDs::satMix, 20.0f }, { IDs::mix, 80.0f } } },

        { "Nigel is a Ninja",
          "50 us attack, 60 ms release at 12:1 with some feed-forward: surgical, blended back in parallel.",
          false,
          { { IDs::ratio, 2 }, { IDs::input, 3.0f }, { IDs::output, 1.0f }, { IDs::detFb, 70.0f },
            { IDs::atkSync, 0 }, { IDs::atkMs, 0.05f }, { IDs::relSync, 0 }, { IDs::relMs, 60.0f }, { IDs::holdMs, 0.0f },
            { IDs::scHpf, 60.0f }, { IDs::mix, 70.0f } } },

        { "Hearing the Clamp",
          "Delta solo: you hear only what the 20:1 clamp removes. Toggle Compressed / Dry to compare.",
          true,
          { { IDs::ratio, 3 }, { IDs::input, 12.0f }, { IDs::output, -2.0f },
            { IDs::atkSync, 0 }, { IDs::atkMs, 0.02f }, { IDs::relSync, 1 }, { IDs::relGrid, 3 }, { IDs::relFeel, 0 }, { IDs::holdDiv, 0 },
            { IDs::listen, (float) Tables::listenDelta } } },

        { "Transient Snap",
          "A 1/32 attack lets the front of each hit through before the clamp lands.",
          true,
          { { IDs::ratio, 0 }, { IDs::input, 6.0f },
            { IDs::atkSync, 1 }, { IDs::atkGrid, 2 }, { IDs::atkFeel, 0 },
            { IDs::relSync, 1 }, { IDs::relGrid, 3 }, { IDs::relFeel, 0 }, { IDs::holdDiv, 0 } } },

        { "Saving the Low End",
          "SC HPF at 150 Hz: the kick and 808 stop driving the pumping. Sweep it to compare.",
          true,
          { { IDs::ratio, 1 }, { IDs::input, 8.0f },
            { IDs::atkSync, 1 }, { IDs::atkGrid, 1 }, { IDs::atkFeel, 0 },
            { IDs::relSync, 1 }, { IDs::relGrid, 4 }, { IDs::relFeel, 0 }, { IDs::holdDiv, 0 }, { IDs::scHpf, 150.0f } } },

        { "Tail Shaping",
          "Hold 1/8 + 1-bar release: the gain reduction breathes with the groove.",
          true,
          { { IDs::ratio, 2 }, { IDs::input, 8.0f },
            { IDs::atkSync, 1 }, { IDs::atkGrid, 1 }, { IDs::atkFeel, Tables::feelTriplet },
            { IDs::relSync, 1 }, { IDs::holdDiv, 4 }, { IDs::relGrid, 7 }, { IDs::relFeel, 0 },
            { IDs::satMode, 0 }, { IDs::satMix, 30.0f } } },

        { "Four-Bar Smash",
          "All-In slam on a drum loop, tube drive and a little crush, blended 50/50.",
          false,
          { { IDs::ratio, Tables::ratioAllIn }, { IDs::input, 8.0f }, { IDs::output, -4.0f },
            { IDs::atkSync, 1 }, { IDs::atkGrid, 1 }, { IDs::atkFeel, 0 },
            { IDs::relSync, 1 }, { IDs::relGrid, 5 }, { IDs::relFeel, 0 }, { IDs::holdDiv, 0 },
            { IDs::scHpf, 40.0f }, { IDs::satMode, 1 }, { IDs::satDrive, 9.0f }, { IDs::satMix, 45.0f },
            { IDs::crushBits, 8.0f }, { IDs::crushRate, 16000.0f }, { IDs::crushTone, 7000.0f }, { IDs::crushMix, 20.0f },
            { IDs::mix, 50.0f } } },

        { "Snare Crack",
          "400 us attack lets the stick through; SC band-limited to the snare body; iron drive.",
          false,
          { { IDs::ratio, 1 }, { IDs::input, 5.0f }, { IDs::output, -1.0f },
            { IDs::atkSync, 0 }, { IDs::atkMs, 0.4f },
            { IDs::relSync, 1 }, { IDs::relGrid, 3 }, { IDs::relFeel, Tables::feelDotted }, { IDs::holdDiv, 0 },
            { IDs::scHpf, 180.0f }, { IDs::scLpf, 8000.0f },
            { IDs::satMode, 2 }, { IDs::satDrive, 8.0f }, { IDs::satMix, 35.0f }, { IDs::mix, 85.0f } } },

        { "Tape Bus Glue",
          "Slowest FET attack, 1/4 release, warm tape saturation, 60% parallel.",
          false,
          { { IDs::ratio, 0 }, { IDs::input, 2.0f },
            { IDs::atkSync, 0 }, { IDs::atkMs, 0.6f },
            { IDs::relSync, 1 }, { IDs::relGrid, 5 }, { IDs::relFeel, 0 }, { IDs::holdDiv, 0 },
            { IDs::scHpf, 100.0f }, { IDs::satMode, 0 }, { IDs::satDrive, 5.0f }, { IDs::satMix, 35.0f }, { IDs::mix, 60.0f } } },

        { "Crusher Underlay",
          "6-bit / 6 kHz grit mixed low under clean transients.",
          false,
          { { IDs::ratio, 0 }, { IDs::input, 3.0f },
            { IDs::atkSync, 1 }, { IDs::atkGrid, 2 }, { IDs::atkFeel, 0 },
            { IDs::relSync, 1 }, { IDs::relGrid, 4 }, { IDs::relFeel, 0 }, { IDs::holdDiv, 0 },
            { IDs::crushBits, 6.0f }, { IDs::crushRate, 6000.0f }, { IDs::crushTone, 4000.0f }, { IDs::crushMix, 18.0f } } },
    };
    return presets;
}
