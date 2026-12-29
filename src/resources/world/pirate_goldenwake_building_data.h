#pragma once

// CPU-only Goldenwake building placements shared by graphics backends.
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include "rendering/mesh/pirate_render_authored_scene_instance.h"
#include "resources/town/pirate_town_asset_reader.h"

namespace PirateWorldData
{
struct GoldenwakeBuildingRecord
{
    std::string id, path;
    std::array<float, 3> position{};
    float yaw = 0, scale = 1;
    uint64_t signature = 0;
};

struct GoldenwakeIslandFrame
{
    uint64_t stableId = 0;
    uint32_t seed = 0;
    int gridX = 0, gridZ = 0;
    std::array<float, 3> worldOrigin{};
};

inline std::vector<PirateRender::AuthoredStaticSceneInstance> DescribeGoldenwakeStaticScene(
    const std::vector<GoldenwakeBuildingRecord>& buildings, const GoldenwakeIslandFrame& island,
    bool verifiedHomeportSource)
{
    std::vector<PirateRender::AuthoredStaticSceneInstance> result;
    result.reserve(buildings.size());
    for (const auto& building : buildings)
    {
        PirateRender::AuthoredStaticSceneInstance scene;
        scene.instanceId = building.id;
        scene.sourceModelPath = building.path;
        scene.sourceSignature = building.signature;
        scene.stableIslandId = island.stableId;
        scene.islandSeed = island.seed;
        scene.islandGridX = island.gridX;
        scene.islandGridZ = island.gridZ;
        scene.worldPosition = {island.worldOrigin[0] + building.position[0], building.position[1],
            island.worldOrigin[2] + building.position[2]};
        scene.yaw = building.yaw;
        scene.uniformScale = building.scale;
        scene.materialSource = PirateRender::AuthoredMaterialSource::TownSharedTextures;
        scene.lodPolicy = PirateRender::AuthoredLodPolicy::TownStaticBuilding;
        scene.physicalLighting = true;
        scene.verifiedHomeportSource = verifiedHomeportSource;
        result.push_back(std::move(scene));
    }
    return result;
}

inline std::vector<GoldenwakeBuildingRecord> ReadGoldenwakeBuildingRecords(const std::filesystem::path& path,
    uint64_t* sourceFnv64=nullptr)
{
    pirate::town::Reader reader(path);
    reader.header("GBUILD01");
    const uint32_t count = reader.count(40);
    std::vector<GoldenwakeBuildingRecord> records;
    records.reserve(count);
    for (uint32_t i = 0; i < count; ++i)
    {
        GoldenwakeBuildingRecord record;
        record.id = reader.string();
        record.path = reader.string();
        float values[5]{};
        for (float& value : values)
        {
            value = reader.scalar<float>();
            if (!std::isfinite(value)) throw std::runtime_error("Non-finite town asset value");
        }
        record.position = {values[0], values[1], values[2]};
        record.yaw = values[3];
        record.scale = values[4];
        record.signature = reader.scalar<uint64_t>();
        records.push_back(std::move(record));
    }
    reader.finish();
    if(sourceFnv64)*sourceFnv64=pirate::town::SourceBytesFnv64(reader.sourceBytes());
    return records;
}
}
