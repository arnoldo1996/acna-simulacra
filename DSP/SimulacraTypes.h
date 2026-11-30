#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <cmath>

namespace simulacra
{

inline constexpr int maxBands = 6;
inline constexpr int maxCrossoverBoundaries = maxBands - 1;
inline constexpr int maxPartialsPerBand = 512;
inline constexpr int maxPeaksPerFrame = 320;
inline constexpr int maxOscillators = 1024;
inline constexpr int maxFftSize = 8192;

enum class AnalysisMode
{
    peak = 0,
    bin,
    hybrid
};

enum class StereoMode
{
    leftRight = 0,
    midSide
};

enum class FreezeMode
{
    off = 0,
    capture,
    hold
};

enum class ModDestination
{
    reconstruct = 0,
    partials,
    shift,
    transpose,
    phase,
    smooth,
    decay,
    residual,
    texture,
    width,
    mix,
    gain,
    outputGain,
    count
};

inline constexpr int numModDestinations = (int) ModDestination::count;

/** Snapshot of everything the DSP engine needs for one band. */
struct BandParameters
{
    bool enabled = true;
    bool mute = false;
    bool solo = false;

    float gainDb = 0.0f;
    float reconstruct = 1.0f;          // 0..1 additive reconstruction amount
    int partials = 128;                // per-band ceiling
    float shiftSemitones = 0.0f;       // formant shift
    float transposeSemitones = 0.0f;   // partial transposition
    float fineCents = 0.0f;
    float phaseDegrees = 0.0f;         // residual phase rotation
    float smooth = 0.0f;               // 0..1 partial attack smoothing
    float decayMs = 500.0f;            // partial release time
    FreezeMode freeze = FreezeMode::off;
    float residual = 1.0f;             // 0..1 non-tonal reconstruction
    float texture = 0.0f;              // 0..1 residual texture / noise modulation
    float width = 1.0f;                // 0..2 stereo width
    float mix = 1.0f;                  // 0..1 dry/wet for the band
    float modDepth = 1.0f;             // 0..1 per-band modulation depth
    float fold = 0.0f;                 // 0..1 spectral folding
    float subharmonic = 0.0f;          // 0..1 subharmonic layer
    float harmonic = 0.0f;             // 0..1 harmonic multiplication
    float gate = 0.0f;                 // 0..1 spectral gate on the residual
    float quantise = 0.0f;             // 0..1 semitone quantisation of partials
};

struct GlobalParameters
{
    int numBands = 4;
    int fftSize = 2048;
    int overlap = 4;
    AnalysisMode analysisMode = AnalysisMode::hybrid;
    float reconstruct = 1.0f;
    float mix = 1.0f;
    float outputGainDb = 0.0f;
    StereoMode stereoMode = StereoMode::leftRight;
    bool bypass = false;
    int crossoverSlope = 24;
    int quality = 1;                    // 0 eco, 1 normal, 2 high
    int windowType = 0;                 // 0 hann, 1 blackman-harris, 2 kaiser
    std::array<float, maxCrossoverBoundaries> crossoverHz { 120.0f, 500.0f, 2000.0f, 8000.0f, 14000.0f };
};

/** Fold a set of parameters into a serialisable scene snapshot. */
struct SceneSnapshot
{
    GlobalParameters global;
    std::array<BandParameters, maxBands> bands {};
    float morphX = 0.5f;
    float morphY = 0.5f;
    juce::String name;
};

inline juce::String defaultBandName (int numBands, int band)
{
    static const char* two[]   { "LOW", "HIGH" };
    static const char* three[] { "LOW", "MID", "HIGH" };
    static const char* four[]  { "SUB", "LOW-MID", "HIGH-MID", "AIR" };
    static const char* five[]  { "SUB", "LOW", "MID", "HIGH", "AIR" };
    static const char* six[]   { "SUB", "LOW", "LOW-MID", "HIGH-MID", "HIGH", "AIR" };

    const char** names = four;
    switch (numBands)
    {
        case 2: names = two; break;
        case 3: names = three; break;
        case 4: names = four; break;
        case 5: names = five; break;
        case 6: names = six; break;
        default: break;
    }

    return juce::String (names[juce::jlimit (0, numBands - 1, band)]);
}

inline float dbToGain (float db) noexcept
{
    return db <= -96.0f ? 0.0f : std::pow (10.0f, db * 0.05f);
}

inline float gainToDb (float gain) noexcept
{
    return gain <= 1.0e-6f ? -96.0f : 20.0f * std::log10 (gain);
}

} // namespace simulacra
