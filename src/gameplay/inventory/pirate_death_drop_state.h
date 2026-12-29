#pragma once
#include <cstdint>
#include <vector>

namespace PirateProgression
{
struct DeathDropEntry
{
    int itemIndex = -1;
    int charges = 0;
    std::uint32_t affixes = 0;
};
struct DeathDropBag
{
    std::uint64_t id = 0;
    std::uint32_t worldSeed = 0;
    float x = 0, y = 0, z = 0; // stable WORLD position, never a ship-local point
    bool floating = false;
    std::vector<DeathDropEntry> entries;
};
}
