#pragma once
#include <cstdint>
#include <limits>

// Apply once at a creature-owned outgoing damage boundary. Keep raw budgets,
// attack multipliers, falloff and zero-damage contacts in their original owners.
// Ordinary weapons and damage received by a creature never call this helper.
namespace PirateColossusDamage
{
inline constexpr int Multiplier=5;
inline constexpr int ScaleDamage(std::int64_t rawDamage) noexcept
{
    if(rawDamage<=0)return 0;
    constexpr int maximum=(std::numeric_limits<int>::max)();
    return rawDamage>maximum/Multiplier?maximum:static_cast<int>(rawDamage*Multiplier);
}
}
