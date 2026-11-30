#include "PluginProcessor.h"

#include "PluginEditor.h"

#include "BandColours.h"

#include <algorithm>
#include <cmath>

namespace
{
    juce::NormalisableRange<float> frequencyRange()
    {
        juce::NormalisableRange<float> range (20.0f, 20000.0f, 1.0f);
        range.setSkewForCentre (800.0f);
        return range;
    }

    juce::NormalisableRange<float> decayRange()
    {
        juce::NormalisableRange<float> range (1.0f, 5000.0f, 1.0f);
        range.setSkewForCentre (350.0f);
        return range;
    }

    juce::NormalisableRange<float> rateRange()
    {
        juce::NormalisableRange<float> range (0.01f, 20.0f, 0.001f);
        range.setSkewForCentre (1.0f);
        return range;
    }

    float clamp01 (float value)
    {
        return juce::jlimit (0.0f, 1.0f, value);
    }
}

SimulacraAudioProcessor::SimulacraAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, &undoManager, "SIMULACRA", createParameterLayout())
{
    presetNames = { "INIT - PURE REPLICA", "SPECTRAL GLASS", "HARMONIC COLLAPSE", "SYNTHETIC CHOIR",
                    "METALLIC TRANSIENTS", "FORMANT GHOST", "DIGITAL DUST", "PHASE ORBIT",
                    "FALSE FUNDAMENTAL", "BROKEN REPLICA", "SPECTRAL FOG", "FROZEN CATHEDRAL",
                    "HARMONIC LADDER", "SUB FOUNDATION", "FOLDED AIR", "SCENE DRIFT" };

    cacheParameterPointers();

    for (auto& solo : bandSolo)
        solo.store (false);

    for (auto& stored : sceneStored)
        stored.store (false);

    morph.prepare (48000.0);
    morph.setAssignment (0, simulacra::ModDestination::reconstruct, 1.0f);
    morph.setAssignment (1, simulacra::ModDestination::phase, 0.5f);

    const simulacra::ModulationEngine::Slot defaultSlots[8]
    {
        { simulacra::ModulationEngine::Source::macro1, simulacra::ModDestination::reconstruct, 0.6f },
        { simulacra::ModulationEngine::Source::macro2, simulacra::ModDestination::decay, 0.4f },
        { simulacra::ModulationEngine::Source::macro3, simulacra::ModDestination::phase, 0.6f },
        { simulacra::ModulationEngine::Source::macro4, simulacra::ModDestination::residual, 0.5f },
        { simulacra::ModulationEngine::Source::lfo, simulacra::ModDestination::transpose, 0.0f },
        { simulacra::ModulationEngine::Source::envelope, simulacra::ModDestination::texture, 0.0f },
        { simulacra::ModulationEngine::Source::random, simulacra::ModDestination::shift, 0.0f },
        { simulacra::ModulationEngine::Source::xyY, simulacra::ModDestination::phase, 0.0f }
    };

    modulation.setSlots (defaultSlots, 8);
}

