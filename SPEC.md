# SynchroComp 5000 v1 Beta — Pre-Implementation Spec

Neptune Precision AudioWare · VST3 (Win/macOS) + AU (macOS) · JUCE 8 + CMake + GitHub Actions

---

## 1. Folder structure

```
SynchroComp5000/
├─ CMakeLists.txt                 # pulls JUCE via FetchContent (pinned tag)
├─ SPEC.md
├─ .github/workflows/build.yml    # Win VST3 + macOS AU/VST3 (universal)
├─ Resources/
│  ├─ Fonts/                      # OFL "Eurostile-alike" (Michroma / Orbitron), embedded as BinaryData
│  └─ Images/                     # optional: logo SVG, screw heads (everything else is procedural)
├─ Source/
│  ├─ PluginProcessor.h/.cpp      # APVTS, prepare/process, latency, state, lesson presets
│  ├─ PluginEditor.h/.cpp         # rack layout, theme switching
│  ├─ Parameters.h/.cpp           # ALL param IDs (constexpr), ranges, choice tables, layout factory
│  ├─ dsp/
│  │  ├─ TempoSync.h              # division tables → seconds, host BPM/PPQ snapshot, 120 BPM fallback
│  │  ├─ SidechainFilter.h        # TPT SVF HPF + LPF, detector path only
│  │  ├─ Envelope.h               # attack / hold / two-stage program-dependent release (dB domain)
│  │  ├─ FetEngine.h/.cpp         # detector (FB/FF blend), stereo link, gain computer + knee, Nuke
│  │  ├─ Saturator.h/.cpp         # Warm/Tape, Tube/Drive, Hard/Iron + FET colour + transformer tilt
│  │  ├─ Crusher.h                # float bit-depth, ZOH rate reduction, post tone LPF
│  │  ├─ Crossfader.h             # click-free switching for choice params / listen modes
│  │  └─ GrFifo.h                 # lock-free (AbstractFifo) GR + PPQ stream → GUI
│  ├─ gui/
│  │  ├─ Theme.h                  # Blue Studio + Red Lecturer palettes (single struct, swapped)
│  │  ├─ NeptuneLookAndFeel.h/.cpp# knobs, buttons, toggles, fonts
│  │  ├─ Faceplate.h/.cpp         # brushed-metal plate rendered ONCE to cached Image per size/theme
│  │  ├─ GrMeter.h/.cpp           # needle/LED GR meter + in/out meters
│  │  ├─ GrTraceView.h/.cpp       # GR trace over beat/bar grid (Lecturer mode)
│  │  └─ LessonPanel.h/.cpp       # 4 lesson slots + Dry / Compressed / Delta buttons + notes text
│  └─ presets/FactoryPresets.h    # 10 factory presets (4 lessons) as param snapshots + hint text
└─ tests/ (optional, later)       # Catch2: static curve vs ratio, latency alignment, null tests
```

Each DSP struct exposes `prepare(spec)`, `reset()`, `process…()`, and a `bypass` flag for debugging.

---

## 2. Parameters (APVTS, version hint 1)

