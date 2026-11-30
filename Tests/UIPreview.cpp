#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <cmath>
#include <iostream>

/**
    Renders the editor headlessly to PNG files so UI changes can be reviewed
    without opening a DAW.

    Usage: SIMULACRA_UI_PREVIEW [outputDirectory] [viewIndex]
*/
int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI gui;

    SimulacraAudioProcessor processor;
    processor.setPlayConfigDetails (2, 2, 48000.0, 512);
    processor.prepareToPlay (48000.0, 512);

    auto set = [&processor] (const juce::String& id, float value)
    {
        if (auto* parameter = processor.parameters.getParameter (id))
            parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
    };

    // A showcase patch for the screenshots: six named bands, harmonic layers,
    // stored scenes and a moved XY puck.
    processor.setCurrentProgram (0);
    set (simulacra::params::bands, 6.0f);
    set (simulacra::params::fftSize, 2.0f);        // 4096
    set (simulacra::params::overlap, 2.0f);        // 8x
    set (simulacra::params::analysisMode, 2.0f);
    set (simulacra::params::windowType, 1.0f);
    set (simulacra::params::reconstruct, 82.0f);
    set (simulacra::params::quality, 1.0f);

    const float crossovers[5] { 80.0f, 260.0f, 900.0f, 3400.0f, 9500.0f };

    for (int i = 0; i < 5; ++i)
        set (simulacra::params::crossoverId (i), crossovers[i]);

    const char* names[6] { "SUBSTRATE", "BODY", "FORMANT", "PRESENCE", "AIR", "ULTRA" };

    for (int b = 0; b < 6; ++b)
        processor.setBandName (b, names[b]);

    const float reconstruct[6] { 100.0f, 88.0f, 76.0f, 64.0f, 48.0f, 34.0f };
    const float partials[6] { 96.0f, 128.0f, 160.0f, 128.0f, 96.0f, 72.0f };
    const float decay[6] { 900.0f, 1200.0f, 1600.0f, 1400.0f, 2200.0f, 3000.0f };
    const float sub[6] { 70.0f, 20.0f, 0.0f, 0.0f, 0.0f, 0.0f };
    const float harm[6] { 0.0f, 15.0f, 45.0f, 60.0f, 40.0f, 25.0f };
    const float fold[6] { 0.0f, 0.0f, 10.0f, 30.0f, 65.0f, 45.0f };
    const float width[6] { 90.0f, 120.0f, 140.0f, 150.0f, 170.0f, 190.0f };
    const float transpose[6] { 0.0f, -12.0f, 0.0f, 7.0f, 12.0f, 19.0f };

    auto applyBandShape = [&] (const float* transposes, float harmonicScale, float phase)
    {
        for (int b = 0; b < 6; ++b)
        {
            set (simulacra::params::bandId (b, "reconstruct"), reconstruct[b]);
            set (simulacra::params::bandId (b, "partials"), partials[b]);
            set (simulacra::params::bandId (b, "decay"), decay[b]);
            set (simulacra::params::bandId (b, "sub"), sub[b]);
            set (simulacra::params::bandId (b, "harm"), harm[b] * harmonicScale);
            set (simulacra::params::bandId (b, "fold"), fold[b]);
            set (simulacra::params::bandId (b, "width"), width[b]);
            set (simulacra::params::bandId (b, "transpose"), transposes[b]);
            set (simulacra::params::bandId (b, "phase"), phase);
        }
    };

    // Store four scene variations so the scene slots are populated in the shot.
    applyBandShape (transpose, 0.4f, 0.0f);
    processor.storeScene (0);

    const float bright[6] { 0.0f, 0.0f, 7.0f, 12.0f, 19.0f, 24.0f };
    applyBandShape (bright, 0.9f, 0.0f);
    processor.storeScene (1);

    const float dark[6] { -12.0f, -12.0f, 0.0f, -5.0f, -7.0f, -12.0f };
    applyBandShape (dark, 0.2f, 90.0f);
    processor.storeScene (2);

    const float abstractShape[6] { 12.0f, -19.0f, 7.0f, -12.0f, 19.0f, -5.0f };
    applyBandShape (abstractShape, 1.0f, 180.0f);
    processor.storeScene (3);

    applyBandShape (transpose, 0.6f, 0.0f);
    set (simulacra::params::bandId (3, "transpose"), 7.0f);
    set (simulacra::params::bandId (4, "transpose"), 12.0f);
    set (simulacra::params::bandId (5, "transpose"), 19.0f);
    set (simulacra::params::bandId (2, "shift"), 5.0f);
    set (simulacra::params::bandId (3, "texture"), 30.0f);

    set (simulacra::params::morphX, 0.63f);
    set (simulacra::params::morphY, 0.37f);
    set (simulacra::params::macro1, 0.24f);
    set (simulacra::params::macro2, 0.46f);
    set (simulacra::params::macro3, 0.32f);
    set (simulacra::params::macro4, 0.58f);
    set (simulacra::params::lfoRate, 0.75f);
    set (simulacra::params::lfoShape, 1.0f);
    set (simulacra::params::lfoSync, 1.0f);
    set (simulacra::params::lfoDivision, 3.0f);

    // Feed a harmonic chord so the spectrum display, meters and readouts live.
    juce::AudioBuffer<float> buffer (2, 512);
    juce::MidiBuffer midi;
    double phase = 0.0;

    for (int block = 0; block < 160; ++block)
    {
        for (int i = 0; i < 512; ++i)
        {
            const double t = phase + (double) i * 220.0 / 48000.0;
            const auto value = 0.16f * (float) (std::sin (juce::MathConstants<double>::twoPi * t)
                                                + 0.55 * std::sin (juce::MathConstants<double>::twoPi * t * 2.0)
                                                + 0.40 * std::sin (juce::MathConstants<double>::twoPi * t * 3.0)
                                                + 0.22 * std::sin (juce::MathConstants<double>::twoPi * t * 5.0)
                                                + 0.12 * std::sin (juce::MathConstants<double>::twoPi * t * 8.0));

            buffer.setSample (0, i, value);
            buffer.setSample (1, i, value);
        }

        phase += 512.0 * 220.0 / 48000.0;
        processor.processBlock (buffer, midi);
    }

    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());

    if (editor == nullptr)
    {
        std::cerr << "Failed to create editor\n";
        return 1;
    }

    editor->setSize (1220, 840);
    editor->setVisible (true);

    auto* simulacraEditor = dynamic_cast<SimulacraAudioProcessorEditor*> (editor.get());

    const juce::File outputDirectory = argc > 1
                                           ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1])
                                           : juce::File::getCurrentWorkingDirectory();

    outputDirectory.createDirectory();

    const int singleView = argc > 2 ? juce::String (argv[2]).getIntValue() : -1;

    for (int view = 0; view < 3; ++view)
    {
        if (singleView >= 0 && view != singleView)
            continue;

        if (simulacraEditor != nullptr)
            simulacraEditor->showView (view);

        auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);

        const auto file = outputDirectory.getChildFile ("simulacra_view_" + juce::String (view) + ".png");
        file.deleteFile();

        auto stream = std::unique_ptr<juce::FileOutputStream> (file.createOutputStream());

        if (stream == nullptr)
        {
            std::cerr << "Cannot write " << file.getFullPathName() << '\n';
            return 1;
        }

        juce::PNGImageFormat png;

        if (! png.writeImageToStream (image, *stream))
        {
            std::cerr << "PNG encode failed\n";
            return 1;
        }

        std::cout << "Wrote " << file.getFullPathName() << '\n';
    }

    return 0;
}
