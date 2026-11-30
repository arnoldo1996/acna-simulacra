#include "OscillatorBank.h"

#include <algorithm>
#include <cmath>

namespace simulacra
{

OscillatorBank::OscillatorBank()
{
    for (auto& indices : bandIndices)
        indices.reserve ((size_t) maxOscillators);

    for (int i = 0; i <= tableSize; ++i)
        sineTable[(size_t) i] = std::sin (juce::MathConstants<float>::twoPi
                                          * (float) i / (float) tableSize);
}

void OscillatorBank::prepare (double newSampleRate)
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 48000.0;
    reset();
}

void OscillatorBank::reset()
{
    for (auto& indices : bandIndices)
        indices.clear();

    phaseOffset.fill (0.0f);
    targetPhaseOffset.fill (0.0f);
    renderedCount = 0;
}

void OscillatorBank::allocate (std::vector<Partial>& partials,
                               const BandParameters* bands,
                               int numBands,
                               float cpuBudgetScale)
{
    for (auto& indices : bandIndices)
        indices.clear();

    for (auto& p : partials)
        p.render = false;

    const int bandCount = juce::jlimit (1, maxBands, numBands);
    const float budget = juce::jmax (32.0f, (float) maxOscillators
                                             * juce::jlimit (0.25f, 2.0f, cpuBudgetScale));

    std::array<int, maxBands> requested {};
    int totalRequested = 0;

    for (int b = 0; b < bandCount; ++b)
    {
        if (! bands[b].enabled || bands[b].mute)
            continue;

        requested[(size_t) b] = juce::jlimit (0, maxPartialsPerBand, bands[b].partials);
        totalRequested += requested[(size_t) b];
    }

    if (totalRequested <= 0)
    {
        renderedCount = 0;
        return;
    }

    const float scale = juce::jmin (1.0f, budget / (float) totalRequested);
    std::array<int, maxBands> limits {};

    for (int b = 0; b < bandCount; ++b)
        limits[(size_t) b] = (int) std::floor ((float) requested[(size_t) b] * scale);

    for (const auto& p : partials)
    {
        const int band = juce::jlimit (0, bandCount - 1, p.band);
        if (requested[(size_t) band] > 0)
            bandIndices[(size_t) band].push_back ((int) (&p - partials.data()));
    }

    int rendered = 0;

    for (int b = 0; b < bandCount; ++b)
    {
        auto& indices = bandIndices[(size_t) b];
        if (indices.empty())
            continue;

        std::sort (indices.begin(), indices.end(), [&partials] (int a, int c)
        {
            return partials[(size_t) a].targetAmplitude > partials[(size_t) c].targetAmplitude;
        });

        const int limit = juce::jmin (limits[(size_t) b], (int) indices.size());

        for (int i = 0; i < limit; ++i)
        {
            auto& p = partials[(size_t) indices[(size_t) i]];
            p.render = true;
            ++rendered;
        }

        // Everything above the ceiling releases into the band's decay tail.
        for (int i = limit; i < (int) indices.size(); ++i)
            partials[(size_t) indices[(size_t) i]].targetAmplitude = 0.0f;
    }

    renderedCount = rendered;
}

