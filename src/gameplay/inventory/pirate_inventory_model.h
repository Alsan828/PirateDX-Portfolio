#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

namespace PirateInventory
{
using ItemInstanceId = std::uint64_t;
using ContainerId = std::uint64_t;
using GridShapeId = std::uint32_t;

constexpr GridShapeId kInvalidGridShapeId = 0;

enum class GridRotation : std::uint8_t
{
    Deg0,
    Deg90,
    Deg180,
    Deg270
};

struct GridCellOffset
{
    int x = 0;
    int y = 0;
};

struct GridShape
{
    int width = 1;
    int height = 1;
    std::vector<GridCellOffset> cells{{0, 0}};
};

inline GridShape MakeRectangleShape(int width, int height)
{
    GridShape shape;
    shape.width = std::max(1, width);
    shape.height = std::max(1, height);
    shape.cells.clear();
    shape.cells.reserve(static_cast<size_t>(shape.width * shape.height));
    for (int y = 0; y < shape.height; ++y)
    {
        for (int x = 0; x < shape.width; ++x)
        {
            shape.cells.push_back({x, y});
        }
    }
    return shape;
}

inline GridShape NormalizeShape(GridShape shape)
{
    if (shape.cells.empty())
    {
        return MakeRectangleShape(1, 1);
    }

    int minX = shape.cells.front().x;
    int minY = shape.cells.front().y;
    int maxX = minX;
    int maxY = minY;
    for (const GridCellOffset& cell : shape.cells)
    {
        minX = std::min(minX, cell.x);
        minY = std::min(minY, cell.y);
        maxX = std::max(maxX, cell.x);
        maxY = std::max(maxY, cell.y);
    }
    for (GridCellOffset& cell : shape.cells)
    {
        cell.x -= minX;
        cell.y -= minY;
    }
    std::sort(shape.cells.begin(), shape.cells.end(), [](const GridCellOffset& a, const GridCellOffset& b)
    {
        return a.y == b.y ? a.x < b.x : a.y < b.y;
});
    shape.cells.erase(std::unique(shape.cells.begin(), shape.cells.end(), [](const GridCellOffset& a, const GridCellOffset& b)
    {
        return a.x == b.x && a.y == b.y;
    }), shape.cells.end());
    shape.width = maxX - minX + 1;
    shape.height = maxY - minY + 1;
    return shape;
}

inline GridShape RotateShape(const GridShape& source, GridRotation rotation)
{
    const GridShape normalized = NormalizeShape(source);
    GridShape result;
    result.cells.clear();
    result.cells.reserve(normalized.cells.size());
    for (const GridCellOffset& cell : normalized.cells)
    {
        switch (rotation)
        {
        case GridRotation::Deg90:
            result.cells.push_back({normalized.height - 1 - cell.y, cell.x});
            break;
        case GridRotation::Deg180:
            result.cells.push_back({normalized.width - 1 - cell.x, normalized.height - 1 - cell.y});
            break;
        case GridRotation::Deg270:
            result.cells.push_back({cell.y, normalized.width - 1 - cell.x});
            break;
        case GridRotation::Deg0:
        default:
            result.cells.push_back(cell);
            break;
        }
    }
    return NormalizeShape(std::move(result));
}

struct GridMask
{
    int width = 1;
    int height = 1;
    std::vector<std::uint8_t> active{1};

    void Resize(int newWidth, int newHeight, bool defaultActive = false)
    {
        width = std::max(1, newWidth);
        height = std::max(1, newHeight);
        active.assign(static_cast<size_t>(width * height), defaultActive ? 1u : 0u);
    }

    bool Contains(int x, int y) const
    {
        return x >= 0 && y >= 0 && x < width && y < height;
    }

    bool IsActive(int x, int y) const
    {
        return Contains(x, y) && active[static_cast<size_t>(y * width + x)] != 0;
    }

