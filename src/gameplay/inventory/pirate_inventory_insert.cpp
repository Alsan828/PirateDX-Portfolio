#include "pirate_inventory_insert.h"

#include <algorithm>

namespace PirateInventoryInsert
{
bool TryInsertFirstEmpty(const RecordsView& records, int itemIndex, int requestedCharges,
    std::uint32_t affixes, int backpackContainer, DefaultCharges& defaultCharges, PlaceRecord& placeRecord)
{
    for (std::size_t i = 0; i < records.recordCount; ++i)
    {
        int& slot = records.itemIndices[i];
        if (slot < 0)
        {
            slot = itemIndex;
            records.containerIds[i] = backpackContainer;
            records.charges[i] = requestedCharges >= 0 ? requestedCharges : defaultCharges(itemIndex);
            records.affixes[i] = affixes;
            if (!placeRecord(static_cast<int>(i)))
            {
                slot = -1;
                records.charges[i] = 0;
                records.affixes[i] = 0u;
                return false;
            }
            return true;
        }
    }
    return false;
}

bool TryInsertStacks(const RecordsView& records, int itemIndex, int amount, int stackLimit,
    int backpackContainer, int lastCarriedContainer, PlaceRecord& placeRecord)
{
    int remaining = amount;
    for (std::size_t i = 0; i < records.recordCount && remaining > 0; ++i)
    {
        if (records.itemIndices[i] != itemIndex ||
            records.containerIds[i] < backpackContainer ||
            records.containerIds[i] > lastCarriedContainer)
        {
            continue;
        }
        int& stack = records.charges[i];
        const int added = std::min(remaining, std::max(0, stackLimit - stack));
        stack += added;
        remaining -= added;
    }
    bool addedAny = remaining < amount;
    while (remaining > 0)
    {
        int emptySlot = -1;
        for (int i = 0; i < static_cast<int>(records.recordCount); ++i)
        {
            if (records.itemIndices[static_cast<std::size_t>(i)] < 0)
            {
                emptySlot = i;
                break;
            }
        }
        if (emptySlot < 0)
        {
            break;
        }
        const int stack = std::min(remaining, stackLimit);
        records.itemIndices[static_cast<std::size_t>(emptySlot)] = itemIndex;
        records.containerIds[static_cast<std::size_t>(emptySlot)] = backpackContainer;
        records.charges[static_cast<std::size_t>(emptySlot)] = stack;
        records.affixes[static_cast<std::size_t>(emptySlot)] = 0u;
        if (!placeRecord(emptySlot))
        {
            records.itemIndices[static_cast<std::size_t>(emptySlot)] = -1;
            records.charges[static_cast<std::size_t>(emptySlot)] = 0;
            records.affixes[static_cast<std::size_t>(emptySlot)] = 0u;
            break;
        }
        remaining -= stack;
        addedAny = true;
    }
    if (!addedAny || remaining > 0)
    {
        return false;
    }
    return true;
}
} // namespace PirateInventoryInsert
