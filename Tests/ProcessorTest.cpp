#include "PluginProcessor.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <cmath>
#include <iostream>
#include <string>

namespace
{
    int failures = 0;

    void check (bool condition, const std::string& message)
    {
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

    void setParameter (SimulacraAudioProcessor& processor, const juce::String& id, float value)
    {
        if (auto* parameter = processor.parameters.getParameter (id))
            parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
    }

    double rms (const juce::AudioBuffer<float>& buffer)
    {
        double sum = 0.0;
        int count = 0;

        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        {
            for (int i = 0; i < buffer.getNumSamples(); ++i)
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

    bool processTone (SimulacraAudioProcessor& processor, double sampleRate, int blockSize,
                      int blocks, float frequency = 440.0f, float amplitude = 0.3f)
    {
        juce::AudioBuffer<float> buffer (2, blockSize);
        juce::MidiBuffer midi;
        double phase = 0.0;
        bool finite = true;

        for (int block = 0; block < blocks; ++block)
        {
            for (int i = 0; i < blockSize; ++i)
            {
                const auto value = amplitude * (float) std::sin (phase);
                phase += juce::MathConstants<double>::twoPi * (double) frequency / sampleRate;

                buffer.setSample (0, i, value);
                buffer.setSample (1, i, value);
            }

            processor.processBlock (buffer, midi);

            if (! allFinite (buffer))
                finite = false;
        }

        return finite;
    }
}

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;

    SimulacraAudioProcessor processor;
    processor.setPlayConfigDetails (2, 2, 48000.0, 512);
    processor.prepareToPlay (48000.0, 512);

    check (processor.getLatencySamples() > 0, "plugin reports latency to the host");
    check (processor.getNumPrograms() >= 8, "factory preset bank is populated");

    check (processor.parameters.getParameter (simulacra::params::lfoSync) != nullptr,
           "tempo-synced LFO parameters are exposed");
    check (processor.parameters.getParameter (simulacra::params::bandId (0, "fold")) != nullptr,
           "spectral fold parameter is exposed");
    check (processor.parameters.getParameter (simulacra::params::bandId (0, "mod")) != nullptr,
           "per-band modulation depth is exposed");
    check (processor.parameters.getParameter (simulacra::params::windowType) != nullptr,
           "analysis window selection is exposed");

    setParameter (processor, simulacra::params::bands, 4.0f);
    processTone (processor, 48000.0, 512, 40);

    check (processor.getActivePartialCount() > 0, "processor tracks partials");
    check (processor.getRenderedOscillatorCount() > 0, "processor renders oscillators");
    check (processor.getCpuLoad() >= 0.0f, "CPU metering is available");
    check (processor.getOutputPeak() > 0.0f, "output meter sees signal");

    // Scene and A/B round trips.
    processor.storeScene (0);
    check (processor.hasScene (0), "scene A stores a snapshot");

    setParameter (processor, simulacra::params::reconstruct, 25.0f);
    processor.recallScene (0);

    const float reconstruct = processor.parameters.getRawParameterValue (simulacra::params::reconstruct)->load();
    check (std::abs (reconstruct - 100.0f) < 1.0f, "scene recall restores parameters");

    processor.toggleAB();
    check (processor.getABSlot() == 1, "A/B switches slots");
    processor.toggleAB();
    check (processor.getABSlot() == 0, "A/B returns to slot A");

    // State round trip.
    juce::MemoryBlock state;
    processor.getStateInformation (state);

    SimulacraAudioProcessor restored;
    restored.setPlayConfigDetails (2, 2, 48000.0, 512);
    restored.prepareToPlay (48000.0, 512);
    restored.setStateInformation (state.getData(), (int) state.getSize());

    check (restored.getCurrentPresetName() == processor.getCurrentPresetName(),
           "preset name survives state restore");

    // Bypass stability.
    setParameter (processor, simulacra::params::bypass, 1.0f);
    processTone (processor, 48000.0, 512, 12);
    setParameter (processor, simulacra::params::bypass, 0.0f);

    // Mono path.
    SimulacraAudioProcessor mono;
    mono.setPlayConfigDetails (1, 1, 48000.0, 256);
    mono.prepareToPlay (48000.0, 256);

    juce::AudioBuffer<float> monoBuffer (1, 256);
    juce::MidiBuffer midi;
    bool monoFinite = true;

    for (int block = 0; block < 40; ++block)
    {
        for (int i = 0; i < 256; ++i)
            monoBuffer.setSample (0, i, 0.3f * std::sin (juce::MathConstants<float>::twoPi
                                                         * 220.0f * (float) (block * 256 + i) / 48000.0f));

        mono.processBlock (monoBuffer, midi);

        if (! allFinite (monoBuffer))
            monoFinite = false;
    }

    check (monoFinite, "mono processing is stable");

    // Oversampling paths.
    setParameter (processor, simulacra::params::oversampling, 1.0f);
    const bool oversampling2x = processTone (processor, 48000.0, 512, 12);
    setParameter (processor, simulacra::params::oversampling, 2.0f);
    const bool oversampling4x = processTone (processor, 48000.0, 512, 12);
    setParameter (processor, simulacra::params::oversampling, 0.0f);

    check (oversampling2x && oversampling4x, "2x and 4x oversampling process cleanly");

    {
        juce::AudioBuffer<float> osBuffer (2, 512);
        juce::MidiBuffer osMidi;
        double osPhase = 0.0;
        float minimumBlockRms = 1.0f;

        auto runBlock = [&]
        {
            for (int i = 0; i < 512; ++i)
            {
                const auto value = 0.3f * (float) std::sin (osPhase);
                osPhase += juce::MathConstants<double>::twoPi * 440.0 / 48000.0;
                osBuffer.setSample (0, i, value);
                osBuffer.setSample (1, i, value);
            }

            processor.processBlock (osBuffer, osMidi);
            minimumBlockRms = juce::jmin (minimumBlockRms, (float) rms (osBuffer));
        };

        for (int block = 0; block < 6; ++block)
            runBlock();

        setParameter (processor, simulacra::params::oversampling, 1.0f);

        for (int block = 0; block < 6; ++block)
            runBlock();

        check (minimumBlockRms > 0.01f,
               "oversampling switch does not drop out (" + std::to_string (minimumBlockRms) + ")");
        setParameter (processor, simulacra::params::oversampling, 0.0f);
    }

    // Tempo-synced LFO, harmonic layers and renamed bands.
    setParameter (processor, simulacra::params::lfoSync, 1.0f);
    setParameter (processor, simulacra::params::lfoDivision, 3.0f);
    setParameter (processor, simulacra::params::bandId (0, "fold"), 70.0f);
    setParameter (processor, simulacra::params::bandId (1, "sub"), 80.0f);
    setParameter (processor, simulacra::params::bandId (2, "harm"), 60.0f);
    setParameter (processor, simulacra::params::bandId (2, "mod"), 35.0f);

    check (processTone (processor, 48000.0, 512, 16),
           "fold, subharmonic, harmonic and sync LFO process cleanly");

    setParameter (processor, simulacra::params::lfoSync, 0.0f);

    processor.setBandName (2, "FORMANT");
    check (processor.getBandName (2) == "FORMANT", "band rename is applied");

    {
        juce::MemoryBlock nameState;
        processor.getStateInformation (nameState);

        SimulacraAudioProcessor named;
        named.setPlayConfigDetails (2, 2, 48000.0, 512);
        named.prepareToPlay (48000.0, 512);
        named.setStateInformation (nameState.getData(), (int) nameState.getSize());

        check (named.getBandName (2) == "FORMANT", "band rename survives state restore");
    }

    // Scene snapshots and scene-morph settings survive state restore.
    processor.storeScene (2);
    processor.setSceneMorph (0, 2, 0.4f, true);

    {
        juce::MemoryBlock sceneState;
        processor.getStateInformation (sceneState);

        SimulacraAudioProcessor restoredScenes;
        restoredScenes.setPlayConfigDetails (2, 2, 48000.0, 512);
        restoredScenes.prepareToPlay (48000.0, 512);
        restoredScenes.setStateInformation (sceneState.getData(), (int) sceneState.getSize());

        check (restoredScenes.hasScene (2), "scene snapshot survives state restore");
        check (restoredScenes.isSceneMorphEnabled()
                   && std::abs (restoredScenes.getSceneMorphAmount() - 0.4f) < 0.01f,
               "scene morph settings survive state restore");
    }

    processor.setSceneMorph (0, 2, 0.0f, false);

    // Scene morphing between A and B snapshots.
    processor.setCurrentProgram (0);
    setParameter (processor, simulacra::params::bandId (0, "transpose"), 0.0f);
    setParameter (processor, simulacra::params::bandId (0, "fold"), 0.0f);
    processor.storeScene (0);

    setParameter (processor, simulacra::params::bandId (0, "transpose"), 12.0f);
    setParameter (processor, simulacra::params::bandId (0, "fold"), 100.0f);
    processor.storeScene (1);

    processor.setSceneMorph (0, 1, 0.5f, true);
    processTone (processor, 48000.0, 512, 24);

    const auto morphed = processor.getEffectiveBandParameters (0);
    check (std::abs (morphed.transposeSemitones - 6.0f) < 1.0f,
           "scene morph interpolates transpose between A and B");
    check (std::abs (morphed.fold - 0.5f) < 0.12f,
           "scene morph interpolates spectral fold between A and B");

    processor.setSceneMorph (0, 1, 0.5f, false);

    // Four-scene bilinear morph from the XY pad.
    processor.setCurrentProgram (0);

    const float transposes[4] { 0.0f, 12.0f, -12.0f, 24.0f };

    for (int i = 0; i < 4; ++i)
    {
        setParameter (processor, simulacra::params::bandId (0, "transpose"), transposes[i]);
        processor.storeScene (i);
    }

    setParameter (processor, simulacra::params::morphX, 0.5f);
    setParameter (processor, simulacra::params::morphY, 0.5f);
    processor.setScenePadEnabled (true);
    processTone (processor, 48000.0, 512, 24);

    const auto padBand = processor.getEffectiveBandParameters (0);
    check (std::abs (padBand.transposeSemitones - 6.0f) < 1.0f,
           "scene pad bilinearly blends four scene corners");
    processor.setScenePadEnabled (false);

    // Factory presets load and remain finite.
    bool presetsValid = true;

    for (int preset = 0; preset < processor.getNumPrograms(); ++preset)
    {
        processor.setCurrentProgram (preset);
        processTone (processor, 48000.0, 512, 4);

        if (processor.getNumActiveBands() < 2)
            presetsValid = false;
    }

    check (presetsValid, "factory presets load with valid band counts");

    std::cout << '\n' << (failures == 0 ? "ALL PROCESSOR TESTS PASSED" : "PROCESSOR TESTS FAILED") << '\n';
    return failures == 0 ? 0 : 1;
}
