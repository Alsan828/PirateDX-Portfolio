#pragma once
#include "pirate_progression_contract.h"
#include <vector>

namespace PirateProgression
{
// One identity per saved world/captain lineage; returning to port does not
// change it. The game creates/loads GameState on its single simulation thread.
inline StableId NewVoyageId()
{
    FILETIME time{};
    GetSystemTimeAsFileTime(&time);
    const StableId now = (static_cast<StableId>(time.dwHighDateTime) << 32) | time.dwLowDateTime;
    static StableId last = 0;
    last = std::max(now, last + 1);
    return last;
}
constexpr size_t kMaxEncounterRecords = 100000;
constexpr std::uint32_t kNavalSpoilsReward = 1;
struct VoyageProgress
{
    StableId id = NewVoyageId();
    std::vector<EncounterResolved> encounters;
    std::vector<RewardKey> claimed;
};
}

bool ConsumeEncounterResolved(const PirateProgression::EncounterResolved& event);
