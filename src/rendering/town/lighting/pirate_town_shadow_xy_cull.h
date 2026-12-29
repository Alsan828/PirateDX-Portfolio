#pragma once
#include "pirate_town_shadow_xy_bounds.h"
#include "pirate_town_shadow_selection_policy_cpu.h"
#include "pirate_town_shadow_aabb.h"

namespace TownShadowXYCull
{
inline const int requestOverride = TownFeatureEnvironmentOverride(L"PIRATEDX_TOWN_SHADOW_XY_CULL");
inline const bool captureRequested = TownEnvironmentFlag(L"PIRATEDX_TOWN_SHADOW_XY_CAPTURE",false);
inline bool Requested()
{
    // Preserve explicit capture/diagnostic selection. Only the ordinary menu
    // test inherits the lossless cull when no process override was supplied.
    return requestOverride >= 0 ? requestOverride == 1 :
        (!captureRequested && TownLosslessTestRenderScope());
}
inline bool runtimeDesired = true, runtimeApplied = true, enabled = false, passEnabled = false;
inline bool framePrepared = false;
inline uint64_t frame = 0, generation = 0;
inline TownPerfClock::time_point changedAt{};
inline TownShadowXYBounds::Projection projection;
struct Counts { uint64_t checked = 0, eligible = 0, invalid = 0, skipped = 0, skippedIndices = 0; };
inline Counts counts;
inline const char* reason = "off";
inline bool CanToggle() { return Requested() && !captureRequested && TownShadowXYBounds::Scope(); }
inline bool Settling()
{
    return changedAt != TownPerfClock::time_point{} && TownPerfClock::now()-changedAt < std::chrono::seconds(2);
}
inline bool BeginFrame()
{
    const bool requested = Requested();
    if (!requested && !captureRequested && !enabled) return false;
    ++frame; counts = {}; passEnabled = framePrepared = false;
    const bool old = enabled, changedRequest = runtimeDesired != runtimeApplied;
    runtimeApplied = runtimeDesired;
    enabled = TownShadowSelectionPolicyCpu::XyFrameEnabled(
        requested,runtimeApplied,captureRequested,TownShadowXYBounds::Scope());
    reason = captureRequested ? "capture_process_original_scene" :
        (!TownShadowXYBounds::Scope() ? "outside_town_test" : (enabled ? "ready" : "runtime_off"));
    if (!changedRequest && old == enabled) return false;
    ++generation; changedAt = TownPerfClock::now();
    return true;
}
inline void PreparePass(bool candidate)
{
    passEnabled = candidate && TownShadowXYBounds::Scope() && TownShadowXYBounds::Prepare(projection);
    if (candidate) framePrepared = passEnabled;
    if (candidate && !passEnabled) reason = "invalid_projection_or_scope";
}
inline bool Skip(const Object& object, int islandIndex)
{
    if (!passEnabled || islandIndex != g_game.activeWorldIslandIndex) return false;
    ++counts.checked;
    const auto result = TownShadowXYBounds::Classify(object,projection);
    if (result.kind == TownShadowXYBounds::Kind::Invalid) ++counts.invalid;
    if (result.kind == TownShadowXYBounds::Kind::Inside || result.kind == TownShadowXYBounds::Kind::Outside)
        ++counts.eligible;
    if (result.kind != TownShadowXYBounds::Kind::Outside) return false;
    ++counts.skipped; counts.skippedIndices += object.mesh.indexCount;
    return true;
}
inline void WriteCsvHeader(std::ostream& out)
{
    out << ",town_shadow_xy_cull_requested,town_shadow_xy_cull_runtime_on,town_shadow_xy_cull_effective_latest,town_shadow_xy_cull_generation,town_shadow_xy_cull_settling,town_shadow_xy_cull_checked_latest,town_shadow_xy_cull_eligible_latest,town_shadow_xy_cull_invalid_latest,town_shadow_xy_cull_skipped_latest,town_shadow_xy_cull_skipped_indices_latest,town_shadow_xy_cull_reason,town_shadow_xy_capture_process,town_shadow_xy_capture_exclude_from_fps";
}
inline void WriteCsv(std::ostream& out)
{
    out << ',' << Requested() << ',' << runtimeApplied << ',' << (enabled && framePrepared) << ',' << generation << ',' << Settling()
        << ',' << counts.checked << ',' << counts.eligible << ',' << counts.invalid << ',' << counts.skipped
        << ',' << counts.skippedIndices << ',' << reason << ',' << captureRequested << ',' << captureRequested;
}
}
