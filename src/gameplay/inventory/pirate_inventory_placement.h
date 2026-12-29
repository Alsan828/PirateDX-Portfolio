#pragma once

#include <cstddef>

// The existing global value type is shared with the host unchanged.
struct ItemGridSize
{
    int width = 1;
    int height = 1;
};

namespace PirateInventoryPlacement
{
// All arrays cover recordCount entries and remain stable during the call.
// Container/chest visibility and item dimensions are supplied by the host.
struct RecordsView
{
    const int* itemIndices;
    const int* gridX;
    const int* gridY;
    std::size_t recordCount;
};

struct PlacementView
{
    int& gridX;
    int& gridY;
    bool& rotated;
};

using CellActive = bool(int container, int x, int y);
using MatchesContainer = bool(int recordIndex, int container);
using SlotSize = ItemGridSize(int recordIndex);
using FitsPlacement = bool(int recordIndex, int x, int y, int ignoredRecordIndex);

// The host has already resolved candidate dimensions and path-specific item
// admission. Check active cells before existing records in original order.
// Use -1 for an exclusion that does not apply; this does not mutate records.
bool FitsRectangle(const RecordsView& records, int itemCount, ItemGridSize candidateSize,
    int container, int gridX, int gridY, int sourceRecordIndex, int ignoredRecordIndex,
    CellActive& cellActive, MatchesContainer& matchesContainer, SlotSize& slotSize);

// Search records from the last to the first, preserving overlapping-hit order.
int RecordAtCell(const RecordsView& records, int itemCount, int container, int gridX, int gridY,
    MatchesContainer& matchesContainer, SlotSize& slotSize);

// Call only after the host's original index/item guards and container-size read.
// Each orientation is written to the real record before slotSize/fitsPlacement
// reads it. If neither orientation fits, clear x/y/rotation as before. Callback
// exceptions propagate with the original partial writes and no rollback. Only
// the supplied record is written.
bool TryPlaceFirstFit(PlacementView target, int recordIndex, ItemGridSize containerSize,
    SlotSize& slotSize, FitsPlacement& fitsPlacement);
} // namespace PirateInventoryPlacement
