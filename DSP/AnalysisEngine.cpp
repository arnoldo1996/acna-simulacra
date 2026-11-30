#include "AnalysisEngine.h"

#include <cmath>

namespace simulacra
{

AnalysisEngine::AnalysisEngine()
{
    for (int i = 0; i < numFftSizes; ++i)
        ffts[(size_t) i] = std::make_unique<juce::dsp::FFT> (10 + i); // 1024 .. 8192

    window.resize ((size_t) maxFftSize);
    windowed.resize ((size_t) maxFftSize);
    fftData.resize ((size_t) maxFftSize * 2);
    magnitude.resize ((size_t) maxFftSize / 2 + 1);
    phase.resize ((size_t) maxFftSize / 2 + 1);
    previousPhase.resize ((size_t) maxFftSize / 2 + 1);
    instantaneousFrequency.resize ((size_t) maxFftSize / 2 + 1);
    binFrequency.resize ((size_t) maxFftSize / 2 + 1);
    previousMagnitude.resize ((size_t) maxFftSize / 2 + 1);
    spectrum.resize ((size_t) maxFftSize * 2);
}

AnalysisEngine::~AnalysisEngine() = default;

void AnalysisEngine::prepare (double newSampleRate)
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 48000.0;
    configure (fftSize, overlap, windowType);
}

void AnalysisEngine::configure (int newFftSize, int newOverlap, int newWindowType)
{
    fftSize = juce::jlimit (1024, maxFftSize, newFftSize);
    overlap = juce::jlimit (2, 8, newOverlap);
    windowType = juce::jlimit (0, numWindowTypes - 1, newWindowType);

    hopSize = juce::jmax (1, fftSize / overlap);
    numBins = fftSize / 2 + 1;
    binWidth = (float) (sampleRate / (double) fftSize);

    rebuildWindow();
    reset();
}

void AnalysisEngine::rebuildWindow()
{
    const auto method = windowType == 0 ? juce::dsp::WindowingFunction<float>::hann
                                        : windowType == 1 ? juce::dsp::WindowingFunction<float>::blackmanHarris
                                                          : juce::dsp::WindowingFunction<float>::kaiser;

    // normalise = false keeps the window peak near unity, so the peak
    // magnitude of a sine is amplitude * windowSum / 2.
    juce::dsp::WindowingFunction<float>::fillWindowingTables (window.data(), (size_t) fftSize,
                                                              method, false,
                                                              windowType == 2 ? 8.0f : 0.0f);

    windowSum = 0.0f;
    for (int i = 0; i < fftSize; ++i)
        windowSum += window[(size_t) i];

    if (windowSum <= 1.0e-9f)
        windowSum = 1.0f;
}

void AnalysisEngine::reset()
{
    std::fill (magnitude.begin(), magnitude.end(), 0.0f);
    std::fill (phase.begin(), phase.end(), 0.0f);
    std::fill (previousPhase.begin(), previousPhase.end(), 0.0f);
    std::fill (instantaneousFrequency.begin(), instantaneousFrequency.end(), 0.0f);
    std::fill (previousMagnitude.begin(), previousMagnitude.end(), 0.0f);
    std::fill (spectrum.begin(), spectrum.end(), 0.0f);
    std::fill (binFrequency.begin(), binFrequency.end(), 0.0f);

    for (int k = 0; k < numBins; ++k)
        binFrequency[(size_t) k] = (float) k * binWidth;

    centroidHz = 0.0f;
    flux = 0.0f;
    noiseEnergy = 0.0f;
    peakMagnitude = 0.0f;
    hasPreviousFrame = false;
}

void AnalysisEngine::analyze (const float* frame)
{
    const auto n = (size_t) fftSize;
    juce::FloatVectorOperations::multiply (windowed.data(), frame, window.data(), (int) n);

    std::fill (fftData.begin(), fftData.end(), 0.0f);
    std::copy (windowed.begin(), windowed.begin() + fftSize, fftData.begin());

    ffts[(size_t) indexForFftSize (fftSize)]->performRealOnlyForwardTransform (fftData.data(), false);

    double weightedFrequency = 0.0;
    double totalMagnitude = 0.0;
    double fluxSum = 0.0;
    double energy = 0.0;
    double lowEnergy = 0.0;
    float peak = 0.0f;

    const float expectedAdvance = juce::MathConstants<float>::twoPi * (float) hopSize / (float) fftSize;
    const float frameRateScale = (float) sampleRate / (juce::MathConstants<float>::twoPi * (float) hopSize);

    for (int k = 0; k < numBins; ++k)
    {
        const float re = fftData[(size_t) k * 2];
        const float im = fftData[(size_t) k * 2 + 1];
        spectrum[(size_t) k * 2] = re;
        spectrum[(size_t) k * 2 + 1] = im;

        const float mag = std::sqrt (re * re + im * im);
        magnitude[(size_t) k] = mag;
        peak = juce::jmax (peak, mag);

        const float ph = std::atan2 (im, re);
        phase[(size_t) k] = ph;

        if (hasPreviousFrame)
        {
            float delta = ph - previousPhase[(size_t) k] - expectedAdvance * (float) k;
            delta = std::remainder (delta, juce::MathConstants<float>::twoPi);

            const float inst = (float) k * binWidth + delta * frameRateScale;
            const float centre = (float) k * binWidth;
            instantaneousFrequency[(size_t) k] = juce::jlimit (centre - binWidth * 0.75f,
                                                               centre + binWidth * 0.75f,
                                                               inst);
        }
        else
        {
            instantaneousFrequency[(size_t) k] = (float) k * binWidth;
        }

        previousPhase[(size_t) k] = ph;

        const float previous = previousMagnitude[(size_t) k];
        fluxSum += (double) juce::jmax (0.0f, mag - previous);

        weightedFrequency += (double) mag * (double) ((float) k * binWidth);
        totalMagnitude += (double) mag;
        energy += (double) mag * (double) mag;

        if (mag < peak * 0.01f)
            lowEnergy += (double) mag * (double) mag;

        previousMagnitude[(size_t) k] = mag;
    }

    centroidHz = totalMagnitude > 1.0e-9 ? (float) (weightedFrequency / totalMagnitude) : 0.0f;
    flux = (float) (fluxSum / juce::jmax (1.0e-9, totalMagnitude));
    noiseEnergy = (float) (lowEnergy / juce::jmax (1.0e-12, energy));
    peakMagnitude = peak;
    hasPreviousFrame = true;
}

const char* AnalysisEngine::getWindowName (int index)
{
    switch (index)
    {
        case 0: return "HANN";
        case 1: return "BLACKMAN-HARRIS";
        default: return "KAISER";
    }
}

const char* AnalysisEngine::getFftSizeName (int index)
{
    static const char* names[] { "1024", "2048", "4096", "8192" };
    return names[juce::jlimit (0, numFftSizes - 1, index)];
}

int AnalysisEngine::fftSizeForIndex (int index)
{
    return 1024 << juce::jlimit (0, numFftSizes - 1, index);
}

int AnalysisEngine::indexForFftSize (int size)
{
    switch (size)
    {
        case 1024: return 0;
        case 2048: return 1;
        case 4096: return 2;
        default: return 3;
    }
}

} // namespace simulacra
