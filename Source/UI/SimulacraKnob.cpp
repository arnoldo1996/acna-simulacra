#include "SimulacraKnob.h"

namespace simulacra
{

SimulacraKnob::SimulacraKnob (juce::AudioProcessorValueTreeState& state,
                              const juce::String& parameterID,
                              const juce::String& displayName,
                              juce::Colour accentColour,
                              float diameter)
    : name (displayName), accent (accentColour), knobDiameter (diameter){
    slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                juce::MathConstants<float>::pi * 2.75f, true);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    addAndMakeVisible (slider);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        state, parameterID, slider);

    if (auto* parameter = state.getParameter (parameterID))
        unit = parameter->getLabel();

    slider.onValueChange = [this] { repaint(); };
    setInterceptsMouseClicks (false, true);
}

void SimulacraKnob::resized()
{
    auto bounds = getLocalBounds();
    const int knobHeight = juce::jmin (bounds.getHeight() - 26, (int) knobDiameter + 12);
    slider.setBounds (bounds.removeFromTop (knobHeight).withSizeKeepingCentre (
        juce::jmin (bounds.getWidth(), (int) knobDiameter + 12), knobHeight));
}

void SimulacraKnob::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds();
    bounds.removeFromTop (juce::jmin (bounds.getHeight() - 26, (int) knobDiameter + 12));

    auto valueText = slider.getTextFromValue (slider.getValue());

    if (unit.isNotEmpty() && ! valueText.containsIgnoreCase (unit))
        valueText += (unit == "%" || unit == "deg") ? unit : " " + unit;

    g.setFont (theme::mono (8.5f, true));
    g.setColour (theme::muted.withAlpha (0.95f));
    g.drawText (name, bounds.removeFromTop (12), juce::Justification::centred);

    g.setFont (theme::mono (8.0f));
    g.setColour (accent.withAlpha (0.95f));
    g.drawText (valueText, bounds, juce::Justification::centredTop);

    juce::ignoreUnused (bounds);
}

} // namespace simulacra
