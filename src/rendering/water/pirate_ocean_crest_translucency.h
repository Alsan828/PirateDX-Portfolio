#pragma once

#include <array>
#include <cmath>
#include <DirectXMath.h>

// Optional crest-translucency candidate (2026-11-20). Sunlight scattered
// through the thin upper part of a wave reaches the camera from the face turned
// away from the sun, giving crests a turquoise glow. The existing crest
// transmission only fires when the camera looks almost straight into the sun;
// this term follows the actual displaced wave height, so the glow stays
// attached to each moving crest and also reads with the sun to the side.
// Lighting only: wave height, buoyancy and physics queries are unchanged.
// Disabled => zero strength constant => the shader branch is skipped exactly.
namespace OceanCrestTranslucency
{
struct Settings
{
    bool enabled = false;
    float strength = 1.0f;       // overall glow
    float distortion = 0.45f;    // how far the surface normal bends the light path
    float focus = 4.0f;          // backlight falloff power: higher = tighter around the sun
    float heightContrast = 1.0f; // >1 confines glow to the highest crests
    float viewGlow = 0.35f;      // scattered glow on camera-facing crest faces
};
inline Settings settings{};

inline constexpr float kMaxStrength = 4.f, kMaxDistortion = 1.f, kMinFocus = 1.f, kMaxFocus = 16.f;
inline constexpr float kMinHeightContrast = .25f, kMaxHeightContrast = 3.f, kMaxViewGlow = 2.f;

inline bool Same(const Settings& a, const Settings& b)
{
    return a.enabled == b.enabled && a.strength == b.strength && a.distortion == b.distortion &&
        a.focus == b.focus && a.heightContrast == b.heightContrast && a.viewGlow == b.viewGlow;
}
inline bool InRange(float value, float minimum, float maximum)
{
    return std::isfinite(value) && value >= minimum && value <= maximum;
}
inline bool Valid(const Settings& s)
{
    return InRange(s.strength, 0.f, kMaxStrength) && InRange(s.distortion, 0.f, kMaxDistortion) &&
        InRange(s.focus, kMinFocus, kMaxFocus) && InRange(s.heightContrast, kMinHeightContrast, kMaxHeightContrast) &&
        InRange(s.viewGlow, 0.f, kMaxViewGlow);
}
inline bool IsDefault() { return Same(settings, Settings{}); }
inline void Reset() { settings = {}; }

// Optional preset extension: written only when different from the default, so
// older authored presets keep their strict field set and load as "off".
inline constexpr const char* keys[] = {"crestTranslucency.enabled", "crestTranslucency.strength",
    "crestTranslucency.distortion", "crestTranslucency.focus", "crestTranslucency.heightContrast",
    "crestTranslucency.viewGlow"};
inline constexpr const char* labels[] = {"Crest translucency (candidate)", "Translucency strength",
    "Light-path distortion", "Backlight focus", "Crest height contrast", "Camera-facing glow"};
inline std::array<double, 6> Values(const Settings& s)
{
    return {s.enabled ? 1.0 : 0.0, double(s.strength), double(s.distortion), double(s.focus),
        double(s.heightContrast), double(s.viewGlow)};
}
inline bool ValidValues(const std::array<double, 6>& v)
{
    for (double x : v) if (!std::isfinite(x)) return false;
    return (v[0] == 0 || v[0] == 1) && v[1] >= 0 && v[1] <= kMaxStrength && v[2] >= 0 && v[2] <= kMaxDistortion &&
        v[3] >= kMinFocus && v[3] <= kMaxFocus && v[4] >= kMinHeightContrast && v[4] <= kMaxHeightContrast &&
        v[5] >= 0 && v[5] <= kMaxViewGlow;
}
inline Settings FromValues(const std::array<double, 6>& v)
{
    return {v[0] != 0, float(v[1]), float(v[2]), float(v[3]), float(v[4]), float(v[5])};
}

// x strength (0 = off), y distortion, z focus, w height contrast; second row x view glow.
inline std::array<DirectX::XMFLOAT4, 2> Constants()
{
    const Settings s = Valid(settings) ? settings : Settings{};
    if (!s.enabled || s.strength <= 0.f) return {DirectX::XMFLOAT4{0, 0, 1, 1}, DirectX::XMFLOAT4{0, 0, 0, 0}};
    return {DirectX::XMFLOAT4{s.strength, s.distortion, s.focus, s.heightContrast},
        DirectX::XMFLOAT4{s.viewGlow, 0, 0, 0}};
}
} // namespace OceanCrestTranslucency
