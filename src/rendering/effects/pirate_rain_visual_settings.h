#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

// Shared by the F1 registry, CPU rain batches and shader parameter upload.
// Rain art settings, shared by F1, snapshots and the world-space rain pass.
namespace PirateRainVisual
{
struct Settings
{
    bool airborneEnabled = true;
    bool impactsEnabled = true;
    bool oceanRipplesEnabled = true;
    bool puddleRipplesEnabled = true;
    bool runoffEnabled = true;
    bool downpourEnabled = true;
    bool farVeilEnabled = true;
    float downpourBoost = 8.0f;
    float downpourStart = 0.25f;
    float coverageScale = 0.85f;
    float volumeHeight = 18.0f;
    float minimumPixelWidth = 1.25f;
    float rainBrightness = 1.35f;
    float farVeilStrength = 1.35f;
    float farVeilWidth = 2.5f;
    float rainDensity = 1.0f;
    float rainOpacity = 1.0f;
    float rainWidth = 1.0f;
    float rainSpeed = 1.0f;
    float rainTrail = 1.0f;
    float rainWind = 1.0f;
    std::array<float, 3> layerDensity{1.0f, 1.0f, 1.0f};
    float impactDensity = 1.0f;
    float impactSize = 1.0f;
    float impactHeight = 1.0f;
    float impactOpacity = 1.0f;
    float oceanRippleStrength = 1.0f;
    float puddleRippleStrength = 1.0f;
    float rippleRadius = 1.0f;
    float rippleLifetime = 1.0f;
    float runoffStrength = 1.0f;
    float runoffSpeed = 1.0f;
    float rippleHeight = 0.00038f;
};

inline const Settings defaults{};
inline Settings settings{};
inline std::uint64_t revision = 0;

inline constexpr float maximumLayerDensity = 16.0f;
struct Statistics
{
    std::array<std::size_t, 3> candidates{}, visible{};
    std::array<float, 3> requested{}, effective{};
    std::size_t drawCalls = 0;
    bool limited = false;
};
inline Statistics statistics{};

// Preset application and explicit reset invalidate transient effects. Ordinary
// live sliders do not call this: density fades and born splash trajectories stay
// continuous while the user adjusts the appearance.
inline void ResetTransient() noexcept { ++revision; }

inline float Bounded(float value, float minimum, float maximum, float fallback = 1.0f) noexcept
{
    if (!std::isfinite(value)) value = fallback;
    return value < minimum ? minimum : (value > maximum ? maximum : value);
}

inline float DownpourAmount(float precipitation) noexcept
{
    if (!settings.downpourEnabled) return 0.0f;
    const float start = Bounded(settings.downpourStart, 0.0f, 0.8f, 0.25f);
    const float amount = Bounded((precipitation - start) / (1.0f - start), 0.0f, 1.0f, 0.0f);
    return amount * amount * (3.0f - 2.0f * amount);
}

inline float RequestedLayerDensity(std::size_t layer, float precipitation = 1.0f) noexcept
{
    if (layer >= settings.layerDensity.size()) return 0.0f;
    const float boost = 1.0f + (Bounded(settings.downpourBoost, 1.0f, 12.0f, 8.0f) - 1.0f) *
        DownpourAmount(precipitation);
    return Bounded(settings.rainDensity, 0.0f, 4.0f) *
        Bounded(settings.layerDensity[layer], 0.0f, 2.0f) * boost;
}

inline float EffectiveLayerDensity(std::size_t layer, float precipitation = 1.0f) noexcept
{
    return Bounded(RequestedLayerDensity(layer, precipitation), 0.0f,
        settings.downpourEnabled ? maximumLayerDensity : 2.0f, 0.0f);
}
}