void OscillatorBank::render (std::vector<Partial>& partials,
                             const BandParameters* bands,
                             int numBands,
                             float globalReconstruct,
                             const float* bandUpperHz,
                             float* const* outMono,
                             int numSamples)
{
    if (numSamples <= 0)
        return;

    const int bandCount = juce::jlimit (1, maxBands, numBands);

    phaseOffsetCoefficient = 1.0f - std::exp (-1.0f / (0.02f * (float) sampleRate));

    std::array<float, maxBands> foldAmount {};
    std::array<float, maxBands> subAmount {};
    std::array<float, maxBands> harmonicAmount {};
    std::array<float, maxBands> bandQuantise {};
    std::array<float, maxBands> layerNormalisation {};

    for (int b = 0; b < bandCount; ++b)
    {
        const auto& band = bands[b];

        targetPhaseOffset[(size_t) b] = band.phaseDegrees / 360.0f;

        const float smoothSeconds = 0.005f + band.smooth * band.smooth * 0.35f;
        const float releaseSeconds = juce::jmax (0.001f, band.decayMs * 0.001f);
        attackCoefficient[(size_t) b] = 1.0f - std::exp (-(float) numSamples
                                                         / (smoothSeconds * (float) sampleRate));
        releaseCoefficient[(size_t) b] = 1.0f - std::exp (-(float) numSamples
                                                          / (releaseSeconds * (float) sampleRate));

        const float semitones = band.transposeSemitones + band.fineCents * 0.01f;
        const float transposeRatio = std::pow (2.0f, semitones / 12.0f);
        const float shiftRatio = std::pow (2.0f, band.shiftSemitones / 12.0f);
        frequencyRatio[(size_t) b] = transposeRatio * shiftRatio;

        amplitudeTilt[(size_t) b] = band.shiftSemitones == 0.0f
                                        ? 1.0f
                                        : std::pow (shiftRatio, -0.5f);

        foldAmount[(size_t) b] = juce::jlimit (0.0f, 1.0f, band.fold);
        subAmount[(size_t) b] = juce::jlimit (0.0f, 1.0f, band.subharmonic);
        harmonicAmount[(size_t) b] = juce::jlimit (0.0f, 1.0f, band.harmonic);
        bandQuantise[(size_t) b] = juce::jlimit (0.0f, 1.0f, band.quantise);
        layerNormalisation[(size_t) b] = 1.0f / (1.0f + subAmount[(size_t) b] * 0.6f
                                                      + harmonicAmount[(size_t) b] * 0.53f);

        const bool active = band.enabled && ! band.mute;
        additiveGain[(size_t) b] = active
                                       ? band.reconstruct * globalReconstruct
                                             * band.mix * dbToGain (band.gainDb)
                                       : 0.0f;
    }

    for (int b = 0; b < bandCount; ++b)
    {
        if (additiveGain[(size_t) b] <= 1.0e-6f)
            continue;

        auto* out = outMono[b];
        if (out == nullptr)
            continue;

        std::fill (out, out + numSamples, 0.0f);

        const auto& indices = bandIndices[(size_t) b];
        const float upper = bandUpperHz != nullptr ? bandUpperHz[b]
                                                   : (float) sampleRate * 0.45f;
        const float fold = foldAmount[(size_t) b];
        const float sub = subAmount[(size_t) b];
        const float harmonic = harmonicAmount[(size_t) b];
        const float normalisation = layerNormalisation[(size_t) b];

        for (int index : indices)
        {
            auto& p = partials[(size_t) index];

            p.frequency += (p.targetFrequency - p.frequency) * 0.5f;

            float frequency = p.frequency * frequencyRatio[(size_t) b];

            if (bandQuantise[(size_t) b] > 1.0e-4f)
            {
                const float midi = 69.0f + 12.0f * std::log2 (juce::jmax (1.0f, p.frequency) / 440.0f);
                const float quantised = 440.0f * std::pow (2.0f, (std::round (midi) - 69.0f) / 12.0f);
                frequency += (quantised * frequencyRatio[(size_t) b] - frequency)
                                 * bandQuantise[(size_t) b];
            }

            if (fold > 1.0e-4f && upper > 20.0f)
            {
                const float wrapped = upper - std::fmod (juce::jmax (0.0f, frequency), upper);
                frequency += (wrapped - frequency) * fold;
            }

            const float increment = juce::jlimit (0.0f, 0.49f, frequency / (float) sampleRate);

            if (p.phase < 0.0f || p.phase >= 1.0f)
                p.phase -= std::floor (p.phase);

            if (p.subPhase < 0.0f || p.subPhase >= 1.0f)
                p.subPhase -= std::floor (p.subPhase);

            if (p.render)
            {
                p.targetAmplitude = juce::jmax (0.0f, p.targetAmplitude);
                const float coefficient = p.targetAmplitude > p.amplitude
                                              ? attackCoefficient[(size_t) b]
                                              : releaseCoefficient[(size_t) b];
                p.amplitude += (p.targetAmplitude - p.amplitude) * coefficient;
            }
            else
            {
                p.amplitude += (0.0f - p.amplitude) * releaseCoefficient[(size_t) b];
            }

            if (p.amplitude < 1.0e-7f && ! p.render)
                continue;

            const float gain = p.amplitude * additiveGain[(size_t) b]
                                   * amplitudeTilt[(size_t) b] * normalisation;

            const float harmonic2Gain = frequency * 2.0f < (float) sampleRate * 0.5f
                                            ? harmonic * 0.35f : 0.0f;
            const float harmonic3Gain = frequency * 3.0f < (float) sampleRate * 0.5f
                                            ? harmonic * 0.18f : 0.0f;

            float phase = p.phase;
            float subPhase = p.subPhase;

            for (int i = 0; i < numSamples; ++i)
            {
                const float offset = phaseOffset[(size_t) b];
                float sample = sine (phase + offset) * gain;

                if (sub > 1.0e-4f)
                    sample += sine (subPhase + offset * 0.5f) * gain * sub * 0.6f;

                if (harmonic2Gain > 1.0e-5f)
                    sample += sine (phase * 2.0f + offset * 2.0f) * gain * harmonic2Gain;

                if (harmonic3Gain > 1.0e-5f)
                    sample += sine (phase * 3.0f + offset * 3.0f) * gain * harmonic3Gain;

                out[i] += sample;

                phase += increment;
                if (phase >= 1.0f)
                    phase -= 1.0f;

                subPhase += increment * 0.5f;
                if (subPhase >= 1.0f)
                    subPhase -= 1.0f;
            }

            p.phase = phase;
            p.subPhase = subPhase;
        }

        phaseOffset[(size_t) b] += (targetPhaseOffset[(size_t) b] - phaseOffset[(size_t) b])
                                       * juce::jmin (1.0f, phaseOffsetCoefficient * (float) numSamples);
    }
}

float OscillatorBank::sine (float phase) const noexcept
{
    phase -= std::floor (phase);
    const float position = phase * (float) tableSize;
    const int index = (int) position;
    const float fraction = position - (float) index;
    const float a = sineTable[(size_t) index];
    const float b = sineTable[(size_t) index + 1];
    return a + (b - a) * fraction;
}

} // namespace simulacra
