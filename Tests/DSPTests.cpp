#include "AnalysisEngine.h"
#include "BandManager.h"
#include "PartialTracker.h"
#include "SpectralEngine.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <cmath>
#include <iostream>
#include <string>

namespace
{
    int failures = 0;
    int checks = 0;

    void check (bool condition, const std::string& message)
    {
        ++checks;

        if (condition)
        {
            std::cout << "PASS  " << message << '\n';
        }
        else
        {
            ++failures;
            std::cout << "FAIL  " << message << '\n';
        }
    }

    void fillSine (juce::AudioBuffer<float>& buffer, double sampleRate, double frequency,
                   float amplitude = 0.4f)
    {
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            for (int i = 0; i < buffer.getNumSamples(); ++i)
                buffer.setSample (ch, i, amplitude * (float) std::sin (
                    juce::MathConstants<double>::twoPi * frequency * (double) i / sampleRate));
    }

    void fillNoise (juce::AudioBuffer<float>& buffer, unsigned int seed)
    {
        juce::Random random ((juce::int64) seed);

        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            for (int i = 0; i < buffer.getNumSamples(); ++i)
                buffer.setSample (ch, i, (random.nextFloat() * 2.0f - 1.0f) * 0.25f);
    }

    double rms (const juce::AudioBuffer<float>& buffer, int start, int length)
    {
        double sum = 0.0;
        int count = 0;

        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        {
            for (int i = start; i < start + length; ++i)
            {
                const auto value = (double) buffer.getSample (ch, i);
                sum += value * value;
                ++count;
            }
        }

        return count > 0 ? std::sqrt (sum / (double) count) : 0.0;
    }

    bool allFinite (const juce::AudioBuffer<float>& buffer)
    {
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            for (int i = 0; i < buffer.getNumSamples(); ++i)
                if (! std::isfinite (buffer.getSample (ch, i)))
                    return false;

        return true;
    }

    double estimateFrequency (const juce::AudioBuffer<float>& buffer, int start, int length,
                              double sampleRate)
    {
        int crossings = 0;
        float previous = buffer.getSample (0, start);

        for (int i = 1; i < length; ++i)
        {
            const float value = buffer.getSample (0, start + i);

            if (previous <= 0.0f && value > 0.0f)
                ++crossings;

            previous = value;
        }

        return (double) crossings * sampleRate / (double) length;
    }

    double toneMagnitude (const juce::AudioBuffer<float>& buffer, double frequency,
                          double sampleRate, int start, int length)
    {
        double re = 0.0;
        double im = 0.0;

        for (int i = 0; i < length; ++i)
        {
            const double phase = juce::MathConstants<double>::twoPi * frequency
                                 * (double) i / sampleRate;
            const double value = (double) buffer.getSample (0, start + i);
            re += value * std::cos (phase);
            im += value * std::sin (phase);
        }

        return std::sqrt (re * re + im * im) / (double) juce::jmax (1, length);
    }

    void processBlocks (simulacra::SpectralEngine& engine, juce::AudioBuffer<float>& buffer,
                        int blockSize)
    {
        for (int start = 0; start < buffer.getNumSamples(); start += blockSize)
        {
            const int length = juce::jmin (blockSize, buffer.getNumSamples() - start);
            juce::AudioBuffer<float> block (buffer.getArrayOfWritePointers(),
                                            buffer.getNumChannels(), start, length);
            engine.process (block);
        }
    }

    simulacra::GlobalParameters makeGlobal (int bands = 4, int fftSize = 2048)
    {
        simulacra::GlobalParameters global;
        global.numBands = bands;
        global.fftSize = fftSize;
        global.overlap = 4;
        global.mix = 1.0f;
        global.reconstruct = 1.0f;
        global.crossoverHz = { 120.0f, 500.0f, 2000.0f, 8000.0f, 14000.0f };
        return global;
    }

    std::array<simulacra::BandParameters, simulacra::maxBands> makeBands()
    {
        std::array<simulacra::BandParameters, simulacra::maxBands> bands {};
        return bands;
    }
}

