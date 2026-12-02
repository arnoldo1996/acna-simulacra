# ACNA SIMULACRA

**ACNA Audio / Spectral Identity Engine / V0.3**

A hybrid STFT + additive resynthesis audio effect: deconstruct, analyse, reconstruct, manipulate, morph.

This repository contains the working spectral engine, the three-view instrument UI, scene and scene-pad
morphing, the spectral transformation toolkit, packaging and a user manual.

## Screenshots

**Spectral view - live analysis, six named bands, draggable crossovers and solo/mute per band.**

![SIMULACRA Spectral view](docs/spectral_view.png)

**Engine view - 19 per-band controls, analysis settings and a live partial/oscillator readout.**

![SIMULACRA Engine view](docs/engine_view.png)

**Morph view - XY surface, stored scenes, scene morphing controls, macros, tempo-synced LFO and modulation matrix.**

![SIMULACRA Morph view](docs/morph_view.png)

---

## What works today

| Area | Status |
| --- | --- |
| VST3 + Standalone (Windows x64) | Built and loading |
| Audio I/O, mono and stereo | Working |
| STFT analysis (1024-8192, 2x/4x/8x) | Working |
| Analysis windows: Hann, Blackman-Harris, Kaiser | Working |
| Magnitude, phase, instantaneous frequency, centroid, flux | Working |
| Peak detection + partial tracking across frames | Working |
| Additive oscillator bank with continuous phase | Working |
| Phase-aware spectral residual reconstruction | Working |
| 2-6 complementary band crossover | Working |
| Per-band reconstruction, partials, shift, transpose, fine, phase, smooth, decay, freeze, residual, texture, width, mix, gain | Working |
| Spectral fold, subharmonic, harmonic layers, spectral gate, semitone quantise | Working |
| Per-band modulation depth | Working |
| Residual freeze with capture, hold and crossfade | Working |
| XY morph surface with assignable destinations | Working |
| 4 macros, LFO, envelope, random modulation matrix | Working |
| Tempo-synced LFO with host BPM | Working |
| 4 scene slots with A/B morphing and four-corner scene pad | Working |
| Band rename with saved names | Working |
| Crossfaded 1x/2x/4x oversampling switching | Working |
| A/B compare, undo/redo | Working |
| 16 factory presets | Working |
| Latency reporting and host delay compensation | Working |
| Resizable three-view UI | Working |
| Plugin state save/restore, versioned preset state | Working |
| ZIP packaging and Inno Setup script | Working |
| User manual | `docs/MANUAL.md` |

### Not in this build

- CLAP. The bundled JUCE 8.0.6 tree does not include the CLAP client format; a CLAP-enabled JUCE fork is required.
- Spectral time-stretching and frequency displacement.
- Scene recall also restoring the modulation matrix and morph assignments (it restores band/global parameters).
- A tested macOS build. The CMake project is platform-neutral but only Windows has been compiled here.

### What changed in 0.3

- **Four-corner scene pad.** The XY pad can blend scenes A-D bilinearly instead of acting as a modulation surface.
- **Spectral gate and semitone quantise** per band.
- **Analysis window selection** (Hann / Blackman-Harris / Kaiser).
- **Freeze crossfade.** Entering and leaving HOLD blends between live and frozen spectra instead of switching.
- **Crossfaded oversampling.** 1x/2x/4x now run independent engine chains and crossfade on switch, removing the
  silent gap.
- **Packaging.** `package.ps1` produces a distributable ZIP and, when Inno Setup is installed, a Windows installer.
- **Manual.** `docs/MANUAL.md` covers installation, controls, recipes and troubleshooting.

### What changed in 0.2

- Scene morphing between two stored scenes.
- Band rename.
- Tempo-synced LFO.
- Per-band modulation depth.
- Spectral fold / subharmonic / harmonic layers.
- Four new presets.

---

## Build

Requirements: Windows 10/11, Visual Studio 2022 (Desktop C++ workload), CMake 3.22+.

JUCE 8.0.6 is expected in `JUCE/` (already present in this workspace). If the folder is absent, CMake fetches
JUCE from GitHub.

```powershell
.\build.ps1
```

The script configures, builds, runs the DSP tests, runs the processor integration tests, and renders the three
UI views to `build/ui/`.

Useful targets:

