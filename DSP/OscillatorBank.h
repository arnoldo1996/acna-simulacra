#pragma once

#include "PartialTracker.h"
#include "SimulacraTypes.h"

#include <array>
#include <vector>

namespace simulacra
{

/**
    Additive oscillator bank.

    Partials are owned by the tracker so their oscillator phase is preserved
    across frames. This class decides how many partials each band may use and
    renders them into per-band stereo buffers.
*/
class OscillatorBank
{
public:
    OscillatorBank();

    void prepare (double sampleRate);
    void reset();

    /** Fills the render flags according to the per-band ceiling and CPU budget. */
    void allocate (std::vector<Partial>& partials,
                   const BandParameters* bands,
                   int numBands,
                   float cpuBudgetScale);

    /** Renders numSamples of mono additive signal into per-band buffers. */
    void render (std::vector<Partial>& partials,
                 const BandParameters* bands,
                 int numBands,
                 float globalReconstruct,
                 const float* bandUpperHz,
                 float* const* outMono,
                 int numSamples);

    int getRenderedCount() const noexcept { return renderedCount; }

    static constexpr int tableSize = 4096;

private:
    float sine (float phase) const noexcept;

    double sampleRate = 48000.0;
    std::array<float, tableSize + 1> sineTable {};
    std::array<float, maxBands> phaseOffset {};
    std::array<float, maxBands> targetPhaseOffset {};
    std::array<float, maxBands> attackCoefficient {};
    std::array<float, maxBands> releaseCoefficient {};
    std::array<float, maxBands> additiveGain {};
    std::array<float, maxBands> frequencyRatio {};
    std::array<float, maxBands> amplitudeTilt {};
    float phaseOffsetCoefficient = 0.001f;
    int renderedCount = 0;

    std::array<std::vector<int>, maxBands> bandIndices;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OscillatorBank)
};

} // namespace simulacra
