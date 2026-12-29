#pragma once
#include "pirate_render_original_object_scalars_cpu.h"

// The complete two-Object death-drop group emitted into g_dynamicObjects for
// each visible WorldMap bag. The geometry catalog owns the exact CPU meshes
// uploaded by DX11; the frame source walks the actual bag vector and owns its
// ordered transforms. It does not describe other dynamic Objects, first-person
// shadows, native GPU residency, or a complete WorldMap CSM roster.
#include "rendering/mesh/pirate_render_mesh_cpu_bounds.h"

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

enum class WorldMapDeathDropPartCpu : std::uint8_t
{
    Chest,
    FloatingMarker,
};

template<class Mesh>
struct WorldMapDeathDropOriginalGeometryCpu
{
    PreparedRenderMeshCpu<Mesh> chest;
    PreparedRenderMeshCpu<Mesh> marker;
};

template<class Mesh>
inline bool ValidWorldMapDeathDropMeshCpu(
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
inline WorldMapDeathDropOriginalGeometryCpu<std::decay_t<Mesh>>
BuildWorldMapDeathDropOriginalGeometryCpu(Mesh&& chest, Mesh&& marker)
{
    WorldMapDeathDropOriginalGeometryCpu<std::decay_t<Mesh>> original{
        PrepareRenderMeshCpu(std::forward<Mesh>(chest)),
        PrepareRenderMeshCpu(std::forward<Mesh>(marker))};
    if (!ValidWorldMapDeathDropMeshCpu(original.chest) ||
        !ValidWorldMapDeathDropMeshCpu(original.marker))
        throw std::runtime_error("WorldMap death drop has invalid original CPU meshes.");
    return original;
}

template<class Mesh>
inline std::optional<WorldMapDeathDropOriginalGeometryCpu<Mesh>>&
WorldMapDeathDropOriginalGeometryStorageCpu()
{
    static std::optional<WorldMapDeathDropOriginalGeometryCpu<Mesh>> original;
    return original;
}

struct WorldMapDeathDropOriginalObjectCpu
{
    WorldMapDeathDropPartCpu part = WorldMapDeathDropPartCpu::Chest;
    std::size_t bagOrdinal = 0;
    std::array<float, 3> position{};
    std::array<float, 3> rotation{};
    std::array<float, 3> scale{1.0f, 1.0f, 1.0f};
    RenderMeshLocalBoundsCpu localBounds{};
    std::optional<OriginalObjectMaterializationCpu41> materialization43;
};

struct WorldMapDeathDropTraversalCpu
{
    std::size_t visitedBagCount = 0;
    std::vector<std::size_t> otherWorldBagOrdinals;
    std::vector<std::size_t> distantBagOrdinals;
};

// `visualPosition(index)` supplies the gameplay DeathDropVisualPosition of an
// accepted bag; StateOnly can use the same world state without constructing a
// DX11 RenderMesh. Every returned object comes from an actual bag in source
// order. The caller must append the returned vector without skipping entries.
template<class Mesh, class Bags, class VisualPosition>
inline std::vector<WorldMapDeathDropOriginalObjectCpu>
EmitWorldMapDeathDropOriginalObjectsCpu(
    const WorldMapDeathDropOriginalGeometryCpu<Mesh>& geometry,
    const Bags& bags,
    std::uint32_t worldSeed,
    const std::array<float, 3>& playerWorldPosition,
    float timeSeconds,
    VisualPosition&& visualPosition,
    WorldMapDeathDropTraversalCpu* traversal = nullptr)
{
    const auto finite = [](const std::array<float, 3>& values) {
        return std::all_of(values.begin(), values.end(),
            [](float value) { return std::isfinite(value); });
    };
    if (!finite(playerWorldPosition) || !std::isfinite(timeSeconds))
        throw std::runtime_error("WorldMap death-drop frame has invalid gameplay values.");

    std::vector<WorldMapDeathDropOriginalObjectCpu> originals;
    if (traversal)
    {
        *traversal = {};
        traversal->visitedBagCount = bags.size();
    }
    for (std::size_t index = 0; index < bags.size(); ++index)
    {
        const auto& bag = bags[index];
        if (bag.worldSeed != worldSeed)
        {
            if (traversal) traversal->otherWorldBagOrdinals.push_back(index);
            continue;
        }
        const float dx = playerWorldPosition[0] - bag.x;
        const float dz = playerWorldPosition[2] - bag.z;
        if (std::sqrt(dx * dx + dz * dz) > 180.0f)
        {
            if (traversal) traversal->distantBagOrdinals.push_back(index);
            continue;
        }

        const std::array<float, 3> position = visualPosition(index);
        if (!finite(position))
            throw std::runtime_error("WorldMap death drop has invalid original position.");
        originals.push_back({WorldMapDeathDropPartCpu::Chest, index,
            position, {}, {0.65f, 0.65f, 0.65f}, geometry.chest.localBounds});

        WorldMapDeathDropOriginalObjectCpu marker = originals.back();
        marker.part = WorldMapDeathDropPartCpu::FloatingMarker;
        marker.position[1] += 1.0f + std::sin(timeSeconds * 2.0f) * 0.08f;
        marker.scale = {0.24f, 0.24f, 0.24f};
        marker.rotation[1] = timeSeconds;
        marker.localBounds = geometry.marker.localBounds;
        originals.push_back(marker);
    }
    for(auto& object:originals)
        object.materialization43=MakeOriginalFreshOrdinaryObjectCpu43(
            {object.position[0],object.position[1],object.position[2]},
            {object.rotation[0],object.rotation[1],object.rotation[2]},
            {object.scale[0],object.scale[1],object.scale[2]});
    return originals;
}

} // namespace PirateRender
