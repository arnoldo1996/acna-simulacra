#include "PluginEditor.h"

#include "PluginProcessor.h"

namespace
{
    using simulacra::SimulacraLookAndFeel;
}

SimulacraAudioProcessorEditor::SimulacraAudioProcessorEditor (SimulacraAudioProcessor& processor)
    : AudioProcessorEditor (&processor),
      main (processor)
{
    setLookAndFeel (&lookAndFeel);
    addAndMakeVisible (main);

    setSize (1220, 840);
    setResizable (true, true);
    setResizeLimits (1180, 780, 1920, 1280);
}

SimulacraAudioProcessorEditor::~SimulacraAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
}

bool SimulacraAudioProcessorEditor::keyPressed (const juce::KeyPress& key)
{
    if (acna::brandtheme::handleThemeKey (key))
    {
        repaint();
        return true;
    }
    return false;
}

void SimulacraAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (simulacra::theme::background);
}

void SimulacraAudioProcessorEditor::resized()
{
    main.setBounds (getLocalBounds());
}

void SimulacraAudioProcessorEditor::showView (int view)
{
    main.showView (view);
}

