#pragma once

// Owned CPU geometry and Object placement for the ordinary shipwreck-slice
// landmark appended in BuildWorldIslandAssetStage stage 4. Shoreline meshes
// and resource previews are separate sources. This does not attest native
// GPU buffers, the island stream state, or a complete CSM roster.
#include "rendering/mesh/pirate_render_mesh_cpu_bounds.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <utility>
#include <vector>

namespace PirateRender
{

inline constexpr float kWorldIslandShipwreckLandmarkYawCpu = -0.24f;
inline constexpr float kWorldIslandShipwreckLandmarkScaleCpu = 1.55f * 0.70f;

struct WorldIslandShipwreckLandmarkOriginalCpu
{
    std::vector<MeshVertex> vertices;
    std::vector<std::uint16_t> indices;
    RenderMeshLocalBoundsCpu localBounds{};
    std::array<float, 3> position{};
    std::array<float, 3> rotation{0.0f,
        kWorldIslandShipwreckLandmarkYawCpu, 0.0f};
    std::array<float, 3> scale{kWorldIslandShipwreckLandmarkScaleCpu,
        kWorldIslandShipwreckLandmarkScaleCpu,
        kWorldIslandShipwreckLandmarkScaleCpu};
};

template<class Mesh>
inline WorldIslandShipwreckLandmarkOriginalCpu
BuildWorldIslandShipwreckLandmarkOriginalCpu(
    Mesh&& mesh, const std::array<float, 3>& worldPosition)
{
    WorldIslandShipwreckLandmarkOriginalCpu original{};
    original.vertices = std::forward<Mesh>(mesh).vertices;
    original.indices = std::forward<Mesh>(mesh).indices;
    if (!MeshUploadSizeFits(original.vertices.size(), original.indices.size(),
            MeshIndexFormat::UInt16) || original.indices.size() % 3 ||
        !std::all_of(original.indices.begin(), original.indices.end(),
            [&original](std::uint16_t index) {
                return index < original.vertices.size();
            }) ||
        !std::all_of(worldPosition.begin(), worldPosition.end(),
            [](float value) { return std::isfinite(value); }))
        throw std::runtime_error(
            "World-island shipwreck landmark has invalid original CPU source.");
    original.localBounds = ComputeRenderMeshLocalBoundsCpu(original.vertices);
    if (!std::isfinite(original.localBounds.center.x) ||
        !std::isfinite(original.localBounds.center.y) ||
        !std::isfinite(original.localBounds.center.z) ||
        !std::isfinite(original.localBounds.radius))
        throw std::runtime_error(
            "World-island shipwreck landmark has invalid local bounds.");
    original.position = worldPosition;
    return original;
}

} // namespace PirateRender
