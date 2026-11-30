#include "EngineView.h"

#include "BandColours.h"
#include "PluginProcessor.h"

namespace simulacra
{

namespace
{
    void styleCombo (juce::ComboBox& box)
    {
        box.setJustificationType (juce::Justification::centredLeft);
    }

    void drawReadout (juce::Graphics& g, juce::Rectangle<float> area,
                      const juce::String& label, const juce::String& value,
                      juce::Colour colour)
    {
        g.setFont (theme::mono (8.0f, true));
        g.setColour (theme::muted);
        g.drawText (label, area.removeFromTop (12.0f), juce::Justification::centredLeft);

        g.setFont (theme::mono (11.0f, true));
        g.setColour (colour);
        g.drawText (value, area.removeFromTop (16.0f), juce::Justification::centredLeft);
    }
}

//==============================================================================
BandPanel::BandPanel (SimulacraAudioProcessor& p, int bandIndex)
    : processor (p), band (bandIndex)
{
    const auto colour = bandColour (band);

    const char* ids[] { "reconstruct", "partials", "shift", "transpose", "fine", "phase",
                        "smooth", "decay", "residual", "texture", "width", "mix", "gain",
                        "mod", "fold", "sub", "harm", "gate", "quantise" };
    const char* names[] { "RECONSTRUCT", "PARTIALS", "SHIFT", "TRANSPOSE", "FINE", "PHASE",
                          "SMOOTH", "DECAY", "RESIDUAL", "TEXTURE", "WIDTH", "MIX", "GAIN",
                          "MOD DEPTH", "FOLD", "SUB", "HARM", "GATE", "QUANTISE" };

    for (int i = 0; i < 19; ++i)
    {
        const auto id = params::bandId (band, ids[i]);
        knobs[(size_t) i] = std::make_unique<SimulacraKnob> (processor.parameters, id, names[i],
                                                             i >= 10 ? theme::green : colour);
        addAndMakeVisible (*knobs[(size_t) i]);
    }

    nameEditor.setText (processor.getBandName (band), false);
    nameEditor.setFont (theme::mono (10.0f, true));
    nameEditor.setColour (juce::TextEditor::backgroundColourId, theme::panelDeep);
    nameEditor.setColour (juce::TextEditor::outlineColourId, theme::edge);
    nameEditor.setColour (juce::TextEditor::focusedOutlineColourId, colour);
    nameEditor.setColour (juce::TextEditor::textColourId, colour);
    nameEditor.setJustification (juce::Justification::centredLeft);
    nameEditor.setSelectAllWhenFocused (true);
    nameEditor.onReturnKey = [this]
    {
        processor.setBandName (band, nameEditor.getText());
        nameEditor.setText (processor.getBandName (band), false);
        nameEditor.giveAwayKeyboardFocus();
    };
    nameEditor.onFocusLost = [this]
    {
        processor.setBandName (band, nameEditor.getText());
        nameEditor.setText (processor.getBandName (band), false);
    };
    addAndMakeVisible (nameEditor);

    freezeBox.addItemList ({ "FREEZE OFF", "CAPTURE", "HOLD" }, 1);
    styleCombo (freezeBox);
    addAndMakeVisible (freezeBox);
    freezeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.parameters, params::bandId (band, "freeze"), freezeBox);

    enableButton.setClickingTogglesState (true);
    addAndMakeVisible (enableButton);
    enableAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor.parameters, params::bandId (band, "on"), enableButton);

    muteButton.setClickingTogglesState (true);
    addAndMakeVisible (muteButton);
    muteAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor.parameters, params::bandId (band, "mute"), muteButton);

    soloButton.setClickingTogglesState (true);
    soloButton.onClick = [this]
    {
        processor.toggleBandSolo (band);
        refresh();
    };
    addAndMakeVisible (soloButton);
}

