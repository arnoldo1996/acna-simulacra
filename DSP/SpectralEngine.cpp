#include "SpectralEngine.h"

#include "PhaseEngine.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace simulacra
{

namespace
{
    constexpr int displayPoints = 256;

    float qualityBudget (int quality)
    {
        switch (quality)
        {
            case 0: return 0.55f;
            case 2: return 1.6f;
            default: return 1.0f;
        }
    }
}

SpectralEngine::SpectralEngine()
{
    for (int i = 0; i < AnalysisEngine::numFftSizes; ++i)
        inverseFfts[(size_t) i] = std::make_unique<juce::dsp::FFT> (10 + i);

    for (auto& value : bandEnergy)
        value.store (0.0f);

    for (auto& value : spectrumDisplay)
        value.store (0.0f);

    prepare (48000.0, 512);
}

SpectralEngine::~SpectralEngine() = default;

void SpectralEngine::prepare (double newSampleRate, int /*maxBlockSize*/)
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 48000.0;

    const auto capacity = (size_t) maxFftSize;

    for (int ch = 0; ch < 2; ++ch)
    {
        history[(size_t) ch].assign (capacity, 0.0f);
        ola[(size_t) ch].assign (capacity, 0.0f);
        frameBuffer[(size_t) ch].assign (capacity, 0.0f);
        outSpectrum[(size_t) ch].assign (capacity * 2, 0.0f);
        ifftBuffer[(size_t) ch].assign (capacity * 2, 0.0f);
        ready[(size_t) ch].assign (capacity, 0.0f);
        dryLine[(size_t) ch].assign (capacity, 0.0f);
        modelMagnitude[(size_t) ch].assign (capacity / 2 + 1, 0.0f);

        analysis[(size_t) ch].prepare (sampleRate);
        trackers[(size_t) ch].prepare (sampleRate, maxFftSize);
        oscillators[(size_t) ch].prepare (sampleRate);
    }

    bandSpectra.assign ((size_t) 2 * maxBands * 2 * maxFftSize, 0.0f);
    frozenSpectra.assign ((size_t) 2 * maxBands * 2 * maxFftSize, 0.0f);
    frozenModel.assign ((size_t) 2 * maxBands * maxFftSize, 0.0f);
    bandAdditive.assign ((size_t) 2 * maxBands * maxFftSize, 0.0f);

    synthesisWindow.assign (capacity, 0.0f);
    overlapNormalisation.assign (capacity, 0.0f);

    for (auto& processor : bandProcessors)
        processor.prepare (sampleRate, fftSize, numBins);

    residual.prepare (maxBands, maxFftSize / 2 + 1);

    mixSmoother.reset (sampleRate, 0.03);
    gainSmoother.reset (sampleRate, 0.03);

    configure (currentGlobal.fftSize, currentGlobal.overlap);
}

void SpectralEngine::reset()
{
    for (int ch = 0; ch < 2; ++ch)
    {
        std::fill (history[(size_t) ch].begin(), history[(size_t) ch].end(), 0.0f);
        std::fill (ola[(size_t) ch].begin(), ola[(size_t) ch].end(), 0.0f);
        std::fill (ready[(size_t) ch].begin(), ready[(size_t) ch].end(), 0.0f);
        std::fill (dryLine[(size_t) ch].begin(), dryLine[(size_t) ch].end(), 0.0f);
        analysis[(size_t) ch].reset();
        trackers[(size_t) ch].reset();
        oscillators[(size_t) ch].reset();
        wetPrevious[ch] = 0.0f;
    }

    historyWrite = 0;
    dryWrite = 0;
    readyCount = 0;
    readyRead = 0;
    totalSamples = 0;

    for (auto& processor : bandProcessors)
        processor.reset();

    for (int b = 0; b < maxBands; ++b)
        bandEnergy[(size_t) b].store (0.0f);

    peakLevel.store (0.0f);
    activePartials.store (0);
    renderedOscillators.store (0);
    smoothedReconstruct = currentGlobal.reconstruct;
}

