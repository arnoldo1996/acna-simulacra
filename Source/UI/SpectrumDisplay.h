#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "SimulacraTypes.h"

#include <array>
#include <vector>

class SimulacraAudioProcessor;

namespace simulacra
{

/**
    Live spectrum, band regions and draggable crossover network.
*/
class SpectrumDisplay : public juce::Component
{
public:
    explicit SpectrumDisplay (SimulacraAudioProcessor& processor);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> plotArea() const;
    float frequencyAtX (float x) const;
    float xForFrequency (float frequency) const;

    SimulacraAudioProcessor& processor;

    std::array<float, 256> spectrum {};
    std::array<juce::Rectangle<float>, maxBands> soloRects {};
    std::array<juce::Rectangle<float>, maxBands> muteRects {};
    std::array<juce::Rectangle<float>, maxBands> bandRects {};

    int dragBoundary = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpectrumDisplay)
};

} // namespace simulacra
