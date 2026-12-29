#pragma once

#include "pirate_held_item.h"
#include "pirate_item_kind.h"

#include <cstddef>
#include <cstdint>

namespace PirateHeldEquipmentSync
{
// The host resolves the selected slot after sanitizing all held slots. An
// empty selection has a negative index; its kind and name are not inspected.
struct ItemView
{
    int index = -1;
    ItemKind kind = ItemKind::Melee;
    const char* name = "";
};

struct Decision
{
    int itemIndex;
    HeldWeaponKind weapon;
    bool holdingBow;
};

// Bow recognition retains the existing ranged-kind and "BOW" name rule.
Decision Evaluate(const ItemView& item, std::size_t itemCount);

// These views borrow game-owned fields only for Apply. Neither the module nor
// the decision owns state. Reload and animation are read at the empty-hand gate.
struct BowState
{
    bool& charging;
    float& charge;
    bool& explosiveCharging;
    float& releaseTimer;
    float& releaseStrength;
};

struct WeaponState
{
    bool& rangedAiming;
    HeldWeaponKind& heldWeapon;
    float& heldWeaponTimer;
    int& melee;
    std::uint32_t& meleeAffixes;
    int& ranged;
    std::uint32_t& rangedAffixes;
    int& rangedItemIndex;
    const float& reload;
    const float& rangedAnim;
};

// Only the two weapon mirrors are exposed. Dedicated grapple, trinket and
// wearable possessions stay with their owners. Affixes are read at the weapon
// branch's original assignment, after its preceding state writes.
void Apply(const Decision& decision, BowState bow, WeaponState weapon,
    const HeldItemSlot& slot, const std::uint32_t* inventoryAffixes, std::size_t recordCount);
} // namespace PirateHeldEquipmentSync
