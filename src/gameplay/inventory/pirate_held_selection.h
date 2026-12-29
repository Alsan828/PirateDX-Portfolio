#pragma once

#include "pirate_held_item.h"

#include <cstddef>
#include <cstdint>

namespace PirateHeldSelection
{
// Borrow both arrays for the call. Each covers recordCount entries; itemCount
// is the current item-definition count, not the number of inventory records.
struct InventoryView
{
    const int* itemIndices;
    const int* containerIds;
    std::size_t recordCount;
    std::size_t itemCount;
    int shipChestContainer;
};

// Resolving an inventory reference does not exclude a ship-chest record.
int ResolveItemIndex(const HeldItemSlot& slot, const InventoryView& inventory);

// Raw affixes follow record bounds without checking item validity or storage.
std::uint32_t ReadAffixes(const HeldItemSlot& slot, const std::uint32_t* inventoryAffixes,
    std::size_t recordCount);

// The caller owns weapon admission and duplicate checks. Success means a
// writable source was found, even when the mask does not add any new bits.
bool TryAddAffix(HeldItemSlot& slot, std::uint32_t* inventoryAffixes,
    std::size_t recordCount, std::uint32_t mask);

// Only this operation excludes chest references. Empty and unknown kinds
// retain their fields, matching the existing slot-cleanup policy.
void SanitizeSlot(HeldItemSlot& slot, const InventoryView& inventory);
} // namespace PirateHeldSelection
