#pragma once

#include <cstddef>
#include <cstdint>

namespace PirateInventoryInsert
{
// Borrow all four game-owned arrays for the call. Each covers recordCount
// entries; placement owns grid, rotation and any remaining record metadata.
struct RecordsView
{
    int* itemIndices;
    int* charges;
    std::uint32_t* affixes;
    int* containerIds;
    std::size_t recordCount;
};

using DefaultCharges = int(int itemIndex);
using PlaceRecord = bool(int recordIndex);

// The caller retains item admission, cargo policy and stack handling. Negative
// charges invoke the default only after the first empty record is initialized.
// Normal placement failure clears only item, charges and affixes, then stops;
// exceptions propagate with the original partial writes and no added rollback.
bool TryInsertFirstEmpty(const RecordsView& records, int itemIndex, int requestedCharges,
    std::uint32_t affixes, int backpackContainer, DefaultCharges& defaultCharges, PlaceRecord& placeRecord);

// The caller supplies the existing positive amount/limit and owns the complete
// record snapshot. Fill carried stacks, then create new stacks with no affixes.
// False can leave partial writes; the caller restores all associated arrays in
// its original order. Exceptions propagate without an added rollback.
bool TryInsertStacks(const RecordsView& records, int itemIndex, int amount, int stackLimit,
    int backpackContainer, int lastCarriedContainer, PlaceRecord& placeRecord);
} // namespace PirateInventoryInsert
