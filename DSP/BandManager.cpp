#include "BandManager.h"

#include <algorithm>
#include <cmath>

namespace simulacra
{

namespace
{
    float transitionOctaves (int slope)
    {
        switch (slope)
        {
            case 12: return 2.0f;
            case 24: return 1.2f;
            case 36: return 0.7f;
            case 48: return 0.45f;
            default: return 1.2f;
        }
    }

    float lowpassMask (float frequency, float cutoff, float widthOctaves)
    {
        if (frequency <= 1.0e-3f)
            return 1.0f;

        const float low = cutoff * std::pow (2.0f, -0.5f * widthOctaves);
        const float high = cutoff * std::pow (2.0f, 0.5f * widthOctaves);

        if (frequency <= low)
            return 1.0f;

        if (frequency >= high)
            return 0.0f;

        const float t = std::log2 (frequency / low) / std::log2 (high / low);
        return 0.5f * (1.0f + std::cos (juce::MathConstants<float>::pi * t));
    }
}

BandManager::BandManager()
{
    masks.resize ((size_t) maxBands * (maxFftSize / 2 + 1), 0.0f);
}

void BandManager::prepare (double newSampleRate, int newFftSize)
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 48000.0;
    fftSize = juce::jlimit (1024, maxFftSize, newFftSize);
    numBins = fftSize / 2 + 1;
    maskStride = maxFftSize / 2 + 1;

    std::fill (masks.begin(), masks.end(), 0.0f);
    rebuildMasks();
}

void BandManager::reset()
{
    rebuildMasks();
}

void BandManager::configure (int newNumBands, const float* crossoversHz, int slopeDbPerOctave)
{
    const int requested = juce::jlimit (2, maxBands, newNumBands);

    if (requested == numBands
        && slope == slopeDbPerOctave
        && std::equal (crossovers.begin(), crossovers.begin() + juce::jmax (0, requested - 1), crossoversHz))
        return;

    numBands = requested;
    slope = slopeDbPerOctave;

    std::array<float, maxCrossoverBoundaries> sorted {};
    for (int i = 0; i < maxCrossoverBoundaries; ++i)
        sorted[(size_t) i] = crossoversHz != nullptr ? crossoversHz[i] : crossovers[(size_t) i];

    std::sort (sorted.begin(), sorted.begin() + juce::jmax (0, numBands - 1));

    for (int i = 0; i < maxCrossoverBoundaries; ++i)
        crossovers[(size_t) i] = sorted[(size_t) i];

    rebuildMasks();
}

void BandManager::rebuildMasks()
{
    const float width = transitionOctaves (slope);
    const int bands = juce::jlimit (2, maxBands, numBands);

    for (int b = 0; b < maxBands; ++b)
        std::fill (masks.begin() + (size_t) b * (size_t) maskStride,
                   masks.begin() + (size_t) b * (size_t) maskStride + (size_t) numBins,
                   0.0f);

    for (int k = 0; k < numBins; ++k)
    {
        const float frequency = (float) k * (float) (sampleRate / (double) fftSize);

        for (int b = 0; b < bands; ++b)
        {
            float mask = 1.0f;

            for (int boundary = 0; boundary < bands - 1; ++boundary)
            {
                const float low = lowpassMask (frequency, crossovers[(size_t) boundary], width);
                mask *= (b <= boundary) ? low : (1.0f - low);
            }

            masks[(size_t) b * (size_t) maskStride + (size_t) k] = mask;
        }
    }
}

int BandManager::getBandForFrequency (float frequency) const noexcept
{
    for (int i = 0; i < numBands - 1; ++i)
        if (frequency < crossovers[(size_t) i])
            return i;

    return numBands - 1;
}

float BandManager::getBoundary (int index) const noexcept
{
    if (index < 0 || index >= maxCrossoverBoundaries)
        return 0.0f;

    return crossovers[(size_t) index];
}

const float* BandManager::getMask (int band) const noexcept
{
    const int b = juce::jlimit (0, maxBands - 1, band);
    return masks.data() + (size_t) b * (size_t) maskStride;
}

float BandManager::getMaskValue (int band, int bin) const noexcept
{
    return getMask (band)[juce::jlimit (0, numBins - 1, bin)];
}

float BandManager::getMaskSum (int bin) const noexcept
{
    float sum = 0.0f;
    for (int b = 0; b < numBands; ++b)
        sum += getMaskValue (b, bin);

    return sum;
}

} // namespace simulacra