void SpectralEngine::configure (int newFftSize, int newOverlap)
{
    configure (newFftSize, newOverlap, windowType);
}

void SpectralEngine::configure (int newFftSize, int newOverlap, int newWindowType)
{
    fftSize = juce::jlimit (1024, maxFftSize, newFftSize);
    overlap = juce::jlimit (2, 8, newOverlap);
    windowType = juce::jlimit (0, AnalysisEngine::numWindowTypes - 1, newWindowType);
    hopSize = juce::jmax (1, fftSize / overlap);
    numBins = fftSize / 2 + 1;
    binWidth = (float) (sampleRate / (double) fftSize);

    for (auto& engine : analysis)
        engine.configure (fftSize, overlap, windowType);

    bandManager.prepare (sampleRate, fftSize);
    residual.prepare (maxBands, numBins);

    rebuildSynthesisTables();
    reset();
}

void SpectralEngine::rebuildSynthesisTables()
{
    const auto* window = analysis[0].getWindow();

    for (int i = 0; i < fftSize; ++i)
        synthesisWindow[(size_t) i] = window[i];

    for (int n = 0; n < fftSize; ++n)
    {
        float sum = 0.0f;
        for (int offset = -fftSize; offset <= fftSize; offset += hopSize)
        {
            const int index = n + offset;
            if (index >= 0 && index < fftSize)
                sum += window[index] * window[index];
        }

        overlapNormalisation[(size_t) n] = sum > 1.0e-6f ? 1.0f / sum : 0.0f;
    }
}

void SpectralEngine::setParameters (const GlobalParameters& global, const BandParameters* bands)
{
    const bool needsConfigure = global.fftSize != fftSize || global.overlap != overlap
                                || global.windowType != windowType;

    currentGlobal = global;

    if (needsConfigure)
        configure (global.fftSize, global.overlap, global.windowType);

    for (int b = 0; b < maxBands; ++b)
    {
        currentBands[(size_t) b] = bands != nullptr ? bands[b] : BandParameters {};
        bandProcessors[(size_t) b].setTarget (currentBands[(size_t) b]);
    }

    bandManager.configure (global.numBands, global.crossoverHz.data(), global.crossoverSlope);

    const float effectiveMix = global.bypass ? 0.0f : juce::jlimit (0.0f, 1.0f, global.mix);
    mixSmoother.setTargetValue (effectiveMix);
    gainSmoother.setTargetValue (dbToGain (juce::jlimit (-24.0f, 24.0f, global.outputGainDb)));
}

