#pragma once

// The ordinary merchant battle ship's two opaque WorldMap Objects. The mesh
// catalog owns the same CPU geometry that DX11 uploads at shared-asset rebuild;
// a frame emission owns only the current transforms and original append order.
// Other enemy ships, contacts, water effects, crew and first-person casters are
// separate sources. This source does not certify a complete CSM frame.
#include "rendering/mesh/pirate_render_mesh_cpu_bounds.h"
#include "pirate_render_original_object_scalars_cpu.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace PirateRender
{

enum class WorldMapMerchantShipPartCpu : std::uint8_t
{
    Hull,
    FactionFlag,
};

template<class Mesh>
struct WorldMapMerchantShipOriginalGeometryCpu
{
    PreparedRenderMeshCpu<Mesh> hull;
    PreparedRenderMeshCpu<Mesh> factionFlag;
};

template<class Mesh>
inline bool ValidWorldMapMerchantShipMeshCpu(
    const PreparedRenderMeshCpu<Mesh>& prepared)
{
    const auto& vertices = prepared.mesh.vertices;
    const auto& indices = prepared.mesh.indices;
    const auto& bounds = prepared.localBounds;
    return !prepared.fallbackTriangleAdded && !vertices.empty() &&
        !indices.empty() && indices.size() % 3 == 0 &&
        MeshUploadSizeFits(vertices.size(), indices.size(), MeshIndexFormat::UInt16) &&
        std::all_of(indices.begin(), indices.end(),
            [&vertices](std::uint16_t index) { return index < vertices.size(); }) &&
        std::isfinite(bounds.center.x) && std::isfinite(bounds.center.y) &&
        std::isfinite(bounds.center.z) && std::isfinite(bounds.minY) &&
        std::isfinite(bounds.maxY) && std::isfinite(bounds.radius);
}

template<class Mesh>
inline WorldMapMerchantShipOriginalGeometryCpu<std::decay_t<Mesh>>
BuildWorldMapMerchantShipOriginalGeometryCpu(Mesh&& hull, Mesh&& factionFlag)
{
    WorldMapMerchantShipOriginalGeometryCpu<std::decay_t<Mesh>> original{
        PrepareRenderMeshCpu(std::forward<Mesh>(hull)),
        PrepareRenderMeshCpu(std::forward<Mesh>(factionFlag))};
    if (!ValidWorldMapMerchantShipMeshCpu(original.hull) ||
        !ValidWorldMapMerchantShipMeshCpu(original.factionFlag))
        throw std::runtime_error("WorldMap merchant ship has invalid original CPU meshes.");
    return original;
}

// One instance per CPU mesh type. RebuildSharedSceneAssetsPart1 replaces this
// alongside its DX11 uploads, so a resource rebuild cannot leave a stale
// original mesh paired with newly uploaded buffers.
template<class Mesh>
inline std::optional<WorldMapMerchantShipOriginalGeometryCpu<Mesh>>&
WorldMapMerchantShipOriginalGeometryStorageCpu()
{
    static std::optional<WorldMapMerchantShipOriginalGeometryCpu<Mesh>> original;
    return original;
}

struct WorldMapMerchantShipOriginalObjectCpu
{
    WorldMapMerchantShipPartCpu part = WorldMapMerchantShipPartCpu::Hull;
    std::array<float, 3> position{};
    std::array<float, 3> rotation{};
    std::array<float, 3> scale{1.0f, 1.0f, 1.0f};
    RenderMeshLocalBoundsCpu localBounds{};
    OriginalObjectMaterializationCpu41 materialization48;
};

template<class Mesh>
inline std::array<WorldMapMerchantShipOriginalObjectCpu, 2>
EmitWorldMapMerchantShipOriginalObjectsCpu(
    const WorldMapMerchantShipOriginalGeometryCpu<Mesh>& geometry,
    const std::array<float, 3>& position,
    const std::array<float, 3>& rotation,
    const std::array<float, 3>& scale)
{
    const auto finite = [](const std::array<float, 3>& values) {
        return std::all_of(values.begin(), values.end(),
            [](float value) { return std::isfinite(value); });
    };
    if (!finite(position) || !finite(rotation) || !finite(scale))
        throw std::runtime_error("WorldMap merchant ship has invalid original transform.");
    std::array<WorldMapMerchantShipOriginalObjectCpu,2> objects{{
        {WorldMapMerchantShipPartCpu::Hull, position, rotation, scale,
            geometry.hull.localBounds},
        {WorldMapMerchantShipPartCpu::FactionFlag, position, rotation, scale,
            geometry.factionFlag.localBounds}
    }};
    for(auto& object:objects)
        object.materialization48=MakeOriginalFreshOrdinaryObjectCpu43(
            {object.position[0],object.position[1],object.position[2]},
            {object.rotation[0],object.rotation[1],object.rotation[2]},
            {object.scale[0],object.scale[1],object.scale[2]});
    return objects;
}

} // namespace PirateRender