| ID | Name | Type / Range | Default | Smoothing / switching |
|---|---|---|---|---|
| `input` | Input Drive | −12 … +36 dB, 0.1 | 0 dB | multiplicative, 20 ms |
| `output` | Output | −24 … +24 dB, 0.1 | 0 dB | multiplicative, 20 ms |
| `ratio` | Ratio | choice: 4:1, 8:1, 12:1, 20:1, All-In | 4:1 | slope + knee interpolated over 15 ms |
| `det_fb` | Detector FB↔FF | 0 … 100 % (100 = feedback) | 100 % | linear, 50 ms |
| `link` | Stereo Link | 0 … 100 % | 100 % | linear, 50 ms |
| `atk_sync` | Attack Sync | bool | **off** (see §4.1) | — |
| `atk_div` | Attack (sync) | 1/64T, 1/64, 1/32T, 1/32, 1/16T, 1/16, 1/8T, 1/8, 1/4T, 1/4, 1/2 | 1/32 | coef recomputed per block |
| `atk_ms` | Attack (free) | 0.02 … 0.8 ms, skewed | 0.2 ms | coef recomputed per block |
| `rel_sync` | Release/Hold Sync | bool | on | — |
| `rel_div` | Release (sync) | 1/16, 1/8T, 1/16D, 1/8, 1/4T, 1/8D, 1/4, 1/4D, 1/2, 1 bar, 2 bars, 4 bars (sorted by length) | 1/8 | coef per block |
| `rel_ms` | Release (free) | 50 … 5000 ms, skewed | 300 ms | coef per block |
| `hold_div` | Hold (sync) | Off, 1/64, 1/32, 1/16, 1/8, 1/4, 1/2, 1 bar, 2, 4, 8 bars | Off | — |
| `hold_ms` | Hold (free) | 0 … 8000 ms | 0 | — |
| `sc_hpf` | SC HPF | 20 … 500 Hz, skewed; 20 = Off | Off | 30 ms (TPT SVF is modulation-safe) |
| `sc_lpf` | SC LPF | 2 k … 20 kHz, skewed; 20 k = Off | Off | 30 ms |
| `sc_listen` | SC Listen | bool (hear detector signal) | off | 10 ms crossfade |
| `sat_mode` | Sat Mode | choice: Warm/Tape, Tube/Drive, Hard/Iron | Warm | 20 ms equal-power crossfade |
| `sat_drive` | Sat Drive | 0 … 24 dB | 6 dB | multiplicative, 20 ms |
| `sat_mix` | Sat Mix | 0 … 100 % | 0 % | linear, 20 ms |
| `crush_bits` | Bits | 2.0 … 16.0 (float, continuous) | 16 | linear 20 ms (continuous step size → no clicks) |
| `crush_rate` | Rate | 1 kHz … 48 kHz, skewed, capped at fs | 48 k | linear 20 ms |
| `crush_tone` | Crush Tone (post-LPF) | 1 k … 20 kHz | 12 kHz | 30 ms |
| `crush_mix` | Crush Mix | 0 … 100 % | 0 % | linear, 20 ms |
| `mix` | Master Dry/Wet | 0 … 100 % | 100 % | linear, 20 ms |
| `listen` | Listen | choice: Compressed, Dry, Delta | Compressed | 10 ms crossfade |

**Non-automatable state** (saved in the APVTS ValueTree, not host params): `lecturerMode` (theme), `lessonSlot`, `uiScale`.
Host bypass uses JUCE's built-in bypass param (`getBypassParameter`), crossfaded.

---

## 3. DSP signal order

The **gain** is computed and applied at base rate. Only the **nonlinear** stages are oversampled. That keeps the feedback detector a clean one-sample loop, makes Delta exact, and halves the cost.

```
in (fs) ─┬─────────────────────────────► Dry delay (L) ─────────────────────────┐
         ▼                                                                      │
 [1] Input gain (smoothed)                                                      │
 [2] FetEngine @ fs                                                             │
       det_src = lerp(x[n] (FF), y[n-1] (FB), det_fb)                           │
       → SidechainFilter (HPF/LPF, detector only)  ── sc_listen tap             │
       → stereo link (max/avg by `link`) → |peak| → dB                          │
       → gain computer (ratio, knee, Nuke curve, FB-calibrated slope)           │
       → Envelope (attack → hold → 2-stage release, in dB) → g[n]               │
       → GR dB ─► GrFifo (with PPQ) ─► GUI                                      │
 [3] v = x·g        Delta tap d = x − v ─► delay (L) ───────────────┐           │
 [4] ↑2x (FIR half-band, linear phase)                              │           │
       FET colour: 2nd/3rd harmonic scaled by GR & input drive      │           │
       Transformer: LF weight / gentle HF tilt                      │           │
       Saturator(mode, drive) ⊕ clean by sat_mix                    │           │
     ↓2x                                    (total latency = L)     │           │
 [5] Crusher @ fs: bits → ZOH rate → tone LPF ⊕ clean by crush_mix  │           │
 [6] Output makeup (smoothed)                                       │           │
 [7] Master mix:   wet·mix + dry_delayed·(1−mix)  ◄─────────────────┼───────────┘
 [8] Listen select (Compressed / Dry / Delta), 10 ms crossfade ◄────┘
out
```

