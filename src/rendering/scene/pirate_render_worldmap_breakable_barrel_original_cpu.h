#pragma once

// The editor-selected food-barrel mesh and the original WorldMap breakable
// barrel Objects. This device-free source preserves the live barrel order and
// destroyed filter; other island interactions and casters remain separate.
#include "rendering/mesh/pirate_render_mesh_cpu_bounds.h"
#include "pirate_render_original_object_scalars_cpu.h"

#include <array>
#include <cstddef>
#include <optional>
#include <type_traits>
#include <utility>
#include <vector>

namespace PirateRender
{

template<class Mesh>
struct WorldMapBreakableBarrelOriginalGeometryCpu
{
    PreparedRenderMeshCpu<Mesh> mesh;
};

// The caller records fallback.editablePrimitives before selecting the live
// editor model, matching CreateEditorAwareRenderMesh. An empty override keeps
// CreateRenderMesh's fallback triangle and cleared collision geometry.
template<class Mesh, class Primitives, class BuildOverride>
inline WorldMapBreakableBarrelOriginalGeometryCpu<std::decay_t<Mesh>>
BuildWorldMapBreakableBarrelOriginalGeometryCpu(
    Mesh&& fallback, bool overridden, const Primitives& primitives,
    BuildOverride&& buildOverride)
{
    using OwnedMesh = std::decay_t<Mesh>;
    OwnedMesh selected = overridden
        ? std::forward<BuildOverride>(buildOverride)(primitives)
        : std::forward<Mesh>(fallback);
    return {PrepareRenderMeshCpu(std::move(selected))};
}

template<class Mesh>
inline std::optional<WorldMapBreakableBarrelOriginalGeometryCpu<Mesh>>&
WorldMapBreakableBarrelOriginalGeometryStorageCpu()
{
    static std::optional<WorldMapBreakableBarrelOriginalGeometryCpu<Mesh>> original;
    return original;
}

struct WorldMapBreakableBarrelOriginalObjectCpu
{
    std::size_t barrelOrdinal = 0;
    int sourceIslandIndex = -1;
    int sourceBarrelIndex = -1;
    std::array<float, 3> position{};
    std::array<float, 3> rotation{};
    std::array<float, 3> scale{1.0f, 1.0f, 1.0f};
    RenderMeshLocalBoundsCpu localBounds{};
    std::optional<OriginalObjectMaterializationCpu41> materialization44;
};

// MakeSceneBreakableBarrelObject uses this for both the original collision and
// dynamic visual paths. Its callers retain their existing visibility gates.
template<class Mesh, class Barrel>
inline WorldMapBreakableBarrelOriginalObjectCpu
EmitWorldMapBreakableBarrelOriginalObjectCpu(
    const WorldMapBreakableBarrelOriginalGeometryCpu<Mesh>& geometry,
    const Barrel& barrel, std::size_t barrelOrdinal = 0)
{
    WorldMapBreakableBarrelOriginalObjectCpu object{barrelOrdinal, barrel.sourceIslandIndex, barrel.sourceBarrelIndex,
        {barrel.position.x, barrel.position.y, barrel.position.z},
        {0.0f, barrel.yaw, 0.0f},
        {barrel.scale, barrel.scale, barrel.scale}, geometry.mesh.localBounds,std::nullopt};
    // MakeSceneBreakableBarrelObject changes only these transforms after
    // selecting its real fresh ordinary food-barrel mesh. All other fields
    // use the exact same declarations/initializers as the real Object.
    object.materialization44=MakeOriginalFreshOrdinaryObjectCpu43(
        {object.position[0],object.position[1],object.position[2]},
        {object.rotation[0],object.rotation[1],object.rotation[2]},
        {object.scale[0],object.scale[1],object.scale[2]});
    return object;
}

// StateOnly can enumerate the same live vector without creating an Object or
// any DX11 resource. Call at the original WorldMap interaction-loop position.
template<class Mesh, class Barrels>
inline std::vector<WorldMapBreakableBarrelOriginalObjectCpu>
CaptureWorldMapBreakableBarrelOriginalsCpu(
    const WorldMapBreakableBarrelOriginalGeometryCpu<Mesh>& geometry,
    bool showWorldIslandInteractions, const Barrels& barrels)
{
    std::vector<WorldMapBreakableBarrelOriginalObjectCpu> originals;
    if (!showWorldIslandInteractions)
        return originals;
    for (std::size_t index = 0; index < barrels.size(); ++index)
    {
        if (!barrels[index].destroyed)
            originals.push_back(EmitWorldMapBreakableBarrelOriginalObjectCpu(
                geometry, barrels[index], index));
    }
    return originals;
}

} // namespace PirateRender
