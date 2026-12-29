#include "pirate_held_assignment.h"

#include <algorithm>

namespace PirateHeldAssignment
{
bool TryAssign(HeldItemSlot& held, RecordView source, int recordIndex,
    int sourceItemIndex, std::size_t itemCount, PlacePrevious placePrevious)
{
    const HeldItemSlot previousHandSlot = held;
    const int sourceCharges = source.charges;
    const std::uint32_t sourceAffixes = source.affixes;
    const int sourceX = source.gridX;
    const int sourceY = source.gridY;
    const bool sourceRotated = source.rotated;
    const int sourceContainer = source.container;
    const std::uint64_t sourceChestId = source.chestId;

    source.itemIndex = -1;
    source.charges = 0;
    source.affixes = 0u;
    source.gridX = -20;
    source.gridY = -20;
    source.rotated = false;

    if (previousHandSlot.kind == HeldItemSlotKind::EquippedItem &&
        previousHandSlot.index >= 0 && previousHandSlot.index < static_cast<int>(itemCount))
    {
        source.itemIndex = previousHandSlot.index;
        source.charges = std::max(0, previousHandSlot.charges);
        source.affixes = previousHandSlot.affixes;
        source.container = sourceContainer;
        source.chestId = sourceChestId;
        source.gridX = sourceX;
        source.gridY = sourceY;
        source.rotated = sourceRotated;
        const bool oldItemPlaced = placePrevious(recordIndex, sourceContainer, sourceX, sourceY);
        if (!oldItemPlaced)
        {
            source.itemIndex = sourceItemIndex;
            source.charges = sourceCharges;
            source.affixes = sourceAffixes;
            source.container = sourceContainer;
            source.chestId = sourceChestId;
            source.gridX = sourceX;
            source.gridY = sourceY;
            source.rotated = sourceRotated;
            held = previousHandSlot;
            return false;
        }
    }

    held = {HeldItemSlotKind::EquippedItem, sourceItemIndex, sourceCharges, sourceAffixes};
    return true;
}

bool TryReturnToBackpack(HeldItemSlot& held, int resolvedItemIndex, ReturnRecordView target,
    int recordIndex, int backpackContainer, PlaceRecord& placeRecord)
{
    target.itemIndex = resolvedItemIndex;
    target.charges = std::max(0, held.charges);
    target.affixes = held.affixes;
    target.container = backpackContainer;
    target.chestId = 0;
    if (placeRecord(recordIndex))
    {
        held = {};
        return true;
    }

    target.itemIndex = -1;
    target.charges = 0;
    target.affixes = 0u;
    target.gridX = -20;
    target.gridY = -20;
    return false;
}
} // namespace PirateHeldAssignment
