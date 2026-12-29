#include "pirate_held_equipment_sync.h"

#include "pirate_held_selection.h"

#include <cstring>

namespace PirateHeldEquipmentSync
{
Decision Evaluate(const ItemView& item, std::size_t itemCount)
{
    const bool holdingBow = item.index >= 0 && item.index < static_cast<int>(itemCount) &&
        item.kind == ItemKind::Ranged && std::strstr(item.name, "BOW");
    HeldWeaponKind weapon = HeldWeaponKind::None;
    if (item.index >= 0)
    {
        if (item.kind == ItemKind::Grapple)
        {
            weapon = HeldWeaponKind::Grapple;
        }
        else if (item.kind == ItemKind::Melee)
        {
            weapon = HeldWeaponKind::Melee;
        }
        else if (item.kind == ItemKind::Ranged)
        {
            weapon = HeldWeaponKind::Ranged;
        }
    }
    return {item.index, weapon, holdingBow};
}

void Apply(const Decision& decision, BowState bow, WeaponState weapon,
    const HeldItemSlot& slot, const std::uint32_t* inventoryAffixes, std::size_t recordCount)
{
    if (!decision.holdingBow)
    {
        bow.charging = false;
        bow.charge = 0.0f;
        bow.explosiveCharging = false;
        bow.releaseTimer = 0.0f;
        bow.releaseStrength = 0.0f;
    }
    if (decision.itemIndex < 0)
    {
        weapon.rangedAiming = false;
        weapon.heldWeapon = HeldWeaponKind::None;
        weapon.heldWeaponTimer = 0.0f;
        weapon.melee = -1;
        weapon.meleeAffixes = 0u;
        weapon.ranged = -1;
        weapon.rangedAffixes = 0u;
        if (!weapon.rangedAiming && weapon.reload <= 0.0f && weapon.rangedAnim <= 0.0f)
        {
            weapon.rangedItemIndex = -1;
        }
        return;
    }

    if (decision.weapon == HeldWeaponKind::Grapple)
    {
        weapon.rangedAiming = false;
        weapon.heldWeapon = HeldWeaponKind::Grapple;
        weapon.heldWeaponTimer = 5.0f;
        weapon.melee = -1;
        weapon.meleeAffixes = 0u;
        weapon.ranged = -1;
        weapon.rangedAffixes = 0u;
        return;
    }
    if (decision.weapon == HeldWeaponKind::Melee)
    {
        weapon.rangedAiming = false;
        weapon.heldWeapon = HeldWeaponKind::Melee;
        weapon.heldWeaponTimer = 5.0f;
        weapon.melee = decision.itemIndex;
        weapon.meleeAffixes = PirateHeldSelection::ReadAffixes(slot, inventoryAffixes, recordCount);
        weapon.ranged = -1;
        weapon.rangedAffixes = 0u;
    }
    else if (decision.weapon == HeldWeaponKind::Ranged)
    {
        weapon.heldWeapon = HeldWeaponKind::Ranged;
        weapon.heldWeaponTimer = 5.0f;
        weapon.ranged = decision.itemIndex;
        weapon.rangedAffixes = PirateHeldSelection::ReadAffixes(slot, inventoryAffixes, recordCount);
        weapon.rangedItemIndex = decision.itemIndex;
        weapon.melee = -1;
        weapon.meleeAffixes = 0u;
    }
    else
    {
        weapon.rangedAiming = false;
        weapon.heldWeapon = HeldWeaponKind::None;
        weapon.heldWeaponTimer = 0.0f;
        weapon.melee = -1;
        weapon.meleeAffixes = 0u;
        weapon.ranged = -1;
        weapon.rangedAffixes = 0u;
    }
}
} // namespace PirateHeldEquipmentSync
