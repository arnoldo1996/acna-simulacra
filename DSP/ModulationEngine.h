#pragma once

#include "SimulacraTypes.h"

#include <array>
#include <atomic>

namespace simulacra
{

const char* modDestinationName (ModDestination destination);

/**
    Block-rate modulation matrix.

    Four macros, one LFO, an envelope follower, a random source and the two XY
    axes can be routed to the engine destinations. Offsets are normalised so
    the processor can add them straight to parameter values.
*/
class ModulationEngine
{
public:
    static constexpr int numSlots = 8;

    enum class Source
    {
        none = 0,
        macro1,
        macro2,
        macro3,
        macro4,
        lfo,
        envelope,
        random,
        xyX,
        xyY,
        count
    };

    struct Slot
    {
        Source source = Source::none;
        ModDestination destination = ModDestination::reconstruct;
        float depth = 0.0f;
    };

    ModulationEngine();

    void prepare (double sampleRate);
    void reset();

    void setSlots (const Slot* newSlots, int count);
    void setMacros (const float* macros);
    void setLfo (float rateHz, int shape, bool sync, int division);
    void setXY (float x, float y) noexcept;
    void pushEnvelope (float level) noexcept;

    void update (int numSamples, double bpm);

    float getOffset (ModDestination destination) const noexcept;
    float getSourceValue (Source source) const noexcept;
    float getLfoPhase() const noexcept { return (float) lfoPhase; }
    float getEnvelope() const noexcept { return envelope; }
    float getMacro (int index) const noexcept;
    Slot getSlot (int index) const noexcept;

    static const char* sourceName (Source source);

private:
    struct AtomicSlot
    {
        std::atomic<int> source { 0 };
        std::atomic<int> destination { 0 };
        std::atomic<float> depth { 0.0f };
    };

    double sampleRate = 48000.0;

    std::array<AtomicSlot, numSlots> slots {};
    std::array<float, 4> macros {};
    std::array<float, (size_t) Source::count> sourceValues {};
    std::array<float, numModDestinations> offsets {};

    float lfoRateHz = 0.5f;
    int lfoShape = 0;
    bool lfoSync = false;
    int lfoDivision = 2;
    double lfoPhase = 0.0;
    float lfoSampleAndHold = 0.0f;

    float envelopeTarget = 0.0f;
    float envelope = 0.0f;

    float randomValue = 0.0f;
    double randomPhase = 0.0;

    float xyX = 0.5f;
    float xyY = 0.5f;

    juce::Random random;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ModulationEngine)
};

} // namespace simulacra