void SpectralEngine::process (juce::AudioBuffer<float>& buffer)
{
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    if (numSamples <= 0 || numChannels <= 0)
        return;

    auto* left = buffer.getWritePointer (0);
    auto* right = numChannels > 1 ? buffer.getWritePointer (1) : buffer.getWritePointer (0);

    for (int b = 0; b < maxBands; ++b)
        bandProcessors[(size_t) b].advance (numSamples);

    const auto mode = currentGlobal.stereoMode;
    float peak = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        float inLeft = left[i];
        float inRight = numChannels > 1 ? right[i] : inLeft;

        StereoEngine::encode (inLeft, inRight, mode);

        history[0][(size_t) historyWrite] = inLeft;
        history[1][(size_t) historyWrite] = inRight;

        const float dryLeft = dryLine[0][(size_t) dryWrite];
        const float dryRight = dryLine[1][(size_t) dryWrite];
        dryLine[0][(size_t) dryWrite] = inLeft;
        dryLine[1][(size_t) dryWrite] = inRight;

        dryWrite = (dryWrite + 1) % fftSize;
        historyWrite = (historyWrite + 1) % fftSize;

        ++totalSamples;

        if (totalSamples >= fftSize && ((totalSamples - fftSize) % hopSize) == 0)
            renderFrame();

        float wetLeft = 0.0f;
        float wetRight = 0.0f;

        if (readyCount > 0)
        {
            wetLeft = ready[0][(size_t) readyRead];
            wetRight = ready[1][(size_t) readyRead];
            ++readyRead;
            --readyCount;
        }

        // One extra sample aligns the OLA output with the delayed dry path.
        const float delayedWetLeft = wetPrevious[0];
        const float delayedWetRight = wetPrevious[1];
        wetPrevious[0] = wetLeft;
        wetPrevious[1] = wetRight;

        const float mix = mixSmoother.getNextValue();
        const float gain = gainSmoother.getNextValue();

        float outLeft = mix * delayedWetLeft + (1.0f - mix) * dryLeft;
        float outRight = mix * delayedWetRight + (1.0f - mix) * dryRight;

        StereoEngine::decode (outLeft, outRight, mode);

        outLeft *= gain;
        outRight *= gain;

        if (! std::isfinite (outLeft)) outLeft = 0.0f;
        if (! std::isfinite (outRight)) outRight = 0.0f;

        left[i] = outLeft;

        if (numChannels > 1)
            right[i] = outRight;

        peak = juce::jmax (peak, std::abs (outLeft), std::abs (outRight));
    }

    const float previousPeak = peakLevel.load (std::memory_order_relaxed);
    peakLevel.store (juce::jmax (peak, previousPeak * 0.72f), std::memory_order_relaxed);
}

void SpectralEngine::updateModel (int channel)
{
    auto& model = modelMagnitude[(size_t) channel];
    std::fill (model.begin(), model.end(), 0.0f);

    const float scale = analysis[(size_t) channel].getWindowSum() * 0.5f;
    const auto& partials = trackers[(size_t) channel].getPartials();
    const int bins = numBins;

    for (const auto& partial : partials)
    {
        if (partial.targetAmplitude < 1.0e-6f)
            continue;

        const float bin = partial.targetFrequency / juce::jmax (1.0e-6f, binWidth);
        const int centre = (int) std::round (bin);

        if (centre <= 0 || centre >= bins - 1)
            continue;

        const float peak = partial.targetAmplitude * scale;
        model[(size_t) centre] += peak;
        model[(size_t) centre - 1] += peak * 0.5f;
        model[(size_t) centre + 1] += peak * 0.5f;
    }
}

