#include "MorphEngine.h"

#include <cmath>

namespace simulacra
{

MorphEngine::MorphEngine()
{
    assignments[0].destination.store ((int) ModDestination::reconstruct);
    assignments[0].depth.store (0.0f);
    assignments[1].destination.store ((int) ModDestination::phase);
    assignments[1].depth.store (0.0f);
}

void MorphEngine::prepare (double newSampleRate)
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 48000.0;
    setSmoothing (0.04f);
    reset();
}

void MorphEngine::reset()
{
    smoothedX = targetX;
    smoothedY = targetY;
    offsets.fill (0.0f);
}

void MorphEngine::setPosition (float x, float y) noexcept
{
    targetX = juce::jlimit (0.0f, 1.0f, x);
    targetY = juce::jlimit (0.0f, 1.0f, y);
}

void MorphEngine::setAssignment (int axis, ModDestination destination, float depth) noexcept
{
    if (axis < 0 || axis > 1)
        return;

    assignments[(size_t) axis].destination.store ((int) destination);
    assignments[(size_t) axis].depth.store (juce::jlimit (-1.0f, 1.0f, depth));
}

void MorphEngine::setSmoothing (float seconds) noexcept
{
    const float time = juce::jmax (0.001f, seconds);
    coefficient = 1.0f - std::exp (-1.0f / (time * (float) sampleRate));
}

void MorphEngine::update (int numSamples)
{
    const float amount = juce::jlimit (0.0f, 1.0f, coefficient * (float) juce::jmax (1, numSamples));
    smoothedX += (targetX - smoothedX) * amount;
    smoothedY += (targetY - smoothedY) * amount;

    offsets.fill (0.0f);

    const float xOffset = (smoothedX * 2.0f - 1.0f) * assignments[0].depth.load();
    const float yOffset = (smoothedY * 2.0f - 1.0f) * assignments[1].depth.load();

    offsets[(size_t) assignments[0].destination.load()] += xOffset;
    offsets[(size_t) assignments[1].destination.load()] += yOffset;
}

ModDestination MorphEngine::getDestination (int axis) const noexcept
{
    return (ModDestination) assignments[(size_t) juce::jlimit (0, 1, axis)].destination.load();
}

float MorphEngine::getDepth (int axis) const noexcept
{
    return assignments[(size_t) juce::jlimit (0, 1, axis)].depth.load();
}

float MorphEngine::getOffset (ModDestination destination) const noexcept
{
    const int index = (int) destination;
    return index >= 0 && index < numModDestinations ? offsets[(size_t) index] : 0.0f;
}

} // namespace simulacra
