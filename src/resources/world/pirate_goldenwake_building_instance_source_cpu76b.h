#pragma once

// Real GBUILD instance metadata in ORIGINAL decoded-record order, not a town
// catalog/main-colour selection or a mesh/model/texture residency certificate.
#include "pirate_goldenwake_building_data.h"
#include <cstddef>
#include <memory>
#include <utility>

namespace PirateWorldData
{
struct GoldenwakeBuildingInstanceSourceCpu76b
{
    GoldenwakeIslandFrame island;
    std::vector<PirateRender::AuthoredStaticSceneInstance> instances;
    std::size_t retainedBytes = 0;
};

inline std::shared_ptr<const GoldenwakeBuildingInstanceSourceCpu76b>
ProduceGoldenwakeBuildingInstanceSourceCpu76b(
    const std::vector<GoldenwakeBuildingRecord>& records,
    const GoldenwakeIslandFrame& island, bool verifiedHomeportSource)
{
    // The genuine GBUILD reader bounds both count and strings. No extra read,
    // placement formula or catalog membership is introduced by this owner.
    if (records.size() > 40)
        throw std::runtime_error("Original Goldenwake GBUILD instance source exceeds reader count");
    auto instances = DescribeGoldenwakeStaticScene(records, island, verifiedHomeportSource);
    std::size_t retainedBytes = sizeof(GoldenwakeBuildingInstanceSourceCpu76b) +
        instances.capacity() * sizeof(PirateRender::AuthoredStaticSceneInstance);
    for (const auto& instance : instances)
        retainedBytes += instance.instanceId.capacity() + 1 + instance.sourceModelPath.capacity() + 1;
    if (retainedBytes > 256u * 1024u)
        throw std::runtime_error("Original Goldenwake GBUILD instance source exceeds CPU retention budget");
    auto source = std::make_shared<GoldenwakeBuildingInstanceSourceCpu76b>();
    source->island = island;
    source->retainedBytes = retainedBytes;
    source->instances = std::move(instances); // SAME original produced vector, no second descriptor copy.
    return source;
}
}
