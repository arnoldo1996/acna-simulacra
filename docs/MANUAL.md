# SIMULACRA - User Manual

**ACNA AUDIO - Spectral Identity Engine - V0.3**

SIMULACRA analyses incoming audio with an STFT, follows its sinusoidal partials, and rebuilds the sound with an
additive oscillator bank plus a phase-aware spectral residual. The result can be shaped per frequency band, then
morphed and modulated in real time.

---

## 1. Installation

### VST3

Copy `SIMULACRA.vst3` to:

```
C:\Program Files\Common Files\VST3\
```

or run the installer if one is provided. Rescan plugins in your host.

### Standalone

Run `SIMULACRA.exe`. Choose an audio device in the standalone audio settings.

### First sound

1. Insert SIMULACRA on a source (drum loop, vocal, pad, field recording).
2. Start with **INIT - PURE REPLICA**.
3. Open **ENGINE** and raise **RECONSTRUCT** / **RESIDUAL** per band.
4. Move the **XY** pad in **MORPH** to hear the default reconstruction/phase morph.
5. Try **SPECTRAL GLASS**, **METALLIC TRANSIENTS** or **HARMONIC LADDER** for a stronger starting point.

Latency is reported to the host. At 48 kHz: 21.3 ms (1024 FFT), 42.7 ms (2048), 85.3 ms (4096), 170.7 ms (8192).

---

## 2. Interface

### Header

- **Preset browser** with previous/next.
- **A/B** comparison. The button shows the slot you are editing; switching stores the current state.
- **UNDO / REDO** (parameter changes only).
- **QUALITY**: ECO, NORMAL, HIGH - scales the oscillator budget.
- **OS**: 1x, 2x, 4x oversampling. Switching is crossfaded; a brief level dip is normal.
- **BYPASS**: latency-compensated dry signal.
- **Views**: SPECTRAL, ENGINE, MORPH.

### Bottom bar

Input/output meters, global mix, output gain, stereo mode (L/R or M/S), latency, CPU, partial and oscillator
counts, sample rate.

---

## 3. Spectral view

- Live spectrum with a log frequency axis and a dB grid.
- Coloured band regions with **S** (solo) and **M** (mute) chips.
- Draggable crossover handles: drag the triangle or the dashed line. Labels show the frequency.
- Footer buttons jump to the selected band in the ENGINE view and show the partial allocation.

Crossover masks are complementary, so bands recombine without gaps or peaks.

---

## 4. Engine view

Tabs select one of the active bands. The name field can be edited directly.

### Band controls

| Control | Range | What it does |
| --- | --- | --- |
| RECONSTRUCT | 0-100% | Additive reconstruction level for the band |
| PARTIALS | 8-512 | Per-band partial ceiling (CPU budget may scale it) |
| SHIFT | -12..+12 st | Formant shift: scales partials and tilts amplitude |
| TRANSPOSE | -24..+24 st | Partial transposition |
| FINE | -100..+100 ct | Fine tuning |
| PHASE | 0-360 deg | Residual phase rotation |
| SMOOTH | 0-100% | Partial attack smoothing |
| DECAY | 1-5000 ms | Partial release time |
| RESIDUAL | 0-100% | Non-tonal reconstruction |
| TEXTURE | 0-100% | Residual noise modulation |
| WIDTH | 0-200% | Band stereo width |
| MIX | 0-100% | Band dry/wet |
| GAIN | -24..+24 dB | Band gain |
| MOD DEPTH | 0-100% | How much modulation reaches this band |
| FOLD | 0-100% | Mirrors partials around the band's upper edge |
| SUB | 0-100% | Half-frequency layer |
| HARM | 0-100% | 2x and 3x harmonic layers |
| GATE | 0-100% | Spectral gate on the residual (up to -24 dB threshold) |
| QUANTISE | 0-100% | Snaps partials to semitones |

**ON / MUTE / SOLO** control band activity with smoothed fades. **FREEZE** has three states:

- **OFF** - live analysis.
- **CAPTURE** - continuously store the band spectrum while you play.
- **HOLD** - freeze the stored spectrum and partials. Releasing the hold crossfades back to live.

### Analysis panel

Active bands, FFT size, overlap, analysis mode, window, crossover slope, quality. Readouts show the active
band count, tracked partials, oscillator count and latency.

---

## 5. Morph view

### XY matrix

A modulation surface with one assignable destination per axis. Defaults: X = reconstruction, Y = phase.
Position is smoothed and host-automatable. The corner labels A-D correspond to the scene slots when
**SCENE PAD** is enabled.

