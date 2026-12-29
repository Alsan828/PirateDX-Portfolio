#pragma once

#include "rendering/pirate_visual_equivalent_candidates.h"
#include "pirate_performance_suite.h"

// Included by the DX11 workbench after the recorder/controller definitions.
// These process-local switches are intentionally outside saved visual presets.
namespace PirateGraphics
{
inline void DrawVisualEquivalentCandidatesUi()
{
    if (!ImGui::CollapsingHeader("Optimization candidates (manual A/B)", ImGuiTreeNodeFlags_DefaultOpen))
        return;
    const bool locked = PerformanceLog::Busy() || CloudComparison::running ||
        PerformanceAbba::running || PerformanceAbba::session != nullptr ||
        CloudCutAabb::running || CloudCutAabb::session != nullptr ||
        PiratePerformanceSuite::Active() || parameterComparisonHeld;
    ImGui::TextWrapped("All candidates start off. They keep the same quality settings and are not saved in visual "
                       "presets. Change them between recordings; the performance log records each switch.");
    ImGui::BeginDisabled(locked);
    ImGui::Checkbox("Reuse prepared main sea data", &PirateVisualEquivalentCandidates::reusePreparedMainSea);
    ImGui::Checkbox("Skip overwritten cloud uploads", &PirateVisualEquivalentCandidates::omitOverwrittenCloudConstants);
    ImGui::Checkbox("Skip unused sea crest noise", &PirateVisualEquivalentCandidates::omitOverwrittenCrestNoise);
    ImGui::Checkbox("Use small wake-tile membership", &ShipWakeRender::smallTileDedupEnabled);
    if (ImGui::Button("All baseline"))
    {
        PirateVisualEquivalentCandidates::SetEnabled(false);
        ShipWakeRender::smallTileDedupEnabled = false;
    }
    ImGui::SameLine();
    if (ImGui::Button("All candidates"))
    {
        PirateVisualEquivalentCandidates::SetEnabled(true);
        ShipWakeRender::smallTileDedupEnabled = true;
    }
    ImGui::EndDisabled();
    if (locked)
        ImGui::TextDisabled("End the active recording, comparison or suite before changing candidates.");
    else
        ImGui::TextDisabled("Use one switch at a time to identify its cost, or compare all four together.");
}
}
