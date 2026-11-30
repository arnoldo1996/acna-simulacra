#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <functional>

class SimulacraAudioProcessor;

namespace simulacra
{

class HeaderBar : public juce::Component,
                  private juce::Timer
{
public:
    explicit HeaderBar (SimulacraAudioProcessor& processor);

    void resized() override;
    void paint (juce::Graphics&) override;

    void setActiveView (int view);
    std::function<void (int)> onViewChanged;

private:
    void timerCallback() override;

    SimulacraAudioProcessor& processor;

    juce::TextButton previousButton { "<" };
    juce::TextButton nextButton { ">" };
    juce::ComboBox presetBox;
    juce::TextButton abButton { "A/B" };
    juce::TextButton undoButton { "UNDO" };
    juce::TextButton redoButton { "REDO" };

    std::array<juce::TextButton, 3> viewButtons;
    juce::ComboBox qualityBox;
    juce::ComboBox oversamplingBox;
    juce::TextButton bypassButton { "BYPASS" };

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> qualityAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> oversamplingAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;

    int activeView = 0;
    int lastProgram = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HeaderBar)
};

} // namespace simulacra
