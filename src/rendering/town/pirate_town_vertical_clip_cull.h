#pragma once
#include <array>
#include <cmath>

// Input corners must bound the complete world-space curved geometry AFTER
// world/view/projection, but BEFORE the mesh VS screen-space horizon arc.
// This helper owns no game state and is also used by the offline math audit.
namespace TownVerticalClipCull
{
struct Point { float x, y, z, w; };
enum class Outside { None, Above, Below };

inline Outside Classify(const std::array<Point, 8>& corners)
{
    // meshShader::VSMain subtracts at most 1.44 * .050 = .072 times
    // clip W from clip Y. Round that bound UP and leave additional NDC room
    // for float transforms/raster rounding. A disabled arc is covered too.
    constexpr double maxScreenDrop = .073;
    constexpr double padding = .002;
    bool above = true, below = true;
    for (const auto& p : corners)
    {
        // Near/eye-plane crossings and nonfinite envelopes retain geometry.
        // Positive W throughout the convex box is required by the proof.
        if (!std::isfinite(p.x) || !std::isfinite(p.y) ||
            !std::isfinite(p.z) || !std::isfinite(p.w) || p.w <= 1.f)
            return Outside::None;
        // Both expressions are affine in the input box. Their extrema occur
        // at its corners; no centre-only or previous-frame visibility test.
        above = above && double(p.y) > (1.0 + maxScreenDrop + padding) * double(p.w);
        below = below && double(p.y) < -(1.0 + padding) * double(p.w);
    }
    return above ? Outside::Above : below ? Outside::Below : Outside::None;
}
}
