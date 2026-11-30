#include "SpectrumDisplay.h"

#include "BandColours.h"
#include "PluginProcessor.h"
#include "SimulacraTheme.h"

namespace simulacra
{

namespace
{
    const float minFrequency = 20.0f;
    const float maxFrequency = 20000.0f;
    const float logRange = 1000.0f; // maxFrequency / minFrequency
}

SpectrumDisplay::SpectrumDisplay (SimulacraAudioProcessor& p)
    : processor (p)
{
    setInterceptsMouseClicks (true, false);
    setMouseCursor (juce::MouseCursor::NormalCursor);
}

juce::Rectangle<float> SpectrumDisplay::plotArea() const
{
    return getLocalBounds().toFloat().reduced (2.0f).withTrimmedLeft (42.0f)
        .withTrimmedRight (14.0f).withTrimmedTop (34.0f).withTrimmedBottom (20.0f);
}

float SpectrumDisplay::frequencyAtX (float x) const
{
    const auto plot = plotArea();
    const float t = juce::jlimit (0.0f, 1.0f, (x - plot.getX()) / juce::jmax (1.0f, plot.getWidth()));
    return minFrequency * std::pow (logRange, t);
}

float SpectrumDisplay::xForFrequency (float frequency) const
{
    const auto plot = plotArea();
    const float t = std::log (juce::jmax (minFrequency, frequency) / minFrequency) / std::log (logRange);
    return plot.getX() + juce::jlimit (0.0f, 1.0f, t) * plot.getWidth();
}

void SpectrumDisplay::paint (juce::Graphics& g)
{
    using namespace theme;

    const auto bounds = getLocalBounds().toFloat();
    g.setColour (panelDeep);
    g.fillRoundedRectangle (bounds, 8.0f);
    g.setColour (edge);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 8.0f, 1.0f);

    const auto plot = plotArea();
    const int bands = juce::jlimit (2, 6, (int) std::round (
        processor.parameters.getRawParameterValue (params::bands)->load()));

    std::array<float, maxCrossoverBoundaries> boundaries {};

    for (int i = 0; i < maxCrossoverBoundaries; ++i)
        boundaries[(size_t) i] = processor.parameters.getRawParameterValue (params::crossoverId (i))->load();

    std::array<float, maxBands + 1> edges {};
    edges[0] = minFrequency;

    for (int b = 0; b < bands - 1; ++b)
        edges[(size_t) b + 1] = boundaries[(size_t) b];

    edges[(size_t) bands] = maxFrequency;

    // Band regions.
    for (int b = 0; b < bands; ++b)
    {
        const float left = xForFrequency (edges[(size_t) b]);
        const float right = xForFrequency (edges[(size_t) b + 1]);
        const juce::Rectangle<float> region (left, plot.getY(), juce::jmax (1.0f, right - left), plot.getHeight());

        bandRects[(size_t) b] = region;
        g.setColour (bandColour (b).withAlpha (0.055f));
        g.fillRect (region);

        g.setColour (bandColour (b).withAlpha (0.75f));
        g.fillRect (region.withHeight (2.0f));

        // Header chips.
        auto header = juce::Rectangle<float> (region.getX() + 5.0f, 5.0f,
                                              juce::jmax (0.0f, region.getWidth() - 10.0f), 24.0f);

        if (header.getWidth() > 24.0f)
        {
            soloRects[(size_t) b] = juce::Rectangle<float> (region.getX() + 5.0f, 8.0f, 12.0f, 12.0f);
            muteRects[(size_t) b] = juce::Rectangle<float> (region.getX() + 19.0f, 8.0f, 12.0f, 12.0f);

            const bool solo = processor.isBandSoloed (b);
            const bool mute = processor.isBandMuted (b);

            g.setColour (solo ? bandColour (b) : panel);
            g.fillRoundedRectangle (soloRects[(size_t) b], 2.0f);
            g.setColour (solo ? background : edgeBright);
            g.drawRoundedRectangle (soloRects[(size_t) b], 2.0f, 0.8f);
            g.setFont (mono (7.0f, true));
            g.setColour (solo ? background : muted);
            g.drawText ("S", soloRects[(size_t) b], juce::Justification::centred);

            g.setColour (mute ? accent : panel);
            g.fillRoundedRectangle (muteRects[(size_t) b], 2.0f);
            g.setColour (mute ? background : edgeBright);
            g.drawRoundedRectangle (muteRects[(size_t) b], 2.0f, 0.8f);
            g.setColour (mute ? background : muted);
            g.drawText ("M", muteRects[(size_t) b], juce::Justification::centred);

            auto nameArea = header.withTrimmedLeft (36.0f).withTrimmedRight (10.0f);
            g.setFont (mono (8.0f, true));
            g.setColour (bandColour (b));
            g.drawText (processor.getBandName (b), nameArea.withHeight (12.0f),
                        juce::Justification::centredLeft, false);

            const float energy = juce::jlimit (0.0f, 1.0f, processor.getBandEnergy (b) * 18.0f);
            g.setColour (bandColour (b).withAlpha (0.22f));
            g.fillRect (nameArea.withTop (nameArea.getY() + 14.0f).withHeight (2.0f));
            g.setColour (bandColour (b).withAlpha (0.9f));
            g.fillRect (nameArea.withTop (nameArea.getY() + 14.0f).withHeight (2.0f)
                            .withWidth (nameArea.getWidth() * energy));
        }
        else
        {
            soloRects[(size_t) b] = {};
            muteRects[(size_t) b] = {};
        }
    }

