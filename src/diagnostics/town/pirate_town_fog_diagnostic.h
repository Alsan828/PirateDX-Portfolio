#pragma once
#include "rendering/presentation/pirate_render_post_policy_original_cpu.h"

// Measurement only: removes RaymarchFog, not a quality or optimization mode.
namespace TownFogDiagnostic
{
inline const bool requested = TownEnvironmentFlag(L"PIRATEDX_TOWN_FOG_DIAGNOSTIC", false);
inline constexpr unsigned kBypassBit = 4u;
struct FrameRecord
{
    bool effective = false, postBound = false, historyCut = false;
    unsigned postBits = 0;
};
inline FrameRecord record;
inline bool previousEnabled = false;
inline uint64_t historyCuts = 0;

inline bool Enabled()
{
    auto input = CaptureOriginalTownPostScenePolicyInputsCpu(
        g_townWorldLighting.loaded, g_townShadowIndependentLab);
    input.diagnosticRequested = requested;input.townVisualLab = g_townVisualLab.enabled;
    input.townWorldLightLab = g_townWorldLightLab.enabled;input.goldenwakeWalkLab = g_goldenwakeWalkLab.enabled;
    input.cloudDiagnosticView = g_game.debugCloudDiagnosticView;
    return PirateRender::OriginalTownFogDiagnosticEnabledCpu(input).value();
}
inline void Observe(bool enabled)
{
    if (enabled == previousEnabled) return;
    g_renderer.cloudHistoryValid = false;
    record.historyCut = true;
    ++historyCuts;
    previousEnabled = enabled;
}
inline void BeginFrame()
{
    record = {};
    Observe(Enabled()); // Includes menu-only Render exits.
}
inline void Bind(PostProcessConstantBuffer& cb)
{
    const bool enabled = Enabled();
    Observe(enabled); // Must run before temporal history acceptance.
    const unsigned bits = static_cast<unsigned>(cb.sunsetQualityParams.z) & ~kBypassBit;
    cb.sunsetQualityParams.z = static_cast<float>(bits | (enabled ? kBypassBit : 0u));
}
inline void RecordSubmitted(const PostProcessConstantBuffer& cb)
{
    record.postBound = true;
    record.postBits = static_cast<unsigned>(cb.sunsetQualityParams.z);
    record.effective = (record.postBits & kBypassBit) != 0u;
}
inline void WriteCsvHeader(std::ostream& out)
{
    out << ",town_fog_diagnostic_requested,town_fog_diagnostic_effective_latest,town_fog_diagnostic_post_bound_latest,town_fog_diagnostic_post_bits_latest,town_fog_diagnostic_history_cut_latest,town_fog_diagnostic_history_cuts_total";
}
inline void WriteCsv(std::ostream& out)
{
    out << ',' << requested << ',' << record.effective << ',' << record.postBound
        << ',' << record.postBits << ',' << record.historyCut << ',' << historyCuts;
}
}
