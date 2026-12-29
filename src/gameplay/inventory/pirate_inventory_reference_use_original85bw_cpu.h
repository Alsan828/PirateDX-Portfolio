#pragma once
// Game TU only, at the original definition point. Complete literal original
// business branches; no renderer access, extra tick or native input permission.
namespace PiratePlayerItemUseOriginal85bwCpu
{
inline bool InventoryReference(int inventorySlot)
{
    if (!IsValidInventorySlotIndex(inventorySlot))
    {
        return false;
    }
    int& itemIndex = g_game.inventory[static_cast<size_t>(inventorySlot)];
    if (!IsValidItemIndex(itemIndex))
    {
        LogMessage(L"Empty hand slot.");
        return false;
    }

    const ItemDef& item = Item(itemIndex);
    if (item.kind == ItemKind::Melee)
    {
        SyncPlayerEquipmentFromHeldItem();
        RequestPlayerMeleeAttack();
        return true;
    }
    if (item.kind == ItemKind::Ranged)
    {
        SyncPlayerEquipmentFromHeldItem();
        TryPlayerRanged();
        return true;
    }
    if (item.kind == ItemKind::Consumable)
    {
        return BeginPlayerItemUse(inventorySlot, -1);
    }
    if (item.kind == ItemKind::Book)
    {
        return BeginPlayerItemUse(inventorySlot, -1);
    }
    if (item.kind == ItemKind::Trinket)
    {
        if (itemIndex == kLanternItemIndex)
        {
            SyncPlayerEquipmentFromHeldItem();
            LogMessage(L"Lantern held.");
            return true;
        }
        LogMessage(L"Charm held.");
        return true;
    }
    if (item.kind == ItemKind::TradeGood)
    {
        LogMessage(L"Trade goods sell at town shops.");
        return true;
    }
    if (item.kind == ItemKind::Grapple)
    {
        if (!MoveInventorySlotToEquipment(inventorySlot, g_game.playerEquipment, L"Grapple equipped."))
        {
            return true;
        }
        SanitizeHeldItemSlots();
        SyncPlayerEquipmentFromHeldItem();
        return true;
    }
    if (item.kind == ItemKind::Clothing)
    {
        MoveInventorySlotToPlayerWearable(inventorySlot, ItemKind::Clothing, 0, L"Clothing equipped.");
        return true;
    }
    if (item.kind == ItemKind::Pocket)
    {
        MoveInventorySlotToPlayerWearable(
            inventorySlot,
            ItemKind::Pocket,
            g_game.playerEquipment.pocketA < 0 ? 0 : 1,
            L"Pocket equipped.");
        return true;
    }
    return false;
}
}
