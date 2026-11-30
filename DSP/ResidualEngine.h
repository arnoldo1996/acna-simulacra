#pragma once

#include "BandProcessor.h"
#include "SimulacraTypes.h"

#include <juce_core/juce_core.h>

namespace simulacra
{

/**
    Spectral residual reconstruction for one band.

    The residual is the part of the band spectrum that the tracked partials do
    not explain. It is reconstructed from the original complex spectrum with
    phase-aware subtraction, optional phase rotation and texture modulation.
*/
class ResidualEngine
{
public:
    ResidualEngine();

    void prepare (int numBands, int numBins);
    void reset();

    void processBand (const float* inputSpectrum,
                      const float* modelMagnitude,
                      const float* mask,
                      int numBins,
                      const BandParameters& band,
                      float frozenMix,
                      const float* frozenSpectrum,
                      const float* frozenModel,
                      float* outputSpectrum,
                      unsigned int frameSeed,
                      float& energyOut) const;

private:
    int numBands = 1;
    int numBins = 1025;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ResidualEngine)
};

} // namespace simulacra
