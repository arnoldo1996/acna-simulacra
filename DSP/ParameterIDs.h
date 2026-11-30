#pragma once

#include <juce_core/juce_core.h>

namespace simulacra::params
{

inline constexpr const char* bands          = "bands";
inline constexpr const char* fftSize        = "fftSize";
inline constexpr const char* overlap        = "overlap";
inline constexpr const char* analysisMode   = "analysisMode";
inline constexpr const char* windowType     = "windowType";
inline constexpr const char* reconstruct    = "reconstruct";
inline constexpr const char* mix            = "mix";
inline constexpr const char* outputGain     = "outputGain";
inline constexpr const char* quality        = "quality";
inline constexpr const char* oversampling   = "oversampling";
inline constexpr const char* stereoMode     = "stereoMode";
inline constexpr const char* bypass         = "bypass";
inline constexpr const char* crossoverSlope = "crossoverSlope";
inline constexpr const char* crossover1     = "crossover1";
inline constexpr const char* crossover2     = "crossover2";
inline constexpr const char* crossover3     = "crossover3";
inline constexpr const char* crossover4     = "crossover4";
inline constexpr const char* crossover5     = "crossover5";
inline constexpr const char* morphX         = "morphX";
inline constexpr const char* morphY         = "morphY";
inline constexpr const char* macro1         = "macro1";
inline constexpr const char* macro2         = "macro2";
inline constexpr const char* macro3         = "macro3";
inline constexpr const char* macro4         = "macro4";
inline constexpr const char* lfoRate        = "lfoRate";
inline constexpr const char* lfoShape       = "lfoShape";
inline constexpr const char* lfoSync        = "lfoSync";
inline constexpr const char* lfoDivision    = "lfoDivision";

inline constexpr const char* bandSuffixes[] =
{
    "on", "gain", "reconstruct", "partials", "shift", "transpose", "fine",
    "phase", "smooth", "decay", "freeze", "residual", "width", "mix", "mute",
    "texture", "mod", "fold", "sub", "harm", "gate", "quantise"
};

inline juce::String bandId (int band, const juce::String& suffix)
{
    return "b" + juce::String (band + 1) + "_" + suffix;
}

inline juce::String bandId (int band, const char* suffix)
{
    return bandId (band, juce::String (suffix));
}

inline const char* crossoverId (int boundary)
{
    switch (boundary)
    {
        case 0: return crossover1;
        case 1: return crossover2;
        case 2: return crossover3;
        case 3: return crossover4;
        default: return crossover5;
    }
}

} // namespace simulacra::params
