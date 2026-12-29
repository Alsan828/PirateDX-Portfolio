#pragma once

namespace PiratePickupNotifications
{
constexpr size_t kVisibleRows = 4;
constexpr float kVisibleSeconds = 4.0f;

inline bool Visible()
{
    return g_game.flow == GameFlow::Playing && !g_game.pauseMenuOpen &&
        !g_game.inventoryOpen && !g_game.saveMenuOpen && !g_game.shopOpen && !g_game.questBoard.open &&
        !g_game.narrative.open && !g_game.arrivalTransitionActive && !IsNavalHudHidden();
}

inline void Push(AcquisitionNoticeKind kind, int itemIndex, int quantity)
{
    if (quantity <= 0 || g_game.flow != GameFlow::Playing) return;
    if (kind == AcquisitionNoticeKind::Item && !IsValidItemIndex(itemIndex)) return;
    auto& notices = g_game.acquisitionNotices;
    // One row per actual item kind, plus gold and supplies: naturally bounded
    // by the item catalog, even when recovering a full death bag at once.
    for (auto& notice : notices)
    {
        if (notice.kind != kind || notice.itemIndex != itemIndex) continue;
        notice.quantity += static_cast<uint64_t>(quantity);
        notice.visibleSeconds = 0.0f;
        return;
    }
    notices.push_back({kind, itemIndex, static_cast<uint64_t>(quantity), 0.0f});
}

inline void ItemReceived(int itemIndex, int charges)
{
    if (!IsValidItemIndex(itemIndex)) return;
    const auto kind = Item(itemIndex).kind;
    int quantity = 1; // Uses/durability on equipment or consumables are not copies.
    if (kind == ItemKind::Ammo) quantity = charges >= 0 ? charges : kAmmoStackLimit;
    if (kind == ItemKind::Throwable) quantity = charges >= 0 ? charges : kThrowableStackLimit;
    Push(AcquisitionNoticeKind::Item, itemIndex, quantity);
}

inline bool CollectItem(int itemIndex, int charges, uint32_t affixes)
{
    // Keep the low-level insertion silent: refunds, inventory rearrangement,
    // initial equipment and load reconstruction must not look like new loot.
    if (!AddInventoryItem(itemIndex, charges, affixes)) return false;
    ItemReceived(itemIndex, charges);
    return true;
}

inline void Update(float dt)
{
    if (!Visible() || !std::isfinite(dt) || dt <= 0.0f) return;
    auto& notices = g_game.acquisitionNotices;
    const size_t count = std::min(kVisibleRows, notices.size());
    for (size_t i = 0; i < count; ++i) notices[i].visibleSeconds += dt;
    notices.erase(std::remove_if(notices.begin(), notices.end(),
        [](const AcquisitionNotice& notice) { return notice.visibleSeconds >= kVisibleSeconds; }), notices.end());
    // Pending rows only start their lifetime when they reach a visible slot.
}
}