    // Grid.
    const float gridFrequencies[] { 20.0f, 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f, 20000.0f };
    const char* gridLabels[] { "20", "50", "100", "200", "500", "1k", "2k", "5k", "10k", "20k" };

    g.setFont (mono (7.5f));

    for (int i = 0; i < 10; ++i)
    {
        const float x = xForFrequency (gridFrequencies[i]);
        g.setColour (edge.withAlpha (0.55f));
        g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
        g.setColour (faint);
        g.drawText (gridLabels[i], juce::Rectangle<float> (x - 18.0f, plot.getBottom() + 3.0f, 36.0f, 12.0f),
                    juce::Justification::centred);
    }

    const float dbLines[] { 0.0f, -24.0f, -48.0f, -72.0f };
    const char* dbLabels[] { "0", "-24", "-48", "-72" };

    for (int i = 0; i < 4; ++i)
    {
        const float y = plot.getY() + plot.getHeight() * (float) i / 3.0f;
        g.setColour (edge.withAlpha (0.4f));
        g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
        g.setColour (faint.withAlpha (0.8f));
        g.drawText (dbLabels[i], juce::Rectangle<float> (2.0f, y - 6.0f, 36.0f, 12.0f),
                    juce::Justification::centredRight);
    }

    // Spectrum curve.
    processor.copySpectrum (spectrum.data(), (int) spectrum.size());

    juce::Path curve;
    curve.startNewSubPath (plot.getX(), plot.getBottom());

    for (int i = 0; i < (int) spectrum.size(); ++i)
    {
        const float t = (float) i / (float) (spectrum.size() - 1);
        const float x = plot.getX() + t * plot.getWidth();
        const float y = plot.getBottom() - spectrum[(size_t) i] * plot.getHeight();
        curve.lineTo (x, y);
    }

    curve.lineTo (plot.getRight(), plot.getBottom());
    curve.closeSubPath();

    juce::ColourGradient fillGradient (green.withAlpha (0.30f), plot.getX(), plot.getY(),
                                       green.withAlpha (0.01f), plot.getX(), plot.getBottom(), false);
    g.setGradientFill (fillGradient);
    g.fillPath (curve);

    juce::Path line;
    bool started = false;

    for (int i = 0; i < (int) spectrum.size(); ++i)
    {
        const float t = (float) i / (float) (spectrum.size() - 1);
        const float x = plot.getX() + t * plot.getWidth();
        const float y = plot.getBottom() - spectrum[(size_t) i] * plot.getHeight();

        if (! started)
        {
            line.startNewSubPath (x, y);
            started = true;
        }
        else
        {
            line.lineTo (x, y);
        }
    }

    g.setColour (green.withAlpha (0.95f));
    g.strokePath (line, juce::PathStrokeType (1.4f));

