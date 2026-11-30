#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "SimulacraTheme.h"

namespace simulacra
{

/** Labelled rotary control bound to an APVTS parameter. */
class SimulacraKnob : public juce::Component
{
public:
    SimulacraKnob (juce::AudioProcessorValueTreeState& state,
                   const juce::String& parameterID,
                   const juce::String& displayName,
                   juce::Colour accentColour,
                   float diameter = 62.0f);

    void resized() override;
    void paint (juce::Graphics&) override;

    juce::Slider& getSlider() noexcept { return slider; }

private:
    juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    juce::String name;
    juce::String unit;
    juce::Colour accent;
    float knobDiameter = 52.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SimulacraKnob)
};

} // namespace simulacra
