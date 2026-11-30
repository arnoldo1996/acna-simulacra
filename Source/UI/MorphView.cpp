#include "MorphView.h"

#include "PluginProcessor.h"

namespace simulacra
{

namespace
{
    void populateDestinations (juce::ComboBox& box)
    {
        for (int i = 0; i < numModDestinations; ++i)
            box.addItem (modDestinationName ((ModDestination) i), i + 1);
    }

    void populateSources (juce::ComboBox& box)
    {
        for (int i = 0; i < (int) ModulationEngine::Source::count; ++i)
            box.addItem (ModulationEngine::sourceName ((ModulationEngine::Source) i), i + 1);
    }

    void styleSmallCombo (juce::ComboBox& box)
    {
        box.setJustificationType (juce::Justification::centredLeft);
    }
}

//==============================================================================
MorphPad::MorphPad (SimulacraAudioProcessor& p)
    : processor (p)
{
}

juce::Rectangle<float> MorphPad::padArea() const
{
    return getLocalBounds().toFloat().reduced (14.0f, 24.0f);
}

void MorphPad::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    theme::drawPanel (g, bounds, theme::green, "MORPH MATRIX", "02");

    const auto pad = padArea();

    juce::ColourGradient gradient (theme::panelDeep, pad.getX(), pad.getY(),
                                   theme::backgroundLow, pad.getRight(), pad.getBottom(), false);
    g.setGradientFill (gradient);
    g.fillRoundedRectangle (pad, 6.0f);
    g.setColour (theme::edge);
    g.drawRoundedRectangle (pad.reduced (0.5f), 6.0f, 1.0f);

    for (int i = 1; i < 8; ++i)
    {
        const float t = (float) i / 8.0f;
        g.setColour (theme::edge.withAlpha (0.5f));
        g.drawVerticalLine ((int) (pad.getX() + t * pad.getWidth()), pad.getY(), pad.getBottom());
        g.drawHorizontalLine ((int) (pad.getY() + t * pad.getHeight()), pad.getX(), pad.getRight());
    }

    g.setColour (theme::green.withAlpha (0.18f));
    g.drawLine (pad.getX(), pad.getBottom(), pad.getRight(), pad.getY(), 1.0f);
    g.drawLine (pad.getX(), pad.getY(), pad.getRight(), pad.getBottom(), 1.0f);

    const float x = processor.parameters.getRawParameterValue (params::morphX)->load();
    const float y = processor.parameters.getRawParameterValue (params::morphY)->load();

    const juce::Point<float> puck (pad.getX() + x * pad.getWidth(),
                                   pad.getBottom() - y * pad.getHeight());

    g.setColour (theme::accent.withAlpha (0.35f));
    g.drawLine (pad.getX(), puck.y, pad.getRight(), puck.y, 1.0f);
    g.drawLine (puck.x, pad.getY(), puck.x, pad.getBottom(), 1.0f);

    const float radius = 11.0f;
    g.setColour (theme::background.withAlpha (0.6f));
    g.fillEllipse (juce::Rectangle<float> (radius * 2.4f, radius * 2.4f).withCentre (puck));
    g.setColour (theme::accent);
    g.drawEllipse (juce::Rectangle<float> (radius * 2.4f, radius * 2.4f).withCentre (puck), 1.5f);
    g.fillEllipse (juce::Rectangle<float> (radius * 1.2f, radius * 1.2f).withCentre (puck));

    g.setFont (theme::mono (7.5f, true));
    g.setColour (theme::muted);

    g.drawText ("C / DISTORT", juce::Rectangle<float> (pad.getX() + 6.0f, pad.getY() + 4.0f, 100.0f, 12.0f),
                juce::Justification::topLeft);
    g.drawText ("D / ABSTRACT", juce::Rectangle<float> (pad.getRight() - 106.0f, pad.getY() + 4.0f, 100.0f, 12.0f),
                juce::Justification::topRight);
    g.drawText ("A / SOURCE", juce::Rectangle<float> (pad.getX() + 6.0f, pad.getBottom() - 16.0f, 100.0f, 12.0f),
                juce::Justification::bottomLeft);
    g.drawText ("B / RECONSTRUCT", juce::Rectangle<float> (pad.getRight() - 126.0f, pad.getBottom() - 16.0f, 120.0f, 12.0f),
                juce::Justification::bottomRight);

