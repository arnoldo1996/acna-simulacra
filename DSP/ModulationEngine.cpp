#include "ModulationEngine.h"

#include <cmath>

namespace simulacra
{

const char* modDestinationName (ModDestination destination)
{
    switch (destination)
    {
        case ModDestination::reconstruct: return "RECONSTRUCT";
        case ModDestination::partials:    return "PARTIALS";
        case ModDestination::shift:       return "SHIFT";
        case ModDestination::transpose:   return "TRANSPOSE";
        case ModDestination::phase:       return "PHASE";
        case ModDestination::smooth:      return "SMOOTH";
        case ModDestination::decay:       return "DECAY";
        case ModDestination::residual:    return "RESIDUAL";
        case ModDestination::texture:     return "TEXTURE";
        case ModDestination::width:       return "WIDTH";
        case ModDestination::mix:         return "MIX";
        case ModDestination::gain:        return "GAIN";
        case ModDestination::outputGain:  return "OUTPUT";
        default:                          return "NONE";
    }
}

ModulationEngine::ModulationEngine()
{
    const Slot initial[8]
    {
        { Source::macro1, ModDestination::reconstruct, 0.0f },
        { Source::macro2, ModDestination::decay, 0.0f },
        { Source::macro3, ModDestination::phase, 0.0f },
        { Source::macro4, ModDestination::residual, 0.0f },
        { Source::lfo, ModDestination::transpose, 0.0f },
        { Source::envelope, ModDestination::texture, 0.0f },
        { Source::random, ModDestination::shift, 0.0f },
        { Source::xyY, ModDestination::phase, 0.0f }
    };

    setSlots (initial, 8);
}

void ModulationEngine::prepare (double newSampleRate)
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 48000.0;
    reset();
}

void ModulationEngine::reset()
{
    lfoPhase = 0.0;
    randomPhase = 0.0;
    envelope = 0.0f;
    envelopeTarget = 0.0f;
    sourceValues.fill (0.0f);
    offsets.fill (0.0f);
}

void ModulationEngine::setSlots (const Slot* newSlots, int count)
{
    for (int i = 0; i < numSlots; ++i)
    {
        const auto slot = i < count && newSlots != nullptr ? newSlots[i] : Slot {};
        slots[(size_t) i].source.store ((int) slot.source);
        slots[(size_t) i].destination.store ((int) slot.destination);
        slots[(size_t) i].depth.store (slot.depth);
    }
}

void ModulationEngine::setMacros (const float* newMacros)
{
    for (int i = 0; i < 4; ++i)
        macros[(size_t) i] = juce::jlimit (0.0f, 1.0f, newMacros != nullptr ? newMacros[i] : 0.0f);
}

void ModulationEngine::setLfo (float rateHz, int shape, bool sync, int division)
{
    lfoRateHz = juce::jlimit (0.01f, 20.0f, rateHz);
    lfoShape = juce::jlimit (0, 3, shape);
    lfoSync = sync;
    lfoDivision = juce::jlimit (0, 5, division);
}

void ModulationEngine::setXY (float x, float y) noexcept
{
    xyX = juce::jlimit (0.0f, 1.0f, x);
    xyY = juce::jlimit (0.0f, 1.0f, y);
}

void ModulationEngine::pushEnvelope (float level) noexcept
{
    envelopeTarget = juce::jlimit (0.0f, 1.0f, level);
}

void ModulationEngine::update (int numSamples, double bpm)
{
    if (numSamples <= 0)
        return;

    const double seconds = (double) numSamples / sampleRate;
    const double beatsPerSecond = juce::jmax (20.0, bpm) / 60.0;
    const double divisionBeats = lfoSync ? std::pow (2.0, (double) (2 - lfoDivision)) : 0.0;
    const double rate = lfoSync ? beatsPerSecond / juce::jmax (0.001, divisionBeats)
                                : (double) lfoRateHz;

    lfoPhase += rate * seconds;
    lfoPhase -= std::floor (lfoPhase);

    double randomRate = rate * 0.5;
    randomPhase += randomRate * seconds;

    if (randomPhase >= 1.0)
    {
        randomPhase -= std::floor (randomPhase);
        randomValue = random.nextFloat() * 2.0f - 1.0f;
        lfoSampleAndHold = randomValue;
    }

    float lfo = 0.0f;
    const float phase = (float) lfoPhase;

    switch (lfoShape)
    {
        case 0: lfo = std::sin (juce::MathConstants<float>::twoPi * phase); break;
        case 1: lfo = 1.0f - 4.0f * std::abs (phase - 0.5f); break;
        case 2: lfo = phase * 2.0f - 1.0f; break;
        default: lfo = lfoSampleAndHold; break;
    }

    const float envelopeCoefficient = 1.0f - std::exp (-(float) seconds / 0.02f);
    envelope += (envelopeTarget - envelope) * envelopeCoefficient;

    sourceValues[(size_t) Source::macro1] = macros[0];
    sourceValues[(size_t) Source::macro2] = macros[1];
    sourceValues[(size_t) Source::macro3] = macros[2];
    sourceValues[(size_t) Source::macro4] = macros[3];
    sourceValues[(size_t) Source::lfo] = lfo * 0.5f + 0.5f;
    sourceValues[(size_t) Source::envelope] = envelope;
    sourceValues[(size_t) Source::random] = randomValue * 0.5f + 0.5f;
    sourceValues[(size_t) Source::xyX] = xyX;
    sourceValues[(size_t) Source::xyY] = xyY;

    offsets.fill (0.0f);

    for (const auto& slot : slots)
    {
        const auto source = (Source) slot.source.load();
        const auto destination = (ModDestination) slot.destination.load();
        const float depth = slot.depth.load();

        if (source == Source::none || std::abs (depth) < 1.0e-5f)
            continue;

        float value = sourceValues[(size_t) source];

        const bool bipolar = source == Source::lfo || source == Source::random;
        if (bipolar)
            value = value * 2.0f - 1.0f;

        offsets[(size_t) destination] += value * depth;
    }
}

float ModulationEngine::getOffset (ModDestination destination) const noexcept
{
    const int index = (int) destination;
    return index >= 0 && index < numModDestinations ? offsets[(size_t) index] : 0.0f;
}

float ModulationEngine::getSourceValue (Source source) const noexcept
{
    const int index = (int) source;
    return index >= 0 && index < (int) Source::count ? sourceValues[(size_t) index] : 0.0f;
}

float ModulationEngine::getMacro (int index) const noexcept
{
    return macros[(size_t) juce::jlimit (0, 3, index)];
}

ModulationEngine::Slot ModulationEngine::getSlot (int index) const noexcept
{
    const auto& slot = slots[(size_t) juce::jlimit (0, numSlots - 1, index)];
    return { (Source) slot.source.load(), (ModDestination) slot.destination.load(), slot.depth.load() };
}

const char* ModulationEngine::sourceName (Source source)
{
    switch (source)
    {
        case Source::none:   return "NONE";
        case Source::macro1: return "MACRO 1";
        case Source::macro2: return "MACRO 2";
        case Source::macro3: return "MACRO 3";
        case Source::macro4: return "MACRO 4";
        case Source::lfo:    return "LFO 1";
        case Source::envelope: return "ENVELOPE";
        case Source::random: return "RANDOM";
        case Source::xyX:    return "XY X";
        case Source::xyY:    return "XY Y";
        default:             return "NONE";
    }
}

} // namespace simulacra
