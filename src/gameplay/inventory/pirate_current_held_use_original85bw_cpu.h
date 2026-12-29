#pragma once
// Game TU only, at the original definition point. Complete literal original
// business branches; no renderer access, extra tick or native input permission.
namespace PiratePlayerItemUseOriginal85bwCpu
{
inline bool CurrentHeld()
{
    if (g_game.playerThrowActive) return false;
    SyncPlayerEquipmentFromHeldItem();
    HeldItemSlot& slot = CurrentHeldItemSlot();
    if (slot.kind == HeldItemSlotKind::InventoryItem)
    {
        return UseInventorySlotItem(slot.index);
    }
    if (slot.kind == HeldItemSlotKind::EquippedItem && IsValidItemIndex(slot.index))
    {
        const ItemDef& item = Item(slot.index);
        if (item.kind == ItemKind::Melee)
        {
            RequestPlayerMeleeAttack();
            return true;
        }
        if (item.kind == ItemKind::Ranged)
        {
            TryPlayerRanged();
            return true;
        }
        if (item.kind == ItemKind::Consumable)
        {
            return BeginPlayerItemUse(-1, g_game.heldItemSlot);
        }
        if (item.kind == ItemKind::Book)
        {
            return BeginPlayerItemUse(-1, g_game.heldItemSlot);
        }
        if (item.kind == ItemKind::Grapple)
        {
            TryUsePlayerGrapple();
            return true;
        }
        if (item.kind == ItemKind::Throwable)
        {
            return TryThrowPlayerExplosive(slot);
        }
        LogMessage(L"Item stored in quick slot.");
        return true;
    }
    RequestPlayerMeleeAttack();
    return true;
}
}
