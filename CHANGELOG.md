# Changelog

## v0.1.2

### Main rack
- **Threshold** knob (detector threshold, −40…0 dBFS). Input stays the drive into the FET and the saturator; Threshold sets how deep the compression goes, independently.
- **Glass FET meter**: sharper scale with major and minor ticks, glass reflection and inner shadow. **GR / IN** modes (IN shows the drive into the FET, −30…+6 dBFS, with a Threshold marker). Peak-hold tick; double-click the meter or use the menu to reset it.
- Hot-source and clip warnings moved off the panels into a **SIGNAL** status lamp in the top bar (OK / HOT / CLIP, with a hover tooltip; click to clear). The Lecturer banner and the meter lamps are gone, so nothing covers knobs or meters.
- Dry/Wet is renamed **Parallel Inject (Mix)** (same parameter, still smoothed and click-free).
- Ratio buttons read **4:1, 8:1, 12:1, 20:1, All**.
- **A / B compare** in the header, with **Copy A>B / B>A**. Both slots are saved with the project. Bypass, Listen and the Loop Lab transport are not part of the snapshots.
- Header menu button; the title and branding are smaller to make room.

### Utility menu (right-click the panel, or the menu button)
- **Output Trim**: 0 dB (Default) / +6 / +12 dB, an automatable, smoothed parameter.
- **Auto-Gain Trim**: measures dry vs processed loudness for 3 s while audio plays, then sets Output to match. **Gain Match / Trim Reset** puts Output and Trim back to unity.
- **Detector Sidechain HPF** quick presets: Off, 60, 90, 120, 150, 200 Hz.
- **Meter**: GR / Input Drive / Reset Peak Hold.
- **A / B Compare**: switch slots, Copy Current State to the other slot.
- **UI Scale** 75 / 100 / 125 / 150 %. **Skin**: Royal Blue, Graphite, Emerald (Lecturer mode keeps its red skin).
- **MIDI Learn** (choose it, move a control, then move a MIDI CC), **Clear MIDI Mappings**, **Init Controls**.
- **Loop Lab** actions (Lecturer mode only): Load, Snap Locators to Zero-Crossings, Auto-Detect Loop BPM, Reset Loop Trim, Reset Locators, Clear Audio Loop. Also Open Lesson Docs.
- **About**: Neptune emblem tinted to the skin, studio note, links (splitstems.com, scribesim.co.uk, soundcloud.com/nigelneptune) and a diagnostics strip (sample rate, buffer, skin, version, MIDI CC count, latency).

### Lecturer mode
- Display view switch: **GR TRACE** or **LOOP LAB**.
- **Lesson docs** drawer: scrollable notes for every lesson, the hearing-safety note, the Loop Lab and Delta.
- **Loop Lab**: load a WAV or AIFF loop or one-shot (button or drag and drop). The file is read, resampled and analysed on a background thread, never in the audio callback.
  - Draggable **L / R** locators, beat grid, playhead.
  - Tempo detected from the region (hits + autocorrelation, 70–180 BPM, rounded to whole bars), with a 1 / 2 / 4 / 8 bar override. While the loop plays, the plugin's tempo sync follows the loop.
  - **PLAY** replaces the track input with the loop (20 ms crossfade). **Loop Gain** fader.
  - **LEARN** scans the region off-thread and suggests a safe Loop Gain ("Suggest −11.0 dB"); the **OK** button applies it, **UNDO** reverts.
  - Attack (amber), hold and release (blue) bands drawn on every hit in the region, from the same maths the engine uses, in Free (ms) and Sync (STR / T / D) modes.
  - The file path and locators are saved with the project; the audio is reloaded on recall.
- Delta audition (what the compressor removes) stays on the LISTEN buttons.

### Engine and audit
- The plugin now accepts MIDI (CC learn only; nothing is sent on). The AU is still an `aufx` effect with the same codes, so existing sessions load. Logic Pro does not route MIDI to effect AUs, so MIDI learn there needs a host that does (or use automation).
- The audio thread reads tempo-sync parameters through cached pointers (no string lookups).
- Loop data is handed to the audio thread through an atomic pointer and released on the message thread two blocks later: no locks, allocations or file I/O in `processBlock`.
- MIDI CC values are queued lock-free and applied on the message thread, so hosts record them as automation.

### Migration
- New parameters (with VST3 version hint 3): `threshold` (default −18 dBFS: the value v0.1.0/v0.1.1 used internally), `out_trim` (0 dB), `loop_gain` (0 dB), `loop_play` (off). Projects saved with v0.1.0 or v0.1.1 load with these defaults and sound the same.
- All existing parameter IDs are unchanged. State version is now 3.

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