```powershell
cmake --build build --config Release --target SIMULACRA_VST3
cmake --build build --config Release --target SIMULACRA_Standalone
cmake --build build --config Release --target SIMULACRA_DSP_TESTS
cmake --build build --config Release --target SIMULACRA_PROCESSOR_TEST
cmake --build build --config Release --target SIMULACRA_UI_PREVIEW
```

Artefacts:

- `build/SIMULACRA_artefacts/Release/VST3/SIMULACRA.vst3`
- `build/SIMULACRA_artefacts/Release/Standalone/SIMULACRA.exe`
- `build/ui/simulacra_view_0.png` (Spectral), `_1` (Engine), `_2` (Morph)

The VST3 is copied to `C:\Program Files\Common Files\VST3\` after a successful build.

### Packaging

```powershell
.\package.ps1
```

Creates `dist/SIMULACRA_<version>_Windows_x64.zip` containing the VST3, Standalone, README, manual and
screenshots. Add `-Installer` to compile `SIMULACRA_<version>_Setup.exe` when Inno Setup 6 is installed.

The manual is `docs/MANUAL.md`.

---

## Signal flow

```
input
  -> stereo format (L/R or Mid/Side)
  -> STFT analysis per channel
  -> peak detection -> partial tracking (identity + continuous phase)
  -> complementary band masks (2-6 bands, 12-48 dB/oct transitions)
  -> per band:
        additive oscillator bank (reconstruct, transpose, shift, phase, decay, width)
        harmonic layers (spectral fold, subharmonic, 2x/3x harmonics)
        residual reconstruction (complex spectrum, partial subtraction, texture, freeze)
        band gain / mix / width
  -> inverse STFT + overlap-add
  -> + additive layer
  -> global mix with latency-aligned dry path
  -> output gain
```

### Key engineering decisions

- **Additive phase is never reinitialised per frame.** Partials own their oscillator phase, so tracked
  components stay continuous and the bank does not click at frame boundaries.
- **Band masks are complementary.** Every crossover boundary contributes a lowpass/highpass pair that sums to
  one, so recombining bands cannot create gaps or peaks.
- **The residual is not an afterthought.** The spectrum is reconstructed from the complex STFT with the tracked
  partial model subtracted, so transients and noise survive.
- **Dry path is delayed by the FFT size.** The reported latency is exact and dry/wet stays phase-aligned.
- **Processing is allocation-free in steady state.** Buffers are sized for the maximum FFT (8192) and all six
  bands during `prepareToPlay`.

### Latency

`latency = FFT size` samples, plus the oversampling filter latency. At 48 kHz: 21.3 ms (1024), 42.7 ms (2048),
85.3 ms (4096), 170.7 ms (8192).

The FFT/latency trade-off is deliberate: stable spectral reconstruction first, lower-latency modes later.

---

## Parameters

Global: active bands, FFT size, overlap, analysis mode, analysis window, reconstruction, mix, quality, oversampling,
stereo mode, bypass, crossover slope, five crossover frequencies, morph X/Y, four macros, LFO rate/shape/sync/division,
output gain.

Per band (six groups): enabled, mute, gain, reconstruction, partial count, shift, transpose, fine, phase, smooth,
decay, freeze mode, residual, texture, width, mix, modulation depth, spectral fold, subharmonic, harmonic, gate and
quantise.

All parameters are exposed through `AudioProcessorValueTreeState`, so host automation, undo/redo and state
recall work out of the box.

### Modulation

Eight matrix slots route macro 1-4, LFO 1, envelope follower, random or XY X/Y to engine destinations.
Destinations: reconstruct, partials, shift, transpose, phase, smooth, decay, residual, texture, width, mix,
gain, output.

The LFO can run free or lock to host tempo (1/1 to 1/32). Each band has an independent MOD DEPTH control.
The XY pad has one assignable destination per axis with independent depth. The default mapping is
X -> reconstruction and Y -> phase rotation.

### Scenes

Four scene slots capture the complete band/global parameter state. A scene-morph row blends between any two
stored scenes; the blend is evaluated per audio block against immutable snapshots, so it is independent of the
host parameter state and does not spam automation. **SCENE PAD** switches the XY pad to bilinear A-D morphing
(corners: A bottom-left, B bottom-right, C top-left, D top-right). Scene morph settings, snapshots and band names
are saved in plugin state.

---

## Repository layout

```
DSP/                     audio engine (no JUCE plugin dependency)
  AnalysisEngine         window, FFT, spectral features
  PartialTracker         peak detection and partial association
  OscillatorBank         additive voice allocation and rendering
  BandManager            complementary crossover masks
  ResidualEngine         band residual reconstruction
  SpectralEngine         frame scheduling, OLA, mixing, metering
  BandProcessor          parameter smoothing and freeze state
  MorphEngine            XY surface
  ModulationEngine       macros, LFO, envelope, matrix
  StereoEngine           L/R and M/S helpers
  PhaseEngine            phase utilities

