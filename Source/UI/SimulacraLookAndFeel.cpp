#include "SimulacraLookAndFeel.h"

namespace simulacra
{

using namespace theme;

SimulacraLookAndFeel::SimulacraLookAndFeel()
{
    setColourScheme ({
        theme::background,        // windowBackground
        theme::panel,             // widgetBackground
        theme::panel,             // menuBackground
        theme::edge,              // outline
        theme::text,              // defaultText
        theme::panelTop,          // defaultFill
        theme::background,        // highlightedText
        theme::accent,            // highlightedFill
        theme::text               // menuText
    });

    setColour (juce::ResizableWindow::backgroundColourId, theme::background);
    setColour (juce::PopupMenu::backgroundColourId, theme::panel);
    setColour (juce::PopupMenu::textColourId, theme::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, theme::accent.withAlpha (0.85f));
    setColour (juce::PopupMenu::highlightedTextColourId, theme::background);
    setColour (juce::Slider::rotarySliderFillColourId, theme::accent);
    setColour (juce::Slider::rotarySliderOutlineColourId, theme::edge);
    setColour (juce::Slider::textBoxTextColourId, theme::text);
    setColour (juce::Label::textColourId, theme::text);
    setColour (juce::TextEditor::backgroundColourId, theme::panelDeep);
    setColour (juce::TextEditor::textColourId, theme::text);
    setColour (juce::TextEditor::outlineColourId, theme::edge);
    setColour (juce::TextButton::buttonColourId, theme::panel);
    setColour (juce::TextButton::buttonOnColourId, theme::accent);
    setColour (juce::TextButton::textColourOffId, theme::text);
    setColour (juce::TextButton::textColourOnId, theme::background);
    setColour (juce::ComboBox::backgroundColourId, theme::panelDeep);
    setColour (juce::ComboBox::textColourId, theme::text);
    setColour (juce::ComboBox::outlineColourId, theme::edge);
    setColour (juce::ComboBox::arrowColourId, theme::muted);
    setColour (juce::TooltipWindow::backgroundColourId, theme::panel);
    setColour (juce::TooltipWindow::textColourId, theme::text);
}

void SimulacraLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                             float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                                             juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (6.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const juce::Point<float> centre (bounds.getCentreX(), bounds.getCentreY());
    const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

    const bool enabled = slider.isEnabled();
    const auto baseColour = enabled ? theme::edgeBright : theme::edge;
    const auto fillColour = slider.findColour (juce::Slider::rotarySliderFillColourId);

    // Outer track.
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, radius - 3.0f, radius - 3.0f,
                         0.0f, rotaryStartAngle, rotaryEndAngle, true);
    g.setColour (baseColour.withAlpha (0.55f));
    g.strokePath (track, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Active arc.
    if (sliderPos > 0.001f)
    {
        juce::Path active;
        active.addCentredArc (centre.x, centre.y, radius - 3.0f, radius - 3.0f,
                              0.0f, rotaryStartAngle, angle, true);
        g.setColour (fillColour.withAlpha (enabled ? 0.95f : 0.35f));
        g.strokePath (active, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Knob body.
    const auto body = juce::Rectangle<float> (radius * 1.18f, radius * 1.18f).withCentre (centre);
    juce::ColourGradient bodyGradient (theme::panelTop, body.getX(), body.getY(),
                                       theme::backgroundLow, body.getRight(), body.getBottom(), false);
    g.setGradientFill (bodyGradient);
    g.fillEllipse (body);
    g.setColour (theme::edgeBright.withAlpha (0.6f));
    g.drawEllipse (body.reduced (0.5f), 1.0f);

    // Pointer.
    const float pointerLength = radius * 0.58f;
    const juce::Point<float> tip (centre.x + std::sin (angle) * pointerLength,
                                  centre.y - std::cos (angle) * pointerLength);
    g.setColour (enabled ? theme::text : theme::faint);
    g.drawLine ({ centre, tip }, 2.0f);

    g.setColour (fillColour.withAlpha (enabled ? 1.0f : 0.4f));
    g.fillEllipse (juce::Rectangle<float> (3.6f, 3.6f).withCentre (tip));
}

void SimulacraLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool,
                                         int, int, int, int, juce::ComboBox& box)
{
    const auto bounds = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (0.5f);
    g.setColour (theme::panelDeep);
    g.fillRoundedRectangle (bounds, 3.0f);
    g.setColour (box.isEnabled() ? theme::edge : theme::edge.withAlpha (0.5f));
    g.drawRoundedRectangle (bounds, 3.0f, 1.0f);

    const float arrowX = (float) width - 12.0f;
    const float arrowY = (float) height * 0.5f;
    juce::Path arrow;
    arrow.addTriangle (arrowX - 3.0f, arrowY - 2.0f, arrowX + 3.0f, arrowY - 2.0f, arrowX, arrowY + 2.5f);
    g.setColour (box.isEnabled() ? theme::muted : theme::faint);
    g.fillPath (arrow);
}

void SimulacraLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (6, 1, box.getWidth() - 18, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (juce::Justification::centredLeft);
}

void SimulacraLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button,
                                                 const juce::Colour& backgroundColour,
                                                 bool highlighted, bool down)
{
    const auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    auto colour = backgroundColour;

    if (down) colour = colour.brighter (0.18f);
    else if (highlighted) colour = colour.brighter (0.08f);

    g.setColour (colour);
    g.fillRoundedRectangle (bounds, 3.0f);

    g.setColour (button.getToggleState() ? theme::accent.withAlpha (0.9f) : theme::edge);
    g.drawRoundedRectangle (bounds, 3.0f, 1.0f);
}

void SimulacraLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button,
                                             bool highlighted, bool down)
{
    const auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (button.getToggleState() ? theme::accent.withAlpha (0.22f) : theme::panelDeep);
    g.fillRoundedRectangle (bounds, 3.0f);
    g.setColour (button.getToggleState() ? theme::accent : theme::edge);
    g.drawRoundedRectangle (bounds, 3.0f, 1.0f);

    g.setFont (mono (9.0f, true));
    g.setColour (button.getToggleState() ? theme::text : (highlighted || down ? theme::text : theme::muted));
    g.drawText (button.getButtonText(), bounds.reduced (4.0f, 0.0f), juce::Justification::centred);
}

juce::Font SimulacraLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return mono (10.5f);
}

juce::Font SimulacraLookAndFeel::getPopupMenuFont()
{
    return mono (11.0f);
}

juce::Font SimulacraLookAndFeel::getTextButtonFont (juce::TextButton&, int)
{
    return mono (9.5f, true);
}

} // namespace simulacra