    g.setFont (theme::mono (8.0f));
    g.setColour (theme::text.withAlpha (0.8f));
    g.drawText ("X  " + juce::String (x, 2) + "      Y  " + juce::String (y, 2),
                pad.getX() + 8.0f, pad.getY() + 16.0f, 160.0f, 12.0f,
                juce::Justification::topLeft);
}

void MorphPad::setPosition (juce::Point<float> position)
{
    const auto pad = padArea();
    const float x = juce::jlimit (0.0f, 1.0f, (position.x - pad.getX()) / juce::jmax (1.0f, pad.getWidth()));
    const float y = juce::jlimit (0.0f, 1.0f, (pad.getBottom() - position.y) / juce::jmax (1.0f, pad.getHeight()));

    auto set = [this] (const char* id, float value)
    {
        if (auto* parameter = processor.parameters.getParameter (id))
            parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
    };

    set (params::morphX, x);
    set (params::morphY, y);
    repaint();
}

void MorphPad::mouseDown (const juce::MouseEvent& event)
{
    setPosition (event.position);
}

void MorphPad::mouseDrag (const juce::MouseEvent& event)
{
    setPosition (event.position);
}

//==============================================================================
MorphView::MorphView (SimulacraAudioProcessor& p)
    : processor (p), pad (p)
{
    addAndMakeVisible (pad);

    for (int i = 0; i < 4; ++i)
    {
        auto& button = sceneButtons[(size_t) i];
        button.setClickingTogglesState (false);
        button.setButtonText (processor.getSceneName (i));
        button.onClick = [this, i]
        {
            if (juce::ModifierKeys::getCurrentModifiers().isShiftDown())
                processor.storeScene (i);
            else
                processor.recallScene (i);

            repaint();
        };
        addAndMakeVisible (button);

        auto& store = sceneStoreButtons[(size_t) i];
        store.setButtonText ("STORE");
        store.onClick = [this, i]
        {
            processor.storeScene (i);
            repaint();
        };
        addAndMakeVisible (store);
    }

    for (int i = 0; i < 4; ++i)
    {
        const juce::String letter (juce::String::charToString ((juce::juce_wchar) ('A' + i)));
        sceneMorphA.addItem (letter, i + 1);
        sceneMorphB.addItem (letter, i + 1);
    }

    sceneMorphA.setSelectedId (processor.getSceneMorphA() + 1, juce::dontSendNotification);
    sceneMorphB.setSelectedId (processor.getSceneMorphB() + 1, juce::dontSendNotification);
    sceneMorphA.setJustificationType (juce::Justification::centredLeft);
    sceneMorphB.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (sceneMorphA);
    addAndMakeVisible (sceneMorphB);

    sceneMorphAmount.setSliderStyle (juce::Slider::LinearHorizontal);
    sceneMorphAmount.setTextBoxStyle (juce::Slider::TextBoxRight, false, 38, 16);
    sceneMorphAmount.setRange (0.0, 100.0, 1.0);
    sceneMorphAmount.setValue (processor.getSceneMorphAmount() * 100.0, juce::dontSendNotification);
    sceneMorphAmount.setColour (juce::Slider::trackColourId, theme::accent);
    sceneMorphAmount.setColour (juce::Slider::backgroundColourId, theme::edge);
    sceneMorphAmount.setTextValueSuffix (" %");
    addAndMakeVisible (sceneMorphAmount);

    sceneMorphEnable.setClickingTogglesState (true);
    sceneMorphEnable.setToggleState (processor.isSceneMorphEnabled(), juce::dontSendNotification);
    addAndMakeVisible (sceneMorphEnable);

    scenePadEnable.setClickingTogglesState (true);
    scenePadEnable.setToggleState (processor.isScenePadEnabled(), juce::dontSendNotification);
    scenePadEnable.onClick = [this]
    {
        processor.setScenePadEnabled (scenePadEnable.getToggleState());
    };
    addAndMakeVisible (scenePadEnable);

    auto applySceneMorph = [this]
    {
        processor.setSceneMorph (juce::jmax (0, sceneMorphA.getSelectedId() - 1),
                                 juce::jmax (0, sceneMorphB.getSelectedId() - 1),
                                 (float) sceneMorphAmount.getValue() * 0.01f,
                                 sceneMorphEnable.getToggleState());
    };

    sceneMorphA.onChange = applySceneMorph;
    sceneMorphB.onChange = applySceneMorph;
    sceneMorphAmount.onValueChange = applySceneMorph;
    sceneMorphEnable.onClick = applySceneMorph;

    lfoRateSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    lfoRateSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 62, 18);
    lfoRateSlider.setTextValueSuffix (" Hz");
    lfoRateSlider.setColour (juce::Slider::trackColourId, theme::green);
    lfoRateSlider.setColour (juce::Slider::backgroundColourId, theme::edge);
    lfoRateAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        processor.parameters, params::lfoRate, lfoRateSlider);
    addAndMakeVisible (lfoRateSlider);

    lfoShapeBox.addItemList ({ "SINE", "TRI", "SAW", "RANDOM" }, 1);
    lfoDivisionBox.addItemList ({ "1/1", "1/2", "1/4", "1/8", "1/16", "1/32" }, 1);
    lfoShapeBox.setJustificationType (juce::Justification::centredLeft);
    lfoDivisionBox.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (lfoShapeBox);
    addAndMakeVisible (lfoDivisionBox);

    lfoShapeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.parameters, params::lfoShape, lfoShapeBox);
    lfoDivisionAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.parameters, params::lfoDivision, lfoDivisionBox);

    lfoSyncButton.setClickingTogglesState (true);
    lfoSyncAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        processor.parameters, params::lfoSync, lfoSyncButton);
    addAndMakeVisible (lfoSyncButton);

    const char* macroIDs[] { params::macro1, params::macro2, params::macro3, params::macro4 };
    const char* macroNames[] { "MACRO 1", "MACRO 2", "MACRO 3", "MACRO 4" };
    const juce::Colour macroColours[] { theme::accent, theme::green, theme::amber, theme::edgeBright };

    for (int i = 0; i < 4; ++i)
    {
        macroKnobs[(size_t) i] = std::make_unique<SimulacraKnob> (
            processor.parameters, macroIDs[i], macroNames[i], macroColours[i], 54.0f);
        addAndMakeVisible (*macroKnobs[(size_t) i]);
    }

    for (int axis = 0; axis < 2; ++axis)
    {
        auto& box = axisDestination[axis];
        populateDestinations (box);
        box.onChange = [this, axis]
        {
            const auto destination = (ModDestination) juce::jmax (0, axisDestination[axis].getSelectedId() - 1);
            processor.setMorphAssignment (axis, destination, processor.getMorphDepth (axis));
        };
        addAndMakeVisible (box);

        auto& depth = axisDepth[axis];
        depth.setSliderStyle (juce::Slider::LinearHorizontal);
        depth.setTextBoxStyle (juce::Slider::TextBoxRight, false, 42, 18);
        depth.setRange (-100.0, 100.0, 1.0);
        depth.setColour (juce::Slider::trackColourId, axis == 0 ? theme::accent : theme::green);
        depth.onValueChange = [this, axis]
        {
            const auto destination = (ModDestination) juce::jmax (0, axisDestination[axis].getSelectedId() - 1);
            processor.setMorphAssignment (axis, destination, (float) axisDepth[axis].getValue() * 0.01f);
        };
        addAndMakeVisible (depth);

        auto& label = axisLabels[axis];
        label.setText (axis == 0 ? "X / SPECTRAL IDENTITY" : "Y / PHASE / TIME", juce::dontSendNotification);
        label.setFont (theme::mono (8.0f, true));
        label.setColour (juce::Label::textColourId, theme::muted);
        addAndMakeVisible (label);

        const int destination = (int) processor.getMorphDestination (axis);
        box.setSelectedId (destination + 1, juce::dontSendNotification);
        depth.setValue (processor.getMorphDepth (axis) * 100.0, juce::dontSendNotification);
    }

    for (int row = 0; row < (int) modRows.size(); ++row)
    {
        auto& mod = modRows[(size_t) row];

        populateSources (mod.source);
        populateDestinations (mod.destination);
        styleSmallCombo (mod.source);
        styleSmallCombo (mod.destination);

        mod.depth.setSliderStyle (juce::Slider::LinearHorizontal);
        mod.depth.setTextBoxStyle (juce::Slider::TextBoxRight, false, 38, 16);
        mod.depth.setRange (-100.0, 100.0, 1.0);
        mod.depth.setColour (juce::Slider::trackColourId, theme::green);

        mod.source.onChange = [this, row]
        {
            const auto& slot = processor.getModSlot (row);
            processor.setModSlot (row, (ModulationEngine::Source) (modRows[(size_t) row].source.getSelectedId() - 1),
                                  slot.destination, slot.depth);
        };

        mod.destination.onChange = [this, row]
        {
            const auto& slot = processor.getModSlot (row);
            processor.setModSlot (row, slot.source,
                                  (ModDestination) (modRows[(size_t) row].destination.getSelectedId() - 1),
                                  slot.depth);
        };

        mod.depth.onValueChange = [this, row]
        {
            const auto& slot = processor.getModSlot (row);
            processor.setModSlot (row, slot.source, slot.destination,
                                  (float) modRows[(size_t) row].depth.getValue() * 0.01f);
        };

        const auto& slot = processor.getModSlot (row);
        mod.source.setSelectedId ((int) slot.source + 1, juce::dontSendNotification);
        mod.destination.setSelectedId ((int) slot.destination + 1, juce::dontSendNotification);
        mod.depth.setValue (slot.depth * 100.0, juce::dontSendNotification);

        addAndMakeVisible (mod.source);
        addAndMakeVisible (mod.destination);
        addAndMakeVisible (mod.depth);
    }

    startTimerHz (8);
    timerCallback();
}

