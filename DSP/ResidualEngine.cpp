#include "ResidualEngine.h"

#include "PhaseEngine.h"

#include <cmath>

namespace simulacra
{

ResidualEngine::ResidualEngine() = default;

void ResidualEngine::prepare (int newNumBands, int newNumBins)
{
    numBands = juce::jlimit (1, maxBands, newNumBands);
    numBins = juce::jmax (2, newNumBins);
    reset();
}

void ResidualEngine::reset() {}

void ResidualEngine::processBand (const float* inputSpectrum,
                                  const float* modelMagnitude,
                                  const float* mask,
                                  int bins,
                                  const BandParameters& band,
                                  float frozenMix,
                                  const float* frozenSpectrum,
                                  const float* frozenModel,
                                  float* outputSpectrum,
                                  unsigned int frameSeed,
                                  float& energyOut) const
{
    const int count = juce::jmin (bins, numBins);
    const float gain = dbToGain (band.gainDb);
    const float mix = juce::jlimit (0.0f, 1.0f, band.mix);
    const float residualAmount = juce::jlimit (0.0f, 1.0f, band.residual);
    const float texture = juce::jlimit (0.0f, 1.0f, band.texture);
    const float subtraction = juce::jlimit (0.0f, 1.0f, band.reconstruct);
    const float gate = juce::jlimit (0.0f, 1.0f, band.gate);
    const float freeze = juce::jlimit (0.0f, 1.0f, frozenMix);

    // Band mean magnitude sets the gate threshold.
    double bandSum = 0.0;

    if (gate > 1.0e-4f)
    {
        for (int k = 0; k < count; ++k)
        {
            float liveRe = 0.0f;
            float liveIm = 0.0f;

            if (inputSpectrum != nullptr)
            {
                const float m = mask != nullptr ? mask[k] : 1.0f;
                liveRe = inputSpectrum[(size_t) k * 2] * m;
                liveIm = inputSpectrum[(size_t) k * 2 + 1] * m;
            }

            const float frozenRe = frozenSpectrum != nullptr ? frozenSpectrum[(size_t) k * 2] : 0.0f;
            const float frozenIm = frozenSpectrum != nullptr ? frozenSpectrum[(size_t) k * 2 + 1] : 0.0f;

            const float re = liveRe + (frozenRe - liveRe) * freeze;
            const float im = liveIm + (frozenIm - liveIm) * freeze;
            const float magnitude = std::sqrt (re * re + im * im);
            bandSum += (double) magnitude;
        }
    }

    const float bandMean = count > 0 ? (float) (bandSum / (double) count) : 0.0f;
    const float gateThreshold = bandMean * (0.25f + 3.0f * gate);

    float energy = 0.0f;

    for (int k = 0; k < count; ++k)
    {
        float liveRe = 0.0f;
        float liveIm = 0.0f;
        float liveModel = 0.0f;

        if (inputSpectrum != nullptr)
        {
            const float m = mask != nullptr ? mask[k] : 1.0f;
            liveRe = inputSpectrum[(size_t) k * 2] * m;
            liveIm = inputSpectrum[(size_t) k * 2 + 1] * m;
            liveModel = modelMagnitude != nullptr ? modelMagnitude[k] * m : 0.0f;
        }

        const float frozenRe = frozenSpectrum != nullptr ? frozenSpectrum[(size_t) k * 2] : 0.0f;
        const float frozenIm = frozenSpectrum != nullptr ? frozenSpectrum[(size_t) k * 2 + 1] : 0.0f;
        const float frozenModelValue = frozenModel != nullptr ? frozenModel[k] : 0.0f;

        const float inRe = liveRe + (frozenRe - liveRe) * freeze;
        const float inIm = liveIm + (frozenIm - liveIm) * freeze;
        const float model = liveModel + (frozenModelValue - liveModel) * freeze;

        const float magnitude = std::sqrt (inRe * inRe + inIm * inIm);

        float residualMagnitude = juce::jmax (0.0f, magnitude - model * subtraction);
        residualMagnitude *= residualAmount;

        if (gate > 1.0e-4f && magnitude > 1.0e-9f)
        {
            const float low = gateThreshold * 0.5f;
            const float high = gateThreshold * 1.5f;
            const float t = juce::jlimit (0.0f, 1.0f, (magnitude - low) / juce::jmax (1.0e-9f, high - low));
            const float shaped = t * t * (3.0f - 2.0f * t);
            residualMagnitude *= (1.0f - gate) + gate * shaped;
        }

        if (texture > 0.0f)
        {
            const float noise = PhaseEngine::hashNoise (k, frameSeed + 17u);
            residualMagnitude *= juce::jmax (0.0f, 1.0f + texture * 0.85f * noise);
        }

        const float inverse = magnitude > 1.0e-12f ? 1.0f / magnitude : 0.0f;
        float outRe = inRe * inverse * residualMagnitude;
        float outIm = inIm * inverse * residualMagnitude;

        PhaseEngine::rotate (outRe, outIm, band.phaseDegrees);

        // Band mix blends the reconstructed band with the corresponding dry band.
        const float dryRe = inRe * (1.0f - mix);
        const float dryIm = inIm * (1.0f - mix);

        outRe = (outRe * mix + dryRe) * gain;
        outIm = (outIm * mix + dryIm) * gain;

        outputSpectrum[(size_t) k * 2] = outRe;
        outputSpectrum[(size_t) k * 2 + 1] = outIm;

        energy += outRe * outRe + outIm * outIm;
    }

    energyOut = energy;
}

} // namespace simulacra
