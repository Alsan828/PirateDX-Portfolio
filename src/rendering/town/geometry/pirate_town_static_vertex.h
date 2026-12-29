#pragma once

// Included after the object eligibility helpers. No shader, geometry or
// constant mutation occurs here; BindAuthoredMaterial selects the real VS.
namespace TownStaticVertex
{
inline const int requestOverride = TownFeatureEnvironmentOverride(L"PIRATEDX_TOWN_STATIC_VERTEX");
inline bool Requested()
{
    // The ordinary menu town test can use the same immutable vertex stream.
    // Explicit diagnostic OFF/ON selections continue to take precedence.
    return TownFeatureRequested(requestOverride,
        g_townGameplayTestActive && !TownLosslessTestRenderScope());
}
inline const bool prepassConflict = TownEnvironmentFlag(L"PIRATEDX_TOWN_DEPTH_PREPASS", false);
inline bool enabled = false;
inline bool runtimeDesired = true, runtimeApplied = true;
inline uint64_t generation = 0;
inline TownPerfClock::time_point changedAt{};
inline const char* reason = "off";
inline uint64_t frame = 0;
inline std::array<uint64_t, 2> draws{}, indices{};

inline const char* ScopeReason()
{
    if (!Requested()) return "off";
    if (prepassConflict) return "depth_prepass_conflict";
    if (!TownPerformanceFeatureScope() && !TownSeaViewGoldenwakeOptimizationScope() &&
        !TownLandGeometryOptimizationScope() && !TownLosslessTestRenderScope())
        return "outside_homeport_performance_or_sea_view";
    if (g_townVisualLab.enabled || g_townWorldLightLab.enabled || g_goldenwakeWalkLab.enabled)
        return "independent_lab";
    if (!g_authoredMaterial.townStaticVs) return g_authoredMaterial.townStaticShaderStatus;
    return "ready";
}
inline bool CanToggle()
{
    return g_townGameplayTestActive && !g_townFormalPerformanceValidation && std::strcmp(ScopeReason(), "ready") == 0;
}
inline bool Settling()
{
    return Requested() && changedAt != TownPerfClock::time_point{} &&
        TownPerfClock::now() - changedAt < std::chrono::seconds(2);
}
// Apply once, before queries and both passes. Input only changes the request.
inline bool BeginFrame()
{
    ++frame; draws = {}; indices = {};
    const bool previous = enabled;
    const bool desired = g_townGameplayTestActive && !g_townFormalPerformanceValidation ? runtimeDesired : true;
    const bool changedRequest = runtimeApplied != desired;
    runtimeApplied = desired;
    reason = ScopeReason();
    enabled = std::strcmp(reason, "ready") == 0 && runtimeApplied;
    if (std::strcmp(reason, "ready") == 0 && !runtimeApplied) reason = "runtime_off";
    if (!changedRequest && previous == enabled) return false;
    ++generation; changedAt = TownPerfClock::now();
    return true;
}
inline bool Eligible(const Object& object)
{
    if (!enabled || !CanRetainTownAuthoredState(object)) return false;
    const auto& source = *object.mesh.authoredSurface;
    // Loader writes exact zero flags into an immutable stream; callbacks opt
    // out. Foliage is an Object/CB property, never inferred from that flag.
    return source.townStaticZeroFlags && source.physicalLighting && !source.shipBreachCutout &&
        !object.collisionOnly && !object.useWorldOverride && !object.windResponsive &&
        !object.foliageSurface && !object.firstPersonViewmodel && !object.renderAfterWeather &&
        object.stylizedEffectKind == 0.0f && object.sailOpen == 1.0f;
}
inline void RecordDraw(const Object& object)
{
    if (!enabled || !object.mesh.authoredSurface || !g_townAuthoredBinding.bound ||
        g_townAuthoredBinding.shadow || !g_authoredMaterial.townStaticVs ||
        g_townAuthoredBinding.vertexShader != g_authoredMaterial.townStaticVs.Get()) return;
    const size_t pass = g_authoredMaterial.reflectionPass ? 1u : 0u;
    ++draws[pass]; indices[pass] += object.mesh.indexCount;
}
inline void WriteCsvHeader(std::ostream& out)
{
    out << ",town_static_vertex_requested,town_static_vertex_scope,town_static_vertex_effective_latest,town_static_vertex_frame,town_static_vertex_main_draws_latest,town_static_vertex_reflection_draws_latest,town_static_vertex_main_indices_latest,town_static_vertex_reflection_indices_latest,town_static_vertex_reason,town_static_vertex_runtime_on,town_static_vertex_generation,town_static_vertex_settling";
}
inline void WriteCsv(std::ostream& out)
{
    out << ',' << Requested() << ',' << enabled << ',' << (draws[0] + draws[1] > 0) << ',' << frame
        << ',' << draws[0] << ',' << draws[1] << ',' << indices[0] << ',' << indices[1] << ',' << reason
        << ',' << runtimeApplied << ',' << generation << ',' << Settling();
}
}
