#include "OutputBar.h"

#include "PluginProcessor.h"

namespace simulacra
{

void LevelMeter::setLevel (float newLevel)
{
    level = juce::jmax (newLevel, level * 0.82f);
    peak = juce::jmax (level, peak * 0.985f);
    repaint();
}

void LevelMeter::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (theme::panelDeep);
    g.fillRoundedRectangle (bounds, 2.0f);
    g.setColour (theme::edge);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 2.0f, 1.0f);

    auto db = [this] (float value)
    {
        return juce::jlimit (0.0f, 1.0f, (20.0f * std::log10 (juce::jmax (1.0e-5f, value)) + 60.0f) / 60.0f);
    };

    const float amount = db (level);
    const float peakAmount = db (peak);

    const auto inner = bounds.reduced (2.0f);

    juce::ColourGradient gradient (theme::green, inner.getX(), inner.getBottom(),
                                   theme::amber, inner.getX(), inner.getY() - inner.getHeight() * 0.35f,
                                   false);
    gradient.addColour (1.0, theme::accent);
    g.setGradientFill (gradient);
    g.fillRoundedRectangle (inner.withTop (inner.getBottom() - inner.getHeight() * amount), 1.5f);

    g.setColour (theme::text.withAlpha (0.7f));
    g.fillRect (inner.getX(), inner.getBottom() - inner.getHeight() * peakAmount,
                inner.getWidth(), 1.0f);

    g.setColour (theme::edge.withAlpha (0.5f));

    for (int i = 1; i < 4; ++i)
        g.drawHorizontalLine ((int) (inner.getY() + inner.getHeight() * (float) i / 4.0f),
                              inner.getX(), inner.getRight());
}

OutputBar::OutputBar (SimulacraAudioProcessor& p)
    : processor (p)
{
    addAndMakeVisible (inputMeter);
    addAndMakeVisible (outputMeter);

    mixKnob = std::make_unique<SimulacraKnob> (processor.parameters, params::mix, "GLOBAL MIX",
                                               theme::accent, 38.0f);
    gainKnob = std::make_unique<SimulacraKnob> (processor.parameters, params::outputGain, "OUTPUT",
                                                theme::text, 38.0f);
    addAndMakeVisible (*mixKnob);
    addAndMakeVisible (*gainKnob);

    stereoBox.addItemList ({ "L/R", "M/S" }, 1);
    stereoBox.setJustificationType (juce::Justification::centredLeft);
    stereoAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        processor.parameters, params::stereoMode, stereoBox);
    addAndMakeVisible (stereoBox);

    startTimerHz (30);
    timerCallback();
}

void OutputBar::resized()
{
    inputMeter.setBounds (16, 30, 14, 40);
    outputMeter.setBounds (52, 30, 14, 40);

    mixKnob->setBounds (96, 5, 74, 76);
    gainKnob->setBounds (174, 5, 74, 76);

    stereoBox.setBounds (264, 34, 70, 24);
}

void OutputBar::paint (juce::Graphics& g)
{
    using namespace theme;

    g.setColour (panel);
    g.fillRect (getLocalBounds());
    g.setColour (edge);
    g.drawHorizontalLine (0, 0.0f, (float) getWidth());

    g.setFont (mono (7.5f, true));
    g.setColour (muted);
    g.drawText ("IN", 10, 14, 26, 10, juce::Justification::centred);
    g.drawText ("OUT", 46, 14, 26, 10, juce::Justification::centred);

    g.setFont (mono (7.0f, true));
    g.setColour (faint);
    g.drawText ("STEREO", (float) stereoBox.getX(), 20.0f, 50.0f, 10.0f, juce::Justification::centredLeft);

    auto info = getLocalBounds().reduced (10, 0).removeFromRight (430);
    info.removeFromTop (16);

    const char* labels[] { "LATENCY", "CPU", "PARTIALS", "OSCILLATORS", "RATE" };
    const juce::String values[] {
        juce::String (processor.getLatencyMilliseconds(), 1) + " ms",
        juce::String (processor.getCpuLoad() * 100.0f, 1) + " %",
        juce::String (processor.getActivePartialCount()),
        juce::String (processor.getRenderedOscillatorCount()),
        juce::String (processor.getSampleRate() / 1000.0, 1) + " kHz"
    };

    const int cellWidth = info.getWidth() / 5;

    for (int i = 0; i < 5; ++i)
    {
        auto cell = info.removeFromLeft (cellWidth).reduced (6, 0);
        g.setFont (mono (7.0f, true));
        g.setColour (faint);
        g.drawText (labels[i], cell.removeFromTop (14), juce::Justification::centredLeft);
        g.setFont (mono (10.0f, true));
        g.setColour (i == 1 ? (processor.getCpuLoad() > 0.7f ? accent : green) : text);
        g.drawText (values[i], cell.removeFromTop (16), juce::Justification::centredLeft);
    }

    g.setFont (mono (7.0f, true));
    g.setColour (green.withAlpha (0.9f));
    g.drawText ("SPECTRAL ENGINE ONLINE", juce::Rectangle<float> (352.0f, 16.0f, 220.0f, 12.0f),
                juce::Justification::centredLeft);
}

void OutputBar::timerCallback()
{
    inputMeter.setLevel (processor.getInputPeak());
    outputMeter.setLevel (processor.getOutputPeak());
    repaint();
}

} // namespace simulacra
