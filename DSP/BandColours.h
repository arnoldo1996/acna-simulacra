#pragma once

#include <juce_graphics/juce_graphics.h>

namespace simulacra
{

/** The six muted band colours of the SIMULACRA identity. */
inline juce::Colour bandColour (int band)
{
    static const juce::Colour colours[6]
    {
        juce::Colour (0xffe0662e),   // burnt orange
        juce::Colour (0xffd9a441),   // amber
        juce::Colour (0xffa8b84a),   // olive
        juce::Colour (0xff57b894),   // spectral green
        juce::Colour (0xff4e8fb8),   // steel
        juce::Colour (0xff9a6fb0)    // muted violet
    };

    return colours[juce::jlimit (0, 5, band)];
}

} // namespace simulacra
