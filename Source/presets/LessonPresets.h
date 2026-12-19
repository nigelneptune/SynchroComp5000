#pragma once

#include "../Parameters.h"
#include <vector>
#include <utility>

// Four guided Lecturer-mode lessons. Values are in real units (dB, ms, Hz, %),
// or the index for choice parameters and 0/1 for switches.
struct Lesson
{
    const char* name;
    const char* hint;
    std::vector<std::pair<const char*, float>> values;
};

inline const std::vector<Lesson>& getLessons()
{
    static const std::vector<Lesson> lessons {
        { "Hearing the Clamp",
          "Delta solo: you hear only what the 20:1 clamp removes.",
          { { IDs::ratio, 3 }, { IDs::input, 24.0f }, { IDs::atkSync, 0 }, { IDs::atkMs, 0.02f },
            { IDs::relSync, 1 }, { IDs::relDiv, 0 }, { IDs::holdDiv, 0 }, { IDs::scHpf, 20.0f },
            { IDs::satMix, 0.0f }, { IDs::crushMix, 0.0f }, { IDs::mix, 100.0f }, { IDs::listen, Tables::listenDelta } } },

        { "Transient Snap",
          "A 1/32 attack lets the front of each hit through before the clamp.",
          { { IDs::ratio, 0 }, { IDs::input, 12.0f }, { IDs::atkSync, 1 }, { IDs::atkDiv, 3 },
            { IDs::relSync, 1 }, { IDs::relDiv, 0 }, { IDs::holdDiv, 0 }, { IDs::scHpf, 20.0f },
            { IDs::mix, 100.0f }, { IDs::listen, Tables::listenCompressed } } },

        { "Saving the Low End",
          "SC HPF at 150 Hz: the kick stops driving the pumping. Sweep it to compare.",
          { { IDs::ratio, 1 }, { IDs::input, 14.0f }, { IDs::atkSync, 1 }, { IDs::atkDiv, 1 },
            { IDs::relSync, 1 }, { IDs::relDiv, 3 }, { IDs::holdDiv, 0 }, { IDs::scHpf, 150.0f },
            { IDs::mix, 100.0f }, { IDs::listen, Tables::listenCompressed } } },

        { "Tail Shaping",
          "Hold 1/8 + 1-bar release: the gain reduction breathes with the groove.",
          { { IDs::ratio, 2 }, { IDs::input, 16.0f }, { IDs::atkSync, 1 }, { IDs::atkDiv, 0 },
            { IDs::relSync, 1 }, { IDs::holdDiv, 4 }, { IDs::relDiv, 9 }, { IDs::scHpf, 20.0f },
            { IDs::satMode, 0 }, { IDs::satMix, 30.0f }, { IDs::mix, 100.0f }, { IDs::listen, Tables::listenCompressed } } },
    };
    return lessons;
}