int main()
{
    using namespace simulacra;

    // ---- analysis ------------------------------------------------------
    {
        AnalysisEngine analysis;
        analysis.prepare (48000.0);
        analysis.configure (2048, 4, 0);

        const int size = 2048;
        std::vector<float> frame ((size_t) size);

        for (int i = 0; i < size; ++i)
            frame[(size_t) i] = 0.5f * std::sin (juce::MathConstants<float>::twoPi
                                                 * 1000.0f * (float) i / 48000.0f);

        analysis.analyze (frame.data());

        int peakBin = 1;
        float peak = 0.0f;

        for (int k = 1; k < analysis.getNumBins(); ++k)
        {
            if (analysis.getMagnitude()[k] > peak)
            {
                peak = analysis.getMagnitude()[k];
                peakBin = k;
            }
        }

        const float peakFrequency = (float) peakBin * analysis.getBinWidth();
        check (std::abs (peakFrequency - 1000.0f) < 30.0f, "STFT locates a 1 kHz sine");
        check (std::abs (analysis.getCentroidHz() - 1000.0f) < 60.0f, "spectral centroid tracks the sine");
        check (analysis.getMagnitude()[peakBin] > 100.0f, "windowed magnitude is present");

        const float inst = analysis.getInstantaneousFrequency()[peakBin];
        check (std::isfinite (inst), "instantaneous frequency is finite");
    }

    // ---- crossover -----------------------------------------------------
    {
        BandManager manager;
        manager.prepare (48000.0, 2048);

        const float crossovers[] { 200.0f, 2000.0f, 8000.0f, 14000.0f };
        manager.configure (3, crossovers, 24);

        float worst = 0.0f;

        for (int k = 1; k < manager.getNumBins(); ++k)
            worst = juce::jmax (worst, std::abs (manager.getMaskSum (k) - 1.0f));

        check (worst < 1.0e-4f, "complementary band masks sum to one");
        check (manager.getBandForFrequency (100.0f) == 0, "low frequency assigned to band 0");
        check (manager.getBandForFrequency (1000.0f) == 1, "mid frequency assigned to band 1");
        check (manager.getBandForFrequency (12000.0f) == 2, "high frequency assigned to band 2");
    }

    // ---- analysis window ----------------------------------------------
    {
        AnalysisEngine analysis;
        analysis.prepare (48000.0);

        for (int window = 0; window < AnalysisEngine::numWindowTypes; ++window)
        {
            analysis.configure (2048, 4, window);

            std::vector<float> frame (2048);

            for (int i = 0; i < 2048; ++i)
                frame[(size_t) i] = 0.5f * std::sin (juce::MathConstants<float>::twoPi
                                                     * 1000.0f * (float) i / 48000.0f);

            analysis.analyze (frame.data());
            check (std::abs (analysis.getCentroidHz() - 1000.0f) < 80.0f,
                   std::string ("analysis window ") + AnalysisEngine::getWindowName (window)
                       + " locates the test tone");
        }
    }

    // ---- partial tracking ---------------------------------------------
    {
        AnalysisEngine analysis;
        analysis.prepare (48000.0);
        analysis.configure (2048, 4, 0);

        PartialTracker tracker;
        tracker.prepare (48000.0, 8192);

        const int frameSize = 2048;
        const int hop = 512;
        std::vector<float> frame ((size_t) frameSize);
        const float crossovers[] { 120.0f, 500.0f, 2000.0f, 8000.0f, 14000.0f };
        bool frozen[6] {};

        float bestFrequency = 0.0f;
        float bestAmplitude = 0.0f;

        for (int f = 0; f < 24; ++f)
        {
            for (int i = 0; i < frameSize; ++i)
            {
                const int index = f * hop + i;
                frame[(size_t) i] = 0.4f * std::sin (juce::MathConstants<float>::twoPi
                                                     * 440.0f * (float) index / 48000.0f);
            }

            analysis.analyze (frame.data());

            tracker.update (analysis.getMagnitude(),
                            analysis.getInstantaneousFrequency(),
                            analysis.getBinFrequency(),
                            analysis.getNumBins(),
                            analysis.getBinWidth(),
                            analysis.getWindowSum(),
                            48000.0f,
                            2,
                            crossovers, 5,
                            frozen, 4);

            for (const auto& partial : tracker.getPartials())
            {
                if (std::abs (partial.frequency - 440.0f) < 20.0f)
                {
                    bestFrequency = partial.frequency;
                    bestAmplitude = partial.targetAmplitude;
                }
            }
        }

        check (std::abs (bestFrequency - 440.0f) < 6.0f, "partial tracker locks to 440 Hz");
        check (bestAmplitude > 0.1f, "tracked partial has usable amplitude");
        check (tracker.getPartials().size() < 32, "tracker does not explode into spurious partials");
    }

    // ---- engine latency and dry alignment ------------------------------
    {
        SpectralEngine engine;
        engine.prepare (48000.0, 512);

        auto global = makeGlobal();
        auto bands = makeBands();
        global.mix = 0.0f;
        engine.setParameters (global, bands.data());

        juce::AudioBuffer<float> buffer (2, 48000);
        buffer.clear();
        processBlocks (engine, buffer, 512);

        buffer.clear();
        buffer.setSample (0, 1000, 1.0f);
        buffer.setSample (1, 1000, 1.0f);
        processBlocks (engine, buffer, 512);

        int peakIndex = 0;
        float peakValue = 0.0f;

        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            if (std::abs (buffer.getSample (0, i)) > peakValue)
            {
                peakValue = std::abs (buffer.getSample (0, i));
                peakIndex = i;
            }
        }

        const int expected = 1000 + engine.getLatencySamples();
        check (std::abs (peakIndex - expected) <= 2,
               "dry path is delayed by exactly the reported latency ("
                   + std::to_string (peakIndex - 1000) + " vs "
                   + std::to_string (engine.getLatencySamples()) + ")");
        check (engine.getLatencySamples() == 2048, "latency equals the FFT size");
    }

    // ---- reconstruction -----------------------------------------------
    {
        SpectralEngine engine;
        engine.prepare (48000.0, 512);

        auto global = makeGlobal();
        auto bands = makeBands();
        engine.setParameters (global, bands.data());

        juce::AudioBuffer<float> buffer (2, 48000);
        fillSine (buffer, 48000.0, 440.0, 0.4f);
        processBlocks (engine, buffer, 512);

        const double level = rms (buffer, 12000, 24000);
        const double frequency = estimateFrequency (buffer, 12000, 24000, 48000.0);

        check (allFinite (buffer), "reconstructed output is finite");
        check (level > 0.05 && level < 1.2, "reconstructed sine has sensible level ("
                                                + std::to_string (level) + ")");
        check (std::abs (frequency - 440.0) < 12.0, "reconstructed sine keeps its frequency");
        check (engine.getActivePartialCount() > 0, "additive bank reports active partials");
    }

    // ---- stereo coherence ---------------------------------------------
    {
        SpectralEngine engine;
        engine.prepare (48000.0, 512);

        auto global = makeGlobal();
        auto bands = makeBands();
        engine.setParameters (global, bands.data());

        juce::AudioBuffer<float> buffer (2, 48000);
        fillSine (buffer, 48000.0, 550.0, 0.35f);
        processBlocks (engine, buffer, 512);

        double sumLR = 0.0;
        double sumLL = 0.0;
        double sumRR = 0.0;

        for (int i = 12000; i < 36000; ++i)
        {
            const double l = buffer.getSample (0, i);
            const double r = buffer.getSample (1, i);
            sumLR += l * r;
            sumLL += l * l;
            sumRR += r * r;
        }

        const double correlation = sumLR / std::sqrt (juce::jmax (1.0e-12, sumLL * sumRR));
        check (correlation > 0.98, "identical stereo input reconstructs coherent L/R ("
                                      + std::to_string (correlation) + ")");
    }

    // ---- harmonic layer toolkit ---------------------------------------
    {
        auto prepareBands = [] (std::array<BandParameters, maxBands>& bands)
        {
            for (auto& band : bands)
            {
                band.reconstruct = 0.0f;
                band.residual = 0.0f;
                band.mix = 1.0f;
            }

            bands[1].reconstruct = 1.0f;
        };

        {
            SpectralEngine engine;
            engine.prepare (48000.0, 512);

            auto global = makeGlobal();
            auto bands = makeBands();
            prepareBands (bands);
            bands[1].subharmonic = 1.0f;
            engine.setParameters (global, bands.data());

            juce::AudioBuffer<float> buffer (2, 48000);
            fillSine (buffer, 48000.0, 440.0, 0.4f);
            processBlocks (engine, buffer, 512);

            const double sub = toneMagnitude (buffer, 220.0, 48000.0, 16000, 24000);
            check (sub > 0.02, "subharmonic layer produces energy at half frequency ("
                                   + std::to_string (sub) + ")");
        }

        {
            SpectralEngine engine;
            engine.prepare (48000.0, 512);

            auto global = makeGlobal();
            auto bands = makeBands();
            prepareBands (bands);
            bands[1].harmonic = 1.0f;
            engine.setParameters (global, bands.data());

            juce::AudioBuffer<float> buffer (2, 48000);
            fillSine (buffer, 48000.0, 440.0, 0.4f);
            processBlocks (engine, buffer, 512);

            const double second = toneMagnitude (buffer, 880.0, 48000.0, 16000, 24000);
            check (second > 0.01, "harmonic layer produces energy at twice the frequency ("
                                      + std::to_string (second) + ")");
        }

        {
            SpectralEngine engine;
            engine.prepare (48000.0, 512);

            auto global = makeGlobal();
            auto bands = makeBands();
            prepareBands (bands);
            bands[1].fold = 1.0f;
            engine.setParameters (global, bands.data());

            juce::AudioBuffer<float> buffer (2, 48000);
            fillSine (buffer, 48000.0, 440.0, 0.4f);
            processBlocks (engine, buffer, 512);

            const double mirrored = toneMagnitude (buffer, 60.0, 48000.0, 16000, 24000);
            const double original = toneMagnitude (buffer, 440.0, 48000.0, 16000, 24000);
            check (mirrored > 0.02 && mirrored > original * 4.0,
                   "spectral fold mirrors a 440 Hz partial below the band edge ("
                       + std::to_string (mirrored) + " vs " + std::to_string (original) + ")");
        }
        {
            SpectralEngine engine;
            engine.prepare (48000.0, 512);

            auto global = makeGlobal();
            auto bands = makeBands();
            prepareBands (bands);
            bands[1].quantise = 1.0f;
            engine.setParameters (global, bands.data());

            juce::AudioBuffer<float> buffer (2, 48000);
            fillSine (buffer, 48000.0, 450.0, 0.4f);
            processBlocks (engine, buffer, 512);

            const double snapped = toneMagnitude (buffer, 440.0, 48000.0, 16000, 24000);
            const double unsnapped = toneMagnitude (buffer, 450.0, 48000.0, 16000, 24000);
            check (snapped > 0.02 && snapped > unsnapped * 4.0,
                   "quantise snaps a 450 Hz partial to 440 Hz ("
                       + std::to_string (snapped) + " vs " + std::to_string (unsnapped) + ")");
        }

        {
            auto measureGate = [] (float gateAmount)
            {
                SpectralEngine engine;
                engine.prepare (48000.0, 512);

                auto global = makeGlobal();
                auto bands = makeBands();

                for (auto& band : bands)
                {
                    band.reconstruct = 0.0f;
                    band.residual = 1.0f;
                    band.gate = gateAmount;
                }

                engine.setParameters (global, bands.data());

                juce::AudioBuffer<float> buffer (2, 48000);
                fillNoise (buffer, 19);
                processBlocks (engine, buffer, 512);
                return rms (buffer, 12000, 24000);
            };

            const double open = measureGate (0.0f);
            const double gated = measureGate (1.0f);
            check (gated < open * 0.9, "spectral gate reduces residual noise ("
                                          + std::to_string (gated) + " vs " + std::to_string (open) + ")");
        }
    }

    // ---- band isolation -----------------------------------------------
    {
        SpectralEngine engine;
        engine.prepare (48000.0, 512);

        auto global = makeGlobal (3, 2048);
        global.crossoverHz = { 200.0f, 2000.0f, 8000.0f, 14000.0f, 16000.0f };

        auto bands = makeBands();
        engine.setParameters (global, bands.data());

        juce::AudioBuffer<float> buffer (2, 48000);
        fillSine (buffer, 48000.0, 100.0, 0.4f);
        processBlocks (engine, buffer, 512);

        const float low = engine.getBandEnergy (0);
        const float high = engine.getBandEnergy (2);

        check (low > high * 4.0f, "100 Hz energy is isolated in the low band");
        check (engine.getBandEnergy (1) < low, "mid band does not dominate the low sine");
    }

    // ---- freeze --------------------------------------------------------
    {
        SpectralEngine engine;
        engine.prepare (48000.0, 512);

        auto global = makeGlobal();
        auto bands = makeBands();
        engine.setParameters (global, bands.data());

        juce::AudioBuffer<float> warmup (2, 24000);
        fillSine (warmup, 48000.0, 330.0, 0.4f);
        processBlocks (engine, warmup, 512);

        for (auto& band : bands)
            band.freeze = FreezeMode::hold;

        engine.setParameters (global, bands.data());

        juce::AudioBuffer<float> silence (2, 24000);
        silence.clear();
        processBlocks (engine, silence, 512);

        const double held = rms (silence, 8000, 12000);
        check (held > 0.005, "freeze sustains spectral content after the input stops ("
                                 + std::to_string (held) + ")");
    }

    // ---- noise / stability --------------------------------------------
    {
        SpectralEngine engine;
        engine.prepare (44100.0, 512);

        auto global = makeGlobal (6, 4096);
        auto bands = makeBands();

        for (int b = 0; b < 6; ++b)
        {
            bands[(size_t) b].texture = 0.5f;
            bands[(size_t) b].width = 1.5f;
            bands[(size_t) b].shiftSemitones = (float) (b - 3);
            bands[(size_t) b].phaseDegrees = (float) b * 40.0f;
        }

        engine.setParameters (global, bands.data());

        juce::AudioBuffer<float> buffer (2, 44100);
        fillNoise (buffer, 7);
        processBlocks (engine, buffer, 512);

        check (allFinite (buffer), "broadband noise reconstruction is finite");
        check (rms (buffer, 8000, 20000) > 0.001, "noise reconstruction produces output");
    }

    std::cout << '\n' << checks - failures << "/" << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