void SimulacraAudioProcessor::cacheParameterPointers()
{
    bandsParam = parameters.getRawParameterValue (simulacra::params::bands);
    fftParam = parameters.getRawParameterValue (simulacra::params::fftSize);
    overlapParam = parameters.getRawParameterValue (simulacra::params::overlap);
    analysisParam = parameters.getRawParameterValue (simulacra::params::analysisMode);
    windowParam = parameters.getRawParameterValue (simulacra::params::windowType);
    reconstructParam = parameters.getRawParameterValue (simulacra::params::reconstruct);
    mixParam = parameters.getRawParameterValue (simulacra::params::mix);
    outputParam = parameters.getRawParameterValue (simulacra::params::outputGain);
    qualityParam = parameters.getRawParameterValue (simulacra::params::quality);
    oversamplingParam = parameters.getRawParameterValue (simulacra::params::oversampling);
    stereoParam = parameters.getRawParameterValue (simulacra::params::stereoMode);
    bypassParam = parameters.getRawParameterValue (simulacra::params::bypass);
    slopeParam = parameters.getRawParameterValue (simulacra::params::crossoverSlope);
    morphXParam = parameters.getRawParameterValue (simulacra::params::morphX);
    morphYParam = parameters.getRawParameterValue (simulacra::params::morphY);
    lfoRateParam = parameters.getRawParameterValue (simulacra::params::lfoRate);
    lfoShapeParam = parameters.getRawParameterValue (simulacra::params::lfoShape);
    lfoSyncParam = parameters.getRawParameterValue (simulacra::params::lfoSync);
    lfoDivisionParam = parameters.getRawParameterValue (simulacra::params::lfoDivision);

    for (int i = 0; i < simulacra::maxCrossoverBoundaries; ++i)
        crossoverParams[i] = parameters.getRawParameterValue (simulacra::params::crossoverId (i));

    for (int i = 0; i < 4; ++i)
        macroParams[i] = parameters.getRawParameterValue ("macro" + juce::String (i + 1));

    for (int b = 0; b < simulacra::maxBands; ++b)
    {
        auto& pointer = bandPointers[(size_t) b];
        pointer.on = parameters.getRawParameterValue (simulacra::params::bandId (b, "on"));
        pointer.gain = parameters.getRawParameterValue (simulacra::params::bandId (b, "gain"));
        pointer.reconstruct = parameters.getRawParameterValue (simulacra::params::bandId (b, "reconstruct"));
        pointer.partials = parameters.getRawParameterValue (simulacra::params::bandId (b, "partials"));
        pointer.shift = parameters.getRawParameterValue (simulacra::params::bandId (b, "shift"));
        pointer.transpose = parameters.getRawParameterValue (simulacra::params::bandId (b, "transpose"));
        pointer.fine = parameters.getRawParameterValue (simulacra::params::bandId (b, "fine"));
        pointer.phase = parameters.getRawParameterValue (simulacra::params::bandId (b, "phase"));
        pointer.smooth = parameters.getRawParameterValue (simulacra::params::bandId (b, "smooth"));
        pointer.decay = parameters.getRawParameterValue (simulacra::params::bandId (b, "decay"));
        pointer.freeze = parameters.getRawParameterValue (simulacra::params::bandId (b, "freeze"));
        pointer.residual = parameters.getRawParameterValue (simulacra::params::bandId (b, "residual"));
        pointer.texture = parameters.getRawParameterValue (simulacra::params::bandId (b, "texture"));
        pointer.width = parameters.getRawParameterValue (simulacra::params::bandId (b, "width"));
        pointer.mix = parameters.getRawParameterValue (simulacra::params::bandId (b, "mix"));
        pointer.mute = parameters.getRawParameterValue (simulacra::params::bandId (b, "mute"));
        pointer.mod = parameters.getRawParameterValue (simulacra::params::bandId (b, "mod"));
        pointer.fold = parameters.getRawParameterValue (simulacra::params::bandId (b, "fold"));
        pointer.sub = parameters.getRawParameterValue (simulacra::params::bandId (b, "sub"));
        pointer.harm = parameters.getRawParameterValue (simulacra::params::bandId (b, "harm"));
        pointer.gate = parameters.getRawParameterValue (simulacra::params::bandId (b, "gate"));
        pointer.quantise = parameters.getRawParameterValue (simulacra::params::bandId (b, "quantise"));
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout SimulacraAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    using Attributes = juce::AudioParameterFloatAttributes;

    auto addFloat = [&layout] (const juce::String& id, const juce::String& name,
                               juce::NormalisableRange<float> range, float defaultValue,
                               const juce::String& suffix = {})
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 }, name, range, defaultValue,
            Attributes().withLabel (suffix)));
    };

    auto addBool = [&layout] (const juce::String& id, const juce::String& name, bool defaultValue)
    {
        layout.add (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { id, 1 }, name, defaultValue));
    };

    auto addChoice = [&layout] (const juce::String& id, const juce::String& name,
                                const juce::StringArray& choices, int defaultIndex)
    {
        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { id, 1 }, name, choices, defaultIndex));
    };

    layout.add (std::make_unique<juce::AudioParameterInt> (
        juce::ParameterID { simulacra::params::bands, 1 }, "Active Bands", 2, 6, 4));

    addChoice (simulacra::params::fftSize, "Analysis FFT", { "1024", "2048", "4096", "8192" }, 1);
    addChoice (simulacra::params::overlap, "Overlap", { "2x", "4x", "8x" }, 1);
    addChoice (simulacra::params::analysisMode, "Analysis Mode", { "PEAK", "BIN", "HYBRID" }, 2);
    addChoice (simulacra::params::windowType, "Analysis Window",
               { "HANN", "BLACKMAN-HARRIS", "KAISER" }, 0);
    addFloat (simulacra::params::reconstruct, "Global Reconstruction",
              juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, "%");
    addFloat (simulacra::params::mix, "Global Mix",
              juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, "%");
    addFloat (simulacra::params::outputGain, "Output Gain",
              juce::NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f, "dB");
    addChoice (simulacra::params::quality, "Quality", { "ECO", "NORMAL", "HIGH" }, 1);
    addChoice (simulacra::params::oversampling, "Oversampling", { "1x", "2x", "4x" }, 0);
    addChoice (simulacra::params::stereoMode, "Stereo Mode", { "L/R", "M/S" }, 0);
    addBool (simulacra::params::bypass, "Bypass", false);
    addChoice (simulacra::params::crossoverSlope, "Crossover Slope",
               { "12 dB/oct", "24 dB/oct", "36 dB/oct", "48 dB/oct" }, 1);

    const float defaults[simulacra::maxCrossoverBoundaries] { 120.0f, 500.0f, 2000.0f, 8000.0f, 14000.0f };

    for (int i = 0; i < simulacra::maxCrossoverBoundaries; ++i)
        addFloat (simulacra::params::crossoverId (i), "Crossover " + juce::String (i + 1),
                  frequencyRange(), defaults[i], "Hz");

    addFloat (simulacra::params::morphX, "Morph X", juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.5f);
    addFloat (simulacra::params::morphY, "Morph Y", juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.5f);

    for (int i = 1; i <= 4; ++i)
        addFloat ("macro" + juce::String (i), "Macro " + juce::String (i),
                  juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f);

    addFloat (simulacra::params::lfoRate, "LFO Rate", rateRange(), 0.5f, "Hz");
    addChoice (simulacra::params::lfoShape, "LFO Shape", { "SINE", "TRI", "SAW", "RANDOM" }, 0);
    addBool (simulacra::params::lfoSync, "LFO Tempo Sync", false);
    addChoice (simulacra::params::lfoDivision, "LFO Division",
               { "1/1", "1/2", "1/4", "1/8", "1/16", "1/32" }, 2);

    for (int b = 0; b < simulacra::maxBands; ++b)
    {
        const juce::String prefix = "Band " + juce::String (b + 1) + " ";

        addBool (simulacra::params::bandId (b, "on"), prefix + "Enabled", true);
        addFloat (simulacra::params::bandId (b, "gain"), prefix + "Gain",
                  juce::NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f, "dB");
        addFloat (simulacra::params::bandId (b, "reconstruct"), prefix + "Reconstruction",
                  juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, "%");
        layout.add (std::make_unique<juce::AudioParameterInt> (
            juce::ParameterID { simulacra::params::bandId (b, "partials"), 1 },
            prefix + "Partials", 8, 512, 128));
        addFloat (simulacra::params::bandId (b, "shift"), prefix + "Shift",
                  juce::NormalisableRange<float> (-12.0f, 12.0f, 0.01f), 0.0f, "st");
        addFloat (simulacra::params::bandId (b, "transpose"), prefix + "Transpose",
                  juce::NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f, "st");
        addFloat (simulacra::params::bandId (b, "fine"), prefix + "Fine",
                  juce::NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 0.0f, "ct");
        addFloat (simulacra::params::bandId (b, "phase"), prefix + "Phase",
                  juce::NormalisableRange<float> (0.0f, 360.0f, 0.1f), 0.0f, " deg");
        addFloat (simulacra::params::bandId (b, "smooth"), prefix + "Smooth",
                  juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, "%");
        addFloat (simulacra::params::bandId (b, "decay"), prefix + "Decay",
                  decayRange(), 500.0f, "ms");
        addChoice (simulacra::params::bandId (b, "freeze"), prefix + "Freeze",
                   { "OFF", "CAPTURE", "HOLD" }, 0);
        addFloat (simulacra::params::bandId (b, "residual"), prefix + "Residual",
                  juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, "%");
        addFloat (simulacra::params::bandId (b, "texture"), prefix + "Texture",
                  juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, "%");
        addFloat (simulacra::params::bandId (b, "width"), prefix + "Width",
                  juce::NormalisableRange<float> (0.0f, 200.0f, 0.1f), 100.0f, "%");
        addFloat (simulacra::params::bandId (b, "mix"), prefix + "Mix",
                  juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, "%");
        addBool (simulacra::params::bandId (b, "mute"), prefix + "Mute", false);
        addFloat (simulacra::params::bandId (b, "mod"), prefix + "Mod Depth",
                  juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, "%");
        addFloat (simulacra::params::bandId (b, "fold"), prefix + "Spectral Fold",
                  juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, "%");
        addFloat (simulacra::params::bandId (b, "sub"), prefix + "Subharmonic",
                  juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, "%");
        addFloat (simulacra::params::bandId (b, "harm"), prefix + "Harmonic",
                  juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, "%");
        addFloat (simulacra::params::bandId (b, "gate"), prefix + "Spectral Gate",
                  juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, "%");
        addFloat (simulacra::params::bandId (b, "quantise"), prefix + "Quantise",
                  juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, "%");
    }

    return layout;
}

void SimulacraAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;
    currentBlockSize = juce::jmax (16, samplesPerBlock);

    stereoScratch.setSize (2, currentBlockSize * 4, false, false, true);

    rebuildOversamplers();

    for (int index = 0; index < 3; ++index)
    {
        if (engines[(size_t) index] == nullptr)
            engines[(size_t) index] = std::make_unique<simulacra::SpectralEngine>();

        engines[(size_t) index]->prepare (currentSampleRate * (double) factorForIndex (index),
                                          currentBlockSize * 4);
        chainOutputs[(size_t) index].setSize (2, juce::jmax (currentBlockSize * 4, 8192),
                                              false, false, true);
    }

    activeOversampling = juce::jlimit (0, 2, (int) std::round (oversamplingParam->load()));
    previousOversampling = -1;
    oversamplingFade = 1.0f;

    morph.prepare (currentSampleRate);
    modulation.prepare (currentSampleRate);

    const int factor = factorForIndex (activeOversampling);
    const int oversamplingLatency = activeOversampling > 0
                                        ? (int) std::round (oversamplers[(size_t) activeOversampling]->getLatencyInSamples())
                                        : 0;

    setLatencySamples (oversamplingLatency + engines[(size_t) activeOversampling]->getLatencySamples() / factor);
    activeBands.store (juce::jlimit (2, 6, (int) std::round (bandsParam->load())), std::memory_order_relaxed);
}

int SimulacraAudioProcessor::factorForIndex (int index) noexcept
{
    return index == 1 ? 2 : index == 2 ? 4 : 1;
}

void SimulacraAudioProcessor::rebuildOversamplers()
{
    const int maxBlock = juce::jmax (currentBlockSize * 4, 8192);

    for (int index = 1; index <= 2; ++index)
    {
        const size_t stages = (size_t) index; // 1 => 2x, 2 => 4x

        oversamplers[(size_t) index] = std::make_unique<juce::dsp::Oversampling<float>> (
            2, stages, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);

        oversamplers[(size_t) index]->initProcessing ((size_t) maxBlock);
    }
}

