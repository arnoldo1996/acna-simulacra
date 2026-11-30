#include "PartialTracker.h"

#include <algorithm>
#include <cmath>

namespace simulacra
{

namespace
{
    constexpr int maxAgeFrames = 600;
    constexpr float minAmplitude = 1.0e-5f;

    float clampFrequency (float frequency, float low, float high)
    {
        return juce::jlimit (low, high, frequency);
    }
}

PartialTracker::PartialTracker()
{
    partials.reserve ((size_t) maxOscillators);
    peaks.reserve ((size_t) maxPeaks);
    order.reserve ((size_t) maxPeaks);
}

void PartialTracker::prepare (double newSampleRate, int maximumFftSize)
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 48000.0;
    previousMagnitude.assign ((size_t) maximumFftSize / 2 + 1, 0.0f);
    reset();
}

void PartialTracker::reset()
{
    partials.clear();
    std::fill (previousMagnitude.begin(), previousMagnitude.end(), 0.0f);
    nextId = 1;
}

void PartialTracker::update (const float* magnitude,
                             const float* instantaneousFrequency,
                             const float* binFrequency,
                             int numBins,
                             float binWidth,
                             float windowSum,
                             float newSampleRate,
                             int analysisMode,
                             const float* boundaryHz,
                             int newNumCrossovers,
                             const bool* frozenBands,
                             int newNumBands)
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : sampleRate;
    numBands = juce::jlimit (1, maxBands, newNumBands);
    numCrossovers = juce::jlimit (0, maxCrossoverBoundaries, newNumCrossovers);

    for (int i = 0; i < numCrossovers; ++i)
        crossovers[i] = boundaryHz != nullptr ? boundaryHz[i] : 0.0f;

    peaks.clear();

    if (numBins < 4 || windowSum <= 0.0f)
        return;

    float peak = 0.0f;
    for (int k = 1; k < numBins - 1; ++k)
        peak = juce::jmax (peak, magnitude[k]);

    if (peak < 1.0e-7f)
    {
        for (auto& p : partials)
        {
            p.targetAmplitude = 0.0f;
            ++p.age;
        }

        removeDeadPartials();
        return;
    }

    const float threshold = peak * 0.0002f; // approx -74 dB below the frame peak
    const float amplitudeScale = 2.0f / windowSum;

    for (int k = 1; k < numBins - 1 && (int) peaks.size() < maxPeaks; ++k)
    {
        const float m0 = magnitude[(size_t) k - 1];
        const float m1 = magnitude[(size_t) k];
        const float m2 = magnitude[(size_t) k + 1];

        if (! (m1 > m0 && m1 >= m2))
            continue;

        if (m1 < threshold)
            continue;

        const float a = std::log (m0 + 1.0e-12f);
        const float b = std::log (m1 + 1.0e-12f);
        const float c = std::log (m2 + 1.0e-12f);
        const float denominator = a - 2.0f * b + c;

        float delta = 0.0f;
        if (std::abs (denominator) > 1.0e-9f)
            delta = juce::jlimit (-0.5f, 0.5f, 0.5f * (a - c) / denominator);

        const float interpolatedLog = b - 0.25f * (a - c) * delta;
        const float interpolated = std::exp (interpolatedLog);

        float frequency = ((float) k + delta) * binWidth;

        if (analysisMode != 1) // peak and hybrid trust instantaneous frequency
        {
            const float inst = instantaneousFrequency[(size_t) k];
            const float centre = binFrequency[(size_t) k];
            const bool trustInst = analysisMode == 2 ? (m1 > peak * 0.02f) : true;

            if (trustInst && std::isfinite (inst) && std::abs (inst - centre) <= binWidth * 0.75f)
                frequency = inst;
        }

        frequency = clampFrequency (frequency, 10.0f, (float) sampleRate * 0.49f);

        Peak p;
        p.frequency = frequency;
        p.amplitude = interpolated * amplitudeScale;
        peaks.push_back (p);
    }

    std::sort (peaks.begin(), peaks.end(), [] (const Peak& a, const Peak& b)
    {
        return a.amplitude > b.amplitude;
    });

    // Match the strongest existing partials to the strongest peaks.
    order.clear();
    for (int i = 0; i < (int) partials.size(); ++i)
        order.push_back (i);

    std::sort (order.begin(), order.end(), [this] (int a, int b)
    {
        return partials[(size_t) a].amplitude > partials[(size_t) b].amplitude;
    });

    for (int index : order)
    {
        auto& p = partials[(size_t) index];

        if (p.band < numBands && frozenBands != nullptr && frozenBands[p.band])
        {
            p.age = 0; // freeze holds the previous targets
            continue;
        }

        int best = -1;
        float bestDistance = 1.0e9f;

        for (int k = 0; k < (int) peaks.size(); ++k)
        {
            if (peaks[(size_t) k].used)
                continue;

            const float ratio = peaks[(size_t) k].frequency / juce::jmax (1.0f, p.frequency);
            const float distance = std::abs (std::log2 (juce::jmax (1.0e-4f, ratio)));

            if (distance < 0.085f && distance < bestDistance) // ~1.5 semitones
            {
                best = k;
                bestDistance = distance;
            }
        }

        if (best >= 0)
        {
            auto& match = peaks[(size_t) best];
            match.used = true;
            p.targetFrequency = match.frequency;
            p.targetAmplitude = match.amplitude;
            p.age = 0;
        }
        else
        {
            p.targetAmplitude = 0.0f;
            ++p.age;
        }
    }

    // Fresh peaks become new partials.
    for (const auto& candidate : peaks)
    {
        if (candidate.used)
            continue;

        if (candidate.amplitude < minAmplitude)
            continue;

        const int band = bandForFrequency (candidate.frequency);

        if (frozenBands != nullptr && band < numBands && frozenBands[band])
            continue;

        if ((int) partials.size() >= maxOscillators)
        {
            auto quietest = std::min_element (partials.begin(), partials.end(),
                                              [] (const Partial& a, const Partial& b)
                                              {
                                                  return a.amplitude < b.amplitude;
                                              });

            if (quietest == partials.end() || quietest->amplitude > candidate.amplitude)
                continue;

            partials.erase (quietest);
        }

        Partial p;
        p.frequency = candidate.frequency;
        p.targetFrequency = candidate.frequency;
        p.amplitude = 0.0f;
        p.targetAmplitude = candidate.amplitude;
        // Deterministic phase keeps identical channels coherent when the
        // additive layer is reconstructed independently for L and R.
        p.phase = std::fmod (std::abs (candidate.frequency) * 0.037f, 1.0f);
        p.subPhase = p.phase * 0.5f;
        p.pan = random.nextFloat() * 2.0f - 1.0f;
        p.band = band;
        p.age = 0;
        p.id = nextId++;
        partials.push_back (p);
    }

    // Keep band assignment current when crossovers move.
    for (auto& p : partials)
        p.band = bandForFrequency (p.frequency);

    removeDeadPartials();
}

void PartialTracker::removeDeadPartials()
{
    partials.erase (std::remove_if (partials.begin(), partials.end(),
                                    [] (const Partial& p)
                                    {
                                        return p.age > maxAgeFrames || (p.age > 2 && p.targetAmplitude < 1.0e-6f && p.amplitude < 1.0e-5f);
                                    }),
                    partials.end());
}

int PartialTracker::bandForFrequency (float frequency) const
{
    for (int i = 0; i < numCrossovers; ++i)
        if (frequency < crossovers[i])
            return i;

    return juce::jmax (0, juce::jmin (numBands - 1, numCrossovers));
}

int PartialTracker::getActiveCount() const noexcept
{
    int count = 0;
    for (const auto& p : partials)
        if (p.render && p.amplitude > 1.0e-4f)
            ++count;

    return count;
}

} // namespace simulacra
