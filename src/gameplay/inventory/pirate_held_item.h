#pragma once

#include <cstdint>

enum class HeldWeaponKind
{
    None,
    Melee,
    Ranged,
    Grapple
};

enum class HeldItemSlotKind
{
    Empty,
    InventoryItem,
    EquippedItem
};

struct HeldItemSlot
{
    HeldItemSlotKind kind = HeldItemSlotKind::Empty;
    int index = -1;
    int charges = 0;
    std::uint32_t affixes = 0;
};