void BandPanel::resized()
{
    auto bounds = getLocalBounds().reduced (8, 34);

    auto headerRow = bounds.removeFromTop (26);
    enableButton.setBounds (headerRow.removeFromLeft (42).reduced (1));
    headerRow.removeFromLeft (5);
    muteButton.setBounds (headerRow.removeFromLeft (48).reduced (1));
    headerRow.removeFromLeft (5);
    soloButton.setBounds (headerRow.removeFromLeft (48).reduced (1));
    headerRow.removeFromLeft (8);
    freezeBox.setBounds (headerRow.removeFromLeft (130).reduced (1, 0));
    headerRow.removeFromLeft (8);
    nameEditor.setBounds (headerRow.removeFromRight (170).reduced (0, 1));

    bounds.removeFromTop (8);

    const int columns = 5;
    const int rows = 4;
    const int cellWidth = bounds.getWidth() / columns;
    const int cellHeight = bounds.getHeight() / rows;
    const int knobHeight = juce::jmin (cellHeight, 104);

    for (int i = 0; i < 19; ++i)
    {
        const int column = i % columns;
        const int row = i / columns;
        knobs[(size_t) i]->setBounds (bounds.getX() + column * cellWidth,
                                      bounds.getY() + row * cellHeight,
                                      cellWidth, knobHeight);
    }
}

void BandPanel::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    const auto colour = bandColour (band);

    theme::drawPanel (g, bounds, colour,
                      "BAND " + juce::String (band + 1),
                      juce::String (band + 1).paddedLeft ('0', 2));

    g.setFont (theme::mono (8.0f));
    g.setColour (theme::muted);
    g.drawText ("NAME", bounds.reduced (12.0f, 8.0f).removeFromTop (16.0f),
                juce::Justification::centredRight);

    juce::ignoreUnused (processor);
}

void BandPanel::refresh()
{
    soloButton.setToggleState (processor.isBandSoloed (band), juce::dontSendNotification);
    soloButton.setColour (juce::TextButton::buttonOnColourId, bandColour (band));

    if (! nameEditor.hasKeyboardFocus (false))
        nameEditor.setText (processor.getBandName (band), false);

    for (auto& knob : knobs)
        knob->repaint();
}

//==============================================================================
AnalysisPanel::AnalysisPanel (SimulacraAudioProcessor& p)
    : processor (p)
{
    addChoice (bandsBox, params::bands, "ACTIVE BANDS", { "2", "3", "4", "5", "6" });
    addChoice (fftBox, params::fftSize, "FFT SIZE", { "1024", "2048", "4096", "8192" });
    addChoice (overlapBox, params::overlap, "OVERLAP", { "2x", "4x", "8x" });
    addChoice (modeBox, params::analysisMode, "ANALYSIS MODE", { "PEAK", "BIN", "HYBRID" });
    addChoice (windowBox, params::windowType, "WINDOW", { "HANN", "BLACKMAN-HARRIS", "KAISER" });
    addChoice (slopeBox, params::crossoverSlope, "CROSSOVER SLOPE", { "12 dB/oct", "24 dB/oct", "36 dB/oct", "48 dB/oct" });
    addChoice (qualityBox, params::quality, "QUALITY", { "ECO", "NORMAL", "HIGH" });

    for (auto& label : choiceLabels)
    {
        label.setFont (theme::mono (8.0f, true));
        label.setColour (juce::Label::textColourId, theme::muted);
        addAndMakeVisible (label);
    }
}

void AnalysisPanel::addChoice (juce::ComboBox& box, const juce::String& parameterID,
                               const juce::String& label, const juce::StringArray& choices)
{
    styleCombo (box);
    box.addItemList (choices, 1);
    addAndMakeVisible (box);

    if (comboCount < (int) choiceLabels.size())
        choiceLabels[(size_t) comboCount].setText (label, juce::dontSendNotification);

    attachments[(size_t) comboCount] = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.parameters, parameterID, box);

    ++comboCount;
}

void AnalysisPanel::resized()
{
    auto bounds = getLocalBounds().reduced (12, 30);

    auto place = [&bounds] (juce::ComboBox& box, juce::Label& label)
    {
        label.setBounds (bounds.removeFromTop (12));
        box.setBounds (bounds.removeFromTop (23));
        bounds.removeFromTop (12);
    };

    place (bandsBox, choiceLabels[0]);
    place (fftBox, choiceLabels[1]);
    place (overlapBox, choiceLabels[2]);
    place (modeBox, choiceLabels[3]);
    place (windowBox, choiceLabels[4]);
    place (slopeBox, choiceLabels[5]);
    place (qualityBox, choiceLabels[6]);
}

