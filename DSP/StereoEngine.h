#pragma once

#include "SimulacraTypes.h"

namespace simulacra
{

/** Channel-format helpers for L/R and Mid/Side operation. */
class StereoEngine
{
public:
    static void encode (float& left, float& right, StereoMode mode) noexcept
    {
        if (mode == StereoMode::midSide)
        {
            const float mid = (left + right) * 0.5f;
            const float side = (left - right) * 0.5f;
            left = mid;
            right = side;
        }
    }

    static void decode (float& left, float& right, StereoMode mode) noexcept
    {
        if (mode == StereoMode::midSide)
        {
            const float mid = left;
            const float side = right;
            left = mid + side;
            right = mid - side;
        }
    }

    /** Width in the 0..2 range, applied to a complex stereo bin (M/S). */
    static void applyWidth (float& leftRe, float& leftIm,
                            float& rightRe, float& rightIm,
                            float width) noexcept
    {
        if (std::abs (width - 1.0f) < 1.0e-4f)
            return;

        const float midRe = (leftRe + rightRe) * 0.5f;
        const float midIm = (leftIm + rightIm) * 0.5f;
        const float sideRe = (leftRe - rightRe) * 0.5f;
        const float sideIm = (leftIm - rightIm) * 0.5f;

        const float scaledSideRe = sideRe * width;
        const float scaledSideIm = sideIm * width;

        leftRe = midRe + scaledSideRe;
        leftIm = midIm + scaledSideIm;
        rightRe = midRe - scaledSideRe;
        rightIm = midIm - scaledSideIm;
    }
};

} // namespace simulacra
