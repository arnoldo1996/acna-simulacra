#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "UI/MainComponent.h"
#include "UI/SimulacraLookAndFeel.h"

class SimulacraAudioProcessor;

class SimulacraAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit SimulacraAudioProcessorEditor (SimulacraAudioProcessor& processor);
    ~SimulacraAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    void showView (int view);

private:
    simulacra::SimulacraLookAndFeel lookAndFeel;
    simulacra::MainComponent main;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SimulacraAudioProcessorEditor)
};
