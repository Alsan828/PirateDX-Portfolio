#pragma once

// BuildWorldIslandAssetStage's original source-family decision. Goldenwake
// returns through BuildGoldenwakeWorldAssets before generic stages 0-6 and
// never creates shorelineObject. Its coastline remains in the High-water
// Shader; an empty decal group is not permission to skip that separate pass.
#include <cstdint>

namespace PirateRender
{
enum class WorldIslandOriginalShorelineSourceCpu : std::uint8_t
{
    Uncaptured,
    GenericStageThreeDecal,
    EmptyGoldenwakeAuthored,
};
inline WorldIslandOriginalShorelineSourceCpu
SelectWorldIslandOriginalShorelineSourceCpu(bool rebuiltGoldenwake) noexcept
{
    return rebuiltGoldenwake ? WorldIslandOriginalShorelineSourceCpu::EmptyGoldenwakeAuthored
        : WorldIslandOriginalShorelineSourceCpu::GenericStageThreeDecal;
}
} // namespace PirateRender
