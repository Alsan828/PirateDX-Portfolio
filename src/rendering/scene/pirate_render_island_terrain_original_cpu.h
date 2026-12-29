#pragma once

// CPU description of the first Object appended by a non-Goldenwake WorldMap
// island. The DX11 asset stage owns the actual Object and GPU buffers; the
// native island source uses the same terrain mesh generator and its CSM
// receipt consumes this description without creating a DX11 resource. This
// description alone does not prove a streamed island or a complete roster.
#include "rendering/mesh/pirate_render_mesh_cpu_bounds.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <stdexcept>

namespace PirateRender
{

struct WorldIslandTerrainOriginalCpu
{
    std::array<float, 3> position{};
    std::array<float, 3> rotation{};
    std::array<float, 3> scale{1.0f, 1.0f, 1.0f};
    RenderMeshLocalBoundsCpu localBounds{};
    bool collisionOnly = false;
    bool excludeFromWaterReflection = true;
};

inline WorldIslandTerrainOriginalCpu BuildWorldIslandTerrainOriginalCpu(
    const std::array<float, 3>& islandPosition,
    const RenderMeshLocalBoundsCpu& meshBounds,
    std::size_t vertexCount, std::size_t indexCount,
    bool externalBodyReplacesTerrain)
{
    const auto finite = [](float value) { return std::isfinite(value); };
    if (!vertexCount || !indexCount || indexCount % 3 ||
        !finite(islandPosition[0]) || !finite(islandPosition[1]) ||
        !finite(islandPosition[2]) ||
        !finite(meshBounds.center.x) || !finite(meshBounds.center.y) ||
        !finite(meshBounds.center.z) ||
        !finite(meshBounds.minY) || !finite(meshBounds.maxY) ||
        meshBounds.minY > meshBounds.maxY ||
        !finite(meshBounds.radius) || meshBounds.radius < 0.0f)
        throw std::runtime_error(
            "World-island terrain original lacks valid CPU geometry or placement.");

    WorldIslandTerrainOriginalCpu original{};
    original.position = islandPosition;
    original.localBounds = meshBounds;
    original.collisionOnly = externalBodyReplacesTerrain;
    return original;
}

} // namespace PirateRender