void SimulacraAudioProcessor::releaseResources() {}

bool SimulacraAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& input = layouts.getMainInputChannelSet();
    const auto& output = layouts.getMainOutputChannelSet();

    if (input != output)
        return false;

    return output == juce::AudioChannelSet::mono()
           || output == juce::AudioChannelSet::stereo();
}

void SimulacraAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const auto startTicks = juce::Time::getHighResolutionTicks();
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    if (numSamples <= 0)
        return;

    if (engines[(size_t) activeOversampling] == nullptr)
        return;

    float inputPeakValue = 0.0f;

    for (int ch = 0; ch < numChannels; ++ch)
        inputPeakValue = juce::jmax (inputPeakValue,
                                     buffer.getMagnitude (ch, 0, numSamples));

    inputPeak.store (juce::jmax (inputPeakValue, inputPeak.load() * 0.72f), std::memory_order_relaxed);

    envelopeFollower += (inputPeakValue - envelopeFollower)
                            * (inputPeakValue > envelopeFollower ? 0.5f : 0.06f);

    // ---- modulation sources -------------------------------------------
    float macros[4];

    for (int i = 0; i < 4; ++i)
        macros[i] = macroParams[i]->load();

    modulation.setMacros (macros);
    modulation.setLfo (lfoRateParam->load(), (int) std::round (lfoShapeParam->load()),
                       lfoSyncParam->load() > 0.5f, (int) std::round (lfoDivisionParam->load()));
    modulation.setXY (morphXParam->load(), morphYParam->load());
    modulation.pushEnvelope (juce::jlimit (0.0f, 1.0f, envelopeFollower * 1.8f));

    double bpm = 120.0;

    if (auto* playHead = getPlayHead())
        if (auto position = playHead->getPosition())
            if (auto tempo = position->getBpm())
                bpm = *tempo;

    modulation.update (numSamples, bpm);

    morph.setPosition (morphXParam->load(), morphYParam->load());
    morph.update (numSamples);

    // ---- engine parameters --------------------------------------------
    simulacra::GlobalParameters global;
    std::array<simulacra::BandParameters, simulacra::maxBands> bands;

    readRawParameters (global, bands);

    if (scenePadEnabled.load (std::memory_order_relaxed))
    {
        bool allStored = true;

        for (int i = 0; i < 4; ++i)
            allStored = allStored && sceneStored[(size_t) i].load (std::memory_order_relaxed);

        if (allStored)
        {
            const juce::SpinLock::ScopedTryLockType lock (sceneLock);

            if (lock.isLocked())
            {
                audioSceneA = storedScenes[0];
                audioSceneB = storedScenes[1];
                audioSceneC = storedScenes[2];
                audioSceneD = storedScenes[3];
                audioSceneValid = true;
            }

            if (audioSceneValid)
                blendFourSnapshots (audioSceneA, audioSceneB, audioSceneC, audioSceneD,
                                    juce::jlimit (0.0f, 1.0f, morphXParam->load()),
                                    juce::jlimit (0.0f, 1.0f, morphYParam->load()),
                                    global, bands);
        }
    }
    else if (sceneMorphEnabled.load (std::memory_order_relaxed))
    {
        const int sceneA = juce::jlimit (0, 3, sceneMorphA.load (std::memory_order_relaxed));
        const int sceneB = juce::jlimit (0, 3, sceneMorphB.load (std::memory_order_relaxed));

        if (sceneStored[(size_t) sceneA].load (std::memory_order_relaxed)
            && sceneStored[(size_t) sceneB].load (std::memory_order_relaxed))
        {
            const juce::SpinLock::ScopedTryLockType lock (sceneLock);

            if (lock.isLocked())
            {
                audioSceneA = storedScenes[(size_t) sceneA];
                audioSceneB = storedScenes[(size_t) sceneB];
                audioSceneValid = true;
            }

            if (audioSceneValid)
                blendSnapshots (audioSceneA, audioSceneB,
                                juce::jlimit (0.0f, 1.0f, sceneBlend.load (std::memory_order_relaxed)),
                                global, bands);
        }
    }

    global.bypass = bypassParam->load() > 0.5f;

    applyMorphAndModulation (global, bands);

    for (auto& engine : engines)
        if (engine != nullptr)
            engine->setParameters (global, bands.data());

    const int latencyFactor = factorForIndex (activeOversampling);
    const int reportedLatency = (activeOversampling > 0
                                     ? (int) std::round (oversamplers[(size_t) activeOversampling]->getLatencyInSamples())
                                     : 0)
                                + engines[(size_t) activeOversampling]->getLatencySamples() / latencyFactor;

    if (getLatencySamples() != reportedLatency)
        setLatencySamples (reportedLatency);

    activeBands.store (global.numBands, std::memory_order_relaxed);

    // ---- oversampling routing -----------------------------------------
    const int requestedOversampling = juce::jlimit (0, 2, (int) std::round (oversamplingParam->load()));

    if (requestedOversampling != activeOversampling)
    {
        previousOversampling = activeOversampling;
        activeOversampling = requestedOversampling;
        oversamplingFade = 0.0f;

        auto& incoming = *engines[(size_t) activeOversampling];
        incoming.reset();
        incoming.setParameters (global, bands.data());

        const int factor = factorForIndex (activeOversampling);
        const int oversamplingLatency = activeOversampling > 0
                                            ? (int) std::round (oversamplers[(size_t) activeOversampling]->getLatencyInSamples())
                                            : 0;

        setLatencySamples (oversamplingLatency + incoming.getLatencySamples() / factor);
    }

    juce::AudioBuffer<float>* target = &buffer;

    if (numChannels == 1)
    {
        stereoScratch.setSize (2, numSamples, false, false, true);
        stereoScratch.copyFrom (0, 0, buffer, 0, 0, numSamples);
        stereoScratch.copyFrom (1, 0, buffer, 0, 0, numSamples);
        target = &stereoScratch;
    }

    auto& activeOutput = chainOutputs[(size_t) activeOversampling];
    processChain (activeOversampling, *target, activeOutput);

    if (oversamplingFade < 1.0f && previousOversampling >= 0)
    {
        auto& previousOutput = chainOutputs[(size_t) previousOversampling];
        processChain (previousOversampling, *target, previousOutput);

        const float newGain = juce::jlimit (0.0f, 1.0f, oversamplingFade);
        const float oldGain = 1.0f - newGain;

        for (int ch = 0; ch < 2; ++ch)
        {
            auto* destination = target->getWritePointer (ch);
            const auto* newData = activeOutput.getReadPointer (ch);
            const auto* oldData = previousOutput.getReadPointer (ch);

            for (int i = 0; i < numSamples; ++i)
                destination[i] = newData[i] * newGain + oldData[i] * oldGain;
        }

        oversamplingFade += (float) numSamples / (0.04f * (float) currentSampleRate);

        if (oversamplingFade >= 1.0f)
        {
            oversamplingFade = 1.0f;
            previousOversampling = -1;
        }
    }
    else
    {
        for (int ch = 0; ch < 2; ++ch)
            target->copyFrom (ch, 0, activeOutput, ch, 0, numSamples);
    }

    if (numChannels == 1)
        buffer.copyFrom (0, 0, *target, 0, 0, numSamples);

    const auto& meterEngine = *engines[(size_t) activeOversampling];
    outputPeak.store (meterEngine.getPeakLevel(), std::memory_order_relaxed);
    activePartials.store (meterEngine.getActivePartialCount(), std::memory_order_relaxed);
    renderedOscillators.store (meterEngine.getRenderedOscillatorCount(), std::memory_order_relaxed);

    const double elapsed = (double) (juce::Time::getHighResolutionTicks() - startTicks)
                           / (double) juce::Time::getHighResolutionTicksPerSecond();
    const double blockSeconds = (double) numSamples / currentSampleRate;
    const float load = blockSeconds > 0.0 ? (float) (elapsed / blockSeconds) : 0.0f;
    cpuLoad.store (cpuLoad.load (std::memory_order_relaxed) * 0.9f
                       + juce::jlimit (0.0f, 8.0f, load) * 0.1f,
                   std::memory_order_relaxed);
}

