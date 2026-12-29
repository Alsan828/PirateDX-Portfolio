#include "pirate_inventory_consume.h"

namespace PirateInventoryConsume
{
bool TryConsumeOne(HeldView held, const InventoryView& inventory, int itemIndex,
    int backpackContainer, int lastCarriedContainer)
{
    for (std::size_t i = 0; i < held.slotCount; ++i)
    {
        HeldItemSlot& slot = held.slots[i];
        if (slot.kind != HeldItemSlotKind::EquippedItem || slot.index != itemIndex || slot.charges <= 0)
        {
            continue;
        }
        --slot.charges;
        if (slot.charges <= 0)
        {
            slot = {};
        }
        return true;
    }
    for (std::size_t i = 0; i < inventory.recordCount; ++i)
    {
        if (inventory.itemIndices[i] != itemIndex || inventory.charges[i] <= 0 ||
            inventory.containerIds[i] < backpackContainer ||
            inventory.containerIds[i] > lastCarriedContainer)
        {
            continue;
        }
        --inventory.charges[i];
        if (inventory.charges[i] <= 0)
        {
            inventory.itemIndices[i] = -1;
            inventory.charges[i] = 0;
            inventory.affixes[i] = 0u;
            inventory.containerIds[i] = backpackContainer;
            inventory.gridX[i] = -20;
            inventory.gridY[i] = -20;
            inventory.rotated[i] = false;
        }
        return true;
    }
    return false;
}
} // namespace PirateInventoryConsume
