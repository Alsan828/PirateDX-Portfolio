#pragma once

#include "rendering/lighting/pirate_render_reflection_target_policy.h"

static_assert(kOceanQualityHigh == PirateRenderReflectionTargetPolicy::High &&
    kOceanQualityMedium == PirateRenderReflectionTargetPolicy::Medium &&
    kOceanQualityLow == PirateRenderReflectionTargetPolicy::Low &&
    kRenderWidth == 1920 && kRenderHeight == 1080,
    "Shared reflection target policy must track DX11 quality indices and base extent.");

// Existing reflection resources only. Never change oceanQuality or the water
// shader quality constants: this is an explicit homeport Performance choice.
UINT WaterReflectionWidthForTarget(size_t reflectionTarget);
UINT WaterReflectionHeightForTarget(size_t reflectionTarget);

namespace TownReflectionTarget
{
inline unsigned Requested()
{
    return static_cast<unsigned>(TownGraphicsSettings::ReflectionTestOverride()
        ? TownGraphicsSettings::ReflectionEnvironment() : std::clamp(g_game.townReflectionPrecision, 0, 2));
}
inline size_t OriginalTarget()
{
    return static_cast<size_t>(std::clamp(g_game.debugOceanQuality, kOceanQualityHigh, kOceanQualityLow));
}
inline size_t selected = 0, original = 0;
inline bool initialized = false, effective = false, eligible = false;
inline const char* reason = "off";
inline uint64_t revision = 0;

inline PirateRenderReflectionTargetPolicy::ScopeReason ScopeReasonCode()
{
    using Scope = PirateRenderReflectionTargetPolicy::ScopeReason;
    if (!Requested()) return Scope::Original;
    if (g_townVisualLab.enabled || g_townWorldLightLab.enabled || g_goldenwakeWalkLab.enabled)
        return Scope::IndependentLab;
    if (!TownPerformanceFeatureScope()) return Scope::OutsideHomeportPerformance;
    // Render can displace the eye during an impulse. Exclude that interval so
    // the unmodified camera position here is exactly the eye used this frame.
    if (g_game.cameraImpulse.remaining > 0.0f && g_game.cameraImpulse.duration > 0.001f)
        return Scope::CameraImpulse;
    const XMFLOAT3 eye = g_game.camera.position;
    if (!std::isfinite(eye.x) || !std::isfinite(eye.y) || !std::isfinite(eye.z))
        return Scope::NonfiniteCamera;
    const float waterY = PlayerWaterSurfaceY(eye);
    if (!std::isfinite(waterY) || !(eye.y > waterY + 0.05f))
        return Scope::CameraAtOrBelowWater;
    return Scope::Eligible;
}
inline const char* ScopeReason()
{
    const auto code = ScopeReasonCode();
    return code == PirateRenderReflectionTargetPolicy::ScopeReason::Eligible
        ? nullptr : PirateRenderReflectionTargetPolicy::ReasonString(
            PirateRenderReflectionTargetPolicy::AsReason(code));
}

// Called once at frame start, before resource/history changes and all queries.
// Subsequent rendering and sampling read this one frozen choice.
inline bool BeginFrame()
{
    const unsigned requested = Requested();
    const size_t oldSelected = selected, oldOriginal = original;
    const bool oldEffective = effective;
    const char* oldReason = reason;
    const auto available=[](size_t target) {
        return g_renderer.waterReflectionRtv[target] &&
            g_renderer.waterReflectionDepthView[target] &&
            g_renderer.waterReflectionSrv[target] &&
            g_renderer.waterReflectionDepthSrv[target];
    };
    const auto choice=PirateRenderReflectionTargetPolicy::Select({
        static_cast<unsigned>(OriginalTarget()),requested,
        ReflectionBudget::requested,g_game.scene==SceneKind::WorldMap,
        g_game.camera.position.y,available(kOceanQualityMedium),
        available(kOceanQualityLow),ScopeReasonCode()});
    original=choice.original;selected=choice.selected;
    effective=choice.effective;eligible=choice.eligible;
    reason=PirateRenderReflectionTargetPolicy::ReasonString(choice.reason);
    const bool changed = initialized
        ? oldSelected != selected || oldOriginal != original || oldEffective != effective
        : effective;
    if (!initialized || changed || std::strcmp(oldReason, reason) != 0) ++revision;
    initialized = true;
    return changed;
}

inline size_t ActiveTarget()
{
    return initialized ? selected : OriginalTarget();
}
inline void WriteJson(std::ostream& out)
{
    out << ",\"town_reflection_requested\":" << Requested()
        << ",\"town_reflection_effective\":" << (effective ? "true" : "false")
        << ",\"town_reflection_eligible\":" << (eligible ? "true" : "false")
        << ",\"town_reflection_target\":" << ActiveTarget()
        << ",\"town_reflection_original_target\":" << OriginalTarget()
        << ",\"town_reflection_revision\":" << revision
        << ",\"town_reflection_reason\":" << std::quoted(reason)
        << ",\"town_reflection_visible_quality_tradeoff\":" << (effective && selected != original ? "true" : "false");
}
inline void WriteCsvHeader(std::ostream& out)
{
    out << ",town_reflection_requested,town_reflection_effective,town_reflection_eligible,town_reflection_target,town_reflection_original_target,town_reflection_revision,town_reflection_reason";
}
inline void WriteCsv(std::ostream& out)
{
    out << ',' << Requested() << ',' << effective << ',' << eligible << ',' << ActiveTarget()
        << ',' << OriginalTarget() << ',' << revision << ',' << reason;
}
}
