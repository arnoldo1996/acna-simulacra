#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "SimulacraKnob.h"

class SimulacraAudioProcessor;

namespace simulacra
{

class LevelMeter : public juce::Component
{
public:
    void setLevel (float newLevel);
    void paint (juce::Graphics&) override;

private:
    float level = 0.0f;
    float peak = 0.0f;
};

class OutputBar : public juce::Component,
                  private juce::Timer
{
public:
    explicit OutputBar (SimulacraAudioProcessor& processor);

    void resized() override;
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    SimulacraAudioProcessor& processor;

    LevelMeter inputMeter;
    LevelMeter outputMeter;

    std::unique_ptr<SimulacraKnob> mixKnob;
    std::unique_ptr<SimulacraKnob> gainKnob;

    juce::ComboBox stereoBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> stereoAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OutputBar)
};

} // namespace simulacra
