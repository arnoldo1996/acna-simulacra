#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "EngineView.h"
#include "HeaderBar.h"
#include "MorphView.h"
#include "OutputBar.h"
#include "SpectrumDisplay.h"

#include <array>

class SimulacraAudioProcessor;

namespace simulacra
{

class MainComponent : public juce::Component,
                      private juce::Timer
{
public:
    explicit MainComponent (SimulacraAudioProcessor& processor);
    ~MainComponent() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

    void showView (int view);

private:
    void timerCallback() override;
    void updateBandButtons();

    SimulacraAudioProcessor& processor;

    HeaderBar header;
    SpectrumDisplay spectrumDisplay;
    EngineView engineView;
    MorphView morphView;
    OutputBar outputBar;

    std::array<juce::TextButton, maxBands> bandButtons;
    int activeView = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};

} // namespace simulacra