void MorphView::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    auto right = bounds.removeFromRight (bounds.getWidth() * 0.42f).reduced (4.0f);

    auto sceneArea = right.removeFromTop (150.0f);
    theme::drawPanel (g, sceneArea, theme::accent, "SCENES", "03");

    g.setFont (theme::mono (7.5f));
    g.setColour (theme::faint);
    g.drawText ("SHIFT-CLICK OR STORE TO CAPTURE", sceneArea.reduced (12.0f, 8.0f).removeFromBottom (12.0f),
                juce::Justification::bottomRight);

    auto macroArea = right.removeFromTop (120.0f);
    theme::drawPanel (g, macroArea, theme::amber, "MACROS", "04");

    auto lfoArea = right.removeFromTop (96.0f);
    theme::drawPanel (g, lfoArea, theme::green, "LFO 1", "05");

    auto matrixArea = right;
    theme::drawPanel (g, matrixArea, theme::green, "MODULATION MATRIX", "06");
}

void MorphView::resized()
{
    auto bounds = getLocalBounds();
    auto left = bounds.removeFromLeft (bounds.getWidth() - (int) (bounds.getWidth() * 0.42f));

    pad.setBounds (left.removeFromTop (left.getHeight() - 86));

    auto axisArea = left.reduced (8, 2);
    const int axisHeight = axisArea.getHeight() / 2;

    for (int axis = 0; axis < 2; ++axis)
    {
        auto row = axisArea.removeFromTop (axisHeight).reduced (0, 2);
        axisLabels[axis].setBounds (row.removeFromTop (12));
        axisDestination[axis].setBounds (row.removeFromLeft (row.getWidth() / 2 - 6).reduced (0, 1));
        row.removeFromLeft (12);
        axisDepth[axis].setBounds (row.reduced (0, 1));
    }

    auto right = getLocalBounds().removeFromRight ((int) (getLocalBounds().getWidth() * 0.42f)).reduced (8, 6);

    auto sceneArea = right.removeFromTop (150.0f).reduced (12, 26);
    auto slotRow = sceneArea.removeFromTop (40);
    const int slotWidth = slotRow.getWidth() / 4;

    for (int i = 0; i < 4; ++i)
    {
        auto column = slotRow.removeFromLeft (slotWidth).reduced (2, 0);
        sceneButtons[(size_t) i].setBounds (column.removeFromTop (24));
        column.removeFromTop (2);
        sceneStoreButtons[(size_t) i].setBounds (column.removeFromTop (14));
    }

    sceneArea.removeFromTop (8);
    auto morphRow = sceneArea.removeFromTop (26);
    scenePadEnable.setBounds (morphRow.removeFromRight (76));
    morphRow.removeFromRight (4);
    sceneMorphEnable.setBounds (morphRow.removeFromRight (54));
    morphRow.removeFromRight (6);
    sceneMorphA.setBounds (morphRow.removeFromLeft (48));
    morphRow.removeFromLeft (6);
    sceneMorphB.setBounds (morphRow.removeFromLeft (48));
    morphRow.removeFromLeft (8);
    sceneMorphAmount.setBounds (morphRow);

    auto macroArea = right.removeFromTop (120.0f).reduced (12, 22);
    const int macroWidth = macroArea.getWidth() / 4;

    for (int i = 0; i < 4; ++i)
        macroKnobs[(size_t) i]->setBounds (macroArea.removeFromLeft (macroWidth).reduced (2, 0));

    auto lfoArea = right.removeFromTop (96.0f).reduced (12, 26);
    lfoRateSlider.setBounds (lfoArea.removeFromLeft (128));
    lfoArea.removeFromLeft (8);
    lfoShapeBox.setBounds (lfoArea.removeFromLeft (102).withSizeKeepingCentre (102, 24));
    lfoArea.removeFromLeft (8);
    lfoSyncButton.setBounds (lfoArea.removeFromLeft (54).withSizeKeepingCentre (54, 24));
    lfoArea.removeFromLeft (8);
    lfoDivisionBox.setBounds (lfoArea.removeFromLeft (84).withSizeKeepingCentre (84, 24));

    auto matrixArea = right.reduced (12, 28);

    for (auto& row : modRows)
    {
        auto rowArea = matrixArea.removeFromTop (22).reduced (0, 1);
        row.source.setBounds (rowArea.removeFromLeft (118));
        rowArea.removeFromLeft (4);
        row.destination.setBounds (rowArea.removeFromLeft (118));
        rowArea.removeFromLeft (4);
        row.depth.setBounds (rowArea);
    }
}

void MorphView::timerCallback()
{
    sceneMorphEnable.setToggleState (processor.isSceneMorphEnabled(), juce::dontSendNotification);
    scenePadEnable.setToggleState (processor.isScenePadEnabled(), juce::dontSendNotification);
    sceneMorphAmount.setValue (processor.getSceneMorphAmount() * 100.0, juce::dontSendNotification);
    sceneMorphA.setSelectedId (processor.getSceneMorphA() + 1, juce::dontSendNotification);
    sceneMorphB.setSelectedId (processor.getSceneMorphB() + 1, juce::dontSendNotification);

    for (int i = 0; i < 4; ++i)
    {
        const bool stored = processor.hasScene (i);
    auto& button = sceneButtons[(size_t) i];
    button.setButtonText (processor.getSceneName (i));
    button.setColour (juce::TextButton::buttonColourId,
                      stored ? theme::accent.withAlpha (0.18f) : theme::panelDeep);
    button.setColour (juce::TextButton::textColourOffId,
                      stored ? theme::text : theme::muted);
    }

    pad.repaint();
}

} // namespace simulacra
