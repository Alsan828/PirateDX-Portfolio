#pragma once
#include "pirate_progression_contract.h"
#include <algorithm>
#include <vector>

namespace PirateProgression
{
enum class AcquisitionResult { Acquired, AlreadyClaimed, InvalidRequest, InsufficientGold, Unavailable };

inline bool SameReward(const RewardKey& a, const RewardKey& b)
{
    return a.voyage == b.voyage && a.source == b.source && a.reward == b.reward;
}

// Installer returns true only after installing one owned entity. It must not
// change gold or the reward ledger; false must leave ownership unchanged.
template<class Installer>
AcquisitionResult PurchaseInstalledEquipment(int& gold, int price, Installer&& install)
{
    if (price <= 0) return AcquisitionResult::InvalidRequest;
    if (gold < price) return AcquisitionResult::InsufficientGold;
    if (!install()) return AcquisitionResult::Unavailable;
    gold -= price;
    return AcquisitionResult::Acquired;
}

template<class Installer>
AcquisitionResult ClaimInstalledEquipment(std::vector<RewardKey>& claimed, StableId currentVoyage,
    const RewardKey& key, Installer&& install)
{
    if (currentVoyage == 0 || key.voyage != currentVoyage || key.source == 0 || key.reward == 0)
        return AcquisitionResult::InvalidRequest;
    if (std::any_of(claimed.begin(), claimed.end(), [&](const RewardKey& prior) { return SameReward(prior, key); }))
        return AcquisitionResult::AlreadyClaimed;
    // Reserve the ledger entry before installing anything. Successful install
    // is followed only by a non-allocating append of this trivial value.
    claimed.reserve(claimed.size() + 1);
    if (!install()) return AcquisitionResult::Unavailable;
    claimed.push_back(key);
    return AcquisitionResult::Acquired;
}
}
