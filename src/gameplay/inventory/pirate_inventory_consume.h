#pragma once

#include "pirate_held_item.h"

#include <cstddef>
#include <cstdint>

namespace PirateInventoryConsume
{
// Borrow all physical held slots, including slots outside the visible quickbar.
struct HeldView
{
    HeldItemSlot* slots;
    std::size_t slotCount;
};

// Each array covers recordCount entries. Depletion clears only these fields;
// chest bindings, held inventory references and equipment remain with the host.
struct InventoryView
{
    int* itemIndices;
    int* charges;
    std::uint32_t* affixes;
    int* containerIds;
    int* gridX;
    int* gridY;
    bool* rotated;
    std::size_t recordCount;
};

// Consume one positive charge from the first matching equipped held slot, then
// from the first carried inventory record. No source means no writes. Views
// are used synchronously; this operation does not clamp, sanitize or emit events.
bool TryConsumeOne(HeldView held, const InventoryView& inventory, int itemIndex,
    int backpackContainer, int lastCarriedContainer);
} // namespace PirateInventoryConsume