    void SetActive(int x, int y, bool value = true)
    {
        if (Contains(x, y))
        {
            active[static_cast<size_t>(y * width + x)] = value ? 1u : 0u;
        }
    }
};

inline void ApplyShapeToMask(GridMask& mask, const GridShape& shape, int originX, int originY, GridRotation rotation, bool active)
{
    const GridShape rotated = RotateShape(shape, rotation);
    for (const GridCellOffset& cell : rotated.cells)
    {
        mask.SetActive(originX + cell.x, originY + cell.y, active);
    }
}

struct GridPlacement
{
    ItemInstanceId itemId = 0;
    GridShapeId shapeId = kInvalidGridShapeId;
    int x = 0;
    int y = 0;
    GridRotation rotation = GridRotation::Deg0;
};

struct ItemContainer
{
    ContainerId id = 0;
    GridMask usableCells;
    std::vector<GridPlacement> placements;
};

struct ItemInstance
{
    ItemInstanceId id = 0;
    int itemDefIndex = -1;
    GridShapeId shapeId = kInvalidGridShapeId;
    int quantity = 1;
    int maxStack = 1;
    int charges = 0;
    float durability = 1.0f;
    float unitWeightKg = 0.0f;
};

class ItemRepository
{
public:
    ItemInstanceId Create(ItemInstance instance)
    {
        if (instance.itemDefIndex < 0 || instance.shapeId == kInvalidGridShapeId || instance.quantity <= 0)
        {
            return 0;
        }
        instance.id = nextId_++;
        instance.maxStack = std::max(1, instance.maxStack);
        instance.quantity = std::clamp(instance.quantity, 1, instance.maxStack);
        instance.durability = std::clamp(instance.durability, 0.0f, 1.0f);
        instance.unitWeightKg = std::max(0.0f, instance.unitWeightKg);
        items_.push_back(instance);
        return instance.id;
    }

    ItemInstance* Find(ItemInstanceId id)
    {
        const auto found = std::find_if(items_.begin(), items_.end(), [&](const ItemInstance& item)
        {
            return item.id == id;
        });
        return found != items_.end() ? &*found : nullptr;
    }

    const ItemInstance* Find(ItemInstanceId id) const
    {
        const auto found = std::find_if(items_.begin(), items_.end(), [&](const ItemInstance& item)
        {
            return item.id == id;
        });
        return found != items_.end() ? &*found : nullptr;
    }

    bool Destroy(ItemInstanceId id)
    {
        const auto oldSize = items_.size();
        items_.erase(std::remove_if(items_.begin(), items_.end(), [&](const ItemInstance& item)
        {
            return item.id == id;
        }), items_.end());
        return items_.size() != oldSize;
    }

    const std::vector<ItemInstance>& Items() const
    {
        return items_;
    }

    bool ContainsUniqueIds() const
    {
        for (size_t i = 0; i < items_.size(); ++i)
        {
            if (items_[i].id == 0)
            {
                return false;
            }
            for (size_t j = i + 1; j < items_.size(); ++j)
            {
                if (items_[i].id == items_[j].id)
                {
                    return false;
                }
            }
        }
        return true;
    }

private:
    ItemInstanceId nextId_ = 1;
    std::vector<ItemInstance> items_;
};

inline const GridPlacement* FindPlacement(const ItemContainer& container, ItemInstanceId itemId)
{
    const auto found = std::find_if(container.placements.begin(), container.placements.end(), [&](const GridPlacement& entry)
    {
        return entry.itemId == itemId;
    });
    return found != container.placements.end() ? &*found : nullptr;
}

inline GridPlacement* FindPlacement(ItemContainer& container, ItemInstanceId itemId)
{
    const auto found = std::find_if(container.placements.begin(), container.placements.end(), [&](const GridPlacement& entry)
    {
        return entry.itemId == itemId;
    });
    return found != container.placements.end() ? &*found : nullptr;
}

class GridShapeCatalog
{
public:
    GridShapeCatalog()
    {
        shapes_.push_back(MakeRectangleShape(1, 1));
    }

    GridShapeId Add(GridShape shape)
    {
        shapes_.push_back(NormalizeShape(std::move(shape)));
        return static_cast<GridShapeId>(shapes_.size() - 1);
    }

    const GridShape* Find(GridShapeId id) const
    {
        return id > kInvalidGridShapeId && id < shapes_.size() ? &shapes_[static_cast<size_t>(id)] : nullptr;
    }

private:
    std::vector<GridShape> shapes_;
};

enum class PlacementFailure
{
    None,
    InvalidItem,
    InvalidShape,
    OutsideUsableCells,
    Occupied
};

struct PlacementResult
{
    PlacementFailure failure = PlacementFailure::None;

