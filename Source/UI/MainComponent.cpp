#include "MainComponent.h"

#include "BandColours.h"
#include "PluginProcessor.h"

namespace simulacra
{

MainComponent::MainComponent (SimulacraAudioProcessor& p)
    : processor (p),
      header (p),
      spectrumDisplay (p),
      engineView (p),
      morphView (p),
      outputBar (p)
{
    addAndMakeVisible (header);
    addChildComponent (spectrumDisplay);
    addChildComponent (engineView);
    addChildComponent (morphView);
    addAndMakeVisible (outputBar);

    header.onViewChanged = [this] (int view) { showView (view); };

    for (int b = 0; b < maxBands; ++b)
    {
        auto& button = bandButtons[(size_t) b];
        button.setClickingTogglesState (false);
        button.onClick = [this, b]
        {
            engineView.setSelectedBand (b);
            showView (1);
            header.setActiveView (1);
        };
        addChildComponent (button);
    }

    showView (0);
    updateBandButtons();
    startTimerHz (24);
}

void MainComponent::showView (int view)
{
    activeView = juce::jlimit (0, 2, view);

    spectrumDisplay.setVisible (activeView == 0);
    engineView.setVisible (activeView == 1);
    morphView.setVisible (activeView == 2);

    header.setActiveView (activeView);
    updateBandButtons();

    resized();
    repaint();
}

void MainComponent::paint (juce::Graphics& g)
{
    theme::drawBackground (g, getLocalBounds().toFloat());
}

void MainComponent::resized()
{
    auto bounds = getLocalBounds();

    header.setBounds (bounds.removeFromTop (78));
    outputBar.setBounds (bounds.removeFromBottom (86));

    auto content = bounds.reduced (10, 8);

    if (activeView == 0)
    {
        auto footer = content.removeFromBottom (44);
        content.removeFromBottom (8);

        spectrumDisplay.setBounds (content);

        const int width = footer.getWidth() / maxBands;

        for (int b = 0; b < maxBands; ++b)
            bandButtons[(size_t) b].setBounds (footer.removeFromLeft (width).reduced (3, 4));
    }
    else if (activeView == 1)
    {
        engineView.setBounds (content);
    }
    else
    {
        morphView.setBounds (content);
    }
}

void MainComponent::timerCallback()
{
    if (activeView == 0)
    {
        spectrumDisplay.repaint();
        updateBandButtons();
    }
}

void MainComponent::updateBandButtons()
{
    const int bands = juce::jlimit (2, 6, processor.getNumActiveBands());

    for (int b = 0; b < maxBands; ++b)
    {
        auto& button = bandButtons[(size_t) b];
        const bool visible = activeView == 0 && b < bands;
        button.setVisible (visible);

        if (visible)
        {
            const auto partials = (int) std::round (
                processor.parameters.getRawParameterValue (params::bandId (b, "partials"))->load());

            button.setButtonText (juce::String (b + 1).paddedLeft ('0', 2) + "  "
                                  + processor.getBandName (b) + "   |   "
                                  + juce::String (partials) + " PARTIALS");

            button.setColour (juce::TextButton::buttonColourId, theme::panelDeep);
            button.setColour (juce::TextButton::textColourOffId, bandColour (b));
        }
    }
}

} // namespace simulacra