void SimulacraAudioProcessor::readRawParameters (
    simulacra::GlobalParameters& global,
    std::array<simulacra::BandParameters, simulacra::maxBands>& bands) const
{
    global.numBands = juce::jlimit (2, 6, (int) std::round (bandsParam->load()));
    global.fftSize = simulacra::AnalysisEngine::fftSizeForIndex ((int) std::round (fftParam->load()));
    global.overlap = 2 + 2 * (int) std::round (overlapParam->load());
    global.analysisMode = (simulacra::AnalysisMode) (int) std::round (analysisParam->load());
    global.windowType = juce::jlimit (0, 2, (int) std::round (windowParam->load()));
    global.reconstruct = clamp01 (reconstructParam->load() * 0.01f);
    global.mix = clamp01 (mixParam->load() * 0.01f);
    global.outputGainDb = outputParam->load();
    global.stereoMode = (simulacra::StereoMode) (int) std::round (stereoParam->load());
    global.bypass = bypassParam->load() > 0.5f;
    global.crossoverSlope = 12 * (1 + (int) std::round (slopeParam->load()));
    global.quality = (int) std::round (qualityParam->load());

    for (int i = 0; i < simulacra::maxCrossoverBoundaries; ++i)
        global.crossoverHz[(size_t) i] = crossoverParams[i]->load();

    const bool anySolo = std::any_of (bandSolo.begin(), bandSolo.end(),
                                      [] (const std::atomic<bool>& value) { return value.load(); });

    for (int b = 0; b < simulacra::maxBands; ++b)
    {
        const auto& pointer = bandPointers[(size_t) b];
        auto& band = bands[(size_t) b];

        band.enabled = pointer.on->load() > 0.5f;
        band.mute = pointer.mute->load() > 0.5f || (anySolo && ! bandSolo[(size_t) b].load());
        band.solo = bandSolo[(size_t) b].load();
        band.gainDb = pointer.gain->load();
        band.reconstruct = clamp01 (pointer.reconstruct->load() * 0.01f);
        band.partials = (int) std::round (pointer.partials->load());
        band.shiftSemitones = pointer.shift->load();
        band.transposeSemitones = pointer.transpose->load();
        band.fineCents = pointer.fine->load();
        band.phaseDegrees = pointer.phase->load();
        band.smooth = clamp01 (pointer.smooth->load() * 0.01f);
        band.decayMs = pointer.decay->load();
        band.freeze = (simulacra::FreezeMode) (int) std::round (pointer.freeze->load());
        band.residual = clamp01 (pointer.residual->load() * 0.01f);
        band.texture = clamp01 (pointer.texture->load() * 0.01f);
        band.width = juce::jlimit (0.0f, 2.0f, pointer.width->load() * 0.01f);
        band.mix = clamp01 (pointer.mix->load() * 0.01f);
        band.modDepth = clamp01 (pointer.mod->load() * 0.01f);
        band.fold = clamp01 (pointer.fold->load() * 0.01f);
        band.subharmonic = clamp01 (pointer.sub->load() * 0.01f);
        band.harmonic = clamp01 (pointer.harm->load() * 0.01f);
        band.gate = clamp01 (pointer.gate->load() * 0.01f);
        band.quantise = clamp01 (pointer.quantise->load() * 0.01f);
    }
}

void SimulacraAudioProcessor::processChain (int index, juce::AudioBuffer<float>& input,
                                            juce::AudioBuffer<float>& output)
{
    const int numSamples = input.getNumSamples();
    auto& engine = *engines[(size_t) index];
    const int factor = factorForIndex (index);

    juce::AudioBuffer<float> outView (output.getArrayOfWritePointers(), 2, numSamples);

    if (factor == 1)
    {
        outView.copyFrom (0, 0, input, 0, 0, numSamples);
        outView.copyFrom (1, 0, input, 1, 0, numSamples);
        engine.process (outView);
        return;
    }

    auto& oversampler = *oversamplers[(size_t) index];
    juce::dsp::AudioBlock<float> inputBlock (input);
    auto upsampled = oversampler.processSamplesUp (inputBlock);

    float* channels[2] { upsampled.getChannelPointer (0), upsampled.getChannelPointer (1) };
    juce::AudioBuffer<float> upView (channels, 2, (int) upsampled.getNumSamples());

    engine.process (upView);

    juce::dsp::AudioBlock<float> outputBlock (outView);
    oversampler.processSamplesDown (outputBlock);
}

void SimulacraAudioProcessor::applyMorphAndModulation (
    simulacra::GlobalParameters& global,
    std::array<simulacra::BandParameters, simulacra::maxBands>& bands)
{
    using simulacra::ModDestination;

    auto offset = [this] (ModDestination destination)
    {
        const float morphOffset = scenePadEnabled.load (std::memory_order_relaxed)
                                      ? 0.0f : morph.getOffset (destination);
        return morphOffset + modulation.getOffset (destination);
    };

    global.reconstruct = clamp01 (global.reconstruct + offset (ModDestination::reconstruct));
    global.mix = clamp01 (global.mix + offset (ModDestination::mix));
    global.outputGainDb = juce::jlimit (-24.0f, 24.0f,
                                        global.outputGainDb + offset (ModDestination::outputGain) * 24.0f);

    for (int b = 0; b < simulacra::maxBands; ++b)
    {
        auto& band = bands[(size_t) b];
        const float depth = juce::jlimit (0.0f, 1.0f, band.modDepth);

        auto bandOffset = [&offset, depth] (ModDestination destination)
        {
            return offset (destination) * depth;
        };

        band.reconstruct = clamp01 (band.reconstruct + bandOffset (ModDestination::reconstruct));
        band.partials = juce::jlimit (8, 512, band.partials
                                              + (int) std::round (bandOffset (ModDestination::partials) * 256.0f));
        band.shiftSemitones = juce::jlimit (-12.0f, 12.0f,
                                            band.shiftSemitones + bandOffset (ModDestination::shift) * 12.0f);
        band.transposeSemitones = juce::jlimit (-24.0f, 24.0f,
                                                band.transposeSemitones + bandOffset (ModDestination::transpose) * 24.0f);
        band.phaseDegrees = std::fmod (band.phaseDegrees + bandOffset (ModDestination::phase) * 180.0f + 360.0f, 360.0f);
        band.smooth = clamp01 (band.smooth + bandOffset (ModDestination::smooth));
        band.decayMs = juce::jlimit (1.0f, 5000.0f,
                                     band.decayMs * std::pow (2.0f, bandOffset (ModDestination::decay) * 2.0f));
        band.residual = clamp01 (band.residual + bandOffset (ModDestination::residual));
        band.texture = clamp01 (band.texture + bandOffset (ModDestination::texture));
        band.width = juce::jlimit (0.0f, 2.0f, band.width + bandOffset (ModDestination::width));
        band.mix = clamp01 (band.mix + bandOffset (ModDestination::mix));
        band.gainDb = juce::jlimit (-24.0f, 24.0f,
                                    band.gainDb + bandOffset (ModDestination::gain) * 24.0f);
    }
}

// ---- metering ---------------------------------------------------------

float SimulacraAudioProcessor::getBandEnergy (int band) const
{
    const auto& engine = engines[(size_t) activeOversampling];
    return engine != nullptr ? engine->getBandEnergy (band) : 0.0f;
}

void SimulacraAudioProcessor::copySpectrum (float* destination, int numPoints) const
{
    const auto& engine = engines[(size_t) activeOversampling];

    if (engine != nullptr)
        engine->copySpectrum (destination, numPoints);
    else
        std::fill (destination, destination + juce::jmax (0, numPoints), 0.0f);
}

