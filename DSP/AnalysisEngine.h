#pragma once

#include "SimulacraTypes.h"

#include <juce_dsp/juce_dsp.h>

#include <array>
#include <memory>
#include <vector>

namespace simulacra
{

/**
    STFT analysis and spectral feature extraction.

    One instance analyses one channel. The engine owns the window tables,
    forward FFT and the derived feature buffers. It is configured for the four
    supported FFT sizes during prepare() so the host can change resolution
    without an audio-thread allocation.
*/
class AnalysisEngine
{
public:
    AnalysisEngine();
    ~AnalysisEngine();

    void prepare (double sampleRate);
    void configure (int fftSize, int overlap, int windowType);
    void reset();

    /** Analyses exactly getFftSize() samples. The buffer must remain valid. */
    void analyze (const float* frame);

    int getFftSize() const noexcept { return fftSize; }
    int getNumBins() const noexcept { return numBins; }
    int getHopSize() const noexcept { return hopSize; }
    int getOverlap() const noexcept { return overlap; }
    double getSampleRate() const noexcept { return sampleRate; }
    float getWindowSum() const noexcept { return windowSum; }
    float getBinWidth() const noexcept { return binWidth; }

    const float* getWindow() const noexcept { return window.data(); }
    const float* getMagnitude() const noexcept { return magnitude.data(); }
    const float* getPhase() const noexcept { return phase.data(); }
    const float* getInstantaneousFrequency() const noexcept { return instantaneousFrequency.data(); }
    const float* getBinFrequency() const noexcept { return binFrequency.data(); }
    const float* getSpectrumRe() const noexcept { return spectrum.data(); }

    float getCentroidHz() const noexcept { return centroidHz; }
    float getFlux() const noexcept { return flux; }
    float getNoiseEnergy() const noexcept { return noiseEnergy; }
    float getPeakMagnitude() const noexcept { return peakMagnitude; }

    static constexpr int numWindowTypes = 3;
    static constexpr int numFftSizes = 4;
    static const char* getWindowName (int index);
    static const char* getFftSizeName (int index);
    static int fftSizeForIndex (int index);
    static int indexForFftSize (int size);

private:
    void rebuildWindow();

    double sampleRate = 48000.0;
    int fftSize = 2048;
    int overlap = 4;
    int windowType = 0;
    int hopSize = 512;
    int numBins = 1025;
    float binWidth = 0.0f;

    std::array<std::unique_ptr<juce::dsp::FFT>, numFftSizes> ffts;

    std::vector<float> window;
    std::vector<float> windowed;
    std::vector<float> fftData;
    std::vector<float> magnitude;
    std::vector<float> phase;
    std::vector<float> previousPhase;
    std::vector<float> instantaneousFrequency;
    std::vector<float> binFrequency;
    std::vector<float> previousMagnitude;
    std::vector<float> spectrum;
    std::vector<float> normalisation;

    float windowSum = 1.0f;
    float centroidHz = 0.0f;
    float flux = 0.0f;
    float noiseEnergy = 0.0f;
    float peakMagnitude = 0.0f;
    bool hasPreviousFrame = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AnalysisEngine)
};

} // namespace simulacra
