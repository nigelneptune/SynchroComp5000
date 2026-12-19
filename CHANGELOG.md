# Changelog

## v0.1.1

### Tempo sync
- Attack and Release sync are now a **grid** knob plus a separate **STR / T / D** (Straight, Triplet, Dotted) selector, instead of one mixed list.
- `1/128` added to both grids. Attack grid: 1/128 … 1/2. Release grid: 1/128 … 4 Bars.
- Hold keeps its own list (Off, 1/64 … 8 Bars).

### Factory presets
- 10-preset bank in a new **Factory Preset** menu in the header, also exposed to the host as programs (VST3 program list, AU factory presets): Neptune Groove, Nigel is a Ninja, Hearing the Clamp, Transient Snap, Saving the Low End, Tail Shaping, Four-Bar Smash, Snare Crack, Tape Bus Glue, Crusher Underlay. Program 0 is **Init**.
- Presets reset every parameter (except Bypass) to default first, so they sound identical whatever was loaded before, in VST3 and AU.
- The four lesson presets switch Lecturer mode on (they use the Listen buttons).
- Lesson input drive lowered (Hearing the Clamp +24 → +12 dB, the others to +6…+8 dB).

### Safety
- Ear/speaker warning banner in Lecturer mode: pull clip/pre-gain down before loading lessons.
- **SRC** meter (source level before the Input knob) with a latching **HOT** lamp at −1 dBFS; **OUT** meter with a latching **CLIP** lamp at 0 dBFS. Meters now hold the peak between UI frames, so short overs are not missed.
- Delta and SC Listen are now referenced to the source level. Before, they included the Input gain, so soloing Delta with Input at +24 dB could be ~24 dB louder than the track.

### DSP and real-time hardening
- NaN/Inf guard: non-finite input is replaced with silence; if a non-finite value ever reaches the output, all filter, oversampler and delay states are reset (allocation-free) and the plugin recovers. Every IIR state is sanity-checked each block.
- +18 dBFS hard safety ceiling on the output (only reached by a runaway).
- FET feedback solver: the result is now clamped to the mathematically valid bracket, so an unconverged step can never overshoot or run away at any ratio, drive or sample rate.
- Envelope times are bounded (attack 10 µs–2 s, release 5 ms–30 s, hold ≤ 60 s) and host tempo is clamped to 20–999 BPM.
- Sidechain HPF/LPF always run; "Off" parks them at 5 Hz / 0.49·fs instead of switching them out, which could click when sweeping through Off.
- FET colour amount is smoothed (~10 ms), so Input jumps and All-In toggles no longer step the harmonic content.
- SC Listen is now delayed by the oversampler latency like Dry and Delta, so crossfading between listen sources doesn't comb-filter.
- Crusher at 88.2/96 kHz: the Rate knob's top position now means "no decimation" at every sample rate (it used to resample to 48 kHz).

### State migration (v0.1.0 → v0.1.1)
- `atk_div` → `atk_grid` + `atk_feel`, and `rel_div` → `rel_grid` + `rel_feel`. v0.1.0 projects are converted on load to the same musical value (e.g. `1/16T` → `1/16` + Triplet, `1/8D` → `1/8` + Dotted).
- Host automation recorded on the old `atk_div` / `rel_div` parameters does not carry over (those parameters no longer exist). All other parameter IDs and ranges are unchanged.
- Any parameter missing from an older project now loads at its default, rather than keeping whatever value was live before the load.
- Saved state now carries `stateVersion = 2` and the selected preset.

## v0.1.0

First beta: feedback FET engine, tempo-synced ballistics, saturator, crusher, Lecturer mode, Windows VST3 and macOS AU/VST3 builds.
