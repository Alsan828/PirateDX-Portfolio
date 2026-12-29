#pragma once
#include "rendering/scene/pirate_render_scene_human_original_cpu.h"
#include <array>
#include <cstddef>
#include <memory>
#include <stdexcept>

namespace PirateRender
{
// The ten authored Chart PMESH originals, then original rainfall/cloud
// legend geometry. Capturing is CPU value retention, not a GPU-ready claim.
inline constexpr std::size_t kInventoryChartMapIconCountCpu=10;
inline constexpr std::size_t kInventoryChartMeshCountCpu=12;
inline constexpr std::size_t kInventoryChartRainLegendCpu=10;
inline constexpr std::size_t kInventoryChartCloudLegendCpu=11;
struct InventoryChartMeshOriginalStorageCpu
{
    std::array<std::shared_ptr<const SceneHumanPartGeometryCpu>,kInventoryChartMeshCountCpu> mesh{};
    std::array<bool,kInventoryChartMeshCountCpu> observed{},fallback{};
};
inline InventoryChartMeshOriginalStorageCpu& InventoryChartMeshOriginalsCpu()
{
    static InventoryChartMeshOriginalStorageCpu storage;
    return storage;
}
template<class Mesh>
inline void RetainInventoryChartMeshOriginalCpu(std::size_t ordinal,const PreparedRenderMeshCpu<Mesh>& prepared)
{
    auto& storage=InventoryChartMeshOriginalsCpu();
    if(ordinal>=storage.mesh.size())throw std::runtime_error("Original Chart mesh ordinal is invalid.");
    storage.mesh[ordinal].reset();storage.observed[ordinal]=true;
    storage.fallback[ordinal]=prepared.fallbackTriangleAdded;
    // Preserve normal fallback rendering, but never offer it as the authored
    // Chart shape. A missing/empty factory cannot open native Chart admission.
    if(!prepared.fallbackTriangleAdded)
        storage.mesh[ordinal]=CaptureSceneHumanPartGeometryCpu<512u*1024u>(prepared);
}
inline void ObserveInventoryChartMeshAbsenceCpu(std::size_t ordinal)
{
    auto& storage=InventoryChartMeshOriginalsCpu();
    if(ordinal>=storage.mesh.size())throw std::runtime_error("Original Chart absence ordinal is invalid.");
    storage.mesh[ordinal].reset();storage.observed[ordinal]=true;storage.fallback[ordinal]=false;
}
}
