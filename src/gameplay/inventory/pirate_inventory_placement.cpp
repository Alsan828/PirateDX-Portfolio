#include "pirate_inventory_placement.h"

namespace PirateInventoryPlacement
{
bool FitsRectangle(const RecordsView& records, int itemCount, ItemGridSize candidateSize,
    int container, int gridX, int gridY, int sourceRecordIndex, int ignoredRecordIndex,
    CellActive& cellActive, MatchesContainer& matchesContainer, SlotSize& slotSize)
{
    for (int y = 0; y < candidateSize.height; ++y)
        for (int x = 0; x < candidateSize.width; ++x)
            if (!cellActive(container, gridX + x, gridY + y)) return false;
    for (int other = 0; other < static_cast<int>(records.recordCount); ++other)
    {
        if (other == sourceRecordIndex || other == ignoredRecordIndex ||
            records.itemIndices[static_cast<std::size_t>(other)] < 0 ||
            records.itemIndices[static_cast<std::size_t>(other)] >= itemCount ||
            !matchesContainer(other, container)) continue;
        const ItemGridSize otherSize = slotSize(other);
        const int otherX = records.gridX[static_cast<std::size_t>(other)];
        const int otherY = records.gridY[static_cast<std::size_t>(other)];
        if (gridX < otherX + otherSize.width && gridX + candidateSize.width > otherX &&
            gridY < otherY + otherSize.height && gridY + candidateSize.height > otherY) return false;
    }
    return true;
}

int RecordAtCell(const RecordsView& records, int itemCount, int container, int gridX, int gridY,
    MatchesContainer& matchesContainer, SlotSize& slotSize)
{
    for (int slot = static_cast<int>(records.recordCount) - 1; slot >= 0; --slot)
    {
        if (records.itemIndices[static_cast<std::size_t>(slot)] < 0 ||
            records.itemIndices[static_cast<std::size_t>(slot)] >= itemCount ||
            !matchesContainer(slot, container)) continue;
        const ItemGridSize size = slotSize(slot);
        const int x = records.gridX[static_cast<std::size_t>(slot)];
        const int y = records.gridY[static_cast<std::size_t>(slot)];
        if (gridX >= x && gridY >= y && gridX < x + size.width && gridY < y + size.height) return slot;
    }
    return -1;
}

bool TryPlaceFirstFit(PlacementView target, int recordIndex, ItemGridSize containerSize,
    SlotSize& slotSize, FitsPlacement& fitsPlacement)
{
    for (int rotation = 0; rotation < 2; ++rotation)
    {
        target.rotated = rotation != 0;
        const ItemGridSize size = slotSize(recordIndex);
        for (int y = 0; y + size.height <= containerSize.height; ++y)
        {
            for (int x = 0; x + size.width <= containerSize.width; ++x)
            {
                if (fitsPlacement(recordIndex, x, y, -1))
                {
                    target.gridX = x;
                    target.gridY = y;
                    return true;
                }
            }
        }
    }

    target.gridX = -20;
    target.gridY = -20;
    target.rotated = false;
    return false;
}
} // namespace PirateInventoryPlacement
