#pragma once
#include "resources/town/pirate_town_assets.h"
#include "pirate_town_static_opening_candidate.h"
#include "diagnostics/town/pirate_town_performance.h"
#include "rendering/town/pirate_render_town_batch_geometry_original_cpu77h.h"
#include "pirate_town_post_batch_original_cpu77i.h"
#include <cctype>
#include <tuple>

namespace pirate::town
{
struct TownBatchParameters
{
    int profile = 3;
    std::array<float, 3> cellExtent{4.0f, 3.0f, 4.0f};
    size_t maxVertices = 24000;
    DWORD environmentLength = 0;
    bool validEnvironmentValue = false;
    bool assetAligned = false;
};

inline const TownBatchParameters& GetTownBatchParameters()
{
    // Cache once per process. Profiles 4/5 are draw-call candidates; 5 aligns
    // the coarse grid to each asset's bounds instead of splitting at zero.
    // The normal default remains profile 3.
    // missing, empty, whitespace, signed and overlong values use default 3.
    // Explicit 0 retains baseline batching; PIRATEDX_TOWN_BATCH=0 disables it.
    static const TownBatchParameters parameters = [] {
        TownBatchParameters value;
        wchar_t text[8]{};
        value.environmentLength = GetEnvironmentVariableW(L"PIRATEDX_TOWN_BATCH_PROFILE", text, 8);
        value.validEnvironmentValue = value.environmentLength == 1 && text[0] >= L'0' && text[0] <= L'5';
        if (value.validEnvironmentValue) value.profile = text[0] - L'0';
        if (value.profile == 1)
        {
            value.cellExtent = {6.0f, 4.5f, 6.0f};
            value.maxVertices = 48000;
        }
        else if (value.profile == 2)
        {
            value.cellExtent = {8.0f, 6.0f, 8.0f};
            value.maxVertices = 48000;
        }
        else if (value.profile == 3)
        {
            value.cellExtent = {16.0f, 12.0f, 16.0f};
            value.maxVertices = 65535;
        }
        else if (value.profile == 4 || value.profile == 5)
        {
            value.cellExtent = {64.0f, 48.0f, 64.0f};
            value.maxVertices = 262140;
            value.assetAligned = value.profile == 5;
        }
        return value;
    }();
    return parameters;
}

inline void AuditTownBatchParameters(const Asset& asset, size_t sourceParts, const TownBatchParameters& parameters,
    const std::array<float, 3>& origin)
{
    if (!g_townPerfEnabled) return;
    static std::ofstream stream(TownPerformanceDirectory() / "batch_profiles.csv");
    static bool header = false;
    if (!header)
    {
        stream << "profile,valid_environment_value,environment_length,cell_x,cell_y,cell_z,max_vertices,source_parts,uploaded_parts,vertices,indices,index_bytes,asset_aligned,origin_x,origin_y,origin_z\n";
        header = true;
    }
    uint64_t vertices = 0, indices = 0;
    for (const auto& mesh : asset.meshes)
    {
        vertices += mesh.vertices.size();
        indices += mesh.indices.size();
    }
    stream << parameters.profile << ',' << parameters.validEnvironmentValue << ',' << parameters.environmentLength << ','
        << parameters.cellExtent[0] << ',' << parameters.cellExtent[1] << ',' << parameters.cellExtent[2] << ','
        << parameters.maxVertices << ',' << sourceParts << ',' << asset.meshes.size() << ','
        << vertices << ',' << indices << ',' << indices * sizeof(uint32_t) << ',' << parameters.assetAligned
        << ',' << origin[0] << ',' << origin[1] << ',' << origin[2] << '\n';
    stream.flush();
}

inline void BatchStaticTownMeshes(Asset& asset, uint64_t verifiedSourceSignature = 0,
    TownBatchProductionCpu77i* production77i = nullptr)
{
    // Original once-per-process environment/cache read remains HERE.
    const auto& parameters = GetTownBatchParameters();
    const auto produced77i = BatchStaticTownMeshesOriginalCpu77i(
        asset, parameters, verifiedSourceSignature);
    // SAME completed output, audit point and actual cached policy.
    AuditTownBatchParameters(asset, produced77i.sourceParts, parameters, produced77i.origin);
    if (production77i) *production77i = produced77i;
}
}
