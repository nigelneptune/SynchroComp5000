#include "Parameters.h"

namespace Params
{
juce::String formatDb (float v)
{
    return (v >= 0.0f ? "+" : "-") + juce::String (std::abs (v), 1) + " dB";
}

juce::String formatTime (float ms)
{
    if (ms < 0.1f)    return juce::String (juce::roundToInt (ms * 1000.0f)) + " us";
    if (ms < 10.0f)   return juce::String (ms, 2) + " ms";
    if (ms < 1000.0f) return juce::String (juce::roundToInt (ms)) + " ms";
    return juce::String (ms / 1000.0f, 2) + " s";
}

juce::String formatHz (float hz)
{
    return hz < 1000.0f ? juce::String (juce::roundToInt (hz)) + " Hz"
                        : juce::String (hz / 1000.0f, 1) + " kHz";
}

juce::String formatPercent (float v)
{
    return juce::String (juce::roundToInt (v)) + "%";
}

using namespace juce;

static NormalisableRange<float> skewed (float lo, float hi, float centre, float step = 0.0f)
{
    NormalisableRange<float> r (lo, hi, step);
    r.setSkewForCentre (centre);
    return r;
}

static std::unique_ptr<AudioParameterFloat> floatParam (const char* id, const String& name, NormalisableRange<float> range,
                                                        float def, std::function<String (float)> fmt, const String& label = {},
                                                        int versionHint = 1)
{
    return std::make_unique<AudioParameterFloat> (ParameterID { id, versionHint }, name, range, def,
        AudioParameterFloatAttributes()
            .withLabel (label)
            .withStringFromValueFunction ([fmt] (float v, int) { return fmt (v); }));
}

AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto pct = [] (float v) { return formatPercent (v); };

    // --- Dynamics
    layout.add (floatParam (IDs::input,  "Input",  { -12.0f, 36.0f, 0.1f }, 0.0f, formatDb, "dB"));
    layout.add (floatParam (IDs::output, "Output", { -24.0f, 24.0f, 0.1f }, 0.0f, formatDb, "dB"));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { IDs::ratio, 1 }, "Ratio", Tables::ratioNames, 0));
    layout.add (floatParam (IDs::detFb, "Detector FB/FF", { 0.0f, 100.0f, 0.1f }, 100.0f,
        [] (float v) { return v > 99.5f ? String ("FB") : v < 0.5f ? String ("FF") : "FB " + formatPercent (v); }, "%"));
    layout.add (floatParam (IDs::link, "Stereo Link", { 0.0f, 100.0f, 0.1f }, 100.0f, pct, "%"));

    // --- Ballistics
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { IDs::atkSync, 1 }, "Attack Sync", false));
    // v0.1.1: grid + feel replace the mixed atk_div / rel_div lists (version hint 2 = added in v0.1.1)
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { IDs::atkGrid, 2 }, "Attack Grid", Tables::attackGridNames, 2));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { IDs::atkFeel, 2 }, "Attack Feel", Tables::feelNames, 0));
    layout.add (floatParam (IDs::atkMs, "Attack (Free)", skewed (0.02f, 0.8f, 0.15f, 0.001f), 0.2f, formatTime, "ms"));

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { IDs::relSync, 1 }, "Release/Hold Sync", true));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { IDs::relGrid, 2 }, "Release Grid", Tables::releaseGridNames, 4));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { IDs::relFeel, 2 }, "Release Feel", Tables::feelNames, 0));
    layout.add (floatParam (IDs::relMs, "Release (Free)", skewed (50.0f, 5000.0f, 400.0f, 1.0f), 300.0f, formatTime, "ms"));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { IDs::holdDiv, 1 }, "Hold (Sync)", Tables::holdNames, 0));
    layout.add (floatParam (IDs::holdMs, "Hold (Free)", skewed (0.0f, 8000.0f, 1000.0f, 1.0f), 0.0f,
        [] (float v) { return v < 1.0f ? String ("Off") : formatTime (v); }, "ms"));

    // --- Sidechain (detector path only)
    layout.add (floatParam (IDs::scHpf, "SC HPF", skewed (20.0f, 500.0f, 100.0f, 1.0f), 20.0f,
        [] (float v) { return v <= 20.5f ? String ("Off") : formatHz (v); }, "Hz"));
    layout.add (floatParam (IDs::scLpf, "SC LPF", skewed (2000.0f, 20000.0f, 6000.0f, 10.0f), 20000.0f,
        [] (float v) { return v >= 19990.0f ? String ("Off") : formatHz (v); }, "Hz"));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { IDs::scListen, 1 }, "SC Listen", false));

    // --- Saturator
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { IDs::satMode, 1 }, "Sat Mode", Tables::satModeNames, 0));
    layout.add (floatParam (IDs::satDrive, "Sat Drive", { 0.0f, 24.0f, 0.1f }, 6.0f,
        [] (float v) { return String (v, 1) + " dB"; }, "dB"));
    layout.add (floatParam (IDs::satMix, "Sat Mix", { 0.0f, 100.0f, 0.1f }, 0.0f, pct, "%"));

    // --- Crusher
    layout.add (floatParam (IDs::crushBits, "Bits", { 2.0f, 16.0f, 0.01f }, 16.0f,
        [] (float v) { return String (v, 1) + " bit"; }, "bit"));
    layout.add (floatParam (IDs::crushRate, "Rate", skewed (1000.0f, 48000.0f, 8000.0f, 1.0f), 48000.0f, formatHz, "Hz"));
    layout.add (floatParam (IDs::crushTone, "Crush Tone", skewed (1000.0f, 20000.0f, 6000.0f, 1.0f), 12000.0f, formatHz, "Hz"));
    layout.add (floatParam (IDs::crushMix, "Crush Mix", { 0.0f, 100.0f, 0.1f }, 0.0f, pct, "%"));

    // --- Master
    layout.add (floatParam (IDs::mix, "Parallel Inject (Mix)", { 0.0f, 100.0f, 0.1f }, 100.0f, pct, "%"));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { IDs::listen, 1 }, "Listen", Tables::listenNames, 0));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { IDs::bypass, 1 }, "Bypass", false));

    // --- v0.1.2 (version hint 3). Threshold defaults to the old fixed -18 dBFS, so
    //     v0.1.0/v0.1.1 sessions sound identical after loading.
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { IDs::threshold, 3 }, "Threshold",
        NormalisableRange<float> { -40.0f, 0.0f, 0.1f }, Tables::defaultThresholdDb,
        AudioParameterFloatAttributes().withLabel ("dB")
            .withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; })));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { IDs::outTrim, 3 }, "Output Trim", Tables::outTrimNames, 0));
    layout.add (floatParam (IDs::loopGain, "Loop Gain", { -36.0f, 12.0f, 0.1f }, 0.0f, formatDb, "dB", 3));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { IDs::loopPlay, 3 }, "Loop Play", false));

    return layout;
}
} // namespace Params
