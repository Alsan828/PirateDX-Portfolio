#pragma once
#include "rendering/town/lighting/pirate_town_shadow_xy_bounds.h"

// Observe only: no visibility result is returned to any drawing code.
namespace TownShadowXYObserver
{
inline const bool requested = TownEnvironmentFlag(L"PIRATEDX_TOWN_SHADOW_XY_OBSERVE",false);
struct FrameRecord
{
    uint64_t frame = 0, observed = 0, eligible = 0, eligibleIndices = 0;
    uint64_t outside = 0, outsideIndices = 0, invalidBounds = 0;
    bool scope = false, prepared = false;
    double prepareCpuMs = 0, checkCpuMs = 0;
    float texelGuard = 0, maxOutsideGap = 0;
    const char* reason = "off";
};
inline FrameRecord record;
inline uint64_t serial = 0;
inline TownShadowXYBounds::Projection projection;
inline void BeginFrame()
{
    if (!requested) return;
    record = {}; record.frame = ++serial;
    record.reason = "outside_town_test";
    if (!TownShadowXYBounds::Scope()) return;
    record.scope = true; record.reason = "shadow_not_submitted";
}
inline void Prepare()
{
    if (!requested || !record.scope) return;
    const auto start = TownPerfClock::now();
    record.reason = "invalid_light_projection";
    record.prepared = TownShadowXYBounds::Prepare(projection);
    record.texelGuard = projection.texelGuard;
    if (record.prepared) record.reason = "observe_only_all_draws_preserved";
    record.prepareCpuMs += std::chrono::duration<double,std::milli>(TownPerfClock::now()-start).count();
}
inline void Observe(const Object& object, int islandIndex)
{
    if (!requested || !record.prepared || islandIndex != g_game.activeWorldIslandIndex) return;
    const auto start = TownPerfClock::now();
    ++record.observed;
    const auto result = TownShadowXYBounds::Classify(object,projection);
    if (result.kind == TownShadowXYBounds::Kind::Invalid) ++record.invalidBounds;
    if (result.kind == TownShadowXYBounds::Kind::Inside || result.kind == TownShadowXYBounds::Kind::Outside)
    { ++record.eligible; record.eligibleIndices += object.mesh.indexCount; }
    if (result.kind == TownShadowXYBounds::Kind::Outside)
    {
        ++record.outside; record.outsideIndices += object.mesh.indexCount;
        record.maxOutsideGap = std::max(record.maxOutsideGap,result.gap);
    }
    record.checkCpuMs += std::chrono::duration<double,std::milli>(TownPerfClock::now()-start).count();
}
inline void WriteCsvHeader(std::ostream& out)
{
    out << ",town_shadow_xy_observe_requested,town_shadow_xy_exclude_from_fps,town_shadow_xy_scope_latest,town_shadow_xy_prepared_latest,town_shadow_xy_frame_latest,town_shadow_xy_observed_draws_latest,town_shadow_xy_eligible_draws_latest,town_shadow_xy_eligible_indices_latest,town_shadow_xy_outside_draws_latest,town_shadow_xy_outside_indices_latest,town_shadow_xy_invalid_bounds_latest,town_shadow_xy_prepare_cpu_latest_ms,town_shadow_xy_check_cpu_latest_ms,town_shadow_xy_texel_guard_latest,town_shadow_xy_max_outside_gap_latest,town_shadow_xy_reason";
}
inline void WriteCsv(std::ostream& out)
{
    out << ',' << requested << ',' << requested << ',' << record.scope << ',' << record.prepared
        << ',' << record.frame << ',' << record.observed << ',' << record.eligible << ',' << record.eligibleIndices
        << ',' << record.outside << ',' << record.outsideIndices << ',' << record.invalidBounds
        << ',' << record.prepareCpuMs << ',' << record.checkCpuMs << ',' << record.texelGuard
        << ',' << record.maxOutsideGap << ',' << record.reason;
}
}
