# SynchroComp 5000 (v1 Beta)

Neptune Precision AudioWare · tempo-synced feedback-FET compressor · VST3 (Windows/macOS) + AU (macOS)

See [SPEC.md](SPEC.md) for parameters, signal flow and design decisions.

## Build in the cloud (recommended)

1. Push this folder to a GitHub repository.
2. GitHub Actions ([.github/workflows/build.yml](.github/workflows/build.yml)) builds:
   - `SynchroComp5000-Windows-VST3.zip`
   - `SynchroComp5000-macOS-AU.zip` and `-macOS-VST3.zip` (universal arm64 + x86_64, validated with `auval`)
3. Download them from the run's **Artifacts**. Push a tag like `v0.1.0` to attach them to a GitHub Release.

## Build locally (Windows)

Needs Visual Studio 2022 with **Desktop development with C++** *and* a **Windows 10/11 SDK** (Visual Studio Installer → Modify → Individual components). Use a short folder path (e.g. `C:\dev\SynchroComp5000`) — MSVC fails on very long paths.

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

The plugin lands in `build/SynchroComp5000_artefacts/Release/VST3/SynchroComp 5000.vst3`; copy it to `C:\Program Files\Common Files\VST3`.

## Fonts (optional)

The UI falls back to a widened bold system sans. For the intended look, download the free (SIL OFL) fonts **Michroma** and **Share Tech Mono** from Google Fonts, put `Michroma-Regular.ttf` and `ShareTechMono-Regular.ttf` in `Resources/Fonts/`, and configure with `-DSC5K_EMBED_FONTS=ON`.

## Layout

```
Source/
  PluginProcessor.*   signal chain, oversampling, latency alignment, state, lessons
  PluginEditor.*      1260x790 scalable rack UI, theme switching
  Parameters.*        all parameter IDs, ranges, formatting
  dsp/                TempoSync, Timing, SidechainFilter (SVF), Envelope, FetEngine,
                      Saturator, Crusher, LatencyDelay, GrFifo
  gui/                Theme, NeptuneLookAndFeel, Controls (Knob, ChoiceGroup,
                      ToggleKey), Faceplate, GrMeter, GrTraceView, LessonPanel,
                      HeaderWidgets (SIGNAL lamp, menu), LoopLabView, Overlays (docs, About)
  loop/               LoopLab: off-thread loop loading, analysis and hand-off to the audio thread
  presets/            10-preset factory bank (4 are Lecturer-mode lessons)
```

See [CHANGELOG.md](CHANGELOG.md) for what changed in each version, including state-migration notes.

## Ear and speaker safety

Sample-pack loops are often mastered very hot. Before loading a lesson or a heavy preset, pull the **clip gain / pre-gain** of the source down (about 12 dB), not just the track fader: the fader comes after the plugin and doesn't change what the compressor and saturator are driven with. The **SIGNAL** lamp in the top bar shows **HOT** when the source itself peaks above −1 dBFS and **CLIP** when the output goes over 0 dBFS; hover it for advice, click it to clear. In the Loop Lab, **LEARN** suggests a safe Loop Gain for the loaded file.

## Known gaps

- Not yet run through pluginval; tested by hand in Cubase Elements only (v0.1.2 is untested in a DAW so far).
- MIDI learn needs a host that sends MIDI to effect plugins; Logic Pro does not route MIDI to ufx effects.
- No auto level-match on the Dry button in Lecturer mode.
- No external sidechain input.
- macOS builds are ad-hoc signed only; notarization needs an Apple Developer ID.