    explicit operator bool() const
    {
        return failure == PlacementFailure::None;
    }
};

inline void MarkPlacementCells(
    std::vector<std::uint8_t>& occupied,
    int maskWidth,
    int maskHeight,
    const GridShape& shape,
    const GridPlacement& placement)
{
    const GridShape rotated = RotateShape(shape, placement.rotation);
    for (const GridCellOffset& cell : rotated.cells)
    {
        const int x = placement.x + cell.x;
        const int y = placement.y + cell.y;
        if (x >= 0 && y >= 0 && x < maskWidth && y < maskHeight)
        {
            occupied[static_cast<size_t>(y * maskWidth + x)] = 1u;
        }
    }
}

inline PlacementResult CanPlace(
    const ItemContainer& container,
    const GridShapeCatalog& catalog,
    const GridPlacement& candidate,
    ItemInstanceId ignoredItemId = 0)
{
    if (candidate.itemId == 0)
    {
        return {PlacementFailure::InvalidItem};
    }
    const GridShape* candidateShape = catalog.Find(candidate.shapeId);
    if (!candidateShape)
    {
        return {PlacementFailure::InvalidShape};
    }

    std::vector<std::uint8_t> occupied(
        static_cast<size_t>(container.usableCells.width * container.usableCells.height), 0u);
    for (const GridPlacement& existing : container.placements)
    {
        if (existing.itemId == ignoredItemId)
        {
            continue;
        }
        const GridShape* existingShape = catalog.Find(existing.shapeId);
        if (!existingShape)
        {
            return {PlacementFailure::InvalidShape};
        }
        MarkPlacementCells(occupied, container.usableCells.width, container.usableCells.height, *existingShape, existing);
    }

    const GridShape rotated = RotateShape(*candidateShape, candidate.rotation);
    for (const GridCellOffset& cell : rotated.cells)
    {
        const int x = candidate.x + cell.x;
        const int y = candidate.y + cell.y;
        if (!container.usableCells.IsActive(x, y))
        {
            return {PlacementFailure::OutsideUsableCells};
        }
        if (occupied[static_cast<size_t>(y * container.usableCells.width + x)] != 0)
        {
            return {PlacementFailure::Occupied};
        }
    }
    return {};
}

inline PlacementResult TryPlace(ItemContainer& container, const GridShapeCatalog& catalog, const GridPlacement& placement)
{
    const PlacementResult result = CanPlace(container, catalog, placement, placement.itemId);
    if (!result)
    {
        return result;
    }

    const auto existing = std::find_if(container.placements.begin(), container.placements.end(), [&](const GridPlacement& entry)
    {
        return entry.itemId == placement.itemId;
    });
    if (existing != container.placements.end())
    {
        *existing = placement;
    }
    else
    {
        container.placements.push_back(placement);
    }
    return {};
}

inline bool RemovePlacement(ItemContainer& container, ItemInstanceId itemId)
{
    const auto oldSize = container.placements.size();
    container.placements.erase(std::remove_if(container.placements.begin(), container.placements.end(), [&](const GridPlacement& entry)
    {
        return entry.itemId == itemId;
    }), container.placements.end());
    return container.placements.size() != oldSize;
}

inline bool TryAutoPack(ItemContainer& container, const GridShapeCatalog& catalog)
{
    ItemContainer packed = container;
    packed.placements.clear();

    std::vector<GridPlacement> ordered = container.placements;
    std::stable_sort(ordered.begin(), ordered.end(), [&](const GridPlacement& a, const GridPlacement& b)
    {
        const GridShape* shapeA = catalog.Find(a.shapeId);
        const GridShape* shapeB = catalog.Find(b.shapeId);
        const size_t areaA = shapeA ? shapeA->cells.size() : 0;
        const size_t areaB = shapeB ? shapeB->cells.size() : 0;
        return areaA > areaB;
    });

    constexpr GridRotation rotations[] = {
        GridRotation::Deg0,
        GridRotation::Deg90,
        GridRotation::Deg180,
        GridRotation::Deg270};
    for (GridPlacement placement : ordered)
    {
        bool placed = false;
        for (GridRotation rotation : rotations)
        {
            placement.rotation = rotation;
            for (int y = 0; y < packed.usableCells.height && !placed; ++y)
            {
                for (int x = 0; x < packed.usableCells.width; ++x)
                {
                    placement.x = x;
                    placement.y = y;
                    if (TryPlace(packed, catalog, placement))
                    {
                        placed = true;
                        break;
                    }
                }
            }
            if (placed)
            {
                break;
            }
        }
        if (!placed)
        {
            return false;
        }
    }

    container.placements = std::move(packed.placements);
    return true;
}

inline bool TryChangeUsableCellsAndRepack(ItemContainer& container, const GridShapeCatalog& catalog, GridMask newMask)
{
    ItemContainer candidate = container;
    candidate.usableCells = std::move(newMask);
    if (!TryAutoPack(candidate, catalog))
    {
        return false;
    }
    container = std::move(candidate);
    return true;
}

inline bool AreStackCompatible(const ItemInstance& a, const ItemInstance& b)
{
    return a.itemDefIndex == b.itemDefIndex &&
        a.shapeId == b.shapeId &&
        a.maxStack > 1 &&
        b.maxStack > 1 &&
        a.charges == b.charges &&
        std::abs(a.durability - b.durability) <= 0.0001f &&
        std::abs(a.unitWeightKg - b.unitWeightKg) <= 0.0001f;
}

inline int StackSpace(const ItemInstance& item)
{
    return std::max(0, item.maxStack - item.quantity);
}

inline int MergeStackQuantity(ItemInstance& target, ItemInstance& source, int requestedQuantity = std::numeric_limits<int>::max())
{
    if (!AreStackCompatible(target, source) || requestedQuantity <= 0)
    {
        return 0;
    }
    const int moved = std::min({StackSpace(target), source.quantity, requestedQuantity});
    target.quantity += moved;
    source.quantity -= moved;
    return moved;
}

inline ItemInstanceId SplitStack(ItemRepository& repository, ItemInstanceId sourceId, int splitQuantity)
{
    ItemInstance* source = repository.Find(sourceId);
    if (!source || splitQuantity <= 0 || splitQuantity >= source->quantity)
    {
        return 0;
    }
    ItemInstance split = *source;
    split.id = 0;
    split.quantity = splitQuantity;
    const ItemInstanceId splitId = repository.Create(split);
    if (splitId != 0)
    {
        source = repository.Find(sourceId);
        if (!source)
        {
            repository.Destroy(splitId);
            return 0;
        }
        source->quantity -= splitQuantity;
    }
    return splitId;
}

inline float ItemWeightKg(const ItemInstance& item)
{
    return item.unitWeightKg * static_cast<float>(std::max(0, item.quantity));
}

inline float ContainerWeightKg(const ItemContainer& container, const ItemRepository& repository)
{
    float total = 0.0f;
    for (const GridPlacement& placement : container.placements)
    {
        if (const ItemInstance* item = repository.Find(placement.itemId))
        {
            total += ItemWeightKg(*item);
        }
    }
    return total;
}

inline bool TryFindFirstFit(
    const ItemContainer& container,
    const GridShapeCatalog& catalog,
    ItemInstanceId itemId,
    GridShapeId shapeId,
    GridPlacement& outPlacement)
{
    constexpr GridRotation rotations[] = {
        GridRotation::Deg0,
        GridRotation::Deg90,
        GridRotation::Deg180,
        GridRotation::Deg270};
    for (GridRotation rotation : rotations)
    {
        for (int y = 0; y < container.usableCells.height; ++y)
        {
            for (int x = 0; x < container.usableCells.width; ++x)
            {
                GridPlacement candidate{itemId, shapeId, x, y, rotation};
                if (CanPlace(container, catalog, candidate))
                {
                    outPlacement = candidate;
                    return true;
                }
            }
        }
    }
    return false;
}

enum class TransferFailure
{
    None,
    SameContainer,
    MissingSourcePlacement,
    MissingItem,
    InvalidQuantity,
    NoSpace,
    PlacementRejected
};

struct TransferResult
{
    TransferFailure failure = TransferFailure::None;
    int quantityMoved = 0;
    ItemInstanceId movedItemId = 0;

