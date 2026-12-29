#pragma once
#include "pirate_leviathan_contact.h"
#include <algorithm>
#include <cstdint>
#include <limits>

// Encounter-only hit accounting. No enemy-ship slot, boss health, death,
// inventory or world advancement is created by a cannon contact.
namespace PirateLeviathanCombat
{
struct State
{
    std::uint64_t generation=0,hitCount=0,damageTaken=0;
    int lastDamage=0;
    CannonAmmoKind lastAmmo=CannonAmmoKind::Round;
    PirateLeviathanContact::Contact lastContact{};
};
inline State state;
inline void Reset() { state={}; }
inline const State& Snapshot() { return state; }
inline void RecordCannonHit(const PirateLeviathanContact::Contact& contact,
    int damage,CannonAmmoKind ammo)
{
    if(!contact.valid || !PirateLeviathanContact::Active())return;
    if(state.generation!=contact.generation)Reset();
    state.generation=contact.generation;
    const auto maximum=(std::numeric_limits<std::uint64_t>::max)();
    if(state.hitCount<maximum)++state.hitCount;
    state.lastDamage=std::max(0,damage);state.lastAmmo=ammo;
    const auto amount=static_cast<std::uint64_t>(state.lastDamage);
    state.damageTaken+=std::min(amount,maximum-state.damageTaken);
    state.lastContact=contact;
}
}
