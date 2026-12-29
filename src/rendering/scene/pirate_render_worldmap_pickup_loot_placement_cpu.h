#pragma once
#include "pirate_render_original_object_scalars_cpu.h"

// Original pickup/loot selection and placement only. These records do not
// contain geometry, prove residency, or certify the full dynamic/CSM roster.
#include <DirectXMath.h>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>
#include <optional>

namespace PirateRender
{
enum class WorldPickupLootMeshCpu : std::uint8_t
{ QuestMarker, CoinMarker, TradeGood, Food, Lantern, ItemDisplay, ItemPickup,
  LootChest, LootTierMarker };

// Literal original non-coin/non-quest catalog precedence, shared by the
// actual loaded-island traversal and future Drop resource preparation.
inline WorldPickupLootMeshCpu SelectWorldItemPickupMeshOriginalCpu(
    bool tradeGood,bool consumable,bool lantern,bool weapon) noexcept
{
    return tradeGood ? WorldPickupLootMeshCpu::TradeGood :
        consumable ? WorldPickupLootMeshCpu::Food :
        lantern ? WorldPickupLootMeshCpu::Lantern :
        weapon ? WorldPickupLootMeshCpu::ItemDisplay : WorldPickupLootMeshCpu::ItemPickup;
}

struct WorldPickupLootPlacementCpu
{
    WorldPickupLootMeshCpu selectedMesh = WorldPickupLootMeshCpu::ItemPickup;
    // Pickup and container ordinals refer to their respective original vectors.
    std::size_t sourceOrdinal = 0;
    int itemIndex = -1, tier = 0;
    // Transient/free drops may retain -1; never invent resource membership.
    int sourceIslandIndex = -1, sourceResourceIndex = -1;
    std::uint64_t resourceEpoch = 0;
    DirectX::XMFLOAT3 position{};
    float yaw = 0.0f, uniformScale = 1.0f;
    std::optional<OriginalObjectMaterializationCpu41> materialization43;
    std::uint64_t inventoryWorldDropSerial = 0; // Actual live selection only; prospective recipes retain zero.
};

struct WorldPickupLootPlacementFrameCpu
{
    bool captured = false, interactionGate = false;
    std::uint32_t worldSeed = 0, islandSeed = 0;
    int islandIndex = -1;
    // Actual interaction lifecycle when available, never a fabricated epoch.
    std::uint64_t sourceEpoch = 0;
    float simulationTimeSeconds = 0.0f, gameClockSeconds = 0.0f;
    std::size_t visitedPickupCount = 0, visitedLootCount = 0;
    std::vector<std::size_t> collectedPickupOrdinals, boundPickupOrdinals;
    std::vector<std::size_t> emptiedLootOrdinals;
    // All surviving pickups, then each surviving chest followed by its marker.
    std::vector<WorldPickupLootPlacementCpu> objects;
};

inline WorldPickupLootPlacementCpu MakeWorldPickupPlacementCpu(
    WorldPickupLootMeshCpu selectedMesh, std::size_t ordinal, int itemIndex,
    const DirectX::XMFLOAT3& position, float groundY, float timeSeconds,
    float age, float coinScale, bool coin, bool quest, bool consumable,
    float humanMetric)
{
    WorldPickupLootPlacementCpu object;
    object.selectedMesh = selectedMesh;
    object.sourceOrdinal = ordinal;
    object.itemIndex = itemIndex;
    object.position = position;
    object.yaw = timeSeconds * (coin ? 2.8f : 1.1f);
    if (coin)
    {
        object.position.y = groundY + 0.42f +
            std::sin(timeSeconds * 4.0f + age) * 0.07f;
        object.uniformScale = coinScale;
    }
    else
    {
        object.position.y = groundY;
        object.uniformScale = quest ? 0.44f :
            (consumable ? 0.64f : 0.56f) * humanMetric;
    }
    object.materialization43=MakeOriginalFreshOrdinaryObjectCpu43(object.position,{0,object.yaw,0},
        {object.uniformScale,object.uniformScale,object.uniformScale});
    return object;
}

inline std::array<WorldPickupLootPlacementCpu, 2> MakeWorldLootPlacementsCpu(
    std::size_t ordinal, const DirectX::XMFLOAT3& position, float groundY,
    float placementRandom, int selectedTier, bool crewCorpse,
    float timeSeconds, float humanMetric)
{
    WorldPickupLootPlacementCpu chest;
    chest.selectedMesh = WorldPickupLootMeshCpu::LootChest;
    chest.sourceOrdinal = ordinal;
    chest.position = position;
    chest.position.y = groundY + 0.018f;
    chest.yaw = (placementRandom - 0.5f) * 0.46f;
    chest.uniformScale = 0.75f * (crewCorpse ? 0.92f : 0.78f * humanMetric);
    WorldPickupLootPlacementCpu marker;
    marker.selectedMesh = WorldPickupLootMeshCpu::LootTierMarker;
    marker.sourceOrdinal = ordinal;
    marker.tier = selectedTier;
    marker.position = {position.x,
        groundY + 0.92f + std::sin(timeSeconds * 2.8f) * 0.06f, position.z};
    marker.yaw = timeSeconds * 1.25f;
    marker.uniformScale = 0.22f;
    chest.materialization43=MakeOriginalFreshOrdinaryObjectCpu43(chest.position,{0,chest.yaw,0},
        {chest.uniformScale,chest.uniformScale,chest.uniformScale});
    marker.materialization43=MakeOriginalFreshOrdinaryObjectCpu43(marker.position,{0,marker.yaw,0},
        {marker.uniformScale,marker.uniformScale,marker.uniformScale});
    return {chest, marker};
}
} // namespace PirateRender
