#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "ModulationEngine.h"
#include "SimulacraKnob.h"
#include "SimulacraTheme.h"

#include <array>

class SimulacraAudioProcessor;

namespace simulacra
{

class MorphPad : public juce::Component
{
public:
    explicit MorphPad (SimulacraAudioProcessor& processor);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> padArea() const;
    void setPosition (juce::Point<float> position);

    SimulacraAudioProcessor& processor;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MorphPad)
};

class MorphView : public juce::Component,
                  private juce::Timer
{
public:
    explicit MorphView (SimulacraAudioProcessor& processor);
    ~MorphView() override = default;

    void resized() override;
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    SimulacraAudioProcessor& processor;

    MorphPad pad;

    std::array<juce::TextButton, 4> sceneButtons;
    std::array<juce::TextButton, 4> sceneStoreButtons;
    std::array<std::unique_ptr<SimulacraKnob>, 4> macroKnobs;

    juce::ComboBox sceneMorphA;
    juce::ComboBox sceneMorphB;
    juce::Slider sceneMorphAmount;
    juce::TextButton sceneMorphEnable { "MORPH" };
    juce::TextButton scenePadEnable { "SCENE PAD" };

    juce::Slider lfoRateSlider;
    juce::ComboBox lfoShapeBox;
    juce::ComboBox lfoDivisionBox;
    juce::TextButton lfoSyncButton { "SYNC" };

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> lfoRateAttachment;

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> lfoShapeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> lfoDivisionAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> lfoSyncAttachment;

    juce::ComboBox axisDestination[2];
    juce::Slider axisDepth[2];
    juce::Label axisLabels[2];

    struct ModRow
    {
        juce::ComboBox source;
        juce::ComboBox destination;
        juce::Slider depth;
    };

    std::array<ModRow, 8> modRows;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MorphView)
};

} // namespace simulacra
