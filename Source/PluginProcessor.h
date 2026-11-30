#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include "MorphEngine.h"
#include "ParameterIDs.h"
#include "SimulacraTypes.h"
#include "SpectralEngine.h"

#include <array>
#include <atomic>
#include <memory>

class SimulacraAudioProcessor final : public juce::AudioProcessor
{
public:
    SimulacraAudioProcessor();
    ~SimulacraAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "SIMULACRA"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState parameters;

    // ---- UI / metering -------------------------------------------------
    int getNumActiveBands() const noexcept { return activeBands.load (std::memory_order_relaxed); }
    float getBandEnergy (int band) const;
    void copySpectrum (float* destination, int numPoints) const;
    float getInputPeak() const noexcept { return inputPeak.load (std::memory_order_relaxed); }
    float getOutputPeak() const noexcept { return outputPeak.load (std::memory_order_relaxed); }
    float getCpuLoad() const noexcept { return cpuLoad.load (std::memory_order_relaxed); }
    double getLatencyMilliseconds() const;
    int getActivePartialCount() const noexcept { return activePartials.load (std::memory_order_relaxed); }
    int getRenderedOscillatorCount() const noexcept { return renderedOscillators.load (std::memory_order_relaxed); }

    juce::String getBandName (int band) const;
    juce::Colour getBandColour (int band) const;
    void setBandName (int band, const juce::String& name);
    bool isBandSoloed (int band) const;
    bool isBandMuted (int band) const;
    void toggleBandSolo (int band);
    void toggleBandMute (int band);

    simulacra::BandParameters getEffectiveBandParameters (int band) const;

    // ---- Presets, scenes and comparison --------------------------------
    const juce::StringArray& getFactoryPresetNames() const noexcept { return presetNames; }
    juce::String getCurrentPresetName() const;
    void loadFactoryPreset (int index);
    void nextPreset (int delta);

    void storeScene (int index);
    void recallScene (int index);
    bool hasScene (int index) const;
    juce::String getSceneName (int index) const;

    void setSceneMorph (int sceneA, int sceneB, float blend, bool enabled);
    void setSceneMorphAmount (float blend);
    void setScenePadEnabled (bool enabled);
    bool isScenePadEnabled() const noexcept { return scenePadEnabled.load (std::memory_order_relaxed); }
    float getSceneMorphAmount() const noexcept { return sceneBlend; }
    bool isSceneMorphEnabled() const noexcept { return sceneMorphEnabled; }
    int getSceneMorphA() const noexcept { return sceneMorphA; }
    int getSceneMorphB() const noexcept { return sceneMorphB; }

    void toggleAB();
    int getABSlot() const noexcept { return abSlot; }

    juce::UndoManager& getUndoManager() noexcept { return undoManager; }

    // ---- Morph and modulation ------------------------------------------
    simulacra::MorphEngine& getMorphEngine() noexcept { return morph; }
    const simulacra::MorphEngine& getMorphEngine() const noexcept { return morph; }
    const simulacra::ModulationEngine& getModulationEngine() const noexcept { return modulation; }

    void setMorphAssignment (int axis, simulacra::ModDestination destination, float depth);
    simulacra::ModDestination getMorphDestination (int axis) const;
    float getMorphDepth (int axis) const;

    void setModSlot (int slot, simulacra::ModulationEngine::Source source,
                     simulacra::ModDestination destination, float depth);
    simulacra::ModulationEngine::Slot getModSlot (int slot) const;

    void processChain (int index, juce::AudioBuffer<float>& input, juce::AudioBuffer<float>& output);
    static int factorForIndex (int index) noexcept;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void cacheParameterPointers();
    void updateFromParameters (int numSamples);
    void applyFactoryPreset (int index);
    void setParameterValue (const juce::String& id, float value);
    void rebuildOversamplers();
    void applyMorphAndModulation (simulacra::GlobalParameters& global,
                                  std::array<simulacra::BandParameters, simulacra::maxBands>& bands);

    void readRawParameters (simulacra::GlobalParameters& global,
                            std::array<simulacra::BandParameters, simulacra::maxBands>& bands) const;
    simulacra::SceneSnapshot captureSnapshot() const;
    void applySnapshot (const simulacra::SceneSnapshot& snapshot);
    static void blendSnapshots (const simulacra::SceneSnapshot& a,
                                const simulacra::SceneSnapshot& b,
                                float blend,
                                simulacra::GlobalParameters& global,
                                std::array<simulacra::BandParameters, simulacra::maxBands>& bands);
    static void blendFourSnapshots (const simulacra::SceneSnapshot& a,
                                    const simulacra::SceneSnapshot& b,
                                    const simulacra::SceneSnapshot& c,
                                    const simulacra::SceneSnapshot& d,
                                    float x, float y,
                                    simulacra::GlobalParameters& global,
                                    std::array<simulacra::BandParameters, simulacra::maxBands>& bands);
    static juce::ValueTree snapshotToTree (const simulacra::SceneSnapshot& snapshot);
    static simulacra::SceneSnapshot snapshotFromTree (const juce::ValueTree& tree);

