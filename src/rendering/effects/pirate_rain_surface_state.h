#pragma once

#include <DirectXMath.h>
#include "pirate_rain_visual_settings.h"

namespace PirateRainSurface
{
// Published once by ConfigureRenderSceneLighting for the real Render frame.
// x is current resolved precipitation, never the retained surface wetness.
// yzw are reserved. Per-object capture copies this value without weather work.
inline DirectX::XMFLOAT4 frameParams{};
inline DirectX::XMFLOAT4 DetailParams()
{
    const auto& value = PirateRainVisual::settings;
    return {value.oceanRipplesEnabled ? value.oceanRippleStrength : 0.0f,
        value.puddleRipplesEnabled ? value.puddleRippleStrength : 0.0f,
        value.rippleHeight, value.rippleRadius};
}
inline DirectX::XMFLOAT4 MotionParams()
{
    const auto& value = PirateRainVisual::settings;
    return {value.rippleLifetime, value.runoffEnabled ? value.runoffStrength : 0.0f,
        value.runoffSpeed, 0.0f};
}
}
