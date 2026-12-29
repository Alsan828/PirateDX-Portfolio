#pragma once

#include <cstddef>
#include <cstdint>

namespace PirateRender
{
// Logical mesh choice made by the generic island stage-6 CPU source.
// Mesh residency and live scene visibility are owned by each backend.
enum class WorldIslandLifePreviewKindCpu : std::uint8_t
{
    Merchant,
    TideMutant,
    TideTouchedIslander,
    Crab,
    Seabird,
    BilgeCrawler,
    DrownedDeckhand,
    SeaWitch,
    AnchorOgre,
    Primitive,
    EnemyCrew
};

enum class WorldIslandPreviewMeshKindCpu : std::uint8_t
{
    Food,
    TradeGood,
    Merchant,
    TideMutant,
    TideTouchedIslander,
    Crab,
    Seabird,
    BilgeCrawler,
    DrownedDeckhand,
    SeaWitch,
    AnchorOgre,
    Primitive,
    EnemyCrew
};

inline constexpr std::size_t kWorldIslandLifePreviewKindCountCpu =
    static_cast<std::size_t>(WorldIslandLifePreviewKindCpu::EnemyCrew) + 1u;
inline constexpr std::size_t kWorldIslandPreviewMeshKindCountCpu =
    static_cast<std::size_t>(WorldIslandPreviewMeshKindCpu::EnemyCrew) + 1u;
static_assert(kWorldIslandPreviewMeshKindCountCpu ==
    kWorldIslandLifePreviewKindCountCpu + 2u);

inline WorldIslandPreviewMeshKindCpu WorldIslandResourcePreviewMeshKindCpu(
    bool tradeGood) noexcept
{
    return tradeGood ? WorldIslandPreviewMeshKindCpu::TradeGood
        : WorldIslandPreviewMeshKindCpu::Food;
}

inline WorldIslandPreviewMeshKindCpu WorldIslandLifePreviewMeshKindCpu(
    WorldIslandLifePreviewKindCpu kind) noexcept
{
    return static_cast<WorldIslandPreviewMeshKindCpu>(
        static_cast<std::size_t>(kind) + 2u);
}

// Six base previews at the sanitized maximum WildIsland route.y of four.
inline constexpr std::size_t kMaximumWorldIslandLifePreviewsCpu = 24;
// The original animal scale override reads actual vertex-buffer equality.
// Other stage-six previews keep the shared placement's scalar Object pose.
inline bool WorldIslandLifePreviewUsesAnimalBufferScaleCpu(WorldIslandLifePreviewKindCpu kind) noexcept
{
    return kind==WorldIslandLifePreviewKindCpu::Crab || kind==WorldIslandLifePreviewKindCpu::Seabird;
}
template<class Object>
inline void ApplyWorldIslandLifePreviewAnimalScaleCpu(Object& object,
    WorldIslandLifePreviewKindCpu kind,bool actualVertexBufferEqualsCrab) noexcept
{
    if(!WorldIslandLifePreviewUsesAnimalBufferScaleCpu(kind))return;
    const float animalScale=actualVertexBufferEqualsCrab ? 0.72f : 0.68f;
    object.scale={animalScale,animalScale,animalScale};
}
}