double SimulacraAudioProcessor::getLatencyMilliseconds() const
{
    const auto rate = currentSampleRate > 0.0 ? currentSampleRate : getSampleRate();
    return rate > 0.0 ? 1000.0 * (double) getLatencySamples() / rate : 0.0;
}

juce::String SimulacraAudioProcessor::getBandName (int band) const
{
    const int index = juce::jlimit (0, simulacra::maxBands - 1, band);

    if (bandNames[(size_t) index].isNotEmpty())
        return bandNames[(size_t) index];

    return simulacra::defaultBandName (getNumActiveBands(), index);
}

void SimulacraAudioProcessor::setBandName (int band, const juce::String& name)
{
    const int index = juce::jlimit (0, simulacra::maxBands - 1, band);
    const auto trimmed = name.trim().substring (0, 14);

    bandNames[(size_t) index] = trimmed;

    if (bandNames[(size_t) index].isEmpty())
        bandNames[(size_t) index] = simulacra::defaultBandName (getNumActiveBands(), index);
}

simulacra::BandParameters SimulacraAudioProcessor::getEffectiveBandParameters (int band) const
{
    const auto& engine = engines[(size_t) activeOversampling];
    return engine != nullptr ? engine->getBandParameters (band) : simulacra::BandParameters {};
}

juce::Colour SimulacraAudioProcessor::getBandColour (int band) const
{
    return simulacra::bandColour (band);
}

bool SimulacraAudioProcessor::isBandSoloed (int band) const
{
    return bandSolo[(size_t) juce::jlimit (0, simulacra::maxBands - 1, band)].load();
}

bool SimulacraAudioProcessor::isBandMuted (int band) const
{
    if (auto* pointer = bandPointers[(size_t) juce::jlimit (0, simulacra::maxBands - 1, band)].mute)
        return pointer->load() > 0.5f;

    return false;
}

void SimulacraAudioProcessor::toggleBandSolo (int band)
{
    auto& solo = bandSolo[(size_t) juce::jlimit (0, simulacra::maxBands - 1, band)];
    solo.store (! solo.load());
}

void SimulacraAudioProcessor::toggleBandMute (int band)
{
    if (auto* parameter = parameters.getParameter (simulacra::params::bandId (band, "mute")))
        parameter->setValueNotifyingHost (parameter->getValue() > 0.5f ? 0.0f : 1.0f);
}

// ---- presets ----------------------------------------------------------

int SimulacraAudioProcessor::getNumPrograms() { return presetNames.size(); }

const juce::String SimulacraAudioProcessor::getProgramName (int index)
{
    return presetNames[juce::jlimit (0, presetNames.size() - 1, index)];
}

juce::String SimulacraAudioProcessor::getCurrentPresetName() const
{
    return currentPresetName;
}

void SimulacraAudioProcessor::setCurrentProgram (int index)
{
    loadFactoryPreset (index);
}

void SimulacraAudioProcessor::nextPreset (int delta)
{
    const int count = presetNames.size();
    loadFactoryPreset ((currentProgram + delta + count) % count);
}

void SimulacraAudioProcessor::setParameterValue (const juce::String& id, float value)
{
    if (auto* parameter = parameters.getParameter (id))
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
}

void SimulacraAudioProcessor::loadFactoryPreset (int index)
{
    currentProgram = juce::jlimit (0, presetNames.size() - 1, index);
    setSceneMorph (sceneMorphA.load(), sceneMorphB.load(), 0.0f, false);
    setScenePadEnabled (false);
    applyFactoryPreset (currentProgram);
    currentPresetName = presetNames[currentProgram];
}

void SimulacraAudioProcessor::applyFactoryPreset (int index)
{
    auto setBand = [this] (int band, const char* suffix, float value)
    {
        setParameterValue (simulacra::params::bandId (band, suffix), value);
    };

    auto resetAll = [this] ()
    {
        for (auto* parameter : parameters.processor.getParameters())
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter))
                ranged->setValueNotifyingHost (ranged->getDefaultValue());
    };

    resetAll();

    switch (index)
    {
        case 0:
            break;

        case 1: // SPECTRAL GLASS
            setParameterValue (simulacra::params::reconstruct, 55.0f);
            for (int b = 0; b < 4; ++b)
                setBand (b, "residual", 35.0f);
            setBand (0, "shift", 7.0f);
            setBand (1, "shift", 12.0f);
            setBand (2, "transpose", 12.0f);
            setBand (3, "width", 150.0f);
            break;

        case 2: // HARMONIC COLLAPSE
            for (int b = 0; b < 4; ++b)
            {
                setBand (b, "transpose", -12.0f);
                setBand (b, "shift", -5.0f);
                setBand (b, "decay", 1400.0f);
                setBand (b, "reconstruct", 75.0f);
            }
            break;

        case 3: // SYNTHETIC CHOIR
            for (int b = 0; b < 4; ++b)
            {
                setBand (b, "shift", 7.0f);
                setBand (b, "smooth", 45.0f);
                setBand (b, "decay", 1800.0f);
                setBand (b, "residual", 65.0f);
                setBand (b, "width", 130.0f);
            }
            break;

        case 4: // METALLIC TRANSIENTS
            for (int b = 0; b < 4; ++b)
            {
                setBand (b, "partials", 64.0f);
                setBand (b, "transpose", 19.0f);
                setBand (b, "residual", 25.0f);
                setBand (b, "texture", 55.0f);
                setBand (b, "decay", 120.0f);
            }
            break;

        case 5: // FORMANT GHOST
            for (int b = 0; b < 4; ++b)
            {
                setBand (b, "shift", -7.0f);
                setBand (b, "phase", 180.0f);
                setBand (b, "residual", 80.0f);
                setBand (b, "reconstruct", 45.0f);
            }
            break;

        case 6: // DIGITAL DUST
            setParameterValue (simulacra::params::bands, 6.0f);
            for (int b = 0; b < 6; ++b)
            {
                setBand (b, "partials", 24.0f);
                setBand (b, "texture", 90.0f);
                setBand (b, "residual", 100.0f);
                setBand (b, "reconstruct", 20.0f);
            }
            break;

        case 7: // PHASE ORBIT
            for (int b = 0; b < 4; ++b)
                setBand (b, "phase", 90.0f);
            setParameterValue (simulacra::params::morphY, 0.85f);
            setParameterValue ("macro3", 0.7f);
            break;

        case 8: // FALSE FUNDAMENTAL
            setBand (0, "transpose", 12.0f);
            setBand (1, "transpose", 7.0f);
            setBand (2, "transpose", -12.0f);
            setBand (3, "transpose", -19.0f);
            for (int b = 0; b < 4; ++b)
                setBand (b, "reconstruct", 80.0f);
            break;

        case 9: // BROKEN REPLICA
            for (int b = 0; b < 4; ++b)
            {
                setBand (b, "partials", 32.0f);
                setBand (b, "residual", 15.0f);
                setBand (b, "mix", 70.0f);
            }
            break;

        case 10: // SPECTRAL FOG
            for (int b = 0; b < 4; ++b)
            {
                setBand (b, "smooth", 85.0f);
                setBand (b, "decay", 3200.0f);
                setBand (b, "width", 170.0f);
                setBand (b, "residual", 60.0f);
            }
            break;

        case 11: // FROZEN CATHEDRAL
            for (int b = 0; b < 4; ++b)
            {
                setBand (b, "freeze", 2.0f);
                setBand (b, "decay", 4200.0f);
                setBand (b, "smooth", 60.0f);
                setBand (b, "width", 160.0f);
            }
            break;

        case 12: // HARMONIC LADDER
            for (int b = 1; b < 4; ++b)
            {
                setBand (b, "harm", 70.0f + (float) b * 5.0f);
                setBand (b, "reconstruct", 75.0f);
                setBand (b, "residual", 45.0f);
                setBand (b, "decay", 900.0f);
            }
            break;

        case 13: // SUB FOUNDATION
            setBand (0, "sub", 100.0f);
            setBand (0, "fold", 25.0f);
            setBand (0, "partials", 96.0f);
            setBand (1, "sub", 55.0f);
            setBand (1, "reconstruct", 85.0f);
            break;

        case 14: // FOLDED AIR
            setBand (2, "fold", 100.0f);
            setBand (3, "fold", 85.0f);
            setBand (3, "width", 165.0f);
            for (int b = 0; b < 4; ++b)
                setBand (b, "residual", 55.0f);
            break;

        case 15: // SCENE DRIFT
            setParameterValue (simulacra::params::morphX, 0.72f);
            setParameterValue (simulacra::params::morphY, 0.35f);
            setParameterValue ("macro2", 0.45f);
            setParameterValue ("macro3", 0.30f);
            for (int b = 0; b < 4; ++b)
            {
                setBand (b, "mod", 65.0f);
                setBand (b, "harm", 30.0f);
                setBand (b, "smooth", 40.0f);
            }
            break;

        default:
            break;
    }
}

