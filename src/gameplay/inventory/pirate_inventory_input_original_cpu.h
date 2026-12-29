#pragma once
// Literal original Inventory handlers. Host only supplies the actual window and
// physical viewport; it does not own a replicated GameState or graphics device.
namespace PirateInventoryInputOriginalCpu
{
struct HostCpu { HWND window=nullptr;UINT width=0,height=0; };
inline float AspectX(const HostCpu& host) { return float(host.height)/float(std::max(1u,host.width)); }
// Split the inner gutters evenly between adjacent cells. Keep the outside edge strict.
inline int CellAtOffset(float offset, float cell, float gap, int count)
{
    return std::clamp(int((offset + gap * .5f) / (cell + gap)), 0, count - 1);
}

inline bool GridCellFromPoint(const HostCpu& host, const HudPoint& point, int& container, int& column, int& row)
{
    const float aspect = AspectX(host), gapX = kBackpackUiGapY*aspect;
    for (int i = 0; i < kInventoryContainerCount; ++i)
    {
        if (!InventoryUiContainerVisible(i)) continue;
        const ItemGridSize size = InventoryContainerGridSize(i);
        if (size.width <= 0 || size.height <= 0) continue;
        const float cellY = InventoryContainerUiCellY(i,aspect), cellX = cellY*aspect;
        const float left = ActiveInventoryContainerUiLeft(i), top = ActiveInventoryContainerUiTop(i);
        const float width = size.width * (cellX + gapX) - gapX;
        const float height = size.height * (cellY + kBackpackUiGapY) - kBackpackUiGapY;
        if (!HitRect(point, left, top, width, height)) continue;
        container = i;
        column = CellAtOffset(point.x - left, cellX, gapX, size.width);
        row = CellAtOffset(point.y - top, cellY, kBackpackUiGapY, size.height);
        return true;
    }
    return false;
}

inline bool DragSourceStillPresent()
{
    if (!g_game.inventoryOpen || g_game.inventoryTab != kInventoryTabItems ||
        !IsValidItemIndex(g_game.inventoryDragSourceItem)) return false;
    if (IsValidInventorySlotIndex(g_game.inventoryDragSlot))
        return g_game.inventorySelectionReady && g_game.inventorySelection == g_game.inventoryDragSlot &&
            g_game.inventory[static_cast<size_t>(g_game.inventoryDragSlot)] == g_game.inventoryDragSourceItem;
    if (!IsValidHeldItemSlotIndex(g_game.inventoryDragHeldSlot)) return false;
    const HeldItemSlot& held = g_game.heldItemSlots[static_cast<size_t>(g_game.inventoryDragHeldSlot)];
    return held.kind == HeldItemSlotKind::EquippedItem && held.index == g_game.inventoryDragSourceItem;
}

inline void UpdateInventoryDrag(const HostCpu& host, const HudPoint& point)
{
    if (!g_game.inventoryDragging && !g_game.inventoryClickCarry) return;
    if (!DragSourceStillPresent())
    {
        CancelInventoryDrag();
        return;
    }
    g_game.inventoryDragPointerX = point.x;
    g_game.inventoryDragPointerY = point.y;
    if (g_game.inventoryDragging && !g_game.inventoryDragMoved)
    {
        g_game.inventoryDragMoved =
            std::abs(point.x - g_game.inventoryPressX) * host.width >= std::max(3, GetSystemMetrics(SM_CXDRAG)) ||
            std::abs(point.y - g_game.inventoryPressY) * host.height >= std::max(3, GetSystemMetrics(SM_CYDRAG));
    }
    g_game.inventoryDragOverGrid = false;
    g_game.inventoryDragFits = false;
    g_game.inventoryDragHoverX = -1;
    g_game.inventoryDragHoverY = -1;
    if (!g_game.storageChestOpen)
    {
        const float quickSlotStep = PlayerHeldItemSlotCount() > 6 ? .028f : .044f;
        for (int i = 0; i < PlayerHeldItemSlotCount(); ++i)
        {
            const float x = .118f + static_cast<float>(i) * quickSlotStep;
            if (!HitRect(point, x - .003f, .710f, quickSlotStep, .060f)) continue;
            if (!g_game.inventoryClickCarry || i != g_game.inventoryDragHeldSlot)
            {
                g_game.inventoryDragHoverX = -2;
                g_game.inventoryDragHoverY = i;
            }
            return;
        }
        if (HitRect(point, kInventoryWorldDropLeft, kInventoryWorldDropTop, kInventoryWorldDropWidth, kInventoryWorldDropHeight))
        {
            g_game.inventoryDragHoverX = -3;
            g_game.inventoryDragHoverY = -3;
            return;
        }
    }

    int container, column, row;
    if (!GridCellFromPoint(host, point, container, column, row)) return;
    // A click on another record selects it for inspection. Only a physical drag
    // attempts to place a record over an occupied cell.
    if (g_game.inventoryClickCarry && InventorySlotAtGridCell(column, row, container) >= 0) return;

    const int item = g_game.inventoryDragSourceItem;
    ItemGridSize size = ItemBackpackGridSize(item);
    if (g_game.inventoryDragRotated) std::swap(size.width, size.height);
    const float aspect = AspectX(host);
    const float pitchY = InventoryContainerUiCellY(container,aspect) + kBackpackUiGapY;
    const float pitchX = pitchY*aspect;
    const float height = size.height * pitchY - kBackpackUiGapY;
    const float width = (size.width*pitchY - kBackpackUiGapY)*aspect;
    // Snap the actual floating top-left corner, so a grab near an item edge changes
    // destination when the footprint crosses half a cell. Never clamp an overhang.
    const int x = static_cast<int>(std::lround((point.x - g_game.inventoryDragGrabX * width -
        ActiveInventoryContainerUiLeft(container)) / pitchX));
    const int y = static_cast<int>(std::lround((point.y - g_game.inventoryDragGrabY * height -
        ActiveInventoryContainerUiTop(container)) / pitchY));
    g_game.inventoryDragContainer = container;
    g_game.inventoryDragHoverX = x;
    g_game.inventoryDragHoverY = y;
    g_game.inventoryDragOverGrid = true;
    g_game.inventoryDragFits = g_game.inventoryDragSlot >= 0
        ? InventoryPlacementFitsInContainerRotation(g_game.inventoryDragSlot, container, x, y, g_game.inventoryDragRotated)
        : FindEmptyInventorySlot() >= 0 && BackpackItemPlacementFits(item, g_game.inventoryDragRotated, x, y, container);
}

inline void BeginInventoryPress(const HostCpu& host, const HudPoint& point, int item)
{
    g_game.inventoryDragSourceItem = item;
    g_game.inventoryDragging = true;
    g_game.inventoryClickCarry = false;
    g_game.inventoryDragMoved = false;
    g_game.inventoryPressX = point.x;
    g_game.inventoryPressY = point.y;
    UpdateInventoryDrag(host, point);
    SetCapture(host.window);
}

inline void OpenInventoryContextMenu(const HostCpu& host, const HudPoint& point)
{
    CloseInventoryContextMenu();
    if (!g_game.inventoryOpen || g_game.inventoryTab != kInventoryTabItems || g_game.storageChestOpen) return;
    for (int slot = 0; slot < 5; ++slot)
    {
        const float top = kPlayerEquipmentUiTop + static_cast<float>(slot) * kPlayerEquipmentUiSlotStep;
        const int itemIndex = PlayerEquipmentUiItemIndex(slot);
        if (!HitRect(point, kPlayerEquipmentUiLeft, top, kPlayerEquipmentUiSlotWidth, kPlayerEquipmentUiSlotHeight) ||
            !IsValidItemIndex(itemIndex))
        {
            continue;
        }
        g_game.inventorySelectedEquipmentSlot = slot;
        g_game.inventorySelectionReady = false;
        g_game.inventoryEquipmentLastClickSlot = -1;
        g_game.inventoryEquipmentLastClickMs = 0;
        g_game.inventoryContextOpen = true;
        g_game.inventoryContextEquipmentSlot = slot;
        g_game.inventoryContextX = std::min(point.x, 0.838f);
        g_game.inventoryContextY = std::min(point.y, 0.936f);
        return;
    }
    const bool compactQuickSlots = PlayerHeldItemSlotCount() > 6;
    const float quickSlotStep = compactQuickSlots ? 0.028f : 0.044f;
    const float quickSlotHitWidth = compactQuickSlots ? 0.028f : 0.044f;
    for (int i = 0; i < PlayerHeldItemSlotCount(); ++i)
    {
        const float x = 0.118f + static_cast<float>(i) * quickSlotStep;
        if (HitRect(point, x - 0.003f, 0.710f, quickSlotHitWidth, 0.060f) && IsValidItemIndex(HeldItemIndex(g_game.heldItemSlots[static_cast<size_t>(i)])))
        {
            g_game.inventoryContextOpen = true;
            g_game.inventoryContextHeldSlot = i;
            g_game.inventoryContextX = std::min(point.x, 0.838f);
            g_game.inventoryContextY = std::min(point.y, 0.844f);
            return;
        }
    }
    int container, column, row;
    if (!GridCellFromPoint(host, point, container, column, row)) return;
    const int slot = InventorySlotAtGridCell(column, row, container);
    if (slot < 0) return;
    g_game.inventorySelection = slot;
    g_game.inventorySelectedEquipmentSlot = -1;
    g_game.inventoryContextOpen = true;
    g_game.inventoryContextSlot = slot;
    g_game.inventoryContextX = std::min(point.x, 0.838f);
    g_game.inventoryContextY = std::min(point.y, 0.844f);
}

inline void HandleInventoryClick(const HostCpu& host, const HudPoint& point, bool showVoyageGuidance=true)
{
    if (g_game.inventoryContextOpen)
    {
        const float left = g_game.inventoryContextX;
        const float top = g_game.inventoryContextY;
        if (HitRect(point, left, top, 0.142f, 0.042f))
        {
            ExecuteInventoryContextAction(true);
            return;
        }
        if (g_game.inventoryContextEquipmentSlot < 0 &&
            HitRect(point, left, top + 0.046f, 0.142f, 0.042f))
        {
            ExecuteInventoryContextAction(false);
            return;
        }
        if (ShipItemSalvageYield(g_game.inventoryContextSlot)>0 &&
            HitRect(point,left,top+0.092f,0.142f,0.042f))
        {
            SalvageShipSuppliesFromItem(g_game.inventoryContextSlot);
            CloseInventoryContextMenu();
            return;
        }
        CloseInventoryContextMenu();
    }
    if (!g_game.storageChestOpen && HitRect(point, kInventoryTabItemsLeft, kInventoryTabTop, kInventoryTabItemsWidth, kInventoryTabHeight))
    {
        if (g_game.inventoryTab == kInventoryTabAttributes) ClearPendingCaptainAttributes();
        g_game.inventoryTab = kInventoryTabItems;
        g_game.inventorySelectionReady = false;
        return;
    }
    if (!g_game.storageChestOpen && HitRect(point, kInventoryTabAttributesLeft, kInventoryTabTop, kInventoryTabAttributesWidth, kInventoryTabHeight))
    {
        g_game.inventoryTab = kInventoryTabAttributes;
        g_game.inventorySelectionReady = false;
        return;
    }

    if (!g_game.storageChestOpen && HitRect(point, kInventoryTabCrewLeft, kInventoryTabTop, kInventoryTabCrewWidth, kInventoryTabHeight))
    {
        if (g_game.inventoryTab == kInventoryTabAttributes) ClearPendingCaptainAttributes();
        g_game.inventoryTab = kInventoryTabCrew;
        g_game.inventorySelectionReady = false;
        return;
    }
    if (!g_game.storageChestOpen && HitRect(point, kInventoryTabChartLeft, kInventoryTabTop, kInventoryTabChartWidth, kInventoryTabHeight))
    {
        if (g_game.inventoryTab == kInventoryTabAttributes) ClearPendingCaptainAttributes();
        g_game.inventoryTab = kInventoryTabChart;
        g_game.inventorySelectionReady = false;
        SyncWorldMapViewToShip();
        return;
    }
    if (!g_game.storageChestOpen && HitRect(point, kInventoryTabShipLeft, kInventoryTabTop, kInventoryTabShipWidth, kInventoryTabHeight))
    {
        if (g_game.inventoryTab == kInventoryTabAttributes) ClearPendingCaptainAttributes();
        g_game.inventoryTab = kInventoryTabShip;
        g_game.inventorySelectionReady = false;
        return;
    }
    if (!g_game.storageChestOpen && HitRect(point, kInventoryTabWeaponSkillsLeft, kInventoryTabTop, kInventoryTabWeaponSkillsWidth, kInventoryTabHeight))
    {
        if (g_game.inventoryTab == kInventoryTabAttributes) ClearPendingCaptainAttributes();
        g_game.inventoryTab = kInventoryTabWeaponSkills;
        g_game.inventorySelectionReady = false;
        if (HasPlayerMelee())
        {
            g_game.weaponSkillPageSelection = static_cast<int>(WeaponSkillForMelee(Item(g_game.playerEquipment.melee), true));
        }
        else if (HasPlayerRanged())
        {
            g_game.weaponSkillPageSelection = static_cast<int>(WeaponSkillForRanged(Item(g_game.playerEquipment.ranged)));
        }
        return;
    }

    if (g_game.inventoryTab == kInventoryTabWeaponSkills)
    {
        for (int i = 0; i < kWeaponSkillCount; ++i)
        {
            if (PirateUi::WeaponSkillRect(i).Contains(point.x,point.y))
            {
                g_game.weaponSkillPageSelection = i;
                return;
            }
        }
        return;
    }

    if (g_game.inventoryTab == kInventoryTabChart)
    {
        if (showVoyageGuidance && HitRect(
                point,
                kTaskDestinationToggleLeft,
                kTaskDestinationToggleTop,
                kTaskDestinationToggleWidth,
                kTaskDestinationToggleHeight))
        {
            g_game.firstContract.destinationHintEnabled =
                !g_game.firstContract.destinationHintEnabled;
            LogMessage(g_game.firstContract.destinationHintEnabled
                ? L"Task destination hint enabled."
                : L"Task destination hint disabled.");
            return;
        }
        PirateInventoryChartInputOriginalCpu::HandleWorldMapClick({host.window,host.width,host.height},point);
        return;
    }

    if (g_game.inventoryTab == kInventoryTabItems)
    {
        if (!g_game.storageChestOpen)
        {
        for (int slot = 0; slot < 5; ++slot)
        {
            const float top = kPlayerEquipmentUiTop + static_cast<float>(slot) * kPlayerEquipmentUiSlotStep;
            if (!HitRect(point, kPlayerEquipmentUiLeft, top, kPlayerEquipmentUiSlotWidth, kPlayerEquipmentUiSlotHeight)) continue;
            const int itemIndex = PlayerEquipmentUiItemIndex(slot);
            if (!IsValidItemIndex(itemIndex))
            {
                g_game.inventoryEquipmentLastClickSlot = -1;
                g_game.inventoryEquipmentLastClickMs = 0;
                return;
            }
            g_game.inventorySelectedEquipmentSlot = slot;
            g_game.inventorySelectionReady = false;

            const uint64_t now = GetTickCount64();
            const bool doubleClick =
                g_game.inventoryEquipmentLastClickSlot == slot &&
                g_game.inventoryEquipmentLastClickMs > 0 &&
                now - g_game.inventoryEquipmentLastClickMs <= static_cast<uint64_t>(GetDoubleClickTime());
            if (doubleClick)
            {
                UnequipPlayerEquipmentUiSlot(slot);
            }
            else
            {
                g_game.inventoryEquipmentLastClickSlot = slot;
                g_game.inventoryEquipmentLastClickMs = now;
                LogMessage(L"Equipment selected. Double-click or right-click to remove it.");
            }
            return;
        }
        g_game.inventoryEquipmentLastClickSlot = -1;
        g_game.inventoryEquipmentLastClickMs = 0;
        const bool compactQuickSlots = PlayerHeldItemSlotCount() > 6;
        const float quickSlotStep = compactQuickSlots ? 0.028f : 0.044f;
        const float quickSlotHitWidth = compactQuickSlots ? 0.028f : 0.044f;
        for (int i = 0; i < PlayerHeldItemSlotCount(); ++i)
        {
            const float x = 0.118f + static_cast<float>(i) * quickSlotStep;
            if (HitRect(point, x - 0.003f, 0.710f, quickSlotHitWidth, 0.060f))
            {
                SelectHeldItemSlot(i);
                if (g_game.heldItemSlots[static_cast<size_t>(i)].kind == HeldItemSlotKind::EquippedItem)
                {
                    g_game.inventoryDragSlot = -1;
                    g_game.inventoryDragHeldSlot = i;
                    g_game.inventoryDragRotated = false;
                    g_game.inventoryDragGrabX = 0.5f;
                    g_game.inventoryDragGrabY = 0.5f;
                    BeginInventoryPress(host, point, g_game.heldItemSlots[static_cast<size_t>(i)].index);
                }
                else
                {
                    LogHeldSlotSelection();
                }
                return;
            }
        }
        }
        int container, column, row;
        if (GridCellFromPoint(host, point, container, column, row))
        {
            const int slot = InventorySlotAtGridCell(column, row, container);
            if (slot < 0)
            {
                g_game.inventorySelectionReady = false;
                LogMessage(L"Empty storage cell.");
                return;
            }
            const size_t record = static_cast<size_t>(slot);
            g_game.inventorySelection = slot;
            g_game.inventorySelectedEquipmentSlot = -1;
            g_game.inventorySelectionReady = true;
            g_game.inventoryDragSlot = slot;
            g_game.inventoryDragHeldSlot = -1;
            g_game.inventoryDragRotated = g_game.inventoryGridRotated[record];
            const ItemGridSize size = InventorySlotGridSize(slot);
            const float aspect = AspectX(host);
            const float pitchY = InventoryContainerUiCellY(container,aspect) + kBackpackUiGapY;
            const float pitchX = pitchY*aspect;
            const float left = ActiveInventoryContainerUiLeft(container) + g_game.inventoryGridX[record] * pitchX;
            const float top = ActiveInventoryContainerUiTop(container) + g_game.inventoryGridY[record] * pitchY;
            g_game.inventoryDragGrabX = std::clamp((point.x - left) / ((size.width*pitchY - kBackpackUiGapY)*aspect), 0.f, 1.f);
            g_game.inventoryDragGrabY = std::clamp((point.y - top) / (size.height * pitchY - kBackpackUiGapY), 0.f, 1.f);
            BeginInventoryPress(host, point, g_game.inventory[record]);
            return;
        }
        if (!g_game.storageChestOpen && HitRect(point, kInventoryActionLeft, kInventoryActionTop, kInventoryActionWidth, kInventoryActionHeight))
        {
            if (g_game.inventorySelectedEquipmentSlot >= 0)
                UnequipPlayerEquipmentUiSlot(g_game.inventorySelectedEquipmentSlot);
            else
                ActivateSelectedInventoryItem();
        }
        return;
    }


    if (g_game.inventoryTab == kInventoryTabCrew)
    {
        const int crewCount = ActiveCrewCount();
        for (int i = 0; i < std::min(crewCount, static_cast<int>(g_game.crewMembers.size())); ++i)
        {
            if (PirateUi::CrewRowRect(i).Contains(point.x,point.y))
            {
                g_game.crewSelection = i;
                return;
            }
        }
        if (crewCount <= 0)
        {
            return;
        }
        const int selectedCrew = std::clamp(g_game.crewSelection, 0, crewCount - 1);
        if (HitRect(point, 0.512f, 0.372f, 0.164f, 0.042f))
        {
            CrewMember& member = g_game.crewMembers[static_cast<size_t>(selectedCrew)];
            member.workPriority = NextWorkPriority(member.workPriority);
            RecalculateCrewStats();
            LogMessage(L"Crew work priority changed.");
            return;
        }
        if (HitRect(point, 0.688f, 0.372f, 0.164f, 0.042f))
        {
            ToggleCrewBehaviorState();
            return;
        }
        for (int i = 0; i < 5; ++i)
        {
            if (PirateUi::CrewStatRect(i).Contains(point.x,point.y))
            {
                AddCrewStatPoint(selectedCrew, i);
                return;
            }
        }
        return;
    }

    if (g_game.inventoryTab == kInventoryTabShip)
    {
        const ShipAreaBounds deck=CurrentShipLayout().deck;
        const auto plan=PirateUi::DeckPlanRect(deck,HudXFromY(1.f));
        if (plan.Contains(point.x,point.y))
        {
            const float x=deck.minX+Clamp01((point.y-plan.y)/plan.h)*(deck.maxX-deck.minX);
            const float z=deck.minZ+Clamp01((point.x-plan.x)/plan.w)*(deck.maxZ-deck.minZ);
            SelectShipBuildingPosition(x,z);
            return;
        }
        if (HitRect(point,0.568f,0.620f,0.272f,0.042f)) { BuildSelectedShipChest(); return; }
        if (HitRect(point,0.568f,0.674f,0.272f,0.042f)) { DismantleSelectedShipChest(); return; }
        return;
    }

    if (g_game.inventoryTab != kInventoryTabAttributes)
    {
        return;
    }

    for (int i = 0; i < 5; ++i)
    {
        const float top = 0.330f + static_cast<float>(i) * 0.048f;
        if (HitRect(point, 0.526f, top + 0.004f, 0.034f, 0.032f))
        {
            QueueCaptainAttributePoint(i);
            return;
        }
        if (HitRect(point, 0.126f, top, 0.386f, 0.040f))
        {
            g_game.captainAttributeSelection = i;
            return;
        }
    }
    if (HitRect(point, 0.136f, 0.674f, 0.172f, 0.038f))
    {
        ConfirmPendingCaptainAttributes();
        return;
    }
    if (HitRect(point, 0.324f, 0.674f, 0.112f, 0.038f))
    {
        ClearPendingCaptainAttributes();
        return;
    }

}

// Literal original inventory keyboard chain; page capability is checked before mutation.
template<class PageAvailable> inline void HandleKeyboard(unsigned key,bool repeated,bool physicalShift,PageAvailable&& pageAvailable)
{
            if (key == 'R' && IsInventoryChartTabOpen())
            {
                SyncWorldMapViewToShip();
                g_game.mapWeatherHasProbe = false;
                LogMessage(L"Chart view reset to the ship.");
            }
            else if (key == 'W' && IsInventoryChartTabOpen())
            {
                if (!repeated)
                    SetWeatherChartOpen(!g_game.mapWeatherOpen);
            }
            else if (key == VK_RETURN && g_game.inventoryTab == kInventoryTabAttributes)
            {
                ConfirmPendingCaptainAttributes();
            }
            else if (key == VK_TAB || key == VK_LEFT || key == VK_RIGHT)
            {
                constexpr std::array<int, 6> visualTabs{
                    kInventoryTabItems,
                    kInventoryTabAttributes,
                    kInventoryTabShip,
                    kInventoryTabCrew,
                    kInventoryTabChart,
                    kInventoryTabWeaponSkills};
                int visualIndex = 0;
                for (int i = 0; i < static_cast<int>(visualTabs.size()); ++i)
                {
                    if (visualTabs[static_cast<size_t>(i)] == g_game.inventoryTab)
                    {
                        visualIndex = i;
                        break;
                    }
                }
                const bool backwards = key == VK_LEFT ||
                    (key == VK_TAB && physicalShift);
                visualIndex = (visualIndex + (backwards ? -1 : 1) + static_cast<int>(visualTabs.size())) % static_cast<int>(visualTabs.size());
                const int nextTab = visualTabs[static_cast<size_t>(visualIndex)];
                // Native must have this entire original page before any tab/pending/context mutation.
                if(!pageAvailable(nextTab))return;
                CancelInventoryDrag();
                if (g_game.inventoryTab == kInventoryTabAttributes && nextTab != kInventoryTabAttributes)
                {
                    ClearPendingCaptainAttributes();
                }
                g_game.inventoryTab = nextTab;
                g_game.inventorySelectionReady = false;
                CloseInventoryContextMenu();
                if (IsInventoryChartTabOpen())
                {
                    SyncWorldMapViewToShip();
                }
            }
            else if (key == 'R' && !repeated && (g_game.inventoryDragging || g_game.inventoryClickCarry))
            {
                RotateInventoryDrag();
            }
        }
template<class Capture>
inline void ToggleNormal(const HostCpu&, Capture&& capture)
{
    if (g_game.inventoryOpen)
    {
        if (g_game.storageChestOpen) CloseStorageChest(false);
        else
        {
            CancelInventoryDrag();
            ClearPendingCaptainAttributes();
            g_game.inventoryOpen = false;
            g_game.inventorySelectionReady = false;
        }
        ReleaseCapture();
        capture(true);
    }
    else if (!g_game.shopOpen && !g_game.saveMenuOpen)
    {
        CancelInventoryDrag();
        g_game.inventoryOpen = true;
        g_game.inventorySelectionReady = false;
        if (g_game.actionTestArena)
        {
            // Arena rewards live in the normal backpack. Always open
            // directly on items and never carry a ship/chart tab into
            // the combat-only scene.
            g_game.inventoryTab = kInventoryTabItems;
            g_game.storageChestOpen = false;
        }
        if (IsInventoryChartTabOpen())
        {
            SyncWorldMapViewToShip();
        }
        capture(false);
    }
}
template<class Capture>
inline void CloseNormal(const HostCpu&, Capture&& capture)
{
    CloseInventoryContextMenu();
    if (g_game.storageChestOpen) CloseStorageChest(false);
    else {
        CancelInventoryDrag();ClearPendingCaptainAttributes();
        g_game.inventoryOpen=false;g_game.inventorySelectionReady=false;
    }
    ReleaseCapture();capture(true);
}
}