### Scenes

Four slots store the complete band/global parameter state.

- Click a slot to recall it.
- **STORE** captures the current state.
- The A/B row morphs continuously between two scenes with the slider; **MORPH** enables it.
- **SCENE PAD** uses the XY pad to blend all four scenes bilinearly:
  A = bottom-left, B = bottom-right, C = top-left, D = top-right.

Scene morph uses immutable snapshots, so the host parameter state is not overwritten.

### Macros and LFO

Four macros and a tempo-synced LFO (1/1 to 1/32) are available as modulation sources. The LFO rate is shown in
Hz; enable **SYNC** to follow host tempo.

### Modulation matrix

Eight slots: source, destination, bipolar depth.

Sources: Macro 1-4, LFO 1, envelope follower, random, XY X, XY Y.

Destinations: reconstruct, partials, shift, transpose, phase, smooth, decay, residual, texture, width, mix,
gain, output.

---

## 6. Presets

Sixteen factory presets:

| Preset | Character |
| --- | --- |
| INIT - PURE REPLICA | Neutral reconstruction |
| SPECTRAL GLASS | Bright transposed partials |
| HARMONIC COLLAPSE | Down-shifted, long decay |
| SYNTHETIC CHOIR | Shifted formants, smoothed partials |
| METALLIC TRANSIENTS | Inharmonic transposition, texture |
| FORMANT GHOST | Phase-rotated formant shadow |
| DIGITAL DUST | Sparse partials, heavy residual texture |
| PHASE ORBIT | Rotating phase, XY motion |
| FALSE FUNDAMENTAL | Opposite transposition per band |
| BROKEN REPLICA | Few partials, thin residual |
| SPECTRAL FOG | Long smoothing, wide stereo |
| FROZEN CATHEDRAL | Frozen bands, long decay |
| HARMONIC LADDER | Harmonic layers across bands |
| SUB FOUNDATION | Subharmonic low band |
| FOLDED AIR | Mirrored high bands |
| SCENE DRIFT | Macro-heavy moving texture |

State saves the active preset name, band names, scenes, scene morph settings, modulation assignments, morph
assignments and all parameters.

---

## 7. Recipes

**Drum loop to synthetic texture**
1. 4 bands, FFT 2048.
2. METALLIC TRANSIENTS or start from INIT.
3. Raise HARM and DECAY on the high bands; lower RESIDUAL.
4. Add a slow LFO to transpose and a macro to texture.

**Vocal to artificial harmonic structure**
1. 3 or 4 bands, FFT 4096.
2. Shift the mid band +7 st, transpose the high band +12 st.
3. SMOOTH 30-50%, DECAY 800-2000 ms.
4. Use SCENE A = source, B = reconstructed; morph with the slider.

**Evolving pad from a recording**
1. 4 bands, FFT 4096, overlap 8x.
2. RESIDUAL 60-100% with TEXTURE 20-50%.
3. WIDTH 150-200%.
4. Freeze CAPTURE, then HOLD at a good moment.
5. Scene pad between two frozen states.

**Spectral freeze performance**
1. Set all bands to CAPTURE.
2. Play; switch one or more bands to HOLD.
3. Morph the XY pad (phase) and scene pad.
4. Release to OFF for a crossfade back to live.

---

## 8. Notes and limits

- FFT size and window changes reset the analysis; expect a short interruption.
- Oversampling switches use a 40 ms crossfade between independent chains. A small level dip can occur because the
  two chains have different latency.
- Scene morphing keeps topology (band count, FFT, window) from scene A.
- Scene recall restores band/global parameters, not the modulation matrix or morph assignments.
- Band rename is limited to 14 characters.
- Harmonic layers are additive; very dense settings raise output level. Use band GAIN or the output gain.

---

## 9. Troubleshooting

**No sound**
- Check global MIX and the band MIX controls.
- Check the host bypass and the plugin BYPASS.
- Confirm active bands are enabled and not muted/soloed.

**Hollow or thin sound**
- Raise RESIDUAL.
- Lower RECONSTRUCT or raise PARTIALS.
- Reduce SMOOTH.

**Harsh or metallic**
- Lower HARM and FOLD.
- Reduce TEXTURE.
- Try a larger FFT and 8x overlap.

**Clicks when automating**
- Increase SMOOTH and DECAY.
- Avoid changing FFT/window during playback.
- Use MOD DEPTH to restrict aggressive modulation.

**High CPU**
- Lower PARTIALS, use ECO, reduce active bands, use 1024/2048 FFT, disable oversampling.
