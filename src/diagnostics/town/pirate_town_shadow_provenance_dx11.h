#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <locale>
#include <stdexcept>
#include <vector>

// Optional, one-frame DX11 evidence from the actual WorldMap static shadow
// loop. These identities belong to DX11; they are not a native DX12 roster or
// a cross-backend scene-generation token.
namespace TownShadowProvenanceDX11
{
inline const bool requested = TownEnvironmentFlag(L"PIRATEDX_DX11_SHADOW_PROVENANCE", false);
inline bool active = false, completed = false;
inline uint64_t frameSerial = 0, goldenwakeGeneration = 0, collisionVersion = 0;
inline uint32_t worldSeed = 0;

struct Cascade
{
    bool valid = false;
    XMFLOAT4X4 lightViewProjection{};
    XMFLOAT3 center{};
    float radius = 0, minimumDepth = 0, maximumDepth = 0;
    UINT width = 0, height = 0, arraySlice = 0;
};
struct IslandVisit
{
    unsigned layer = 0;
    int islandIndex = -1;
    uint64_t stableIslandId = 0;
    uint32_t islandSeed = 0, placeGenerationVersion = 0, assetBuildSeed = 0;
    int gridX = 0, gridZ = 0;
    size_t staticCount = 0, interactionCount = 0;
};
struct Draw
{
    unsigned layer = 0;
    size_t layerOrdinal = 0, islandVisit = 0, islandOrdinal = 0;
    bool interaction = false;
    size_t selectedOrdinal = 0, sourceObjectOrdinal = 0, representativeOrdinal = 0;
    int replacementLevel = 0;
    size_t mediumPartOrdinal = TownHlod::kNoSelectedMediumPart;
    UINT vertexCount = 0, indexCount = 0;
};
inline std::array<Cascade, ShadowCSM::kCount> cascades{};
inline std::array<size_t, ShadowCSM::kCount> layerOrdinals{};
inline std::vector<IslandVisit> islands;
inline std::vector<Draw> draws;
inline unsigned currentLayer = 0;
inline size_t currentVisit = 0, currentIslandOrdinal = 0;

inline bool Capturing() noexcept { return active; }

inline void BeginFrame()
{
    if (!requested || completed || g_game.flow != GameFlow::Playing ||
        g_game.scene != SceneKind::WorldMap || IsLocalCombatScene() ||
        g_townVisualLab.enabled)
        return;
    bool hasBuiltStreamedIsland = false;
    for (const auto& instance : g_worldIslandInstances)
        hasBuiltStreamedIsland |= instance.streamed && instance.assetsBuilt;
    if (!hasBuiltStreamedIsland) return;
    frameSerial = TownGraphicsSettings::frame;
    worldSeed = g_game.worldSeed;
    goldenwakeGeneration = g_goldenwakeRawHeightGeneration;
    collisionVersion = g_sceneCollisionVersion;
    cascades = {};
    layerOrdinals = {};
    islands.clear();
    draws.clear();
    active = true;
}

inline void BeginLayer(unsigned layer, ID3D11DepthStencilView* target)
{
    if (!active) return;
    if (layer >= ShadowCSM::kCount || ShadowCSM::activeLayer != layer ||
        !target || target != g_renderer.shadowCascadeViews[layer].Get())
        throw std::runtime_error("DX11 shadow provenance cascade target changed");
    D3D11_DEPTH_STENCIL_VIEW_DESC view{};
    target->GetDesc(&view);
    if (view.ViewDimension != D3D11_DSV_DIMENSION_TEXTURE2DARRAY ||
        view.Texture2DArray.ArraySize != 1 ||
        view.Texture2DArray.FirstArraySlice != layer)
        throw std::runtime_error("DX11 shadow provenance cascade slice changed");
    XMFLOAT4X4 current{}, expected{};
    XMStoreFloat4x4(&current, g_renderLightViewProjection);
    XMStoreFloat4x4(&expected, ShadowCSM::matrices[layer]);
    if (std::memcmp(&current, &expected, sizeof(current)) != 0)
        throw std::runtime_error("DX11 shadow provenance cascade matrix changed");
    if (!g_renderer.shadowDepthTexture)
        throw std::runtime_error("DX11 shadow provenance cascade texture missing");
    ComPtr<ID3D11Resource> targetResource;
    target->GetResource(&targetResource);
    if (targetResource.Get() != g_renderer.shadowDepthTexture.Get())
        throw std::runtime_error("DX11 shadow provenance cascade resource changed");
    D3D11_TEXTURE2D_DESC texture{};
    g_renderer.shadowDepthTexture->GetDesc(&texture);
    if (texture.ArraySize != ShadowCSM::kCount ||
        texture.Width != ShadowCSM::kSize || texture.Height != ShadowCSM::kSize)
        throw std::runtime_error("DX11 shadow provenance cascade resource changed");
    currentLayer = layer;
    cascades[layer] = {true, current, ShadowCSM::centers[layer],
        ShadowCSM::radii[layer], ShadowCSM::minimumDepth[layer],
        ShadowCSM::maximumDepth[layer], texture.Width, texture.Height, layer};
}

inline void BeginIsland(const WorldIslandInstance& instance)
{
    if (!active || !cascades[currentLayer].valid || instance.islandIndex < 0 ||
        static_cast<size_t>(instance.islandIndex) >= g_game.islands.size())
        throw std::runtime_error("DX11 shadow provenance island identity changed");
    const auto& island = g_game.islands[static_cast<size_t>(instance.islandIndex)];
    currentVisit = islands.size();
    currentIslandOrdinal = 0;
    islands.push_back({currentLayer, instance.islandIndex, island.stableIslandId,
        island.seed, island.placeGenerationVersion, instance.assetBuildSeed,
        island.gridX, island.gridZ, instance.objects.size(),
        instance.interactionObjects.size()});
}

// DrawShadowMeshWithWorld has this final material rejection after the outer
// ShouldDraw/Visible/XY guards. Called only after DrawShadowObject returns.
inline bool Submitted(const Object& object) noexcept
{
    const auto* surface = object.mesh.authoredSurface.get();
    return g_renderer.shadowVs && object.mesh.vertexBuffer && object.mesh.indexBuffer &&
        (!surface || !(surface->emission.w > 0.5f || surface->thinGlass));
}

inline void Record(const Object& object, bool interaction, size_t selectedOrdinal,
    const TownHlod::SelectedObjectSource& source)
{
    if (!Submitted(object)) return;
    const IslandVisit& island = islands.at(currentVisit);
    if (source.sourceObjectOrdinal >=
            (interaction ? island.interactionCount : island.staticCount) ||
        (!interaction && source.representativeOrdinal >= island.staticCount) ||
        (interaction && (source.replacementLevel != 0 ||
            source.mediumPartOrdinal != TownHlod::kNoSelectedMediumPart)) ||
        (source.replacementLevel == 0 &&
            source.mediumPartOrdinal != TownHlod::kNoSelectedMediumPart) ||
        (source.replacementLevel == 1 &&
            source.mediumPartOrdinal == TownHlod::kNoSelectedMediumPart) ||
        source.replacementLevel < 0 || source.replacementLevel > 1)
        throw std::runtime_error("DX11 shadow provenance source ordinal changed");
    draws.push_back({currentLayer, layerOrdinals[currentLayer]++, currentVisit,
        currentIslandOrdinal++, interaction, selectedOrdinal,
        source.sourceObjectOrdinal, source.representativeOrdinal,
        source.replacementLevel, source.mediumPartOrdinal,
        object.mesh.vertexCount, object.mesh.indexCount});
}

inline void FinishFrame()
{
    if (!active) return;
    for (const auto& cascade : cascades)
        if (!cascade.valid)
            throw std::runtime_error("DX11 shadow provenance missing cascade");
    const auto path = TownPerformanceDirectory() / "shadow_dx11_static_provenance.jsonl";
    const auto temporary = std::filesystem::path(path.wstring() + L".tmp");
    std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
    out.imbue(std::locale::classic());
    out << std::setprecision(9);
    out << "{\"kind\":\"frame\",\"version\":1,\"backend\":\"dx11\","
        "\"scope\":\"WorldMap streamed island static and interaction DrawIndexed\","
        "\"native_scene_generation_equivalent\":false,\"frame_serial\":" << frameSerial
        << ",\"world_seed\":" << worldSeed
        << ",\"goldenwake_raw_height_generation\":" << goldenwakeGeneration
        << ",\"scene_collision_version\":" << collisionVersion
        << ",\"cascade_count\":" << ShadowCSM::kCount << "}\n";
    for (unsigned layer = 0; layer < ShadowCSM::kCount; ++layer)
    {
        const auto& cascade = cascades[layer];
        out << "{\"kind\":\"cascade\",\"layer\":" << layer
            << ",\"array_slice\":" << cascade.arraySlice
            << ",\"width\":" << cascade.width << ",\"height\":" << cascade.height
            << ",\"center\":[" << cascade.center.x << ',' << cascade.center.y
            << ',' << cascade.center.z << "],\"radius\":" << cascade.radius
            << ",\"minimum_depth\":" << cascade.minimumDepth
            << ",\"maximum_depth\":" << cascade.maximumDepth << ",\"light_vp\":[";
        for (unsigned row = 0; row < 4; ++row)
            for (unsigned column = 0; column < 4; ++column)
                out << (row || column ? "," : "") << cascade.lightViewProjection.m[row][column];
        out << "]}\n";
    }
    for (size_t ordinal = 0; ordinal < islands.size(); ++ordinal)
    {
        const auto& island = islands[ordinal];
        out << "{\"kind\":\"island_visit\",\"visit\":" << ordinal
            << ",\"layer\":" << island.layer
            << ",\"island_index\":" << island.islandIndex
            << ",\"stable_island_id\":" << island.stableIslandId
            << ",\"island_seed\":" << island.islandSeed
            << ",\"place_generation_version\":" << island.placeGenerationVersion
            << ",\"asset_build_seed\":" << island.assetBuildSeed
            << ",\"grid_x\":" << island.gridX << ",\"grid_z\":" << island.gridZ
            << ",\"static_count\":" << island.staticCount
            << ",\"interaction_count\":" << island.interactionCount << "}\n";
    }
    for (const auto& draw : draws)
    {
        out << "{\"kind\":\"draw\",\"layer\":" << draw.layer
            << ",\"layer_ordinal\":" << draw.layerOrdinal
            << ",\"island_visit\":" << draw.islandVisit
            << ",\"island_ordinal\":" << draw.islandOrdinal
            << ",\"source_list\":\"" << (draw.interaction ? "interaction" : "static") << '"'
            << ",\"selected_ordinal\":" << draw.selectedOrdinal
            << ",\"source_object_ordinal\":" << draw.sourceObjectOrdinal
            << ",\"representative_ordinal\":" << draw.representativeOrdinal
            << ",\"replacement_level\":" << draw.replacementLevel
            << ",\"medium_part_ordinal\":";
        if (draw.mediumPartOrdinal == TownHlod::kNoSelectedMediumPart) out << "null";
        else out << draw.mediumPartOrdinal;
        out << ",\"vertex_count\":" << draw.vertexCount
            << ",\"index_count\":" << draw.indexCount << "}\n";
    }
    out.flush();
    if (!out) throw std::runtime_error("DX11 shadow provenance write failed");
    out.close();
    if (!out) throw std::runtime_error("DX11 shadow provenance close failed");
    std::filesystem::rename(temporary, path);
    active = false;
    completed = true;
    std::vector<IslandVisit>().swap(islands);
    std::vector<Draw>().swap(draws);
}
}