    explicit operator bool() const
    {
        return failure == TransferFailure::None;
    }
};

inline TransferResult TryTransfer(
    ItemRepository& repository,
    const GridShapeCatalog& catalog,
    ItemContainer& source,
    ItemContainer& target,
    ItemInstanceId itemId,
    int requestedQuantity = std::numeric_limits<int>::max(),
    const GridPlacement* requestedPlacement = nullptr)
{
    if (&source == &target || (source.id != 0 && source.id == target.id))
    {
        return {TransferFailure::SameContainer};
    }
    const GridPlacement* sourcePlacement = FindPlacement(source, itemId);
    if (!sourcePlacement)
    {
        return {TransferFailure::MissingSourcePlacement};
    }
    const ItemInstance* sourceItem = repository.Find(itemId);
    if (!sourceItem)
    {
        return {TransferFailure::MissingItem};
    }
    const int quantityToMove = std::min(sourceItem->quantity, requestedQuantity);
    if (quantityToMove <= 0)
    {
        return {TransferFailure::InvalidQuantity};
    }

    ItemRepository candidateRepository = repository;
    ItemContainer candidateSource = source;
    ItemContainer candidateTarget = target;
    ItemInstance* candidateSourceItem = candidateRepository.Find(itemId);
    int remaining = quantityToMove;
    int merged = 0;
    ItemInstanceId mergedIntoItemId = 0;

    for (const GridPlacement& targetPlacement : candidateTarget.placements)
    {
        ItemInstance* targetItem = candidateRepository.Find(targetPlacement.itemId);
        if (!targetItem || !candidateSourceItem)
        {
            continue;
        }
        const int moved = MergeStackQuantity(*targetItem, *candidateSourceItem, remaining);
        if (moved > 0)
        {
            mergedIntoItemId = targetPlacement.itemId;
        }
        remaining -= moved;
        merged += moved;
        if (remaining == 0)
        {
            break;
        }
    }

    ItemInstanceId placedItemId = 0;
    if (remaining > 0)
    {
        candidateSourceItem = candidateRepository.Find(itemId);
        if (!candidateSourceItem)
        {
            return {TransferFailure::MissingItem};
        }

        if (remaining == candidateSourceItem->quantity)
        {
            placedItemId = itemId;
        }
        else
        {
            placedItemId = SplitStack(candidateRepository, itemId, remaining);
            if (placedItemId == 0)
            {
                return {TransferFailure::InvalidQuantity};
            }
            candidateSourceItem = candidateRepository.Find(itemId);
        }

        const ItemInstance* placedItem = candidateRepository.Find(placedItemId);
        if (!placedItem)
        {
            return {TransferFailure::MissingItem};
        }
        GridPlacement placement;
        if (requestedPlacement)
        {
            placement = *requestedPlacement;
            placement.itemId = placedItemId;
            placement.shapeId = placedItem->shapeId;
            if (!CanPlace(candidateTarget, catalog, placement))
            {
                return {TransferFailure::PlacementRejected};
            }
        }
        else if (!TryFindFirstFit(candidateTarget, catalog, placedItemId, placedItem->shapeId, placement))
        {
            return {TransferFailure::NoSpace};
        }
        if (!TryPlace(candidateTarget, catalog, placement))
        {
            return {TransferFailure::PlacementRejected};
        }
    }

    candidateSourceItem = candidateRepository.Find(itemId);
    if (!candidateSourceItem)
    {
        return {TransferFailure::MissingItem};
    }
    if (candidateSourceItem->quantity == 0 || placedItemId == itemId)
    {
        RemovePlacement(candidateSource, itemId);
        if (candidateSourceItem->quantity == 0)
        {
            candidateRepository.Destroy(itemId);
        }
    }

    repository = std::move(candidateRepository);
    source = std::move(candidateSource);
    target = std::move(candidateTarget);
    return {
        TransferFailure::None,
        merged + remaining,
        placedItemId != 0 ? placedItemId : (mergedIntoItemId != 0 ? mergedIntoItemId : itemId)};
}

enum class ValidationFailure
{
    None,
    DuplicateRepositoryId,
    DuplicatePlacementId,
    MissingInstance,
    InvalidInstance,
    ShapeMismatch,
    InvalidPlacement
};

inline ValidationFailure ValidateInventoryState(
    const ItemRepository& repository,
    const GridShapeCatalog& catalog,
    const std::vector<const ItemContainer*>& containers)
{
    if (!repository.ContainsUniqueIds())
    {
        return ValidationFailure::DuplicateRepositoryId;
    }
    std::vector<ItemInstanceId> placedIds;
    for (const ItemContainer* container : containers)
    {
        if (!container)
        {
            continue;
        }
        for (const GridPlacement& placement : container->placements)
        {
            const ItemInstance* item = repository.Find(placement.itemId);
            if (!item)
            {
                return ValidationFailure::MissingInstance;
            }
            if (item->quantity <= 0 || item->quantity > item->maxStack || item->maxStack <= 0)
            {
                return ValidationFailure::InvalidInstance;
            }
            if (item->shapeId != placement.shapeId)
            {
                return ValidationFailure::ShapeMismatch;
            }
            if (std::find(placedIds.begin(), placedIds.end(), placement.itemId) != placedIds.end())
            {
                return ValidationFailure::DuplicatePlacementId;
            }
            placedIds.push_back(placement.itemId);
            if (!CanPlace(*container, catalog, placement, placement.itemId))
            {
                return ValidationFailure::InvalidPlacement;
            }
        }
    }
    return ValidationFailure::None;
}

inline bool RunInventoryModelSelfTests()
{
    GridShapeCatalog catalog;
    const GridShapeId cell = catalog.Add(MakeRectangleShape(1, 1));
    const GridShapeId vertical = catalog.Add(MakeRectangleShape(1, 2));
    const GridShapeId lShape = catalog.Add({2, 2, {{0, 0}, {0, 1}, {1, 1}}});

    const GridShape* l = catalog.Find(lShape);
    if (!l)
    {
        return false;
    }
    const GridShape rotated = RotateShape(*l, GridRotation::Deg90);
    if (rotated.width != 2 || rotated.height != 2 || rotated.cells.size() != 3)
    {
        return false;
    }

    ItemContainer irregular;
    irregular.id = 1;
    irregular.usableCells.Resize(3, 3, true);
    if (!TryPlace(irregular, catalog, {10, lShape, 0, 0, GridRotation::Deg0}))
    {
        return false;
    }
    // The empty corner inside the L-shaped bounding box remains usable.
    if (!TryPlace(irregular, catalog, {11, cell, 1, 0, GridRotation::Deg0}))
    {
        return false;
    }
    if (TryPlace(irregular, catalog, {12, cell, 0, 1, GridRotation::Deg0}))
    {
        return false;
    }

    ItemContainer pockets;
    pockets.id = 2;
    pockets.usableCells.Resize(5, 2, false);
    pockets.usableCells.SetActive(0, 0);
    pockets.usableCells.SetActive(0, 1);
    pockets.usableCells.SetActive(4, 0);
    pockets.usableCells.SetActive(4, 1);
    if (!TryPlace(pockets, catalog, {20, vertical, 0, 0, GridRotation::Deg0}) ||
        !TryPlace(pockets, catalog, {21, vertical, 4, 0, GridRotation::Deg0}))
    {
        return false;
    }

    const ItemContainer beforeFailedChange = pockets;
    GridMask tooSmall;
    tooSmall.Resize(1, 2, true);
    if (TryChangeUsableCellsAndRepack(pockets, catalog, std::move(tooSmall)))
    {
        return false;
    }
    if (pockets.usableCells.width != beforeFailedChange.usableCells.width ||
        pockets.usableCells.height != beforeFailedChange.usableCells.height ||
        pockets.placements.size() != beforeFailedChange.placements.size())
    {
        return false;
    }

    GridMask joined;
    joined.Resize(2, 2, true);
    if (!TryChangeUsableCellsAndRepack(pockets, catalog, std::move(joined)))
    {
        return false;
    }
    if (pockets.placements.size() != 2)
    {
        return false;
    }

    ItemRepository repository;
    const ItemInstanceId rumA = repository.Create({0, 7, cell, 3, 3, 0, 1.0f, 0.7f});
    const ItemInstanceId rumB = repository.Create({0, 7, cell, 2, 3, 0, 1.0f, 0.7f});
    const ItemInstanceId dagger = repository.Create({0, 38, vertical, 1, 1, 0, 0.9f, 0.8f});
    if (rumA == 0 || rumB == 0 || dagger == 0 || !repository.ContainsUniqueIds())
    {
        return false;
    }

    ItemContainer backpack;
    backpack.id = 100;
    backpack.usableCells.Resize(3, 2, true);
    if (!TryPlace(backpack, catalog, {rumA, cell, 0, 0, GridRotation::Deg0}) ||
        !TryPlace(backpack, catalog, {dagger, vertical, 2, 0, GridRotation::Deg0}))
    {
        return false;
    }
    ItemContainer chest;
    chest.id = 101;
    chest.usableCells.Resize(2, 2, true);
    if (!TryPlace(chest, catalog, {rumB, cell, 0, 0, GridRotation::Deg0}))
    {
        return false;
    }

    const TransferResult mergeResult = TryTransfer(repository, catalog, backpack, chest, rumA, 2);
    const ItemInstance* mergedRumA = repository.Find(rumA);
    const ItemInstance* mergedRumB = repository.Find(rumB);
    if (!mergeResult || mergeResult.quantityMoved != 2 || !mergedRumA || !mergedRumB ||
        mergedRumA->quantity != 1 || mergedRumB->quantity != 3)
    {
        return false;
    }

    const TransferResult partialResult = TryTransfer(repository, catalog, backpack, chest, rumA, 1);
    const ItemInstance* consolidatedRum = repository.Find(partialResult.movedItemId);
    if (!partialResult || partialResult.quantityMoved != 1 || repository.Find(rumA) ||
        FindPlacement(backpack, rumA) || FindPlacement(chest, rumA) ||
        !consolidatedRum || consolidatedRum->quantity != 2 ||
        !FindPlacement(chest, partialResult.movedItemId))
    {
        return false;
}

    const ItemInstanceId bandages = repository.Create({0, 8, cell, 5, 5, 0, 1.0f, 0.2f});
    if (bandages == 0 || !TryPlace(backpack, catalog, {bandages, cell, 0, 0, GridRotation::Deg0}))
    {
        return false;
    }
    const ItemInstanceId splitBandages = SplitStack(repository, bandages, 2);
    if (splitBandages == 0 || !repository.Find(bandages) || repository.Find(bandages)->quantity != 3 ||
        !repository.Find(splitBandages) || repository.Find(splitBandages)->quantity != 2)
    {
        return false;
    }
    if (!TryPlace(backpack, catalog, {splitBandages, cell, 1, 0, GridRotation::Deg0}))
    {
        return false;
    }

    ItemContainer fullTarget;
    fullTarget.id = 102;
    fullTarget.usableCells.Resize(1, 1, true);
    const ItemInstanceId blocker = repository.Create({0, 3, cell, 1, 1, 0, 1.0f, 0.3f});
    if (blocker == 0 || !TryPlace(fullTarget, catalog, {blocker, cell, 0, 0, GridRotation::Deg0}))
    {
        return false;
    }
    const ItemRepository beforeFailedRepository = repository;
    const ItemContainer beforeFailedSource = backpack;
    const ItemContainer beforeFailedTarget = fullTarget;
    const TransferResult failedTransfer = TryTransfer(repository, catalog, backpack, fullTarget, dagger);
    if (failedTransfer || failedTransfer.failure != TransferFailure::NoSpace ||
        repository.Items().size() != beforeFailedRepository.Items().size() ||
        backpack.placements.size() != beforeFailedSource.placements.size() ||
        fullTarget.placements.size() != beforeFailedTarget.placements.size())
    {
        return false;
    }

    if (std::abs(ContainerWeightKg(backpack, repository) - 1.8f) > 0.0001f)
    {
        return false;
    }
    const std::vector<const ItemContainer*> containers{&backpack, &chest, &fullTarget};
    return ValidateInventoryState(repository, catalog, containers) == ValidationFailure::None;
}
}
