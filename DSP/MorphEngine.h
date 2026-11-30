#pragma once

#include "ModulationEngine.h"
#include "SimulacraTypes.h"

#include <juce_core/juce_core.h>

#include <array>
#include <atomic>

namespace simulacra
{

/**
    XY morph surface.

    The pad is a modulation surface rather than a hard-wired crossfade: each
    axis has an assignable destination and depth, and the resulting offsets are
    added to the engine parameters every block.
*/
class MorphEngine
{
public:
    MorphEngine();

    void prepare (double sampleRate);
    void reset();

    void setPosition (float x, float y) noexcept;
    void setAssignment (int axis, ModDestination destination, float depth) noexcept;
    void setSmoothing (float seconds) noexcept;

    void update (int numSamples);

    float getX() const noexcept { return smoothedX; }
    float getY() const noexcept { return smoothedY; }
    ModDestination getDestination (int axis) const noexcept;
    float getDepth (int axis) const noexcept;

    float getOffset (ModDestination destination) const noexcept;

private:
    struct Assignment
    {
        std::atomic<int> destination { 0 };
        std::atomic<float> depth { 0.0f };
    };

    std::array<Assignment, 2> assignments;
    std::array<float, numModDestinations> offsets {};

    double sampleRate = 48000.0;
    float targetX = 0.5f;
    float targetY = 0.5f;
    float smoothedX = 0.5f;
    float smoothedY = 0.5f;
    float coefficient = 0.01f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MorphEngine)
};

} // namespace simulacra
