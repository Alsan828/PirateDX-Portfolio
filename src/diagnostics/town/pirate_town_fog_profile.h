#pragma once
#include "rendering/presentation/pirate_render_post_policy_original_cpu.h"

// Independent town-view fog quality experiment; never selects cloud/water
// quality. Included by ui_render after scene and town definitions.
namespace TownFogProfile
{
inline const int requested = TownEnvironmentFlag(L"PIRATEDX_TOWN_FOG_PROFILE", false) ? 1 : 0;
using Reason = PirateRender::OriginalTownFogProfileReasonCpu;
struct FrameRecord
{
    int effective = 0, originalQuality = -1, originalSteps = 0, budgetSteps = 0;
    Reason reason = Reason::Original;
    bool postBound = false, historyCut = false, heavy = false, distant = false;
    float active = 0, vlightEnabled = 0, vlightIntensity = 0;
};
inline FrameRecord record;
inline int previousProfile = 0;
inline uint64_t historyCuts = 0;

inline int Select(Reason& reason)
{
    auto input = CaptureOriginalTownPostScenePolicyInputsCpu(
        g_townWorldLighting.loaded, g_townShadowIndependentLab);
    input.profileRequested = requested != 0;input.townVisualLab = g_townVisualLab.enabled;
    input.townWorldLightLab = g_townWorldLightLab.enabled;input.goldenwakeWalkLab = g_goldenwakeWalkLab.enabled;
    // This DX11 wrapper supplied its actual loaded bool, including original
    // false, so it can never receive the native unresolved-owner result.
    const auto selection = PirateRender::SelectOriginalTownFogProfileCpu(input).value();
    reason = selection.reason;
    return selection.selectedProfile;
}

inline void Observe(int profile)
{
    if (profile == previousProfile) return;
    // History holds final fogged RGB, including sky. Reject it once on each
    // transition, including exits that take a menu-only Render shortcut.
    g_renderer.cloudHistoryValid = false;
    record.historyCut = true;
    ++historyCuts;
    previousProfile = profile;
}
inline void BeginFrame()
{
    record = {};
    Observe(Select(record.reason));
}

inline void Bind(PostProcessConstantBuffer& cb)
{
    int profile = Select(record.reason);
    const bool finite = std::isfinite(cb.sunsetQualityParams.x) && std::isfinite(cb.volumeFogParams.w) &&
        std::isfinite(cb.weatherFogCellParams.z) && std::isfinite(cb.weatherFogCellParams.w) &&
        std::isfinite(cb.weatherFogCellParams.z * cb.weatherFogCellParams.w);
    if (!finite && profile != 0) { profile = 0; record.reason = Reason::NonfiniteFog; }
    Observe(profile);
    // Explicit zero replaces the formerly unread .72/.92/1 multiplier.
    cb.sunsetQualityParams.y = static_cast<float>(profile);
    record.effective = profile;
    if (!finite) return;
    record.originalQuality = static_cast<int>(std::clamp(cb.sunsetQualityParams.x + 0.5f, 0.0f, 2.0f));
    record.heavy = Clamp01(cb.volumeFogParams.w) > 0.25f;
    record.distant = Clamp01(cb.weatherFogCellParams.z * cb.weatherFogCellParams.w) > 0.02f;
    const int quality = record.originalQuality;
    int steps = quality <= 0 ? 7 : (quality == 1 ? 10 : 16);
    if (record.heavy) steps = quality <= 0 ? 12 : (quality == 1 ? 15 : 16);
    if (record.distant) steps = std::max(steps, quality <= 0 ? 10 : (quality == 1 ? 13 : 16));
    record.originalSteps = steps;
    const int floor = std::max(record.heavy ? 12 : 7, record.distant ? 10 : 7);
    record.budgetSteps = profile == 1 ? std::min(steps, std::max(floor, (steps * 4 + 4) / 5)) : steps;
}

inline void RecordSubmitted(const PostProcessConstantBuffer& cb)
{
    // Read the completed atmosphere CB, before presentation resets its fields.
    record.postBound = true;
    record.vlightEnabled = cb.volumetricLightParams.x;
    record.vlightIntensity = cb.volumetricLightParams.y;
    record.active = std::max(std::max(Clamp01(cb.volumeFogParams.x) * Clamp01(cb.volumeFogParams.z),
        cb.localFogControl.x >= 0.5f ? 1.0f : 0.0f),
        Clamp01(cb.weatherFogCellParams.z * cb.weatherFogCellParams.w));
}

inline void WriteCsvHeader(std::ostream& out)
{
    out << ",town_fog_profile_requested,town_fog_profile_effective_latest,town_fog_profile_reason_latest,town_fog_post_bound_latest,town_fog_original_quality_latest,town_fog_original_steps_latest,town_fog_budget_steps_latest,town_fog_heavy_latest,town_fog_distant_latest,town_fog_active_latest,town_fog_history_cut_latest,town_fog_history_cuts_total,fog_vlight_enabled_latest,fog_vlight_intensity_latest";
}
inline void WriteCsv(std::ostream& out)
{
    out << ',' << requested << ',' << record.effective << ',' << static_cast<int>(record.reason)
        << ',' << record.postBound << ',' << record.originalQuality << ',' << record.originalSteps
        << ',' << record.budgetSteps << ',' << record.heavy << ',' << record.distant << ',' << record.active
        << ',' << record.historyCut << ',' << historyCuts << ',' << record.vlightEnabled << ',' << record.vlightIntensity;
}
}
