#pragma once
// Included at the original combat-inventory transaction point. No duplicate ledger.
#include "rendering/ui/pirate_render_loot_hud_original_cpu.h"
struct HudPoint;
bool HitRect(const HudPoint& point, float left, float top, float width, float height);
namespace PirateLootInputOriginalCpu
{
inline HWND ActualHostWindow(){return g_renderer.hwnd;}
inline void Close(bool recaptureMouse,HWND host)
{
    g_game.lootContainerOpen = false;
    g_game.activeLootContainer = -1;
    if (recaptureMouse && host) CaptureMouse(host, true);
}

inline void Open(int index,HWND host)
{
    if (index < 0 || index >= static_cast<int>(g_game.lootContainers.size())) return;
    if (g_game.lootContainers[static_cast<size_t>(index)].crewCorpse && HasActiveCombatThreat())
    {
        LogMessage(L"You cannot recover crew equipment while threats remain.");
        return;
    }
    g_game.lootContainerOpen = true;
    g_game.activeLootContainer = index;
    CaptureMouse(host, false);
    PlayUiSfx(UiSfxCue::Open);
    LogMessage(g_game.lootContainers[static_cast<size_t>(index)].crewCorpse
        ? L"Recovering a fallen crew member's equipment."
        : L"Searching the body. Inspect unknown slots to identify loot.");
}

inline void ActivateEntry(int entryIndex)
{
    if (!g_game.lootContainerOpen || g_game.activeLootContainer < 0 ||
        g_game.activeLootContainer >= static_cast<int>(g_game.lootContainers.size())) return;
    LootContainer& container = g_game.lootContainers[static_cast<size_t>(g_game.activeLootContainer)];
    if (entryIndex < 0 || entryIndex >= container.entryCount) return;
    LootEntry& entry = container.entries[static_cast<size_t>(entryIndex)];
    if (entry.taken) return;
    if (!entry.revealed)
    {
        if (container.searchingEntry >= 0) return;
        container.searchingEntry = entryIndex;
        container.searchTimer = 0.0f;
        container.searchDuration = 0.65f + 0.22f * static_cast<float>(container.tier) + 0.08f * static_cast<float>(entryIndex);
        return;
    }
    if (entry.kind == LootEntryKind::Gold)
    {
        g_game.ship.gold += std::max(1, entry.amount);
        entry.taken = true;
        PiratePickupNotifications::Push(AcquisitionNoticeKind::Gold, -1, std::max(1, entry.amount));
        LogMessage(L"Looted coins.");
        PlayUiSfx(UiSfxCue::Coin);
    }
    else if (PiratePickupNotifications::CollectItem(entry.itemIndex, entry.charges, entry.affixes))
    {
        entry.taken = true;
        LogMessage(L"Loot moved to backpack.");
        PlayUiSfx(UiSfxCue::Pickup);
    }
    else
    {
        LogMessage(L"No room in backpack.");
        PlayUiSfx(UiSfxCue::Error);
    }
    if (entry.taken && !container.crewCorpse && !container.suppliesClaimed)
    {
        container.suppliesClaimed=true;
        const int suppliesBefore = g_game.shipMaterials;
        AddShipMaterials(std::clamp(container.tier+1,2,5));
        PiratePickupNotifications::Push(AcquisitionNoticeKind::Supplies, -1, g_game.shipMaterials - suppliesBefore);
        LogMessage(L"Loot collected, including universal supplies.");
    }
    bool empty = true;
    for (int i = 0; i < container.entryCount; ++i) empty = empty && container.entries[static_cast<size_t>(i)].taken;
    container.emptied = empty;
    if (empty) Close(true,ActualHostWindow());
}
inline void HandleClick(const HudPoint& point)
{
    // Shared with the actual eight-slot renderer; activation still validates the live entry.
    for(int i=0;i<PirateUi::LootSlotCount;++i) {
        const auto slot=PirateUi::LootSlot(i);
        if(HitRect(point,slot.x,slot.y,slot.w,slot.h)){ActivateEntry(i);break;}
    }
}
inline std::uint64_t CurrentStateSignature()
{
    std::uint64_t hash=PirateRender::OriginalLootMembersSignatureCpu(
        PirateRender::CaptureOriginalLootMembersCpu(g_game));
    const auto value=[&](const auto& v){PirateRender::SceneHumanHashBytesCpu(hash,&v,sizeof(v));};
    value(g_game.lootContainerOpen);value(g_game.activeLootContainer);value(g_game.ship.gold);value(g_game.shipMaterials);
    for(const auto& v:g_game.inventory)value(v);
    for(const auto& v:g_game.inventoryCharges)value(v);
    for(const auto& v:g_game.inventoryAffixes)value(v);
    for(const auto& v:g_game.inventoryGridX)value(v);
    for(const auto& v:g_game.inventoryGridY)value(v);
    for(const auto& v:g_game.inventoryGridRotated)value(v);
    for(const auto& v:g_game.inventoryContainer)value(v);
    for(const auto& v:g_game.inventoryChestId)value(v);
    const auto size=InventoryContainerGridSize(kInventoryContainerBackpack);
    value(size.width);value(size.height);
    for(int y=0;y<size.height;++y)for(int x=0;x<size.width;++x)
        value(InventoryContainerCellActive(kInventoryContainerBackpack,x,y));
    value(g_game.acquisitionNotices.size());
    for(const auto& notice:g_game.acquisitionNotices){value(notice.kind);value(notice.itemIndex);value(notice.quantity);value(notice.visibleSeconds);}
    return hash?hash:1; // Read only; no insertion, search update, cache build or GDI factory.
}
}