    // Crossover handles.
    for (int b = 0; b < bands - 1; ++b)
    {
        const float x = xForFrequency (boundaries[(size_t) b]);
        g.setColour (text.withAlpha (0.28f));
        const float dashes[] { 3.0f, 3.0f };
        g.drawDashedLine ({ x, plot.getY(), x, plot.getBottom() }, dashes, 2, 0.8f);

        const float handleY = plot.getY() + 8.0f;
        juce::Path handle;
        handle.addTriangle (x - 4.5f, handleY - 5.0f, x + 4.5f, handleY - 5.0f, x, handleY + 1.0f);
        g.setColour (b == dragBoundary ? accent : bandColour (b));
        g.fillPath (handle);

        g.setFont (mono (7.0f, true));
        g.setColour (b == dragBoundary ? text : muted);
        juce::String label = boundaries[(size_t) b] >= 1000.0f
                                 ? juce::String (boundaries[(size_t) b] / 1000.0f, 1) + "k"
                                 : juce::String ((int) boundaries[(size_t) b]);
        g.drawText (label, juce::Rectangle<float> (x - 24.0f, handleY + 3.0f, 48.0f, 11.0f),
                    juce::Justification::centred);
    }

    g.setColour (green.withAlpha (0.9f));
    g.fillEllipse (plot.getRight() - 78.0f, plot.getBottom() - 16.0f, 4.0f, 4.0f);
    g.setFont (mono (7.5f));
    g.setColour (muted);
    g.drawText ("LIVE ANALYSIS", juce::Rectangle<float> (plot.getRight() - 70.0f, plot.getBottom() - 22.0f, 80.0f, 14.0f),
                juce::Justification::centredLeft);
}

void SpectrumDisplay::mouseDown (const juce::MouseEvent& event)
{
    const auto position = event.position;

    for (int b = 0; b < maxBands; ++b)
    {
        if (soloRects[(size_t) b].contains (position))
        {
            processor.toggleBandSolo (b);
            repaint();
            return;
        }

        if (muteRects[(size_t) b].contains (position))
        {
            processor.toggleBandMute (b);
            repaint();
            return;
        }
    }

    const int bands = juce::jlimit (2, 6, (int) std::round (
        processor.parameters.getRawParameterValue (params::bands)->load()));

    float bestDistance = 14.0f;
    dragBoundary = -1;

    for (int b = 0; b < bands - 1; ++b)
    {
        const float boundary = processor.parameters.getRawParameterValue (params::crossoverId (b))->load();
        const float distance = std::abs (position.x - xForFrequency (boundary));

        if (distance < bestDistance)
        {
            bestDistance = distance;
            dragBoundary = b;
        }
    }

    if (dragBoundary >= 0)
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
}

void SpectrumDisplay::mouseDrag (const juce::MouseEvent& event)
{
    if (dragBoundary < 0)
        return;

    const int bands = juce::jlimit (2, 6, (int) std::round (
        processor.parameters.getRawParameterValue (params::bands)->load()));

    const float lower = dragBoundary > 0
                            ? processor.parameters.getRawParameterValue (params::crossoverId (dragBoundary - 1))->load() * 1.04f
                            : 22.0f;

    const float upper = dragBoundary < bands - 2
                            ? processor.parameters.getRawParameterValue (params::crossoverId (dragBoundary + 1))->load() * 0.96f
                            : 19500.0f;

    const float frequency = juce::jlimit (lower, upper, frequencyAtX (event.position.x));

    if (auto* parameter = processor.parameters.getParameter (params::crossoverId (dragBoundary)))
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (frequency));

    repaint();
}

void SpectrumDisplay::mouseUp (const juce::MouseEvent&)
{
    dragBoundary = -1;
    setMouseCursor (juce::MouseCursor::NormalCursor);
}

void SpectrumDisplay::mouseMove (const juce::MouseEvent& event)
{
    const int bands = juce::jlimit (2, 6, (int) std::round (
        processor.parameters.getRawParameterValue (params::bands)->load()));

    bool nearBoundary = false;

    for (int b = 0; b < bands - 1; ++b)
    {
        const float boundary = processor.parameters.getRawParameterValue (params::crossoverId (b))->load();
        if (std::abs (event.position.x - xForFrequency (boundary)) < 12.0f)
            nearBoundary = true;
    }

    setMouseCursor (nearBoundary ? juce::MouseCursor::LeftRightResizeCursor
                                 : juce::MouseCursor::NormalCursor);
}

void SpectrumDisplay::mouseExit (const juce::MouseEvent&)
{
    if (dragBoundary < 0)
        setMouseCursor (juce::MouseCursor::NormalCursor);
}

} // namespace simulacra
