#pragma once
// Included at the original Shop input definition site, after the actual shared
// GameState/grid/transaction APIs. No replicated state or backend transaction.
#include <cstdint>
#include <cstring>
namespace PirateShopInputOriginalCpu
{
struct HostCpu
{
    HWND window=nullptr;
    UINT width=1,height=1;
    float AspectX() const {return static_cast<float>(std::max<UINT>(height,1))/static_cast<float>(std::max<UINT>(width,1));}
    float CellX() const {return kShopGridCellY*AspectX();}
    float GapX() const {return kShopGridGapY*AspectX();}
    void Capture() const {SetCapture(window);} // Original drag OS capture, not relative mouse capture.
};
inline void ClearDrag()
{
    g_game.shopDragging = false;
    g_game.shopDragPending = false;
    g_game.shopDragOfferIndex = -1;
    g_game.shopDragInventorySlot = -1;
    g_game.shopDragHoverContainer = -1;
    g_game.shopDragHoverX = -1;
    g_game.shopDragHoverY = -1;
    g_game.shopDragSnapped = false;
}

inline void HandleClick(const HostCpu& host,const HudPoint& point)
{
    const std::vector<ShopOffer>& offers = ShopOffers(g_game.activeShop);
    const std::vector<ShopGridPlacement> placements = BuildShopGridPlacements(offers);
    const float cellX = host.CellX();
    const float gapX = host.GapX();
    for (int container = kInventoryContainerBackpack; container <= kInventoryContainerShipChest; ++container)
    {
        const float tabLeft = 0.574f + static_cast<float>(container) * 0.060f;
        if (!HitRect(point, tabLeft, 0.222f, 0.056f, 0.034f)) continue;
        if (!ShopStorageContainerAvailable(container))
        {
            LogMessage(L"That storage container is not available.");
            return;
        }
        g_game.shopStorageContainer = container;
        g_game.shopHoverInventorySlot = -1;
        ClearDrag();
        return;
    }
    for (int i = 0; i < static_cast<int>(offers.size()); ++i)
    {
        const ShopGridPlacement& placement = placements[static_cast<size_t>(i)];
        const float x = kShopGridLeft + static_cast<float>(placement.x) * (cellX + gapX);
        const float y = kShopGridTop + static_cast<float>(placement.y) * (kShopGridCellY + kShopGridGapY);
        const float width = static_cast<float>(placement.width) * cellX + static_cast<float>(placement.width - 1) * gapX;
        const float height = static_cast<float>(placement.height) * kShopGridCellY + static_cast<float>(placement.height - 1) * kShopGridGapY;
        if (!HitRect(point, x, y, width, height)) continue;
        if (!ShopOfferInStock(offers[static_cast<size_t>(i)]))
        {
            LogMessage(L"That offer is sold out.");
            return;
        }
        g_game.shopSelection = i;
        g_game.shopSelectionReady = true;
        g_game.shopDragPending = true;
        g_game.shopDragging = false;
        g_game.shopDragFromOffer = true;
        g_game.shopDragOfferIndex = i;
        g_game.shopDragInventorySlot = -1;
        g_game.shopDragRotated = false;
        g_game.shopDragHoverContainer = -1;
        g_game.shopDragPressX = point.x;
        g_game.shopDragPressY = point.y;
        g_game.shopDragPointerX = point.x;
        g_game.shopDragPointerY = point.y;
        g_game.shopDragGrabX = std::clamp((point.x - x) / std::max(width, 0.0001f), 0.0f, 0.999f);
        g_game.shopDragGrabY = std::clamp((point.y - y) / std::max(height, 0.0001f), 0.0f, 0.999f);
        host.Capture();
        return;
    }

    const int storageContainer = ShopStorageContainer();
    const ItemGridSize packSize = InventoryContainerGridSize(storageContainer);
    for (int row = 0; row < packSize.height; ++row)
    {
        for (int column = 0; column < packSize.width; ++column)
        {
            const float x = kShopPackLeft + static_cast<float>(column) * (cellX + gapX);
            const float y = kShopPackTop + static_cast<float>(row) * (kShopGridCellY + kShopGridGapY);
            if (!HitRect(point, x, y, cellX, kShopGridCellY)) continue;
            if (!InventoryContainerCellActive(storageContainer, column, row)) return;
            const int slot = InventorySlotAtGridCell(column, row, storageContainer);
            if (slot >= 0 && !InventorySlotMatchesShopStorage(slot)) return;
            if (slot < 0) return;
            const ItemGridSize itemSize = InventorySlotGridSize(slot);
            const float itemLeft = kShopPackLeft + static_cast<float>(g_game.inventoryGridX[static_cast<size_t>(slot)]) * (cellX + gapX);
            const float itemTop = kShopPackTop + static_cast<float>(g_game.inventoryGridY[static_cast<size_t>(slot)]) * (kShopGridCellY + kShopGridGapY);
            const float itemWidth = static_cast<float>(itemSize.width) * cellX + static_cast<float>(itemSize.width - 1) * gapX;
            const float itemHeight = static_cast<float>(itemSize.height) * kShopGridCellY + static_cast<float>(itemSize.height - 1) * kShopGridGapY;
            g_game.shopDragPending = true;
            g_game.shopDragging = false;
            g_game.shopDragFromOffer = false;
            g_game.shopDragInventorySlot = slot;
            g_game.shopDragOfferIndex = -1;
            g_game.shopDragRotated = g_game.inventoryGridRotated[static_cast<size_t>(slot)];
            g_game.shopDragHoverContainer = storageContainer;
            g_game.shopDragHoverX = g_game.inventoryGridX[static_cast<size_t>(slot)];
            g_game.shopDragHoverY = g_game.inventoryGridY[static_cast<size_t>(slot)];
            g_game.shopDragPressX = point.x;
            g_game.shopDragPressY = point.y;
            g_game.shopDragPointerX = point.x;
            g_game.shopDragPointerY = point.y;
            g_game.shopDragGrabX = std::clamp((point.x - itemLeft) / std::max(itemWidth, 0.0001f), 0.0f, 0.999f);
            g_game.shopDragGrabY = std::clamp((point.y - itemTop) / std::max(itemHeight, 0.0001f), 0.0f, 0.999f);
            host.Capture();
            return;
        }
    }
}

inline void UpdatePointer(const HostCpu& host,const HudPoint& point)
{
    g_game.shopDragPointerX = point.x;
    g_game.shopDragPointerY = point.y;
    if (g_game.shopDragPending && !g_game.shopDragging)
    {
        const float dx = point.x - g_game.shopDragPressX;
        const float dy = point.y - g_game.shopDragPressY;
        const float thresholdY = 5.0f / static_cast<float>(std::max<UINT>(host.height, 1));
        const float thresholdX = 5.0f / static_cast<float>(std::max<UINT>(host.width, 1));
        if ((dx * dx) / (thresholdX * thresholdX) + (dy * dy) / (thresholdY * thresholdY) >= 1.0f)
        {
            g_game.shopDragging = true;
            g_game.shopDragPending = false;
        }
    }
    g_game.shopHoverOfferIndex = -1;
    g_game.shopHoverInventorySlot = -1;
    if (g_game.shopDragging)
    {
        g_game.shopDragHoverContainer = -1;
        g_game.shopDragSnapped = false;
    }
    const std::vector<ShopOffer>& offers = ShopOffers(g_game.activeShop);
    const std::vector<ShopGridPlacement> placements = BuildShopGridPlacements(offers);
    const float cellX = host.CellX();
    const float gapX = host.GapX();
    for (int i = 0; i < static_cast<int>(offers.size()); ++i)
    {
        const ShopGridPlacement& p = placements[static_cast<size_t>(i)];
        const float x = kShopGridLeft + static_cast<float>(p.x) * (cellX + gapX);
        const float y = kShopGridTop + static_cast<float>(p.y) * (kShopGridCellY + kShopGridGapY);
        const float width = static_cast<float>(p.width) * cellX + static_cast<float>(p.width - 1) * gapX;
        const float height = static_cast<float>(p.height) * kShopGridCellY + static_cast<float>(p.height - 1) * kShopGridGapY;
        if (HitRect(point, x, y, width, height)) g_game.shopHoverOfferIndex = i;
    }
    const int storageContainer = ShopStorageContainer();
    const ItemGridSize packSize = InventoryContainerGridSize(storageContainer);
    for (int row = 0; row < packSize.height; ++row)
        for (int column = 0; column < packSize.width; ++column)
        {
            const float x = kShopPackLeft + static_cast<float>(column) * (cellX + gapX);
            const float y = kShopPackTop + static_cast<float>(row) * (kShopGridCellY + kShopGridGapY);
            if (HitRect(point, x, y, cellX, kShopGridCellY))
            {
                g_game.shopHoverInventorySlot = InventoryContainerCellActive(storageContainer, column, row)
                    ? InventorySlotAtGridCell(column, row, storageContainer)
                    : -1;
            }
        }
    if (g_game.shopDragging)
    {
        int itemIndex = -1;
        int sourceSlot = -1;
        if (g_game.shopDragFromOffer && g_game.shopDragOfferIndex >= 0 && g_game.shopDragOfferIndex < static_cast<int>(offers.size()))
            itemIndex = offers[static_cast<size_t>(g_game.shopDragOfferIndex)].itemIndex;
        else if (g_game.shopDragInventorySlot >= 0)
        {
            sourceSlot = g_game.shopDragInventorySlot;
            itemIndex = g_game.inventory[static_cast<size_t>(sourceSlot)];
        }

        if (IsValidItemIndex(itemIndex))
        {
            ItemGridSize dragSize = ItemBackpackGridSize(itemIndex);
            if (g_game.shopDragRotated) std::swap(dragSize.width, dragSize.height);
            const float stepX = cellX + gapX;
            const float stepY = kShopGridCellY + kShopGridGapY;
            const float ghostWidth = dragSize.width * cellX + (dragSize.width - 1) * gapX;
            const float ghostHeight = dragSize.height * kShopGridCellY + (dragSize.height - 1) * kShopGridGapY;
            const float desiredLeft = point.x - g_game.shopDragGrabX * ghostWidth;
            const float desiredTop = point.y - g_game.shopDragGrabY * ghostHeight;
            const int rawX = static_cast<int>(std::round((desiredLeft - kShopPackLeft) / stepX));
            const int rawY = static_cast<int>(std::round((desiredTop - kShopPackTop) / stepY));
            const float packWidth = packSize.width * cellX + (packSize.width - 1) * gapX;
            const float packHeight = packSize.height * kShopGridCellY + (packSize.height - 1) * kShopGridGapY;
            const float magnetX = stepX * 0.55f;
            const float magnetY = stepY * 0.55f;
            if (HitRect(point, kShopPackLeft - magnetX, kShopPackTop - magnetY, packWidth + magnetX * 2.0f, packHeight + magnetY * 2.0f))
            {
                g_game.shopDragHoverContainer = storageContainer;
                g_game.shopDragHoverX = rawX;
                g_game.shopDragHoverY = rawY;

                auto placementFits = [&](int x, int y)
                {
                    if (sourceSlot < 0)
                        return BackpackItemPlacementFits(itemIndex, g_game.shopDragRotated, x, y, storageContainer);
                    return InventoryPlacementFitsInContainerRotation(
                        sourceSlot,storageContainer,x,y,g_game.shopDragRotated);
                };

                float bestScore = 1000.0f;
                int bestX = rawX;
                int bestY = rawY;
                bool found = false;
                for (int offsetY = -1; offsetY <= 1; ++offsetY)
                    for (int offsetX = -1; offsetX <= 1; ++offsetX)
                    {
                        const int candidateX = rawX + offsetX;
                        const int candidateY = rawY + offsetY;
                        if (!placementFits(candidateX, candidateY)) continue;
                        const float candidateLeft = kShopPackLeft + candidateX * stepX;
                        const float candidateTop = kShopPackTop + candidateY * stepY;
                        const float dx = (candidateLeft - desiredLeft) / stepX;
                        const float dy = (candidateTop - desiredTop) / stepY;
                        const float score = dx * dx + dy * dy;
                        if (score < bestScore)
                        {
                            bestScore = score;
                            bestX = candidateX;
                            bestY = candidateY;
                            found = true;
                        }
                    }
                if (found && bestScore <= 1.10f)
                {
                    g_game.shopDragHoverX = bestX;
                    g_game.shopDragHoverY = bestY;
                    g_game.shopDragSnapped = true;
                }
            }
        }
    }
    if (g_game.shopDragging && HitRect(point, kShopGridLeft - 0.010f, kShopGridTop - 0.020f, 0.430f, 0.360f))
        g_game.shopDragHoverContainer = -2;
    if (g_game.shopDragging && HitRect(point, kShopDeliveryLeft, kShopDeliveryTop, kShopDeliveryWidth, kShopDeliveryHeight))
        g_game.shopDragHoverContainer = -3;
}



inline void RotateDrag(const HostCpu& host)
{
    if (g_game.shopDragging)
    {
        const float oldX = g_game.shopDragGrabX;
        g_game.shopDragGrabX = g_game.shopDragGrabY;
        g_game.shopDragGrabY = 1.0f - oldX;
        g_game.shopDragRotated = !g_game.shopDragRotated;
        UpdatePointer(host,{g_game.shopDragPointerX, g_game.shopDragPointerY});
    }
}

inline void EndDrag()
{
    if (!g_game.shopDragging) return;
    const std::vector<ShopOffer>& offers = ShopOffers(g_game.activeShop);
    if (g_game.shopDragFromOffer && g_game.shopDragOfferIndex >= 0 && g_game.shopDragOfferIndex < static_cast<int>(offers.size()))
    {
        const ShopOffer& offer = offers[static_cast<size_t>(g_game.shopDragOfferIndex)];
        const int storageContainer = ShopStorageContainer();
        if (offer.type == ShopOfferType::Item && g_game.shopDragHoverContainer == storageContainer)
        {
            if (BuyShopItemAt(offer, storageContainer, g_game.shopStorageChestId, g_game.shopDragHoverX, g_game.shopDragHoverY, g_game.shopDragRotated))
                ConsumeShopOfferStock(g_game.shopDragOfferIndex);
        }
        else if (offer.type != ShopOfferType::Item && g_game.shopDragHoverContainer == -3)
        {
            if (BuyShopOffer(offer)) ConsumeShopOfferStock(g_game.shopDragOfferIndex);
        }
        else LogMessage(L"Drop goods into the correct destination.");
    }
    else if (!g_game.shopDragFromOffer && g_game.shopDragInventorySlot >= 0 && g_game.shopDragHoverContainer == -2)
        SellInventorySlot(g_game.shopDragInventorySlot);
    else if (!g_game.shopDragFromOffer && g_game.shopDragInventorySlot >= 0 &&
        g_game.shopDragHoverContainer == ShopStorageContainer())
    {
        const int slot = g_game.shopDragInventorySlot;
        const bool originalRotation = g_game.inventoryGridRotated[static_cast<size_t>(slot)];
        g_game.inventoryGridRotated[static_cast<size_t>(slot)] = g_game.shopDragRotated;
        const int storageContainer = ShopStorageContainer();
        if (InventoryPlacementFitsInContainer(slot, storageContainer, g_game.shopDragHoverX, g_game.shopDragHoverY))
        {
            g_game.inventoryContainer[static_cast<size_t>(slot)] = storageContainer;
            g_game.inventoryChestId[static_cast<size_t>(slot)] = storageContainer == kInventoryContainerShipChest
                ? g_game.shopStorageChestId
                : 0;
            g_game.inventoryGridX[static_cast<size_t>(slot)] = g_game.shopDragHoverX;
            g_game.inventoryGridY[static_cast<size_t>(slot)] = g_game.shopDragHoverY;
            LogMessage(L"Backpack item moved.");
        }
        else
        {
            g_game.inventoryGridRotated[static_cast<size_t>(slot)] = originalRotation;
            LogMessage(L"That item does not fit there.");
        }
    }
    ClearDrag();
}

// Read-only actual input identity retained by the real Shop render capture.
// Never builds stock, emits ink, draws a ghost or repeats a commerce transaction.
inline std::uint64_t CurrentInputStateSignature()
{
    if(!g_game.shopOpen)return 0;
    std::uint64_t hash=14695981039346656037ull;
    const auto value=[&](const auto& v){PirateRender::SceneHumanHashBytesCpu(hash,&v,sizeof(v));};
    value(g_game.shopOpen);
    value(g_game.shopSellMode);
    value(g_game.activeShop);
    value(g_game.activeShopTier);
    value(g_game.activeShopIndex);
    value(g_game.activeShopSeed);
    value(g_game.activeShopPricePercent);
    value(g_game.activeShopStockCycle);
    value(g_game.shopSelection);
    value(g_game.shopSelectionReady);
    value(g_game.shopDragging);
    value(g_game.shopDragPending);
    value(g_game.shopDragFromOffer);
    value(g_game.shopDragOfferIndex);
    value(g_game.shopDragInventorySlot);
    value(g_game.shopDragRotated);
    value(g_game.shopDragHoverContainer);
    value(g_game.shopDragHoverX);
    value(g_game.shopDragHoverY);
    value(g_game.shopDragSnapped);
    value(g_game.shopDragPressX);
    value(g_game.shopDragPressY);
    value(g_game.shopDragPointerX);
    value(g_game.shopDragPointerY);
    value(g_game.shopDragGrabX);
    value(g_game.shopDragGrabY);
    value(g_game.shopHoverOfferIndex);
    value(g_game.shopHoverInventorySlot);
    value(g_game.shopStorageContainer);
    value(g_game.shopStorageChestId);
    value(g_game.shipMaterials);
    value(g_game.inventorySelection);
    value(g_game.studyingInventorySlot);
    value(g_game.studyTimer);
    value(g_game.studyDuration);
    PirateRender::SceneHumanHashBytesCpu(hash,g_game.activeShopDialogue,sizeof(g_game.activeShopDialogue));
    for(const auto& v:g_game.inventory)value(v);
    for(const auto& v:g_game.inventoryCharges)value(v);
    for(const auto& v:g_game.inventoryAffixes)value(v);
    for(const auto& v:g_game.inventoryGridX)value(v);
    for(const auto& v:g_game.inventoryGridY)value(v);
    for(const auto& v:g_game.inventoryGridRotated)value(v);
    for(const auto& v:g_game.inventoryContainer)value(v);
    for(const auto& v:g_game.inventoryChestId)value(v);
    value(g_game.ship.gold);value(g_game.ship.food);value(g_game.ship.rum);
    value(g_game.ship.fuel);value(g_game.ship.hull);value(ShipCargoCapacity());
    for(int container=kInventoryContainerBackpack;container<=kInventoryContainerShipChest;++container) {
        const auto size=InventoryContainerGridSize(container);
        value(size.width);value(size.height);value(ShopStorageContainerAvailable(container));
        for(int y=0;y<size.height;++y)for(int x=0;x<size.width;++x)
            value(InventoryContainerCellActive(container,x,y));
    }
    const auto& offers=ReadOnlyExistingShopOffersCpu(g_game.activeShop);
    value(offers.size());
    for(const auto& offer:offers) {
        value(offer.type);value(offer.itemIndex);value(offer.amount);value(offer.price);value(offer.stock);
        const auto length=offer.label?std::strlen(offer.label):0;
        value(length);if(length)PirateRender::SceneHumanHashBytesCpu(hash,offer.label,length);
    }
    return hash?hash:1;
}
}