void SpectralEngine::renderFrame()
{
    const int bands = juce::jlimit (2, maxBands, currentGlobal.numBands);
    const int crossovers = bands - 1;

    std::array<bool, maxBands> frozen {};
    std::array<bool, maxBands> capture {};
    std::array<bool, maxBands> enabled {};
    std::array<float, maxBands> activity {};
    std::array<float, maxBands> freezeMix {};

    for (int b = 0; b < maxBands; ++b)
    {
        auto& processor = bandProcessors[(size_t) b];
        const auto& parameters = processor.getParameters();

        enabled[(size_t) b] = parameters.enabled && ! parameters.mute && b < bands;
        frozen[(size_t) b] = processor.isFrozen() && enabled[(size_t) b];
        activity[(size_t) b] = processor.getActivity();
        freezeMix[(size_t) b] = processor.getFreezeMix();

        const bool captureRequested = processor.consumeCaptureRequest();
        capture[(size_t) b] = enabled[(size_t) b]
                              && (parameters.freeze == FreezeMode::capture || captureRequested);
    }

    // Copy the most recent frame from the ring, oldest sample first.
    for (int ch = 0; ch < 2; ++ch)
    {
        auto& frame = frameBuffer[(size_t) ch];
        const auto& ring = history[(size_t) ch];

        for (int i = 0; i < fftSize; ++i)
            frame[(size_t) i] = ring[(size_t) ((historyWrite + i) % fftSize)];

        analysis[(size_t) ch].analyze (frame.data());

        trackers[(size_t) ch].update (analysis[(size_t) ch].getMagnitude(),
                                      analysis[(size_t) ch].getInstantaneousFrequency(),
                                      analysis[(size_t) ch].getBinFrequency(),
                                      numBins,
                                      binWidth,
                                      analysis[(size_t) ch].getWindowSum(),
                                      (float) sampleRate,
                                      (int) currentGlobal.analysisMode,
                                      currentGlobal.crossoverHz.data(),
                                      crossovers,
                                      frozen.data(),
                                      bands);

        updateModel (ch);
    }

    // Capture frozen spectra once per request (or every frame in capture mode).
    for (int b = 0; b < bands; ++b)
    {
        if (! capture[(size_t) b])
            continue;

        const float* mask = bandManager.getMask (b);

        for (int ch = 0; ch < 2; ++ch)
        {
            const float* input = analysis[(size_t) ch].getSpectrumRe();
            const float* model = modelMagnitude[(size_t) ch].data();
            float* destination = frozenSpectra.data() + spectrumIndex (ch, b);
            float* destinationModel = frozenModel.data() + modelIndex (ch, b);

            for (int k = 0; k < numBins; ++k)
            {
                destination[(size_t) k * 2] = input[(size_t) k * 2] * mask[k];
                destination[(size_t) k * 2 + 1] = input[(size_t) k * 2 + 1] * mask[k];
                destinationModel[k] = model[k] * mask[k];
            }
        }
    }

    for (int ch = 0; ch < 2; ++ch)
        std::fill (outSpectrum[(size_t) ch].begin(),
                   outSpectrum[(size_t) ch].begin() + 2 * fftSize, 0.0f);

    std::array<float, maxBands> energies {};
    ++frameSeed;

    for (int b = 0; b < bands; ++b)
    {
        if (! enabled[(size_t) b] && activity[(size_t) b] <= 1.0e-4f)
            continue;

        if (activity[(size_t) b] <= 1.0e-5f)
            continue;

        const float* mask = bandManager.getMask (b);
        const auto& parameters = bandProcessors[(size_t) b].getParameters();

        float bandEnergyValue = 0.0f;

        for (int ch = 0; ch < 2; ++ch)
        {
            float* bandSpectrum = bandSpectra.data() + spectrumIndex (ch, b);
            float channelEnergy = 0.0f;

            residual.processBand (analysis[(size_t) ch].getSpectrumRe(),
                                  modelMagnitude[(size_t) ch].data(),
                                  mask,
                                  numBins,
                                  parameters,
                                  freezeMix[(size_t) b],
                                  frozenSpectra.data() + spectrumIndex (ch, b),
                                  frozenModel.data() + modelIndex (ch, b),
                                  bandSpectrum,
                                  frameSeed,
                                  channelEnergy);

            bandEnergyValue += channelEnergy;
        }

        // Band stereo width.
        if (std::abs (parameters.width - 1.0f) > 1.0e-4f)
        {
            float* leftBand = bandSpectra.data() + spectrumIndex (0, b);
            float* rightBand = bandSpectra.data() + spectrumIndex (1, b);

            if (currentGlobal.stereoMode == StereoMode::midSide)
            {
                for (int k = 0; k < numBins; ++k)
                {
                    rightBand[(size_t) k * 2] *= parameters.width;
                    rightBand[(size_t) k * 2 + 1] *= parameters.width;
                }
            }
            else
            {
                for (int k = 0; k < numBins; ++k)
                    StereoEngine::applyWidth (leftBand[(size_t) k * 2], leftBand[(size_t) k * 2 + 1],
                                              rightBand[(size_t) k * 2], rightBand[(size_t) k * 2 + 1],
                                              parameters.width);
            }
        }

        for (int ch = 0; ch < 2; ++ch)
        {
            const float* bandSpectrum = bandSpectra.data() + spectrumIndex (ch, b);
            float* output = outSpectrum[(size_t) ch].data();
            const float bandActivity = activity[(size_t) b];

            for (int k = 0; k < 2 * numBins; ++k)
                output[k] += bandSpectrum[k] * bandActivity;
        }

        energies[(size_t) b] += bandEnergyValue;
    }

    // One inverse transform per channel (all bands have already been combined).
    for (int ch = 0; ch < 2; ++ch)
    {
        auto& ifft = ifftBuffer[(size_t) ch];
        std::fill (ifft.begin(), ifft.begin() + 2 * fftSize, 0.0f);

        const float* spectrum = outSpectrum[(size_t) ch].data();
        std::copy (spectrum, spectrum + 2 * numBins, ifft.begin());

        ifft[1] = 0.0f;
        ifft[(size_t) numBins * 2 - 1] = 0.0f;

        inverseFfts[(size_t) AnalysisEngine::indexForFftSize (fftSize)]
            ->performRealOnlyInverseTransform (ifft.data());

        auto& accumulation = ola[(size_t) ch];

        for (int n = 0; n < fftSize; ++n)
            accumulation[(size_t) n] += ifft[(size_t) n]
                                        * synthesisWindow[(size_t) n]
                                        * overlapNormalisation[(size_t) n];
    }

    // Additive layer.
    std::fill (bandAdditive.begin(), bandAdditive.end(), 0.0f);

    const float budget = qualityBudget (currentGlobal.quality);

    std::array<BandParameters, maxBands> renderBands {};

    for (int b = 0; b < maxBands; ++b)
        renderBands[(size_t) b] = bandProcessors[(size_t) b].getParameters();

    std::array<float, maxBands> bandUpper {};

    for (int b = 0; b < maxBands; ++b)
        bandUpper[(size_t) b] = b < bands - 1
                                    ? currentGlobal.crossoverHz[(size_t) b]
                                    : (float) sampleRate * 0.5f;

    smoothedReconstruct += (juce::jlimit (0.0f, 1.0f, currentGlobal.reconstruct) - smoothedReconstruct) * 0.25f;

    for (int ch = 0; ch < 2; ++ch)
    {
        auto& partials = trackers[(size_t) ch].getPartials();
        oscillators[(size_t) ch].allocate (partials, renderBands.data(), bands, budget);

        std::array<float*, maxBands> monoPointers {};

        for (int b = 0; b < maxBands; ++b)
            monoPointers[(size_t) b] = bandAdditive.data() + additiveIndex (ch, b);

        oscillators[(size_t) ch].render (partials, renderBands.data(), bands,
                                         smoothedReconstruct,
                                         bandUpper.data(),
                                         monoPointers.data(), hopSize);
    }

    // Band width for the additive layer, matching the residual band width.
    for (int b = 0; b < bands; ++b)
    {
        const float width = renderBands[(size_t) b].width;

        if (std::abs (width - 1.0f) < 1.0e-4f)
            continue;

        float* leftAdditive = bandAdditive.data() + additiveIndex (0, b);
        float* rightAdditive = bandAdditive.data() + additiveIndex (1, b);

        if (currentGlobal.stereoMode == StereoMode::midSide)
        {
            for (int i = 0; i < hopSize; ++i)
                rightAdditive[i] *= width;
        }
        else
        {
            for (int i = 0; i < hopSize; ++i)
            {
                const float mid = (leftAdditive[i] + rightAdditive[i]) * 0.5f;
                const float side = (leftAdditive[i] - rightAdditive[i]) * 0.5f;
                leftAdditive[i] = mid + side * width;
                rightAdditive[i] = mid - side * width;
            }
        }
    }

    for (int i = 0; i < hopSize; ++i)
    {
        float leftSample = ola[0][(size_t) i];
        float rightSample = ola[1][(size_t) i];

        for (int b = 0; b < bands; ++b)
        {
            leftSample += bandAdditive[(size_t) additiveIndex (0, b) + (size_t) i] * activity[(size_t) b];
            rightSample += bandAdditive[(size_t) additiveIndex (1, b) + (size_t) i] * activity[(size_t) b];
        }

        ready[0][(size_t) i] = leftSample;
        ready[1][(size_t) i] = rightSample;
    }

    for (int ch = 0; ch < 2; ++ch)
    {
        auto& accumulation = ola[(size_t) ch];
        std::memmove (accumulation.data(), accumulation.data() + hopSize,
                      sizeof (float) * (size_t) (fftSize - hopSize));
        std::fill (accumulation.begin() + (fftSize - hopSize),
                   accumulation.begin() + fftSize, 0.0f);
    }

    readyCount = hopSize;
    readyRead = 0;
    activePartials.store (trackers[0].getActiveCount() + trackers[1].getActiveCount(),
                          std::memory_order_relaxed);
    renderedOscillators.store (oscillators[0].getRenderedCount() + oscillators[1].getRenderedCount(),
                               std::memory_order_relaxed);

    for (int b = 0; b < maxBands; ++b)
    {
        const float current = bandEnergy[(size_t) b].load (std::memory_order_relaxed);
        const float target = energies[(size_t) b] / (float) juce::jmax (1, numBins * 2);
        bandEnergy[(size_t) b].store (current * 0.72f + target * 0.28f, std::memory_order_relaxed);
    }

    publishMeters();
}

