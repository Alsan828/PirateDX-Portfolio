#pragma once

namespace PirateCannonAmmoEffects
{
enum class Trail { None, BlackSmoke };

constexpr Trail TrailFor(CannonAmmoKind ammo)
{
    // Flight effects belong to the ammunition. None of the current solid
    // round, chain or grape projectiles carries a burning smoke source.
    switch (ammo)
    {
    case CannonAmmoKind::Round: return Trail::None;
    case CannonAmmoKind::Chain: return Trail::None;
    case CannonAmmoKind::Grape: return Trail::None;
    }
    return Trail::None;
}
} // namespace PirateCannonAmmoEffects