void AnalysisPanel::paint (juce::Graphics& g)
{
    theme::drawPanel (g, getLocalBounds().toFloat(), theme::accent, "ANALYSIS", "01");

    auto area = getLocalBounds().toFloat().reduced (12.0f, 30.0f);
    area.removeFromTop (7 * 47.0f + 6.0f);

    const char* labels[] { "ACTIVE BANDS", "PARTIALS", "OSCILLATORS", "LATENCY" };
    const juce::String values[] {
        juce::String (processor.getNumActiveBands()),
        juce::String (processor.getActivePartialCount()) + " TRACKED",
        juce::String (processor.getRenderedOscillatorCount()),
        juce::String (processor.getLatencyMilliseconds(), 1) + " ms"
    };

    for (int i = 0; i < 4; ++i)
        drawReadout (g, area.removeFromTop (32.0f), labels[i], values[i],
                     i == 2 ? theme::green : theme::text);

    juce::ignoreUnused (processor);
}

void AnalysisPanel::refresh()
{
    repaint();
}

//==============================================================================
EngineView::EngineView (SimulacraAudioProcessor& p)
    : processor (p), analysisPanel (p)
{
    for (int b = 0; b < maxBands; ++b)
    {
        bandPanels[(size_t) b] = std::make_unique<BandPanel> (processor, b);
        addChildComponent (*bandPanels[(size_t) b]);

        auto& tab = bandTabs[(size_t) b];
        tab.setClickingTogglesState (true);
        tab.onClick = [this, b] { setSelectedBand (b); };
        addAndMakeVisible (tab);
    }

    addAndMakeVisible (analysisPanel);

    setSelectedBand (0);
    updateTabs();
    startTimerHz (10);
    timerCallback();
}

void EngineView::setSelectedBand (int band)
{
    selectedBand = juce::jlimit (0, maxBands - 1, band);

    for (int b = 0; b < maxBands; ++b)
    {
        bandPanels[(size_t) b]->setVisible (b == selectedBand);
        bandTabs[(size_t) b].setToggleState (b == selectedBand, juce::dontSendNotification);
    }

    resized();
    repaint();
}

void EngineView::resized()
{
    auto bounds = getLocalBounds();

    auto tabs = bounds.removeFromTop (48).reduced (4, 4);
    const int bands = juce::jlimit (2, 6, processor.getNumActiveBands());
    const int tabWidth = tabs.getWidth() / bands;

    for (int b = 0; b < maxBands; ++b)
    {
        const bool visible = b < bands;
        bandTabs[(size_t) b].setVisible (visible);

        if (visible)
            bandTabs[(size_t) b].setBounds (tabs.removeFromLeft (tabWidth).reduced (3, 0));
        else
            bandTabs[(size_t) b].setBounds ({});
    }

    auto analysisArea = bounds.removeFromRight (296).reduced (4);
    analysisPanel.setBounds (analysisArea);

    for (auto& panel : bandPanels)
        panel->setBounds (bounds.reduced (4));
}

void EngineView::paint (juce::Graphics& g)
{
    juce::ignoreUnused (g);
}

void EngineView::timerCallback()
{
    updateTabs();
    bandPanels[(size_t) selectedBand]->refresh();
    analysisPanel.refresh();
}

void EngineView::updateTabs()
{
    const int bands = juce::jlimit (2, 6, processor.getNumActiveBands());

    for (int b = 0; b < maxBands; ++b)
    {
        auto& tab = bandTabs[(size_t) b];
        tab.setVisible (b < bands);
        tab.setButtonText (juce::String (b + 1).paddedLeft ('0', 2) + "  " + processor.getBandName (b));
        tab.setColour (juce::TextButton::buttonOnColourId, bandColour (b).withAlpha (0.22f));
        tab.setColour (juce::TextButton::textColourOnId, bandColour (b));
        tab.setColour (juce::TextButton::textColourOffId, theme::muted);
    }

    if (selectedBand >= bands)
        setSelectedBand (bands - 1);

    resized();
}

} // namespace simulacra