    struct BandPointers
    {
        std::atomic<float>* on = nullptr;
        std::atomic<float>* gain = nullptr;
        std::atomic<float>* reconstruct = nullptr;
        std::atomic<float>* partials = nullptr;
        std::atomic<float>* shift = nullptr;
        std::atomic<float>* transpose = nullptr;
        std::atomic<float>* fine = nullptr;
        std::atomic<float>* phase = nullptr;
        std::atomic<float>* smooth = nullptr;
        std::atomic<float>* decay = nullptr;
        std::atomic<float>* freeze = nullptr;
        std::atomic<float>* residual = nullptr;
        std::atomic<float>* texture = nullptr;
        std::atomic<float>* width = nullptr;
        std::atomic<float>* mix = nullptr;
        std::atomic<float>* mute = nullptr;
        std::atomic<float>* mod = nullptr;
        std::atomic<float>* fold = nullptr;
        std::atomic<float>* sub = nullptr;
        std::atomic<float>* harm = nullptr;
        std::atomic<float>* gate = nullptr;
        std::atomic<float>* quantise = nullptr;
    };

    std::atomic<float>* bandsParam = nullptr;
    std::atomic<float>* fftParam = nullptr;
    std::atomic<float>* overlapParam = nullptr;
    std::atomic<float>* analysisParam = nullptr;
    std::atomic<float>* windowParam = nullptr;
    std::atomic<float>* reconstructParam = nullptr;
    std::atomic<float>* mixParam = nullptr;
    std::atomic<float>* outputParam = nullptr;
    std::atomic<float>* qualityParam = nullptr;
    std::atomic<float>* oversamplingParam = nullptr;
    std::atomic<float>* stereoParam = nullptr;
    std::atomic<float>* bypassParam = nullptr;
    std::atomic<float>* slopeParam = nullptr;
    std::atomic<float>* crossoverParams[simulacra::maxCrossoverBoundaries] {};
    std::atomic<float>* morphXParam = nullptr;
    std::atomic<float>* morphYParam = nullptr;
    std::atomic<float>* macroParams[4] {};
    std::atomic<float>* lfoRateParam = nullptr;
    std::atomic<float>* lfoShapeParam = nullptr;
    std::atomic<float>* lfoSyncParam = nullptr;
    std::atomic<float>* lfoDivisionParam = nullptr;

    std::array<BandPointers, simulacra::maxBands> bandPointers;

    std::array<std::unique_ptr<simulacra::SpectralEngine>, 3> engines;
    std::array<juce::AudioBuffer<float>, 3> chainOutputs;
    simulacra::MorphEngine morph;
    simulacra::ModulationEngine modulation;

    juce::UndoManager undoManager;
    juce::StringArray presetNames;
    juce::String currentPresetName { "INIT - PURE REPLICA" };
    int currentProgram = 0;

    std::array<juce::ValueTree, 2> abStates;
    int abSlot = 0;

    std::array<juce::String, simulacra::maxBands> bandNames;

    mutable juce::SpinLock sceneLock;
    std::array<simulacra::SceneSnapshot, 4> storedScenes;
    std::array<std::atomic<bool>, 4> sceneStored {};
    simulacra::SceneSnapshot audioSceneA;
    simulacra::SceneSnapshot audioSceneB;
    simulacra::SceneSnapshot audioSceneC;
    simulacra::SceneSnapshot audioSceneD;
    bool audioSceneValid = false;
    std::atomic<int> sceneMorphA { 0 };
    std::atomic<int> sceneMorphB { 1 };
    std::atomic<float> sceneBlend { 0.0f };
    std::atomic<bool> sceneMorphEnabled { false };
    std::atomic<bool> scenePadEnabled { false };

    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 3> oversamplers;
    int activeOversampling = 1;
    int previousOversampling = -1;
    float oversamplingFade = 1.0f;

    juce::AudioBuffer<float> stereoScratch;

    double currentSampleRate = 48000.0;
    int currentBlockSize = 512;

    std::atomic<int> activeBands { 4 };
    std::atomic<float> inputPeak { 0.0f };
    std::atomic<float> outputPeak { 0.0f };
    std::atomic<float> cpuLoad { 0.0f };
    std::atomic<int> activePartials { 0 };
    std::atomic<int> renderedOscillators { 0 };
    std::array<std::atomic<bool>, simulacra::maxBands> bandSolo {};
    float envelopeFollower = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SimulacraAudioProcessor)
};
