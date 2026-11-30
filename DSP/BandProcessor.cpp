#include "BandProcessor.h"

#include <cmath>

namespace simulacra
{

BandProcessor::BandProcessor() = default;

void BandProcessor::prepare (double sampleRate, int /*fftSize*/, int /*numBins*/)
{
    smoothingCoefficient = 1.0f - std::exp (-1.0f / (0.025f * (float) juce::jmax (1.0, sampleRate)));
    reset();
}

void BandProcessor::reset()
{
    current = BandParameters {};
    target = BandParameters {};
    previousFreeze = FreezeMode::off;
    captureRequested = false;
    energy = 0.0f;
    activity = 1.0f;
    freezeMix = 0.0f;
}

void BandProcessor::setTarget (const BandParameters& newTarget)
{
    if (newTarget.freeze == FreezeMode::hold && previousFreeze != FreezeMode::hold)
        captureRequested = true;

    previousFreeze = newTarget.freeze;
    target = newTarget;
}

void BandProcessor::advance (int numSamples)
{
    const float amount = juce::jlimit (0.0f, 1.0f, smoothingCoefficient * (float) juce::jmax (1, numSamples));

    auto blend = [amount] (float& value, float destination)
    {
        value += (destination - value) * amount;
    };

    blend (current.gainDb, target.gainDb);
    blend (current.reconstruct, target.reconstruct);
    blend (current.shiftSemitones, target.shiftSemitones);
    blend (current.transposeSemitones, target.transposeSemitones);
    blend (current.fineCents, target.fineCents);
    blend (current.phaseDegrees, target.phaseDegrees);
    blend (current.smooth, target.smooth);
    blend (current.decayMs, target.decayMs);
    blend (current.residual, target.residual);
    blend (current.texture, target.texture);
    blend (current.width, target.width);
    blend (current.mix, target.mix);
    blend (current.modDepth, target.modDepth);
    blend (current.fold, target.fold);
    blend (current.subharmonic, target.subharmonic);
    blend (current.harmonic, target.harmonic);
    blend (current.gate, target.gate);
    blend (current.quantise, target.quantise);

    current.partials = target.partials;
    current.enabled = target.enabled;
    current.mute = target.mute;
    current.solo = target.solo;
    current.freeze = target.freeze;

    const float targetActivity = (current.enabled && ! current.mute) ? 1.0f : 0.0f;
    activity += (targetActivity - activity) * amount;

    const float targetFreeze = current.freeze == FreezeMode::hold ? 1.0f : 0.0f;
    freezeMix += (targetFreeze - freezeMix) * juce::jlimit (0.0f, 1.0f, amount * 1.5f);
}

bool BandProcessor::consumeCaptureRequest() noexcept
{
    const bool requested = captureRequested;
    captureRequested = false;
    return requested;
}

} // namespace simulacra
