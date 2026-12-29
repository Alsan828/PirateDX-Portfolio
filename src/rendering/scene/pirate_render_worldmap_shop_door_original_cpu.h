#pragma once

// Original closed-shop-door Objects emitted within the WorldMap shop loop.
// The source owns the uploaded CPU mesh and each door's exact placement. The
// per-shop emitter lets DX11 keep doors interleaved with that shop's merchant
// and marker Objects; StateOnly may traverse the actual shop count with the
// list helper. Neither path certifies those other Objects or a full CSM roster.
#include "rendering/mesh/pirate_render_mesh_cpu_bounds.h"
#include "pirate_render_original_object_scalars_cpu.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

namespace PirateRender
{

template<class Mesh>
struct WorldMapShopDoorOriginalGeometryCpu
{
    PreparedRenderMeshCpu<Mesh> mesh;
};

template<class Mesh>
inline WorldMapShopDoorOriginalGeometryCpu<std::decay_t<Mesh>>
BuildWorldMapShopDoorOriginalGeometryCpu(Mesh&& mesh)
{
    WorldMapShopDoorOriginalGeometryCpu<std::decay_t<Mesh>> original{
        PrepareRenderMeshCpu(std::forward<Mesh>(mesh))};
    const auto& prepared = original.mesh;
    const auto& vertices = prepared.mesh.vertices;
    const auto& indices = prepared.mesh.indices;
    const auto& bounds = prepared.localBounds;
    if (prepared.fallbackTriangleAdded || vertices.empty() || indices.empty() ||
        indices.size() % 3 != 0 ||
        !MeshUploadSizeFits(vertices.size(), indices.size(), MeshIndexFormat::UInt16) ||
        !std::all_of(indices.begin(), indices.end(),
            [&vertices](std::uint16_t index) { return index < vertices.size(); }) ||
        !std::isfinite(bounds.center.x) || !std::isfinite(bounds.center.y) ||
        !std::isfinite(bounds.center.z) || !std::isfinite(bounds.minY) ||
        !std::isfinite(bounds.maxY) || !std::isfinite(bounds.radius))
        throw std::runtime_error("WorldMap shop door has invalid original CPU mesh.");
    return original;
}

template<class Mesh>
inline std::optional<WorldMapShopDoorOriginalGeometryCpu<Mesh>>&
WorldMapShopDoorOriginalGeometryStorageCpu()
{
    static std::optional<WorldMapShopDoorOriginalGeometryCpu<Mesh>> original;
    return original;
}

struct WorldMapShopDoorOriginalObjectCpu
{
    int shopIndex = -1;
    std::array<float, 3> position{};
    std::array<float, 3> rotation{};
    std::array<float, 3> scale{1.0f, 1.0f, 1.0f};
    RenderMeshLocalBoundsCpu localBounds{};
    OriginalObjectMaterializationCpu41 originalObject79o;
};

inline OriginalObjectMaterializationCpu41 CaptureWorldMapShopDoorObjectCpu79o(
    const WorldMapShopDoorOriginalObjectCpu& door)
{
    return MakeOriginalFreshOrdinaryObjectCpu43({door.position[0],door.position[1],door.position[2]},
        {door.rotation[0],door.rotation[1],door.rotation[2]},{door.scale[0],door.scale[1],door.scale[2]});
}

template<class Mesh, class DoorOpen, class RebuiltShops,
    class DoorPosition, class GroundY>
inline std::optional<WorldMapShopDoorOriginalObjectCpu>
EmitWorldMapShopDoorOriginalCpu(
    const WorldMapShopDoorOriginalGeometryCpu<Mesh>& geometry,
    int shopIndex, float shopScale, float shopYaw,
    DoorOpen&& doorOpen, RebuiltShops&& rebuiltShops,
    DoorPosition&& doorPosition, GroundY&& groundY)
{
    if (shopIndex < 0)
        throw std::runtime_error("WorldMap shop door has invalid gameplay inputs.");
    if (doorOpen(shopIndex) || rebuiltShops())
        return std::nullopt;
    if (!std::isfinite(shopScale) || !std::isfinite(shopYaw))
        throw std::runtime_error("WorldMap shop door has invalid gameplay inputs.");

    std::array<float, 3> position = doorPosition(shopIndex);
    const bool positionFinite = std::all_of(position.begin(), position.end(),
        [](float value) { return std::isfinite(value); });
    if (!positionFinite)
        throw std::runtime_error("WorldMap shop door has invalid original position.");
    position[1] = groundY(position) + 0.82f * shopScale;
    if (!std::isfinite(position[1]))
        throw std::runtime_error("WorldMap shop door has invalid ground height.");
    WorldMapShopDoorOriginalObjectCpu original{
        shopIndex, position, {0.0f, shopYaw, 0.0f},
        {shopScale, shopScale, shopScale}, geometry.mesh.localBounds};
    original.originalObject79o=CaptureWorldMapShopDoorObjectCpu79o(original);
    return original;
}

// Full door-only source enumeration for StateOnly. The outer interaction gate,
// `shopCount` and both arrays must be the live scene values. A false gate is
// the original RebuildDynamicScene omission of the entire shop loop.
template<class Mesh, class Scales, class Yaws, class DoorOpen,
    class RebuiltShops, class DoorPosition, class GroundY>
inline std::vector<WorldMapShopDoorOriginalObjectCpu>
CaptureWorldMapShopDoorOriginalsCpu(
    const WorldMapShopDoorOriginalGeometryCpu<Mesh>& geometry,
    bool showWorldIslandInteractions,
    int shopCount, const Scales& scales, const Yaws& yaws,
    DoorOpen&& doorOpen, RebuiltShops&& rebuiltShops,
    DoorPosition&& doorPosition, GroundY&& groundY)
{
    std::vector<WorldMapShopDoorOriginalObjectCpu> originals;
    if (!showWorldIslandInteractions)
        return originals;
    if (shopCount < 0 || static_cast<std::size_t>(shopCount) > scales.size() ||
        static_cast<std::size_t>(shopCount) > yaws.size())
        throw std::runtime_error("WorldMap shop door has invalid live shop count.");
    for (int index = 0; index < shopCount; ++index)
    {
        auto original = EmitWorldMapShopDoorOriginalCpu(geometry, index,
            scales[static_cast<std::size_t>(index)],
            yaws[static_cast<std::size_t>(index)],
            doorOpen, rebuiltShops, doorPosition, groundY);
        if (original)
            originals.push_back(*original);
    }
    return originals;
}

} // namespace PirateRender
