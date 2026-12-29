#include "pirate_inventory_drop.h"

namespace PirateInventoryDrop
{
bool TryDropRecord(RecordView record, WorldDrop& dropToWorld)
{
    const int itemIndex = record.itemIndex;
    const int charges = record.charges;
    const std::uint32_t affixes = record.affixes;
    if (!dropToWorld(itemIndex, charges, affixes))
    {
        return false;
    }

    record.itemIndex = -1;
    record.charges = 0;
    record.affixes = 0u;
    record.gridX = -20;
    record.gridY = -20;
    record.rotated = false;
    return true;
}

bool TryDropDraggedRecord(DragRecordView record, WorldDrop& dropToWorld)
{
    const int itemIndex = record.itemIndex;
    const int charges = record.charges;
    const std::uint32_t affixes = record.affixes;
    if (!dropToWorld(itemIndex, charges, affixes))
    {
        return false;
    }

    record.itemIndex = -1;
    record.charges = 0;
    record.affixes = 0u;
    record.chestId = 0;
    record.gridX = -20;
    record.gridY = -20;
    record.rotated = false;
    return true;
}

bool TryDropHeld(HeldItemSlot& held, int resolvedItemIndex, WorldDrop& dropToWorld)
{
    if (!dropToWorld(resolvedItemIndex, held.charges, held.affixes))
    {
        return false;
    }

    held = {};
    return true;
}
} // namespace PirateInventoryDrop
