#pragma once

#include "SimulacraTypes.h"

#include <juce_core/juce_core.h>

#include <vector>

namespace simulacra
{

/** One tracked sinusoidal component with its oscillator state. */
struct Partial
{
    float frequency = 0.0f;         // smoothed, oscillator frequency
    float targetFrequency = 0.0f;
    float amplitude = 0.0f;         // smoothed, linear sine amplitude
    float targetAmplitude = 0.0f;
    float phase = 0.0f;             // normalised 0..1 oscillator phase
    float subPhase = 0.0f;          // normalised 0..1 subharmonic phase
    float pan = 0.0f;               // -1..1, derived from width
    int band = 0;
    int age = 0;
    int id = 0;
    bool render = false;
};

/**
    Peak detection and partial association.

    Peaks are picked from one analysis frame, matched to the previous frame's
    partials by log-frequency proximity and then handed to the oscillator bank.
    Unmatched partials release instead of stopping, which avoids the classic
    frame-rate clicking of naive additive resynthesis.
*/
class PartialTracker
{
public:
    PartialTracker();

    void prepare (double sampleRate, int maxFftSize);
    void reset();

    void update (const float* magnitude,
                 const float* instantaneousFrequency,
                 const float* binFrequency,
                 int numBins,
                 float binWidth,
                 float windowSum,
                 float sampleRate,
                 int analysisMode,
                 const float* crossovers,
                 int numCrossovers,
                 const bool* frozenBands,
                 int numBands);

    std::vector<Partial>& getPartials() noexcept { return partials; }
    const std::vector<Partial>& getPartials() const noexcept { return partials; }

    int getActiveCount() const noexcept;

    static constexpr int maxPeaks = maxPeaksPerFrame;

private:
    struct Peak
    {
        float frequency = 0.0f;
        float amplitude = 0.0f;
        bool used = false;
    };

    int bandForFrequency (float frequency) const;
    void removeDeadPartials();

    double sampleRate = 48000.0;

    std::vector<Partial> partials;
    std::vector<Peak> peaks;
    std::vector<int> order;
    std::vector<float> previousMagnitude;

    float crossovers[maxCrossoverBoundaries] {};
    int numCrossovers = 0;
    int numBands = 1;

    int nextId = 1;
    juce::Random random;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PartialTracker)
};

} // namespace simulacra
