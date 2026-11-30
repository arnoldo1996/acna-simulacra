#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "SimulacraKnob.h"
#include "SimulacraTheme.h"
#include "SimulacraTypes.h"

#include <array>

class SimulacraAudioProcessor;

namespace simulacra
{

class BandPanel : public juce::Component
{
public:
    BandPanel (SimulacraAudioProcessor& processor, int bandIndex);

    void resized() override;
    void paint (juce::Graphics&) override;
    void refresh();

private:
    SimulacraAudioProcessor& processor;
    int band = 0;

    std::array<std::unique_ptr<SimulacraKnob>, 19> knobs;
    juce::ComboBox freezeBox;
    juce::TextEditor nameEditor;
    juce::TextButton enableButton { "ON" };
    juce::TextButton muteButton { "MUTE" };
    juce::TextButton soloButton { "SOLO" };

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> freezeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> enableAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> muteAttachment;

    juce::Label partialsLabel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BandPanel)
};

class AnalysisPanel : public juce::Component
{
public:
    explicit AnalysisPanel (SimulacraAudioProcessor& processor);

    void resized() override;
    void paint (juce::Graphics&) override;
    void refresh();

private:
    void addChoice (juce::ComboBox& box, const juce::String& parameterID,
                    const juce::String& label, const juce::StringArray& choices);

    SimulacraAudioProcessor& processor;

    juce::ComboBox bandsBox, fftBox, overlapBox, modeBox, slopeBox, qualityBox, windowBox;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>, 7> attachments;
    std::array<juce::Label, 7> choiceLabels;
    int comboCount = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AnalysisPanel)
};

class EngineView : public juce::Component,
                   private juce::Timer
{
public:
    explicit EngineView (SimulacraAudioProcessor& processor);
    ~EngineView() override = default;

    void resized() override;
    void paint (juce::Graphics&) override;

    void setSelectedBand (int band);
    int getSelectedBand() const noexcept { return selectedBand; }

private:
    void timerCallback() override;
    void updateTabs();

    SimulacraAudioProcessor& processor;

    std::array<std::unique_ptr<BandPanel>, maxBands> bandPanels;
    std::array<juce::TextButton, maxBands> bandTabs;
    AnalysisPanel analysisPanel;
    int selectedBand = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EngineView)
};

} // namespace simulacra
