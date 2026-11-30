#pragma once

#include <cmath>

namespace simulacra
{

/** Phase helpers shared by the residual and additive paths. */
class PhaseEngine
{
public:
    static float wrap (float phase) noexcept
    {
        return phase - std::floor (phase);
    }

    static void rotate (float& re, float& im, float degrees) noexcept
    {
        if (std::abs (degrees) < 1.0e-4f)
            return;

        const float radians = degrees * 0.017453292519943295f;
        const float c = std::cos (radians);
        const float s = std::sin (radians);
        const float r = re * c - im * s;
        const float i = re * s + im * c;
        re = r;
        im = i;
    }

    /** Deterministic bipolar noise in -1..1 for a bin/frame pair. */
    static float hashNoise (int bin, unsigned int seed) noexcept
    {
        unsigned int x = (unsigned int) bin * 0x9e3779b9u + seed * 0x85ebca6bu;
        x ^= x >> 16;
        x *= 0x7feb352du;
        x ^= x >> 15;
        x *= 0x846ca68bu;
        x ^= x >> 16;

        return (float) (x & 0x00ffffffu) / 8388607.5f - 1.0f;
    }
};

} // namespace simulacra
