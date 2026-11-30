#include "HeaderBar.h"

#include "PluginProcessor.h"
#include "SimulacraTheme.h"

namespace simulacra
{

HeaderBar::HeaderBar (SimulacraAudioProcessor& p)
    : processor (p)
{
    previousButton.onClick = [this] { processor.nextPreset (-1); };
    nextButton.onClick = [this] { processor.nextPreset (1); };
    previousButton.setButtonText ("<");
    nextButton.setButtonText (">");
    addAndMakeVisible (previousButton);
    addAndMakeVisible (nextButton);

    for (int i = 0; i < processor.getFactoryPresetNames().size(); ++i)
        presetBox.addItem (processor.getFactoryPresetNames()[i], i + 1);

    presetBox.setSelectedId (processor.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.setJustificationType (juce::Justification::centredLeft);
    presetBox.onChange = [this]
    {
        if (presetBox.getSelectedId() > 0)
            processor.loadFactoryPreset (presetBox.getSelectedId() - 1);
    };
    addAndMakeVisible (presetBox);

    abButton.onClick = [this] { processor.toggleAB(); };
    addAndMakeVisible (abButton);

    undoButton.onClick = [this] { processor.getUndoManager().undo(); };
    redoButton.onClick = [this] { processor.getUndoManager().redo(); };
    addAndMakeVisible (undoButton);
    addAndMakeVisible (redoButton);

    const char* viewNames[] { "01 SPECTRAL", "02 ENGINE", "03 MORPH" };

    for (int i = 0; i < 3; ++i)
    {
        auto& button = viewButtons[(size_t) i];
        button.setButtonText (viewNames[i]);
        button.setClickingTogglesState (true);
        button.setRadioGroupId (5010);
        button.onClick = [this, i]
        {
            setActiveView (i);
            if (onViewChanged != nullptr)
                onViewChanged (i);
        };
        addAndMakeVisible (button);
    }

    qualityBox.addItemList ({ "ECO", "NORMAL", "HIGH" }, 1);
    oversamplingBox.addItemList ({ "1x", "2x", "4x" }, 1);
    qualityBox.setJustificationType (juce::Justification::centredLeft);
    oversamplingBox.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (qualityBox);
    addAndMakeVisible (oversamplingBox);

    qualityAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.parameters, params::quality, qualityBox);
    oversamplingAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.parameters, params::oversampling, oversamplingBox);

    bypassButton.setClickingTogglesState (true);
    bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor.parameters, params::bypass, bypassButton);
    addAndMakeVisible (bypassButton);

    setActiveView (0);
    startTimerHz (6);
    timerCallback();
}

void HeaderBar::setActiveView (int view)
{
    activeView = juce::jlimit (0, 2, view);

    for (int i = 0; i < 3; ++i)
        viewButtons[(size_t) i].setToggleState (i == activeView, juce::dontSendNotification);

    repaint();
}

void HeaderBar::resized()
{
    const int rowY = 22;
    const int rowH = 27;

    previousButton.setBounds (266, rowY, 22, rowH);
    nextButton.setBounds (290, rowY, 22, rowH);
    presetBox.setBounds (318, rowY, 196, rowH);
    abButton.setBounds (522, rowY, 38, rowH);
    undoButton.setBounds (566, rowY, 46, rowH);
    redoButton.setBounds (616, rowY, 46, rowH);

    const int viewWidth = 82;
    const int bypassX = getWidth() - 10 - 66;
    const int oversamplingX = bypassX - 6 - 62;
    const int qualityX = oversamplingX - 6 - 84;
    const int viewStart = qualityX - 10 - viewWidth * 3;

    for (int i = 0; i < 3; ++i)
        viewButtons[(size_t) i].setBounds (viewStart + i * viewWidth, rowY, viewWidth - 4, rowH);

    qualityBox.setBounds (qualityX, rowY, 84, rowH);
    oversamplingBox.setBounds (oversamplingX, rowY, 62, rowH);
    bypassButton.setBounds (bypassX, rowY, 66, rowH);
}

void HeaderBar::paint (juce::Graphics& g)
{
    using namespace theme;

    juce::ColourGradient gradient (panelTop, 0.0f, 0.0f, background, 0.0f, (float) getHeight(), false);
    g.setGradientFill (gradient);
    g.fillAll();

    g.setColour (edge);
    g.drawHorizontalLine (getHeight() - 1, 0.0f, (float) getWidth());

    const auto logoArea = juce::Rectangle<float> (14.0f, 16.0f, 34.0f, 42.0f);
    theme::drawLogo (g, logoArea, accent);

    g.setFont (theme::sans (23.0f, true));
    g.setColour (text);
    g.drawText ("SIMULACRA", juce::Rectangle<float> (58.0f, 12.0f, 240.0f, 26.0f),
                juce::Justification::centredLeft, false);

    g.setFont (theme::mono (8.0f, true));
    g.setColour (accent);
    g.drawText ("ACNA AUDIO", juce::Rectangle<float> (59.0f, 36.0f, 120.0f, 12.0f),
                juce::Justification::centredLeft, false);
    g.setColour (muted);
    g.drawText ("SPECTRAL IDENTITY ENGINE  /  V0.3", juce::Rectangle<float> (133.0f, 36.0f, 220.0f, 12.0f),
                juce::Justification::centredLeft, false);

    g.setFont (theme::mono (7.5f));
    g.setColour (faint);
    g.drawText ("PRESET", juce::Rectangle<float> (318.0f, 10.0f, 80.0f, 10.0f),
                juce::Justification::centredLeft);
    g.drawText ("COMPARE", juce::Rectangle<float> ((float) abButton.getX(), 9.0f, 60.0f, 10.0f),
                juce::Justification::centredLeft);

    g.setFont (theme::mono (7.5f, true));
    g.setColour (green);
    g.drawText ("ENGINE READY", juce::Rectangle<float> (274.0f, 56.0f, 120.0f, 12.0f),
                juce::Justification::centredLeft);

    g.setColour (green.withAlpha (0.85f));
    g.fillEllipse (264.0f, 59.0f, 4.0f, 4.0f);

    g.setColour (faint);
    g.setFont (theme::mono (7.0f));
    g.drawText ("QUALITY", juce::Rectangle<float> ((float) qualityBox.getX(), 10.0f, 60.0f, 10.0f),
                juce::Justification::centredLeft);
    g.drawText ("OS", juce::Rectangle<float> ((float) oversamplingBox.getX(), 10.0f, 30.0f, 10.0f),
                juce::Justification::centredLeft);

    juce::ignoreUnused (activeView);
}

void HeaderBar::timerCallback()
{
    if (lastProgram != processor.getCurrentProgram())
    {
        lastProgram = processor.getCurrentProgram();
        presetBox.setSelectedId (lastProgram + 1, juce::dontSendNotification);
    }

    abButton.setButtonText (processor.getABSlot() == 0 ? "A" : "B");
    repaint();
}

} // namespace simulacra