// ---- scenes and A/B ---------------------------------------------------

simulacra::SceneSnapshot SimulacraAudioProcessor::captureSnapshot() const
{
    simulacra::SceneSnapshot snapshot;
    readRawParameters (snapshot.global, snapshot.bands);
    snapshot.morphX = morphXParam->load();
    snapshot.morphY = morphYParam->load();
    return snapshot;
}

void SimulacraAudioProcessor::applySnapshot (const simulacra::SceneSnapshot& snapshot)
{
    const auto& global = snapshot.global;

    auto setBand = [this] (int band, const char* suffix, float value)
    {
        setParameterValue (simulacra::params::bandId (band, suffix), value);
    };

    setParameterValue (simulacra::params::bands, (float) global.numBands);
    setParameterValue (simulacra::params::fftSize,
                       (float) simulacra::AnalysisEngine::indexForFftSize (global.fftSize));
    setParameterValue (simulacra::params::overlap, (float) (global.overlap / 2 - 1));
    setParameterValue (simulacra::params::analysisMode, (float) (int) global.analysisMode);
    setParameterValue (simulacra::params::windowType, (float) global.windowType);
    setParameterValue (simulacra::params::reconstruct, global.reconstruct * 100.0f);
    setParameterValue (simulacra::params::mix, global.mix * 100.0f);
    setParameterValue (simulacra::params::outputGain, global.outputGainDb);
    setParameterValue (simulacra::params::stereoMode, (float) (int) global.stereoMode);
    setParameterValue (simulacra::params::crossoverSlope, (float) (global.crossoverSlope / 12 - 1));
    setParameterValue (simulacra::params::quality, (float) global.quality);

    for (int i = 0; i < simulacra::maxCrossoverBoundaries; ++i)
        setParameterValue (simulacra::params::crossoverId (i), global.crossoverHz[(size_t) i]);

    setParameterValue (simulacra::params::morphX, snapshot.morphX);
    setParameterValue (simulacra::params::morphY, snapshot.morphY);

    for (int b = 0; b < simulacra::maxBands; ++b)
    {
        const auto& band = snapshot.bands[(size_t) b];

        setBand (b, "on", band.enabled ? 1.0f : 0.0f);
        setBand (b, "mute", band.mute ? 1.0f : 0.0f);
        setBand (b, "gain", band.gainDb);
        setBand (b, "reconstruct", band.reconstruct * 100.0f);
        setBand (b, "partials", (float) band.partials);
        setBand (b, "shift", band.shiftSemitones);
        setBand (b, "transpose", band.transposeSemitones);
        setBand (b, "fine", band.fineCents);
        setBand (b, "phase", band.phaseDegrees);
        setBand (b, "smooth", band.smooth * 100.0f);
        setBand (b, "decay", band.decayMs);
        setBand (b, "freeze", (float) (int) band.freeze);
        setBand (b, "residual", band.residual * 100.0f);
        setBand (b, "texture", band.texture * 100.0f);
        setBand (b, "width", band.width * 100.0f);
        setBand (b, "mix", band.mix * 100.0f);
        setBand (b, "mod", band.modDepth * 100.0f);
        setBand (b, "fold", band.fold * 100.0f);
        setBand (b, "sub", band.subharmonic * 100.0f);
        setBand (b, "harm", band.harmonic * 100.0f);
        setBand (b, "gate", band.gate * 100.0f);
        setBand (b, "quantise", band.quantise * 100.0f);
    }
}

void SimulacraAudioProcessor::blendSnapshots (
    const simulacra::SceneSnapshot& a,
    const simulacra::SceneSnapshot& b,
    float blend,
    simulacra::GlobalParameters& global,
    std::array<simulacra::BandParameters, simulacra::maxBands>& bands)
{
    const float t = juce::jlimit (0.0f, 1.0f, blend);

    auto mix = [t] (float from, float to)
    {
        return from + (to - from) * t;
    };

    global.numBands = a.global.numBands;
    global.fftSize = a.global.fftSize;
    global.overlap = a.global.overlap;
    global.quality = a.global.quality;
    global.stereoMode = a.global.stereoMode;
    global.analysisMode = t < 0.5f ? a.global.analysisMode : b.global.analysisMode;
    global.windowType = a.global.windowType;
    global.crossoverSlope = t < 0.5f ? a.global.crossoverSlope : b.global.crossoverSlope;
    global.reconstruct = mix (a.global.reconstruct, b.global.reconstruct);
    global.mix = mix (a.global.mix, b.global.mix);
    global.outputGainDb = mix (a.global.outputGainDb, b.global.outputGainDb);

    for (int i = 0; i < simulacra::maxCrossoverBoundaries; ++i)
        global.crossoverHz[(size_t) i] = mix (a.global.crossoverHz[(size_t) i],
                                              b.global.crossoverHz[(size_t) i]);

    for (int i = 0; i < simulacra::maxBands; ++i)
    {
        const auto& from = a.bands[(size_t) i];
        const auto& to = b.bands[(size_t) i];
        auto& band = bands[(size_t) i];

        band = from;
        band.enabled = t < 0.5f ? from.enabled : to.enabled;
        band.mute = t < 0.5f ? from.mute : to.mute;
        band.solo = false;
        band.freeze = t < 0.5f ? from.freeze : to.freeze;
        band.partials = (int) std::round (mix ((float) from.partials, (float) to.partials));
        band.gainDb = mix (from.gainDb, to.gainDb);
        band.reconstruct = mix (from.reconstruct, to.reconstruct);
        band.shiftSemitones = mix (from.shiftSemitones, to.shiftSemitones);
        band.transposeSemitones = mix (from.transposeSemitones, to.transposeSemitones);
        band.fineCents = mix (from.fineCents, to.fineCents);
        band.phaseDegrees = mix (from.phaseDegrees, to.phaseDegrees);
        band.smooth = mix (from.smooth, to.smooth);
        band.decayMs = mix (from.decayMs, to.decayMs);
        band.residual = mix (from.residual, to.residual);
        band.texture = mix (from.texture, to.texture);
        band.width = mix (from.width, to.width);
        band.mix = mix (from.mix, to.mix);
        band.modDepth = mix (from.modDepth, to.modDepth);
        band.fold = mix (from.fold, to.fold);
        band.subharmonic = mix (from.subharmonic, to.subharmonic);
        band.harmonic = mix (from.harmonic, to.harmonic);
        band.gate = mix (from.gate, to.gate);
        band.quantise = mix (from.quantise, to.quantise);
    }
}

void SimulacraAudioProcessor::blendFourSnapshots (
    const simulacra::SceneSnapshot& a,
    const simulacra::SceneSnapshot& b,
    const simulacra::SceneSnapshot& c,
    const simulacra::SceneSnapshot& d,
    float x, float y,
    simulacra::GlobalParameters& global,
    std::array<simulacra::BandParameters, simulacra::maxBands>& bands)
{
    simulacra::SceneSnapshot ab;
    simulacra::SceneSnapshot cd;

    blendSnapshots (a, b, x, ab.global, ab.bands);
    blendSnapshots (c, d, x, cd.global, cd.bands);
    blendSnapshots (ab, cd, y, global, bands);
}

