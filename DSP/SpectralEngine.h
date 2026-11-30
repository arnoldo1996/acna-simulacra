#pragma once

#include "AnalysisEngine.h"
#include "BandManager.h"
#include "BandProcessor.h"
#include "MorphEngine.h"
#include "OscillatorBank.h"
#include "PartialTracker.h"
#include "ResidualEngine.h"
#include "SimulacraTypes.h"
#include "StereoEngine.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <atomic>
#include <memory>
#include <vector>

namespace simulacra
{

/**
    The SIMULACRA processing engine.

    Deconstruct -> analyse -> reconstruct -> manipulate:
      1. STFT analysis per channel.
      2. Partial tracking with continuous oscillator phase.
      3. Complementary band masks.
      4. Residual reconstruction from the complex spectrum.
      5. Additive oscillator bank blended per band.
      6. Morph and modulation applied by the processor before this point.

    The engine reports latency equal to the FFT size and delays the dry path to
    match, so dry/wet and host delay compensation stay phase-aligned.
*/
class SpectralEngine
{
public:
    SpectralEngine();
    ~SpectralEngine();

    void prepare (double sampleRate, int maxBlockSize);
    void reset();
    void setParameters (const GlobalParameters& global, const BandParameters* bands);
    void process (juce::AudioBuffer<float>& buffer);

    int getLatencySamples() const noexcept { return fftSize; }
    int getNumBands() const noexcept { return currentGlobal.numBands; }
    int getFftSize() const noexcept { return fftSize; }
    int getActivePartialCount() const noexcept { return activePartials.load (std::memory_order_relaxed); }
    int getRenderedOscillatorCount() const noexcept { return renderedOscillators.load (std::memory_order_relaxed); }

    float getBandEnergy (int band) const noexcept;
    float getPeakLevel() const noexcept { return peakLevel.load (std::memory_order_relaxed); }
    void copySpectrum (float* destination, int numPoints) const;
    const GlobalParameters& getGlobalParameters() const noexcept { return currentGlobal; }
    const BandParameters& getBandParameters (int band) const noexcept;

private:
    void configure (int newFftSize, int newOverlap);
    void configure (int newFftSize, int newOverlap, int newWindowType);
    void rebuildSynthesisTables();
    void renderFrame();
    void updateModel (int channel);
    void publishMeters();

    int spectrumIndex (int channel, int band) const noexcept
    {
        return (channel * maxBands + band) * 2 * maxFftSize;
    }

    int modelIndex (int channel, int band) const noexcept
    {
        return (channel * maxBands + band) * maxFftSize;
    }

    int additiveIndex (int channel, int band) const noexcept
    {
        return (channel * maxBands + band) * maxFftSize;
    }

    double sampleRate = 48000.0;
    int fftSize = 2048;
    int overlap = 4;
    int hopSize = 512;
    int numBins = 1025;
    int windowType = 0;
    float binWidth = 0.0f;

    GlobalParameters currentGlobal;
    std::array<BandParameters, maxBands> currentBands {};

    std::array<AnalysisEngine, 2> analysis;
    std::array<PartialTracker, 2> trackers;
    std::array<OscillatorBank, 2> oscillators;
    std::array<BandProcessor, maxBands> bandProcessors;
    BandManager bandManager;
    ResidualEngine residual;

    std::array<std::unique_ptr<juce::dsp::FFT>, AnalysisEngine::numFftSizes> inverseFfts;

    std::array<std::vector<float>, 2> history;
    std::array<std::vector<float>, 2> ola;
    std::array<std::vector<float>, 2> frameBuffer;
    std::array<std::vector<float>, 2> outSpectrum;
    std::array<std::vector<float>, 2> ifftBuffer;
    std::array<std::vector<float>, 2> ready;
    std::array<std::vector<float>, 2> dryLine;
    std::array<std::vector<float>, 2> modelMagnitude;

    std::vector<float> bandSpectra;
    std::vector<float> frozenSpectra;
    std::vector<float> frozenModel;
    std::vector<float> bandAdditive;

    std::vector<float> synthesisWindow;
    std::vector<float> overlapNormalisation;

    int historyWrite = 0;
    int dryWrite = 0;
    int readyCount = 0;
    int readyRead = 0;
    juce::int64 totalSamples = 0;
    unsigned int frameSeed = 1;

    float wetPrevious[2] { 0.0f, 0.0f };
    juce::SmoothedValue<float> mixSmoother { 1.0f };
    juce::SmoothedValue<float> gainSmoother { 1.0f };
    float smoothedReconstruct = 1.0f;

    std::array<std::atomic<float>, maxBands> bandEnergy;
    std::array<std::atomic<float>, 256> spectrumDisplay;
    std::atomic<float> peakLevel { 0.0f };
    std::atomic<int> activePartials { 0 };
    std::atomic<int> renderedOscillators { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpectralEngine)
};

} // namespace simulacra
