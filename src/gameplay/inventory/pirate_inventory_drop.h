#pragma once

#include "pirate_held_item.h"

#include <cstdint>

namespace PirateInventoryDrop
{
// Borrow one inventory record for a synchronous world-drop attempt.
struct RecordView
{
    int& itemIndex;
    int& charges;
    std::uint32_t& affixes;
    int& gridX;
    int& gridY;
    bool& rotated;
};

// Dragged records clear the chest binding before their grid coordinates.
struct DragRecordView
{
    int& itemIndex;
    int& charges;
    std::uint32_t& affixes;
    std::uint64_t& chestId;
    int& gridX;
    int& gridY;
    bool& rotated;
};

using WorldDrop = bool(int itemIndex, int charges, std::uint32_t affixes);

// Clear the record only after the world accepts the drop. The caller retains
// admission checks, messages and menu lifetime; callback exceptions propagate.
bool TryDropRecord(RecordView record, WorldDrop& dropToWorld);

bool TryDropDraggedRecord(DragRecordView record, WorldDrop& dropToWorld);

// The caller resolves the item index at its original point and retains
// equipment synchronization and any backpack fallback work.
bool TryDropHeld(HeldItemSlot& held, int resolvedItemIndex, WorldDrop& dropToWorld);
} // namespace PirateInventoryDrop
