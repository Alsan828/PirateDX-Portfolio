#pragma once

#include "pirate_held_item.h"

#include <cstddef>
#include <cstdint>

namespace PirateHeldAssignment
{
// Borrow the admitted source record for this synchronous assignment. Storage
// binding stays intact when the source is cleared, and is restored on failure.
struct RecordView
{
    int& itemIndex;
    int& charges;
    std::uint32_t& affixes;
    int& gridX;
    int& gridY;
    bool& rotated;
    int& container;
    std::uint64_t& chestId;
};

// The host checks the old position, then attempts first fit only if needed.
// This callback sees the previous held item already written into the record.
using PlacePrevious = bool (*)(int recordIndex, int container, int gridX, int gridY);

// The host owns source/slot admission and supplies a non-null placement policy.
// sourceItemIndex was resolved before admission; itemCount is the actual item
// catalog size. Normal placement failure restores the record and held slot;
// callback exceptions propagate without introducing an additional rollback.
// Activation and equipment synchronization remain with the caller on success.
bool TryAssign(HeldItemSlot& held, RecordView source, int recordIndex,
    int sourceItemIndex, std::size_t itemCount, PlacePrevious placePrevious);

// The host selects an empty record before the call. Placement owns rotation;
// this view exposes only the fields the return path itself writes.
struct ReturnRecordView
{
    int& itemIndex;
    int& charges;
    std::uint32_t& affixes;
    int& container;
    std::uint64_t& chestId;
    int& gridX;
    int& gridY;
};

using PlaceRecord = bool(int recordIndex);

// Read the held fields at their original assignments. Success clears the held
// slot; normal failure clears five target fields and retains placement metadata
// for the caller's existing drop fallback. Exceptions propagate without rollback.
bool TryReturnToBackpack(HeldItemSlot& held, int resolvedItemIndex, ReturnRecordView target,
    int recordIndex, int backpackContainer, PlaceRecord& placeRecord);
} // namespace PirateHeldAssignment
