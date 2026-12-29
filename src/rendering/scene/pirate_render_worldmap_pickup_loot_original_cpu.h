#pragma once

// Immutable meshes captured at the real DX11 upload producer and selected
// against the shared live placements. This subset is not the full CSM roster.
#include "pirate_render_worldmap_pickup_loot_placement_cpu.h"
#include "rendering/mesh/pirate_render_mesh_cpu_bounds.h"
#include <map>
#include <memory>
#include <stdexcept>
#include <utility>

namespace PirateRender
{
// ItemDisplay: catalog index or real generic melee=-2/ranged=-3 fallback.
// LootTierMarker: tier 1..4. All other sources: -1.
using WorldPickupLootGeometryKeyCpu = std::pair<WorldPickupLootMeshCpu, int>;
struct WorldPickupLootGeometryCpu
{
    WorldPickupLootGeometryKeyCpu key{};
    std::vector<MeshVertex> vertices;
    std::vector<std::uint16_t> indices;
    RenderMeshLocalBoundsCpu localBounds{};
    bool fallbackTriangleAdded = false;
    std::uint64_t contentHash = 0;
};
inline auto& WorldPickupLootGeometryStorageCpu()
{
    static std::map<WorldPickupLootGeometryKeyCpu,
        std::shared_ptr<const WorldPickupLootGeometryCpu>> sources;
    return sources;
}
inline void WorldPickupLootHashBytesCpu(std::uint64_t& hash,
    const void* data, std::size_t bytes) noexcept
{
    const auto* input = static_cast<const unsigned char*>(data);
    for (std::size_t i = 0; i < bytes; ++i)
    {
        hash ^= input[i]; hash *= 1099511628211ull;
    }
}
template<class Mesh>
inline std::shared_ptr<const WorldPickupLootGeometryCpu>
CaptureWorldPickupLootGeometryCpu(WorldPickupLootGeometryKeyCpu key,
    const PreparedRenderMeshCpu<Mesh>& prepared)
{
    const auto& mesh = prepared.mesh;
    constexpr std::size_t maximumBytes = 4u * 1024u * 1024u;
    if (key.first > WorldPickupLootMeshCpu::LootTierMarker ||
        (key.first == WorldPickupLootMeshCpu::ItemDisplay
            ? (key.second != -2 && key.second != -3 && (key.second < 0 || key.second >= 80))
            : key.first == WorldPickupLootMeshCpu::LootTierMarker
                ? key.second < 1 || key.second > 4 : key.second != -1))
        throw std::runtime_error("Pickup/loot geometry producer key is invalid.");
    if (mesh.vertices.empty() || mesh.indices.empty() || mesh.indices.size() % 3 ||
        mesh.vertices.size() > maximumBytes / sizeof(MeshVertex) ||
        mesh.indices.size() > (maximumBytes - mesh.vertices.size() * sizeof(MeshVertex)) /
            sizeof(std::uint16_t) ||
        !MeshUploadSizeFits(mesh.vertices.size(), mesh.indices.size(), MeshIndexFormat::UInt16) ||
        !std::all_of(mesh.indices.begin(), mesh.indices.end(),
            [&mesh](std::uint16_t index) { return index < mesh.vertices.size(); }))
        throw std::runtime_error("Pickup/loot original geometry is invalid or oversized.");
    const auto& bounds = prepared.localBounds;
    for (float value : {bounds.center.x, bounds.center.y, bounds.center.z,
        bounds.radius, bounds.minY, bounds.maxY})
        if (!std::isfinite(value))
            throw std::runtime_error("Pickup/loot original bounds are nonfinite.");
    if (bounds.radius < 0.0f || bounds.minY > bounds.maxY)
        throw std::runtime_error("Pickup/loot original bounds are invalid.");
    for (const auto& v : mesh.vertices)
        for (float value : {v.position.x, v.position.y, v.position.z,
            v.color.x, v.color.y, v.color.z, v.color.w, v.uv.x, v.uv.y,
            v.flags.x, v.flags.y})
            if (!std::isfinite(value))
                throw std::runtime_error("Pickup/loot original vertex is nonfinite.");
    auto owned = std::make_shared<WorldPickupLootGeometryCpu>();
    owned->key = key; owned->vertices = mesh.vertices; owned->indices = mesh.indices;
    owned->localBounds = bounds; owned->fallbackTriangleAdded = prepared.fallbackTriangleAdded;
    std::uint64_t hash = 14695981039346656037ull;
    WorldPickupLootHashBytesCpu(hash, owned->vertices.data(), owned->vertices.size() * sizeof(MeshVertex));
    WorldPickupLootHashBytesCpu(hash, owned->indices.data(), owned->indices.size() * sizeof(std::uint16_t));
    for (float value : {bounds.center.x, bounds.center.y, bounds.center.z,
        bounds.radius, bounds.minY, bounds.maxY})
        WorldPickupLootHashBytesCpu(hash, &value, sizeof(value));
    WorldPickupLootHashBytesCpu(hash, &owned->fallbackTriangleAdded, sizeof(bool));
    owned->contentHash = hash ? hash : 1;
    return owned;
}

template<class Mesh>
inline void StoreWorldPickupLootGeometryCpu(WorldPickupLootGeometryKeyCpu key,
    const PreparedRenderMeshCpu<Mesh>& prepared)
{
    auto owned = CaptureWorldPickupLootGeometryCpu(key, prepared);
    auto& storage = WorldPickupLootGeometryStorageCpu();
    // 80 catalog slots + seven direct sources + four tiers + two fallbacks.
    if (storage.find(key) == storage.end() && storage.size() >= 96)
        throw std::runtime_error("Pickup/loot original geometry key bound exceeded.");
    std::size_t bytes = owned->vertices.size() * sizeof(MeshVertex) +
        owned->indices.size() * sizeof(std::uint16_t);
    for (const auto& entry : storage)
        if (entry.first != key)
            bytes += entry.second->vertices.size() * sizeof(MeshVertex) +
                entry.second->indices.size() * sizeof(std::uint16_t);
    if (bytes > 32u * 1024u * 1024u)
        throw std::runtime_error("Pickup/loot original CPU geometry payload bound exceeded.");
    storage[key] = std::move(owned); // Older snapshots retain the previous value.
}

struct WorldPickupLootOriginalFrameCpu
{
    WorldPickupLootPlacementFrameCpu placements;
    // Exactly one immutable selected mesh for every placement in source order.
    std::vector<std::shared_ptr<const WorldPickupLootGeometryCpu>> geometry;
};

inline std::uint64_t WorldPickupLootOriginalFrameSignatureCpu(
    const WorldPickupLootOriginalFrameCpu& frame)
{
    const auto& source = frame.placements;
    if (!source.captured) return 0;
    if (!source.worldSeed || !std::isfinite(source.simulationTimeSeconds) ||
        !std::isfinite(source.gameClockSeconds) || frame.geometry.size() != source.objects.size())
        throw std::runtime_error("Pickup/loot original frame identity is invalid.");
    const auto validExclusions = [](const auto& exclusions, std::size_t count) {
        for (std::size_t i = 0; i < exclusions.size(); ++i)
            if (exclusions[i] >= count || (i && exclusions[i] <= exclusions[i - 1])) return false;
        return true;
    };
    if (!validExclusions(source.collectedPickupOrdinals, source.visitedPickupCount) ||
        !validExclusions(source.boundPickupOrdinals, source.visitedPickupCount) ||
        !validExclusions(source.emptiedLootOrdinals, source.visitedLootCount) ||
        (!source.interactionGate && (source.visitedPickupCount || source.visitedLootCount ||
            !source.objects.empty() || !source.collectedPickupOrdinals.empty() ||
            !source.boundPickupOrdinals.empty() || !source.emptiedLootOrdinals.empty())))
        throw std::runtime_error("Pickup/loot original exclusions escaped traversal.");
    std::size_t selected = 0, collected = 0, bound = 0, emptied = 0;
    const auto take = [](const auto& exclusions, std::size_t& cursor, std::size_t ordinal) {
        if (cursor < exclusions.size() && exclusions[cursor] == ordinal) { ++cursor; return true; }
        return false;
    };
    for (std::size_t ordinal = 0; ordinal < source.visitedPickupCount; ++ordinal)
    {
        const bool wasCollected = take(source.collectedPickupOrdinals, collected, ordinal);
        const bool wasBound = take(source.boundPickupOrdinals, bound, ordinal);
        if (wasCollected && wasBound)
            throw std::runtime_error("Pickup original has conflicting exclusion reasons.");
        if (wasCollected || wasBound) continue;
        if (selected >= source.objects.size() || source.objects[selected].sourceOrdinal != ordinal ||
            source.objects[selected].selectedMesh >= WorldPickupLootMeshCpu::LootChest)
            throw std::runtime_error("Pickup original traversal is incomplete or reordered.");
        ++selected;
    }
    for (std::size_t ordinal = 0; ordinal < source.visitedLootCount; ++ordinal)
    {
        if (take(source.emptiedLootOrdinals, emptied, ordinal)) continue;
        if (selected >= source.objects.size() || source.objects.size() - selected < 2 ||
            source.objects[selected].sourceOrdinal != ordinal ||
            source.objects[selected].selectedMesh != WorldPickupLootMeshCpu::LootChest ||
            source.objects[selected + 1].sourceOrdinal != ordinal ||
            source.objects[selected + 1].selectedMesh != WorldPickupLootMeshCpu::LootTierMarker ||
            source.objects[selected + 1].tier < 1 || source.objects[selected + 1].tier > 4)
            throw std::runtime_error("Loot original chest/marker traversal is incomplete or reordered.");
        selected += 2;
    }
    if (selected != source.objects.size())
        throw std::runtime_error("Pickup/loot original traversal has extra objects.");
    std::uint64_t hash = 14695981039346656037ull;
    const auto add = [&hash](const auto& value) {
        WorldPickupLootHashBytesCpu(hash, &value, sizeof(value));
    };
    add(source.worldSeed); add(source.islandSeed); add(source.islandIndex); add(source.sourceEpoch);
    add(source.interactionGate); add(source.simulationTimeSeconds); add(source.gameClockSeconds);
    add(source.visitedPickupCount); add(source.visitedLootCount);
    for (const auto* exclusions : {&source.collectedPickupOrdinals,
        &source.boundPickupOrdinals, &source.emptiedLootOrdinals})
    {
        add(exclusions->size());
        for (const auto ordinal : *exclusions) add(ordinal);
    }
    for (std::size_t i = 0; i < source.objects.size(); ++i)
    {
        const auto& object = source.objects[i]; const auto& geometry = frame.geometry[i];
        const bool itemFallback = geometry && object.selectedMesh == WorldPickupLootMeshCpu::ItemDisplay &&
            ((geometry->key.first == WorldPickupLootMeshCpu::ItemPickup ||
              geometry->key.first == WorldPickupLootMeshCpu::Lantern) && geometry->key.second == -1);
        if (!geometry || !geometry->contentHash ||
            (!itemFallback && geometry->key.first != object.selectedMesh) ||
            (object.selectedMesh == WorldPickupLootMeshCpu::LootTierMarker && geometry->key.second != object.tier) ||
            (!itemFallback && object.selectedMesh == WorldPickupLootMeshCpu::ItemDisplay &&
                geometry->key.second != object.itemIndex && geometry->key.second != -2 && geometry->key.second != -3))
            throw std::runtime_error("Pickup/loot selected geometry changed its original key.");
        for (float value : {object.position.x, object.position.y, object.position.z,
            object.yaw, object.uniformScale})
            if (!std::isfinite(value))
                throw std::runtime_error("Pickup/loot original placement is nonfinite.");
        const auto expected=MakeOriginalFreshOrdinaryObjectCpu43(object.position,{0,object.yaw,0},
            {object.uniformScale,object.uniformScale,object.uniformScale});
        if(!object.materialization43 || !SameOriginalObjectMaterializationCpu41(*object.materialization43,expected))
            throw std::runtime_error("Pickup/loot full original Object fields changed after actual selection.");
        VisitOriginalObjectMaterializationCpu41(*object.materialization43,[&](const auto& value){add(value);});
        add(object.selectedMesh); add(object.sourceOrdinal); add(object.itemIndex); add(object.tier);
        add(object.sourceIslandIndex); add(object.sourceResourceIndex); add(object.resourceEpoch);
        add(object.inventoryWorldDropSerial);
        add(object.position.x); add(object.position.y); add(object.position.z);
        add(object.yaw); add(object.uniformScale); add(geometry->key.first);
        add(geometry->key.second); add(geometry->contentHash);
    }
    return hash ? hash : 1;
}
} // namespace PirateRender
