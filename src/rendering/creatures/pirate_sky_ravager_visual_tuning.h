#pragma once
#include <algorithm>
#include <cmath>

// Session-only visual controls shared by the ImGui workbench and Sky effects.
// Never serialized, and unaffected by form switches or cloud/weather resets.
namespace PirateSkyRavager::VisualTuning
{
inline constexpr float DefaultCloudWispDensity=1.0f;
inline float cloudWispDensity=DefaultCloudWispDensity;
inline float CloudWispDensity()
{
    return std::isfinite(cloudWispDensity)?std::clamp(cloudWispDensity,0.0f,4.0f):DefaultCloudWispDensity;
}
}