* `L` = oversampler latency (reported via `setLatencySamples`, re-reported when fs changes). Dry and Delta both go through an `L`-sample delay line, so parallel blending is phase-aligned with no comb filtering.
* `processBlock` runs in sub-blocks of 32 samples so smoothed coefficients update often without per-sample `exp()`.
* `ScopedNoDenormals` at the top of `processBlock`.

### Ballistics details
* **Sync → seconds:** `t = beats(div) · 60 / BPM`. A division is the time to reach about 90 % of the move, so τ = t / ln(10). This makes "1/8 release" sound like it finishes on the 8th.
* **Release (FET character):** a two-stage release. A fast stage (τ) and a slow stage (≈ 3–5 τ) are blended by how long GR has been sustained. Short peaks recover quickly; sustained compression recovers slowly, which gives the log-ish FET recovery.
* **Hold:** after the gain computer stops asking for more GR, the envelope freezes for the hold time, then releases. The hold restarts whenever a new peak exceeds the held GR.
* **Fallback:** with no host or no tempo (standalone, some offline renders), use 120 BPM, show "120 (no host)" on the UI, and keep PPQ free-running from the sample clock.

### Ratio / knee table (static curve, feedback-calibrated)

| Ratio | Knee width | Notes |
|---|---|---|
| 4:1 | 12 dB | wide and soft |
| 8:1 | 8 dB | |
| 12:1 | 6 dB | |
| 20:1 | 3 dB | |
| All-In | 1 dB | slope ≈ 20:1 plus about 1.5 dB over-compression above threshold +10 dB (output dips), attack ~2× faster, release ~1.5× slower, FET colour ×3 |

The feedback detector changes the effective ratio. With detector slope `s`, pure feedback gives an output slope of `1/(1+s)`, so use `s = R − 1` in FB and `s = 1 − 1/R` in FF, interpolated by `det_fb`. That way the labelled ratio stays true at every blend.

### Lesson presets
| Slot | Teaches | Key settings |
|---|---|---|
| Hearing the Clamp | what GR sounds like | 20:1, input +24, atk 0.02 ms (free), rel 1/16, listen **Delta** |
| Transient Snap | attack lets the transient through | 4:1, atk 1/32 sync, rel 1/16, input +12 |
| Saving the Low End | SC HPF stops kick-driven pumping | 8:1, atk 1/64, rel 1/8, `sc_hpf` 150 Hz (toggle on/off to compare) |
| Tail Shaping | hold + release pump the groove | 12:1, atk 1/64T, hold 1/8, rel 1 bar, Warm sat 30 % |

---

## 4. Ambiguities — decisions needed