void SpectralEngine::publishMeters()
{
    const auto& engine = analysis[0];
    const float* magnitude = engine.getMagnitude();
    const float windowSum = engine.getWindowSum();
    const float bins = (float) numBins;

    for (int i = 0; i < displayPoints; ++i)
    {
        const float t = (float) i / (float) (displayPoints - 1);
        const float frequency = 20.0f * std::pow (1000.0f, t);
        const float bin = juce::jlimit (0.0f, bins - 1.0f, frequency / juce::jmax (1.0e-6f, binWidth));
        const int index = (int) bin;
        const float fraction = bin - (float) index;
        const float value = magnitude[index] * (1.0f - fraction)
                            + magnitude[juce::jmin (numBins - 1, index + 1)] * fraction;

        const float amplitude = value * 2.0f / juce::jmax (1.0f, windowSum);
        const float db = 20.0f * std::log10 (amplitude + 1.0e-6f);
        const float normalised = juce::jlimit (0.0f, 1.0f, (db + 90.0f) / 90.0f);

        const float previous = spectrumDisplay[(size_t) i].load (std::memory_order_relaxed);
        const float smoothed = normalised > previous ? normalised : previous * 0.94f + normalised * 0.06f;
        spectrumDisplay[(size_t) i].store (smoothed, std::memory_order_relaxed);
    }
}

float SpectralEngine::getBandEnergy (int band) const noexcept
{
    return bandEnergy[(size_t) juce::jlimit (0, maxBands - 1, band)].load (std::memory_order_relaxed);
}

void SpectralEngine::copySpectrum (float* destination, int points) const
{
    if (destination == nullptr || points <= 0)
        return;

    for (int i = 0; i < points; ++i)
    {
        const float position = (float) i / (float) juce::jmax (1, points - 1)
                               * (float) (displayPoints - 1);
        const int index = (int) position;
        const float fraction = position - (float) index;
        const float a = spectrumDisplay[(size_t) index].load (std::memory_order_relaxed);
        const float b = spectrumDisplay[(size_t) juce::jmin (displayPoints - 1, index + 1)].load (std::memory_order_relaxed);
        destination[i] = a * (1.0f - fraction) + b * fraction;
    }
}

const BandParameters& SpectralEngine::getBandParameters (int band) const noexcept
{
    return bandProcessors[(size_t) juce::jlimit (0, maxBands - 1, band)].getParameters();
}

} // namespace simulacra
