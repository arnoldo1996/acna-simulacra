#pragma once

#include "SimulacraTypes.h"

#include <juce_core/juce_core.h>

#include <vector>

namespace simulacra
{

/**
    Complementary frequency-domain crossover.

    Each boundary is a raised-cosine transition. Because every boundary is
    used as a lowpass/highpass pair that sums to one, the band masks sum to
    exactly one at every bin. That makes band recombination free of gaps and
    peaks, and keeps the crossover inside the resynthesis framework.
*/
class BandManager
{
public:
    BandManager();

    void prepare (double sampleRate, int fftSize);
    void configure (int numBands, const float* crossoversHz, int slopeDbPerOctave);
    void reset();

    int getNumBands() const noexcept { return numBands; }
    int getNumBins() const noexcept { return numBins; }
    int getBandForFrequency (float frequency) const noexcept;
    float getBoundary (int index) const noexcept;
    float getSlope() const noexcept { return (float) slope; }

    const float* getMask (int band) const noexcept;
    float getMaskValue (int band, int bin) const noexcept;

    /** Sum of every mask at a bin. Used by the acceptance tests. */
    float getMaskSum (int bin) const noexcept;

private:
    void rebuildMasks();

    double sampleRate = 48000.0;
    int fftSize = 2048;
    int numBins = 1025;
    int numBands = 4;
    int slope = 24;

    std::array<float, maxCrossoverBoundaries> crossovers {};

    std::vector<float> masks; // maxBands * maxFftSize/2+1
    int maskStride = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BandManager)
};

} // namespace simulacra
