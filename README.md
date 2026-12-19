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
  dsp/                TempoSync, SidechainFilter (SVF), Envelope, FetEngine,
                      Saturator, Crusher, LatencyDelay, GrFifo
  gui/                Theme, NeptuneLookAndFeel, Controls (Knob, ChoiceGroup,
                      ToggleKey), Faceplate, GrMeter, GrTraceView, LessonPanel
  presets/            4 Lecturer-mode lessons
```

## Known gaps in v1 beta

- Not yet compiled or run: needs a first CI build, then a pass in a DAW and with pluginval.
- No auto level-match on the Dry button in Lecturer mode.
- No external sidechain input.
- macOS builds are ad-hoc signed only; notarization needs an Apple Developer ID.
