#pragma once

#include <algorithm>
#include <cmath>
#include <DirectXMath.h>

namespace ShipLanternTuning
{
inline constexpr float kIntensityAtOneX = 3.0f;
inline constexpr float kMaxIntensity = 5.0f;
struct Settings
{
    // Keep physical intensity in named presets; the UI displays a ratio to the new default.
    float intensity = kIntensityAtOneX;
    bool swingEnabled = true;
    float swingDegrees = 12.0f;
    float swingSpeed = 1.0f;
};
inline Settings settings;
}

namespace PirateRender
{
// Adventurer source coordinates: X/right, Y/up, Z/bow. The fixed bracket
// starts at this pivot; the hanger, frame and glass rotate together below it.
inline constexpr DirectX::XMFLOAT3 kShipBowLanternPivot{0.0f, 2.60f, 7.65f};
inline constexpr DirectX::XMFLOAT3 kShipBowLanternLight{0.0f, 2.20f, 7.65f};

inline DirectX::XMMATRIX ShipBowLanternMotion(float timeSeconds, float windGust,
    const ShipLanternTuning::Settings& settings)
{
    using namespace DirectX;
    if (!settings.swingEnabled || settings.swingDegrees <= 0.0f)
        return XMMatrixIdentity();
    // Evaluate the simulation clock, never advance animation in a draw pass.
    // Main view, reflections, shadows and the light centre get the same pose,
    // including when paused or comparing parameter presets on a frozen frame.
    const double time = static_cast<double>(timeSeconds) * std::clamp(settings.swingSpeed, .25f, 2.0f);
    const float amplitude = XMConvertToRadians(std::clamp(settings.swingDegrees, 0.0f, 24.0f)) *
        (.75f + .25f * std::clamp(windGust, 0.0f, 1.0f));
    const float roll = amplitude * static_cast<float>(.72 * std::sin(time * 2.05) +
        .28 * std::sin(time * 1.17 + .80));
    const float pitch = amplitude * static_cast<float>(std::sin(time * 1.61 + .50));
    const auto& pivot = kShipBowLanternPivot;
    return XMMatrixTranslation(-pivot.x, -pivot.y, -pivot.z) *
        XMMatrixRotationRollPitchYaw(pitch, 0.0f, roll) *
        XMMatrixTranslation(pivot.x, pivot.y, pivot.z);
}
}
