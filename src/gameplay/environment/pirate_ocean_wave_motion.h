#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

// The Seascape field that owns
// ordinary near-water geometry translates each octave rigidly at roughly one
// ninth of deep-water phase speed, so a stationary camera reads it as a sheet
// being dragged. Speed adjustments run separately for the long, middle and fine
// octaves. Optional shape evolution drifts the domain warp so crests reshape.
//
// Shader constants hold (multiplier - 1) and a per-band continuity offset.
// All-zero constants, the disabled state, reproduce the original field exactly.
// Speed edits preserve the phase of each wave band.
// Zero shape evolution restores the unwarped field.
// Disabling the adjustment gives the exact original comparison.
namespace OceanWaveMotion
{
struct Settings
{
    bool enabled = true;
    float longSpeed = 1.5f, midSpeed = 2.5f, fineSpeed = 5.0f, morph = 0.65f;
};
inline constexpr Settings LegacyPreset() { return {false, 1.5f, 2.5f, 5.0f, 1.0f}; }
inline Settings settings{};

inline constexpr float kMinSpeed = .5f, kMaxLongSpeed = 4.f, kMaxMidSpeed = 6.f, kMaxFineSpeed = 10.f;
inline constexpr float kMaxMorph = 3.f;

inline bool Same(const Settings& a, const Settings& b)
{
    return a.enabled == b.enabled && a.longSpeed == b.longSpeed && a.midSpeed == b.midSpeed &&
        a.fineSpeed == b.fineSpeed && a.morph == b.morph;
}
inline bool InRange(float value, float minimum, float maximum)
{
    return std::isfinite(value) && value >= minimum && value <= maximum;
}
inline bool Valid(const Settings& s)
{
    return InRange(s.longSpeed, kMinSpeed, kMaxLongSpeed) && InRange(s.midSpeed, kMinSpeed, kMaxMidSpeed) &&
        InRange(s.fineSpeed, kMinSpeed, kMaxFineSpeed) && InRange(s.morph, 0.f, kMaxMorph);
}
inline bool IsDefault() { return Same(settings, Settings{}); }
inline void Reset() { settings = {}; }

// Presets without the extension retain the original off state.
inline constexpr const char* keys[] = {"waveMotion.enabled", "waveMotion.longSpeed", "waveMotion.midSpeed",
    "waveMotion.fineSpeed", "waveMotion.morph"};
inline constexpr const char* labels[] = {"Wave speed adjustment", "Long-wave speed",
    "Mid-wave speed", "Fine-wave speed", "Fine-wave shape evolution"};
inline std::array<double, 5> Values(const Settings& s)
{
    return {s.enabled ? 1.0 : 0.0, double(s.longSpeed), double(s.midSpeed), double(s.fineSpeed), double(s.morph)};
}
inline bool ValidValues(const std::array<double, 5>& v)
{
    for (double x : v) if (!std::isfinite(x)) return false;
    return (v[0] == 0 || v[0] == 1) && v[1] >= kMinSpeed && v[1] <= kMaxLongSpeed &&
        v[2] >= kMinSpeed && v[2] <= kMaxMidSpeed && v[3] >= kMinSpeed && v[3] <= kMaxFineSpeed &&
        v[4] >= 0 && v[4] <= kMaxMorph;
}
inline Settings FromValues(const std::array<double, 5>& v)
{
    return {v[0] != 0, float(v[1]), float(v[2]), float(v[3]), float(v[4])};
}

// Runtime band clocks: index 0 fine, 1 mid, 2 long, 3 morph.
struct Runtime
{
    std::array<float, 4> rate{}, offset{};
    float lastTime = 0;
    bool initialized = false;
};
inline Runtime runtime{};
inline std::uint64_t revision = 0;

inline std::array<float, 4> Targets(const Settings& s)
{
    if (!s.enabled) return {0, 0, 0, 0};
    return {s.fineSpeed - 1.f, s.midSpeed - 1.f, s.longSpeed - 1.f, s.morph};
}
inline void Update(float time)
{
    time = std::isfinite(time) ? time : 0.f;
    const Settings s = Valid(settings) ? settings : Settings{};
    const auto target = Targets(s);
    bool changed = false;
    if (!s.enabled)
    {
        // Exact original constants for comparison.
        changed = runtime.rate != std::array<float, 4>{} || runtime.offset != std::array<float, 4>{};
        runtime.rate = {};
        runtime.offset = {};
    }
    else if (!runtime.initialized || time < runtime.lastTime)
    {
        // New world clock: start from the original phase at this moment.
        for (std::size_t k = 0; k < 4; ++k) { runtime.rate[k] = target[k]; runtime.offset[k] = -target[k] * time; }
        changed = true;
    }
    else
    {
        // Zero shape evolution restores the unwarped field. Preserve travel phases.
        constexpr std::size_t morphClock = 3;
        if (target[morphClock] == 0.0f)
        {
            changed = runtime.rate[morphClock] != 0.0f || runtime.offset[morphClock] != 0.0f;
            runtime.rate[morphClock] = 0.0f;
            runtime.offset[morphClock] = 0.0f;
        }
        for (std::size_t k = 0; k < 4; ++k)
        {
            if (runtime.rate[k] == target[k]) continue;
            // Keep rate * time + offset continuous across the edit.
            runtime.offset[k] += (runtime.rate[k] - target[k]) * time;
            runtime.rate[k] = target[k];
            changed = true;
        }
    }
    runtime.lastTime = time;
    runtime.initialized = true;
    if (changed) ++revision;
}
} // namespace OceanWaveMotion