Source/
  PluginProcessor        APVTS, presets, scenes, A/B, oversampling, state
  PluginEditor           editor shell
  UI/                    theme, look and feel, three views, meters

Tests/
  DSPTests               analysis, crossover, tracking, latency, reconstruction, freeze, noise
  ProcessorTest          plugin integration, presets, scenes, mono, oversampling, state
  UIPreview              headless screenshot renderer
```

The DSP folder can be compiled without the plugin wrapper (this is how the DSP tests build), which keeps the
engine reusable for future ACNA products.

---

## Test results

`SIMULACRA_DSP_TESTS`: 31/31 checks.

- 1 kHz sine located within 30 Hz; centroid within 60 Hz.
- Complementary masks sum to 1 within 1e-4.
- Partial tracker locks to 440 Hz without spurious partials.
- Dry path delayed by exactly the reported latency.
- Reconstructed sine retains frequency and level.
- 100 Hz energy isolated in the low band.
- Freeze sustains output after input stops.
- Identical stereo input reconstructs coherent L/R (correlation > 0.98).
- Subharmonic layer produces energy at half frequency.
- Harmonic layer produces energy at twice the frequency.
- Spectral fold mirrors a 440 Hz partial below the band edge.
- Quantise snaps a 450 Hz partial to 440 Hz.
- Spectral gate reduces residual noise.
- All three analysis windows locate the test tone.
- Broadband noise reconstruction is finite.

`SIMULACRA_PROCESSOR_TEST`: all checks.

- Latency reported, partials tracked, oscillators rendered.
- Scene store/recall, A/B, preset round trip, state restore.
- Mono path stable, 2x/4x oversampling stable.
- Tempo sync, fold/sub/harmonic layers process cleanly.
- Band rename survives state restore.
- Scene snapshot and scene-morph settings survive state restore.
- Scene morph interpolates transpose and fold between A and B.
- Scene pad bilinearly blends four scene corners.
- Oversampling switch does not drop out.
- Analysis window selection is exposed.
- All 16 factory presets load with valid band counts.

`SIMULACRA_VST3_HOST_TEST`: all checks.

- VST3 bundle discovered and instantiated by JUCE's VST3 host.
- Full parameter set exposed, 2048-sample latency reported.
- Sixteen programs, finite processing, state serialise/restore.
- Editor created at 1220x840.

---

## Design notes and next steps

1. **Scene morph topology.** Number of bands, FFT size, window and quality are taken from scene A during a
   morph. Interpolating topology itself (band count changes) would need a crossfaded topology engine.
2. **CPU scaling** should be profiled per partial count and FFT size on the target machine before release.
3. **Harmonic layers** are additive and can raise peak level; a per-band output limiter/auto-gain is a sensible
   next addition.
4. **CLAP** needs a JUCE fork with the CLAP client format; the bundled JUCE 8.0.6 does not provide it.
5. **macOS** has not been compiled here. The engine and CMake project avoid Windows-only APIs, but a macOS build
   and host pass are still required.
6. **Remaining spectral toolkit.** Time-stretching and frequency displacement are the next specification items.

---

## Visual identity

Near-black graphite, burnt orange primary accent, spectral green secondary, six muted band colours,
monospace technical labels with a geometric display face. No purple/blue sci-fi gradient.

Screenshots:

- `docs/spectral_view.png`
- `docs/engine_view.png`
- `docs/morph_view.png`

Re-render at any time with `SIMULACRA_UI_PREVIEW` (writes to `build/ui/`).

---

*ACNA AUDIO / SIMULACRA / V0.3*