1. **Synced attack can't be FET-fast.** At 120 BPM the shortest division in the brief (1/64T) is about 21 ms, roughly 25× slower than the slowest classic FET attack (0.8 ms), and 1/2 is a full second. **Recommendation:** use separate sync toggles for attack and for release/hold (as in the table), with attack defaulting to **Free (µs)**. A synced attack is still useful for deliberate "breathing" effects.
2. **"Input Drive / Threshold".** **Recommendation:** use a FET-faithful design: one Input knob driving into a fixed internal threshold (about −18 dBFS), plus Output. A separate threshold knob would undermine the hardware feel and the drive-dependent THD.
3. **Delta definition.** **Recommendation:** Delta = input × (1 − g), meaning only what the gain reduction removed, before saturation, crusher and makeup. A "full wet − dry" delta would mix in saturation and level changes, which confuses students.
4. **Lecturer mode and audio.** **Recommendation:** the theme is UI-only, non-automatable state, so switching it never changes the sound. Listen (Dry/Compressed/Delta) is a real param, so its buttons are visible only in Lecturer mode, and leaving Lecturer mode forces Listen back to Compressed.
5. **Level-matched A/B for teaching.** Dry vs Compressed is louder-wins biased. Should Lecturer mode add an optional auto level-match on the Dry button? (Proposed: yes, matched by long-term RMS.)
6. **Stereo behaviour and external sidechain.** These aren't in the brief. Proposed: internal sidechain only for v1, with the `link` param defaulting to 100 %. External SC (ducking) can come in v1.1.
7. **Nuke character.** I've modelled it as all-buttons-in style behaviour (over-compression, faster attack, more distortion) rather than just "infinite ratio". Confirm.
8. **Ranges.** Free release is extended from the classic 1.1 s to 5 s, and hold goes up to 8 bars or 8 s. OK?
9. **Fonts.** Eurostile is a commercial Linotype font and can't be embedded freely. Proposed: **Michroma** or **Orbitron** (SIL OFL).
10. **Naming.** Avoid "1176", "UAD", "Universal Audio" and similar trademarks in the UI, presets and marketing. Use "FET" and "feedback FET" only.
11. **Licensing.** JUCE 8 is AGPLv3 or commercial (free Starter tier under a revenue cap), so check which applies before distributing binaries. The VST3 SDK is MIT-licensed since 3.8.
12. **macOS distribution.** CI produces ad-hoc-signed bundles. Downloaded copies will be blocked by Gatekeeper unless they're signed with an Apple Developer ID and notarized ($99/yr account, certs stored as GitHub secrets). Until then, users must clear quarantine manually.

---

## 5. CPU / aliasing traps (and the plan for each)

| Trap | Plan |
|---|---|
| Oversampling the feedback loop | The detector and gain stay at base rate, so there's no OS latency inside the loop. |
| Fast FET attack with the 1-sample FB loop can chatter at 20:1 / All-In | Clamp the minimum attack to ≥ 1 sample of τ, run the gain-computer slope through a 1-pole smoother, and test with a sine burst at 20 µs. |
| Very fast GR modulation is AM, so sidebands can alias | Usually inaudible. If 20 µs sounds grainy, move `v = x·g` inside the 2× block with an upsampled g (costs little). |
| Hard/Iron clipper aliases even at 2× | Use 1st-order ADAA (antiderivative anti-aliasing) on the hard clip, with tanh/asymmetric curves for the other modes. Leave room for an "HQ 4×" toggle later. |
| IIR oversampling causes phase smear, which combs with the parallel dry | Use a linear-phase FIR half-band and report latency, with dry and delta delayed to match. |
| Crusher rate reduction aliases (by design) | Add the post tone LPF. Bits are float, with a continuous step size, so there are no clicks while sweeping. |
| Per-sample `exp/log` | One `log` per sample (stereo-linked detector) and one `exp` per channel for the gain. Ballistic coefs are recomputed only per sub-block or on BPM change. |
| Denormals in long releases or holds | `ScopedNoDenormals`, plus a DC-safe floor on the envelope (−120 dB). |
| Zipper noise | Covered by the smoothing column above. Choice params crossfade instead of jumping. |
| GUI: brushed metal and gradients repainted every frame | Render the faceplate once to a cached `Image` (re-render only on resize or theme change). Meters and the trace repaint only their own bounds at 30–60 Hz from `GrFifo`. No locks or allocation on the audio thread. |
| Sample-rate or block-size change | Re-prepare the oversampler and delay lines in `prepareToPlay` and re-report latency. |
| Windows users missing the VC++ runtime | Statically link the MSVC runtime (set in CMakeLists). |
