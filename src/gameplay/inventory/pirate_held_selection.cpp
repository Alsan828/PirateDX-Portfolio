#include "pirate_held_selection.h"

namespace PirateHeldSelection
{
namespace
{
bool ContainsIndex(int index, std::size_t count)
{
    return index >= 0 && index < static_cast<int>(count);
}
} // namespace

int ResolveItemIndex(const HeldItemSlot& slot, const InventoryView& inventory)
{
    if (slot.kind == HeldItemSlotKind::EquippedItem)
    {
        return ContainsIndex(slot.index, inventory.itemCount) ? slot.index : -1;
    }
    if (slot.kind != HeldItemSlotKind::InventoryItem ||
        !ContainsIndex(slot.index, inventory.recordCount))
    {
        return -1;
    }
    const int itemIndex = inventory.itemIndices[static_cast<std::size_t>(slot.index)];
    return ContainsIndex(itemIndex, inventory.itemCount) ? itemIndex : -1;
}

std::uint32_t ReadAffixes(const HeldItemSlot& slot, const std::uint32_t* inventoryAffixes,
    std::size_t recordCount)
{
    if (slot.kind == HeldItemSlotKind::EquippedItem)
    {
        return slot.affixes;
    }
    if (slot.kind == HeldItemSlotKind::InventoryItem && ContainsIndex(slot.index, recordCount))
    {
        return inventoryAffixes[static_cast<std::size_t>(slot.index)];
    }
    return 0u;
}

bool TryAddAffix(HeldItemSlot& slot, std::uint32_t* inventoryAffixes,
    std::size_t recordCount, std::uint32_t mask)
{
    if (slot.kind == HeldItemSlotKind::EquippedItem)
    {
        slot.affixes |= mask;
        return true;
    }
    if (slot.kind == HeldItemSlotKind::InventoryItem && ContainsIndex(slot.index, recordCount))
    {
        inventoryAffixes[static_cast<std::size_t>(slot.index)] |= mask;
        return true;
    }
    return false;
}

void SanitizeSlot(HeldItemSlot& slot, const InventoryView& inventory)
{
    if (slot.kind == HeldItemSlotKind::InventoryItem)
    {
        if (!ContainsIndex(slot.index, inventory.recordCount) ||
            !ContainsIndex(inventory.itemIndices[static_cast<std::size_t>(slot.index)], inventory.itemCount) ||
            inventory.containerIds[static_cast<std::size_t>(slot.index)] == inventory.shipChestContainer)
        {
            slot = {};
        }
        return;
    }
    if (slot.kind == HeldItemSlotKind::EquippedItem &&
        !ContainsIndex(slot.index, inventory.itemCount))
    {
        slot = {};
    }
}
} // namespace PirateHeldSelection
