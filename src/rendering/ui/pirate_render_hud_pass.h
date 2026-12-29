#pragma once

#include <array>

namespace PirateRender
{
enum class ColorLoad { Preserve, Clear };

// Presentation color target, no depth attachment, full viewport, triangle
// mesh pipeline, disabled depth and opaque initial blend. Individual UI
// helpers may change pipeline/blend afterwards; their order remains intact.
struct HudPassDescription
{
    float width = 0.0f;
    float height = 0.0f;
    ColorLoad colorLoad = ColorLoad::Preserve;
    std::array<float, 4> clearColor{};
};
}
