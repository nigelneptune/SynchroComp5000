#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>

// All parameter IDs, ranges and choice tables live here so DSP, GUI and presets agree.
namespace IDs
{
    inline constexpr const char* input      = "input";
    inline constexpr const char* output     = "output";
    inline constexpr const char* ratio      = "ratio";
    inline constexpr const char* detFb      = "det_fb";
    inline constexpr const char* link       = "link";
    inline constexpr const char* atkSync    = "atk_sync";
    inline constexpr const char* atkDiv     = "atk_div";
    inline constexpr const char* atkMs      = "atk_ms";
    inline constexpr const char* relSync    = "rel_sync";
    inline constexpr const char* relDiv     = "rel_div";
    inline constexpr const char* relMs      = "rel_ms";
    inline constexpr const char* holdDiv    = "hold_div";
    inline constexpr const char* holdMs     = "hold_ms";
    inline constexpr const char* scHpf      = "sc_hpf";
    inline constexpr const char* scLpf      = "sc_lpf";
    inline constexpr const char* scListen   = "sc_listen";
    inline constexpr const char* satMode    = "sat_mode";
    inline constexpr const char* satDrive   = "sat_drive";
    inline constexpr const char* satMix     = "sat_mix";
    inline constexpr const char* crushBits  = "crush_bits";
    inline constexpr const char* crushRate  = "crush_rate";
    inline constexpr const char* crushTone  = "crush_tone";
    inline constexpr const char* crushMix   = "crush_mix";
    inline constexpr const char* mix        = "mix";
    inline constexpr const char* listen     = "listen";
    inline constexpr const char* bypass     = "bypass";

    // Non-automatable UI state stored as ValueTree properties
    inline constexpr const char* lecturerMode = "lecturerMode";
    inline constexpr const char* lessonSlot   = "lessonSlot";
    inline constexpr const char* uiScale      = "uiScale";
}

namespace Tables
{
    // Attack divisions (beats, quarter note = 1)
    inline const juce::StringArray attackNames { "1/64T", "1/64", "1/32T", "1/32", "1/16T", "1/16", "1/8T", "1/8", "1/4T", "1/4", "1/2" };
    inline constexpr std::array<double, 11> attackBeats { 1.0 / 24, 1.0 / 16, 1.0 / 12, 1.0 / 8, 1.0 / 6, 1.0 / 4, 1.0 / 3, 1.0 / 2, 2.0 / 3, 1.0, 2.0 };

    // Release divisions, sorted by length
    inline const juce::StringArray releaseNames { "1/16", "1/8T", "1/16D", "1/8", "1/4T", "1/8D", "1/4", "1/4D", "1/2", "1 Bar", "2 Bars", "4 Bars" };
    inline constexpr std::array<double, 12> releaseBeats { 0.25, 1.0 / 3, 0.375, 0.5, 2.0 / 3, 0.75, 1.0, 1.5, 2.0, 4.0, 8.0, 16.0 };

    // Hold divisions ("Bar" values are multiplied by the host's beats-per-bar)
    inline const juce::StringArray holdNames { "Off", "1/64", "1/32", "1/16", "1/8", "1/4", "1/2", "1 Bar", "2 Bars", "4 Bars", "8 Bars" };
    inline constexpr std::array<double, 11> holdBeats { 0.0, 1.0 / 16, 1.0 / 8, 0.25, 0.5, 1.0, 2.0, 4.0, 8.0, 16.0, 32.0 };

    inline const juce::StringArray ratioNames   { "4:1", "8:1", "12:1", "20:1", "All-In" };
    inline const juce::StringArray satModeNames { "Warm / Tape", "Tube / Drive", "Hard / Iron" };
    inline const juce::StringArray listenNames  { "Compressed", "Dry", "Delta" };

    inline constexpr int ratioAllIn = 4;
    inline constexpr int listenCompressed = 0, listenDry = 1, listenDelta = 2;
}

namespace Params
{
    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::String formatDb (float v);
    juce::String formatTime (float ms);
    juce::String formatHz (float hz);
    juce::String formatPercent (float v);
}
