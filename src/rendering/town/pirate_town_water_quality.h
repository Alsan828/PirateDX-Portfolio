#pragma once

// Only the water draw reads this override. Global ocean, reflection and spray
// settings remain independent, including when leaving the actual homeport.
namespace TownWaterQuality
{
inline int Requested() { return std::clamp(g_game.townWaterQuality, -1, kOceanQualityLow); }
inline int OriginalQuality() { return std::clamp(g_game.debugOceanQuality, kOceanQualityHigh, kOceanQualityLow); }
inline int requested = -1, original = kOceanQualityHigh, actual = kOceanQualityHigh;
inline bool initialized = false, eligible = false, effective = false;
inline const char* reason = "not_initialized";
inline uint64_t revision = 0;
inline const char* Name(int quality)
{
    return quality < 0 ? "ORIGINAL" : quality == kOceanQualityHigh ? "HIGH" :
        quality == kOceanQualityMedium ? "MEDIUM" : "LOW";
}
inline const char* ScopeReason()
{
    using Reason=PirateRender::OriginalWaterQualityScopeReasonCpu79b;
    const auto result=PirateRender::ResolveOriginalWaterQualityScopeCpu79b(
        TownGraphicsSettings::CaptureConflict(),
        g_townVisualLab.enabled || g_townWorldLightLab.enabled || g_goldenwakeWalkLab.enabled,
        []{return std::optional<bool>(TownPerformanceFeatureScope());},
        []{return g_game.cameraImpulse.remaining>0.f && g_game.cameraImpulse.duration>0.001f;},
        []()->std::optional<Reason> {
            const auto eye=g_game.camera.position;
            if(!std::isfinite(eye.x) || !std::isfinite(eye.y) || !std::isfinite(eye.z))return Reason::NonfiniteCamera;
            const float waterY=PlayerWaterSurfaceY(eye);
            if(!std::isfinite(waterY) || !(eye.y>waterY+0.05f))return Reason::CameraAtOrBelowWater;
            return Reason::Eligible;
        });
    if(!result)throw std::runtime_error("Original DX11 water quality scope unexpectedly unresolved.");
    return PirateRender::OriginalWaterQualityScopeReasonNameCpu79b(*result);
}
// Freeze before history invalidation and any GPU queries for this frame.
inline bool BeginFrame()
{
    const int oldRequested = requested, oldOriginal = original, oldActual = actual;
    const bool oldEligible = eligible, oldEffective = effective;
    const char* oldReason = reason;
    requested = Requested(); original = OriginalQuality(); actual = original;
    reason = ScopeReason(); eligible = reason == nullptr; effective = eligible && requested >= 0;
    if (effective)
    {
        actual = requested;
        reason = actual == kOceanQualityHigh ? "town_water_high" :
            actual == kOceanQualityMedium ? "town_water_medium" : "town_water_low";
    }
    else if (eligible) reason = "original";
    const bool changed = !initialized || oldRequested != requested || oldOriginal != original ||
        oldActual != actual || oldEligible != eligible || oldEffective != effective || std::strcmp(oldReason, reason) != 0;
    if (changed) ++revision;
    initialized = true;
    return changed;
}
inline int ActiveQuality() { return initialized ? actual : OriginalQuality(); }
inline bool VisibleQualityTradeoff() { return effective && actual > kOceanQualityHigh; }
inline void WriteJson(std::ostream& out)
{
    out << ',' << std::quoted("town_water_requested") << ':' << requested
        << ',' << std::quoted("town_water_actual") << ':' << ActiveQuality()
        << ',' << std::quoted("town_water_original") << ':' << original
        << ',' << std::quoted("town_water_eligible") << ':' << (eligible ? "true" : "false")
        << ',' << std::quoted("town_water_effective") << ':' << (effective ? "true" : "false")
        << ',' << std::quoted("town_water_reason") << ':' << std::quoted(reason)
        << ',' << std::quoted("town_water_revision") << ':' << revision
        << ',' << std::quoted("town_water_visible_quality_tradeoff") << ':' << (VisibleQualityTradeoff() ? "true" : "false");
}
inline void WriteCsvHeader(std::ostream& out)
{
    out << ",town_water_requested,town_water_actual,town_water_original,town_water_eligible,town_water_effective,town_water_reason,town_water_revision,town_water_visible_quality_tradeoff";
}
inline void WriteCsv(std::ostream& out)
{
    out << ',' << requested << ',' << ActiveQuality() << ',' << original << ',' << eligible << ',' << effective
        << ',' << reason << ',' << revision << ',' << VisibleQualityTradeoff();
}
}
