#pragma once

#include "SimulacraTypes.h"

#include <juce_core/juce_core.h>

namespace simulacra
{

/**
    Per-band runtime state: parameter smoothing, freeze state and metering.

    Parameters are smoothed once per audio block, so moving a control or
    changing a preset never steps a gain or a phase offset in one sample.
*/
class BandProcessor
{
public:
    BandProcessor();

    void prepare (double sampleRate, int fftSize, int numBins);
    void reset();

    void setTarget (const BandParameters& newTarget);
    void advance (int numSamples);

    const BandParameters& getParameters() const noexcept { return current; }

    bool isEnabled() const noexcept { return current.enabled && ! current.mute; }
    bool isFrozen() const noexcept { return current.freeze == FreezeMode::hold; }
    bool isCapturing() const noexcept { return current.freeze != FreezeMode::off; }

    /** True on the first frame after freeze was engaged without a capture. */
    bool consumeCaptureRequest() noexcept;

    float getEnergy() const noexcept { return energy; }
    void setEnergy (float newEnergy) noexcept { energy = newEnergy; }

    /** Smoothed enable/mute gain so solo and mute never click. */
    float getActivity() const noexcept { return activity; }

    /** Smoothed freeze blend, 0 = live, 1 = held. */
    float getFreezeMix() const noexcept { return freezeMix; }

private:
    BandParameters current;
    BandParameters target;
    float smoothingCoefficient = 0.2f;
    FreezeMode previousFreeze = FreezeMode::off;
    bool captureRequested = false;
    float energy = 0.0f;
    float activity = 1.0f;
    float freezeMix = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BandProcessor)
};

} // namespace simulacra