juce::ValueTree SimulacraAudioProcessor::snapshotToTree (const simulacra::SceneSnapshot& snapshot)
{
    juce::ValueTree tree ("SCENE");
    const auto& global = snapshot.global;

    tree.setProperty ("numBands", global.numBands, nullptr);
    tree.setProperty ("fftSize", global.fftSize, nullptr);
    tree.setProperty ("overlap", global.overlap, nullptr);
    tree.setProperty ("analysisMode", (int) global.analysisMode, nullptr);
    tree.setProperty ("windowType", global.windowType, nullptr);
    tree.setProperty ("reconstruct", global.reconstruct, nullptr);
    tree.setProperty ("mix", global.mix, nullptr);
    tree.setProperty ("outputGainDb", global.outputGainDb, nullptr);
    tree.setProperty ("stereoMode", (int) global.stereoMode, nullptr);
    tree.setProperty ("crossoverSlope", global.crossoverSlope, nullptr);
    tree.setProperty ("quality", global.quality, nullptr);
    tree.setProperty ("morphX", snapshot.morphX, nullptr);
    tree.setProperty ("morphY", snapshot.morphY, nullptr);

    for (int i = 0; i < simulacra::maxCrossoverBoundaries; ++i)
        tree.setProperty ("x" + juce::String (i), global.crossoverHz[(size_t) i], nullptr);

    for (int b = 0; b < simulacra::maxBands; ++b)
    {
        const auto& band = snapshot.bands[(size_t) b];
        juce::ValueTree bandTree ("BAND");

        bandTree.setProperty ("index", b, nullptr);
        bandTree.setProperty ("enabled", band.enabled, nullptr);
        bandTree.setProperty ("mute", band.mute, nullptr);
        bandTree.setProperty ("gainDb", band.gainDb, nullptr);
        bandTree.setProperty ("reconstruct", band.reconstruct, nullptr);
        bandTree.setProperty ("partials", band.partials, nullptr);
        bandTree.setProperty ("shift", band.shiftSemitones, nullptr);
        bandTree.setProperty ("transpose", band.transposeSemitones, nullptr);
        bandTree.setProperty ("fine", band.fineCents, nullptr);
        bandTree.setProperty ("phase", band.phaseDegrees, nullptr);
        bandTree.setProperty ("smooth", band.smooth, nullptr);
        bandTree.setProperty ("decay", band.decayMs, nullptr);
        bandTree.setProperty ("freeze", (int) band.freeze, nullptr);
        bandTree.setProperty ("residual", band.residual, nullptr);
        bandTree.setProperty ("texture", band.texture, nullptr);
        bandTree.setProperty ("width", band.width, nullptr);
        bandTree.setProperty ("mix", band.mix, nullptr);
        bandTree.setProperty ("mod", band.modDepth, nullptr);
        bandTree.setProperty ("fold", band.fold, nullptr);
        bandTree.setProperty ("sub", band.subharmonic, nullptr);
        bandTree.setProperty ("harm", band.harmonic, nullptr);
        bandTree.setProperty ("gate", band.gate, nullptr);
        bandTree.setProperty ("quantise", band.quantise, nullptr);

        tree.addChild (bandTree, -1, nullptr);
    }

    return tree;
}

simulacra::SceneSnapshot SimulacraAudioProcessor::snapshotFromTree (const juce::ValueTree& tree)
{
    simulacra::SceneSnapshot snapshot;

    if (! tree.isValid())
        return snapshot;

    auto& global = snapshot.global;

    global.numBands = (int) tree.getProperty ("numBands", 4);
    global.fftSize = (int) tree.getProperty ("fftSize", 2048);
    global.overlap = (int) tree.getProperty ("overlap", 4);
    global.analysisMode = (simulacra::AnalysisMode) (int) tree.getProperty ("analysisMode", 2);
    global.windowType = (int) tree.getProperty ("windowType", 0);
    global.reconstruct = (float) tree.getProperty ("reconstruct", 1.0f);
    global.mix = (float) tree.getProperty ("mix", 1.0f);
    global.outputGainDb = (float) tree.getProperty ("outputGainDb", 0.0f);
    global.stereoMode = (simulacra::StereoMode) (int) tree.getProperty ("stereoMode", 0);
    global.crossoverSlope = (int) tree.getProperty ("crossoverSlope", 24);
    global.quality = (int) tree.getProperty ("quality", 1);
    snapshot.morphX = (float) tree.getProperty ("morphX", 0.5f);
    snapshot.morphY = (float) tree.getProperty ("morphY", 0.5f);

    for (int i = 0; i < simulacra::maxCrossoverBoundaries; ++i)
        global.crossoverHz[(size_t) i] = (float) tree.getProperty ("x" + juce::String (i),
                                                                   global.crossoverHz[(size_t) i]);

    for (int b = 0; b < simulacra::maxBands; ++b)
    {
        const auto bandTree = tree.getChild (b);

        if (! bandTree.isValid())
            continue;

        auto& band = snapshot.bands[(size_t) b];

        band.enabled = (bool) bandTree.getProperty ("enabled", true);
        band.mute = (bool) bandTree.getProperty ("mute", false);
        band.gainDb = (float) bandTree.getProperty ("gainDb", 0.0f);
        band.reconstruct = (float) bandTree.getProperty ("reconstruct", 1.0f);
        band.partials = (int) bandTree.getProperty ("partials", 128);
        band.shiftSemitones = (float) bandTree.getProperty ("shift", 0.0f);
        band.transposeSemitones = (float) bandTree.getProperty ("transpose", 0.0f);
        band.fineCents = (float) bandTree.getProperty ("fine", 0.0f);
        band.phaseDegrees = (float) bandTree.getProperty ("phase", 0.0f);
        band.smooth = (float) bandTree.getProperty ("smooth", 0.0f);
        band.decayMs = (float) bandTree.getProperty ("decay", 500.0f);
        band.freeze = (simulacra::FreezeMode) (int) bandTree.getProperty ("freeze", 0);
        band.residual = (float) bandTree.getProperty ("residual", 1.0f);
        band.texture = (float) bandTree.getProperty ("texture", 0.0f);
        band.width = (float) bandTree.getProperty ("width", 1.0f);
        band.mix = (float) bandTree.getProperty ("mix", 1.0f);
        band.modDepth = (float) bandTree.getProperty ("mod", 1.0f);
        band.fold = (float) bandTree.getProperty ("fold", 0.0f);
        band.subharmonic = (float) bandTree.getProperty ("sub", 0.0f);
        band.harmonic = (float) bandTree.getProperty ("harm", 0.0f);
        band.gate = (float) bandTree.getProperty ("gate", 0.0f);
        band.quantise = (float) bandTree.getProperty ("quantise", 0.0f);
    }

    return snapshot;
}

void SimulacraAudioProcessor::storeScene (int index)
{
    const int slot = juce::jlimit (0, 3, index);
    auto snapshot = captureSnapshot();
    snapshot.name = getSceneName (slot);

    {
        const juce::SpinLock::ScopedLockType lock (sceneLock);
        storedScenes[(size_t) slot] = snapshot;
    }

    sceneStored[(size_t) slot].store (true);
}

void SimulacraAudioProcessor::recallScene (int index)
{
    const int slot = juce::jlimit (0, 3, index);

    if (! sceneStored[(size_t) slot].load())
        return;

    simulacra::SceneSnapshot snapshot;

    {
        const juce::SpinLock::ScopedLockType lock (sceneLock);
        snapshot = storedScenes[(size_t) slot];
    }

    applySnapshot (snapshot);
    currentPresetName = getSceneName (slot);
}

bool SimulacraAudioProcessor::hasScene (int index) const
{
    return sceneStored[(size_t) juce::jlimit (0, 3, index)].load();
}

void SimulacraAudioProcessor::setSceneMorph (int sceneA, int sceneB, float blend, bool enabled)
{
    sceneMorphA.store (juce::jlimit (0, 3, sceneA));
    sceneMorphB.store (juce::jlimit (0, 3, sceneB));
    sceneBlend.store (juce::jlimit (0.0f, 1.0f, blend));
    sceneMorphEnabled.store (enabled);
}

void SimulacraAudioProcessor::setSceneMorphAmount (float blend)
{
    sceneBlend.store (juce::jlimit (0.0f, 1.0f, blend));
}

void SimulacraAudioProcessor::setScenePadEnabled (bool enabled)
{
    scenePadEnabled.store (enabled);
}

juce::String SimulacraAudioProcessor::getSceneName (int index) const
{
    static const char* names[] { "A / SOURCE", "B / RECONSTRUCT", "C / DISTORT", "D / ABSTRACT" };
    return names[juce::jlimit (0, 3, index)];
}

void SimulacraAudioProcessor::toggleAB()
{
    abStates[(size_t) abSlot] = parameters.copyState();
    abSlot = 1 - abSlot;

    if (abStates[(size_t) abSlot].isValid())
        parameters.replaceState (abStates[(size_t) abSlot].createCopy());
    else
        abStates[(size_t) abSlot] = parameters.copyState();
}

// ---- morph / modulation assignments ----------------------------------

void SimulacraAudioProcessor::setMorphAssignment (int axis, simulacra::ModDestination destination, float depth)
{
    morph.setAssignment (axis, destination, depth);
}

simulacra::ModDestination SimulacraAudioProcessor::getMorphDestination (int axis) const
{
    return morph.getDestination (axis);
}

float SimulacraAudioProcessor::getMorphDepth (int axis) const
{
    return morph.getDepth (axis);
}

void SimulacraAudioProcessor::setModSlot (int slot, simulacra::ModulationEngine::Source source,
                                          simulacra::ModDestination destination, float depth)
{
    auto slots = std::array<simulacra::ModulationEngine::Slot, simulacra::ModulationEngine::numSlots> {};

    for (int i = 0; i < simulacra::ModulationEngine::numSlots; ++i)
        slots[(size_t) i] = modulation.getSlot (i);

    const int index = juce::jlimit (0, simulacra::ModulationEngine::numSlots - 1, slot);
    slots[(size_t) index] = { source, destination, juce::jlimit (-1.0f, 1.0f, depth) };
    modulation.setSlots (slots.data(), (int) slots.size());
}

simulacra::ModulationEngine::Slot SimulacraAudioProcessor::getModSlot (int slot) const
{
    return modulation.getSlot (slot);
}

// ---- state ------------------------------------------------------------

void SimulacraAudioProcessor::getStateInformation (juce::MemoryBlock& destination)
{
    auto state = parameters.copyState();

    juce::ValueTree meta ("SIMULACRA_META");
    meta.setProperty ("preset", currentPresetName, nullptr);
    meta.setProperty ("program", currentProgram, nullptr);

    for (int b = 0; b < simulacra::maxBands; ++b)
    {
        meta.setProperty ("solo" + juce::String (b), bandSolo[(size_t) b].load(), nullptr);
        meta.setProperty ("bandName" + juce::String (b), bandNames[(size_t) b], nullptr);
    }

    meta.setProperty ("sceneMorphA", sceneMorphA.load(), nullptr);
    meta.setProperty ("sceneMorphB", sceneMorphB.load(), nullptr);
    meta.setProperty ("sceneBlend", sceneBlend.load(), nullptr);
    meta.setProperty ("sceneMorphOn", sceneMorphEnabled.load(), nullptr);
    meta.setProperty ("scenePadOn", scenePadEnabled.load(), nullptr);

    for (int i = 0; i < 8; ++i)
    {
        const auto& slot = modulation.getSlot (i);
        meta.setProperty ("modSource" + juce::String (i), (int) slot.source, nullptr);
        meta.setProperty ("modDest" + juce::String (i), (int) slot.destination, nullptr);
        meta.setProperty ("modDepth" + juce::String (i), slot.depth, nullptr);
    }

    for (int axis = 0; axis < 2; ++axis)
    {
        meta.setProperty ("morphDest" + juce::String (axis), (int) morph.getDestination (axis), nullptr);
        meta.setProperty ("morphDepth" + juce::String (axis), morph.getDepth (axis), nullptr);
    }

    for (int i = 0; i < 4; ++i)
        if (sceneStored[(size_t) i].load())
        {
            simulacra::SceneSnapshot snapshot;

            {
                const juce::SpinLock::ScopedLockType lock (sceneLock);
                snapshot = storedScenes[(size_t) i];
            }

            meta.setProperty ("scene" + juce::String (i), snapshotToTree (snapshot).toXmlString(), nullptr);
        }

    state.addChild (meta, -1, nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destination);
}

void SimulacraAudioProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);

    if (xml == nullptr || ! xml->hasTagName (parameters.state.getType()))
        return;

    auto tree = juce::ValueTree::fromXml (*xml);

    if (! tree.isValid())
        return;

    auto meta = tree.getChildWithName ("SIMULACRA_META");

    if (meta.isValid())
    {
        currentPresetName = meta.getProperty ("preset", "INIT - PURE REPLICA").toString();
        currentProgram = (int) meta.getProperty ("program", 0);

        for (int b = 0; b < simulacra::maxBands; ++b)
        {
            bandSolo[(size_t) b].store ((bool) meta.getProperty ("solo" + juce::String (b), false));
            bandNames[(size_t) b] = meta.getProperty ("bandName" + juce::String (b), "").toString();
        }

        setSceneMorph ((int) meta.getProperty ("sceneMorphA", 0),
                       (int) meta.getProperty ("sceneMorphB", 1),
                       (float) meta.getProperty ("sceneBlend", 0.0f),
                       (bool) meta.getProperty ("sceneMorphOn", false));
        setScenePadEnabled ((bool) meta.getProperty ("scenePadOn", false));

        for (int i = 0; i < 8; ++i)
        {
            const auto source = (simulacra::ModulationEngine::Source) (int) meta.getProperty ("modSource" + juce::String (i), 0);
            const auto destination = (simulacra::ModDestination) (int) meta.getProperty ("modDest" + juce::String (i), 0);
            const float depth = (float) meta.getProperty ("modDepth" + juce::String (i), 0.0f);
            setModSlot (i, source, destination, depth);
        }

        for (int axis = 0; axis < 2; ++axis)
        {
            const auto destination = (simulacra::ModDestination) (int) meta.getProperty ("morphDest" + juce::String (axis), 0);
            const float depth = (float) meta.getProperty ("morphDepth" + juce::String (axis), 0.0f);
            morph.setAssignment (axis, destination, depth);
        }

        for (int i = 0; i < 4; ++i)
        {
            const auto text = meta.getProperty ("scene" + juce::String (i), "").toString();

            sceneStored[(size_t) i].store (false);

            if (text.isNotEmpty())
            {
                if (auto sceneXml = juce::parseXML (text))
                {
                    const auto sceneTree = juce::ValueTree::fromXml (*sceneXml);
                    const juce::SpinLock::ScopedLockType lock (sceneLock);
                    storedScenes[(size_t) i] = snapshotFromTree (sceneTree);
                    storedScenes[(size_t) i].name = getSceneName (i);
                    sceneStored[(size_t) i].store (true);
                }
            }
        }

        tree.removeChild (meta, nullptr);
    }

    parameters.replaceState (tree);
    cacheParameterPointers();
}

juce::AudioProcessorEditor* SimulacraAudioProcessor::createEditor()
{
    return new SimulacraAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SimulacraAudioProcessor();
}
