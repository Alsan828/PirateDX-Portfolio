#pragma once
#include "pirate_held_selection.h"
#include <stdexcept>
// Complete ORIGINAL selected held/equipment math; water remains a public gate.
// Include at the original HasPlayerMelee site after catalog/quick-slot math.
bool PlayerWaterBlocksWeapons();
struct PlayerHeldSelectionDefaultSourcesCpu
{
    const GameState& State() const {return g_game;}
    bool NavalTestActive() const {return g_navalTestActive;}
    size_t InventoryCount() const {return g_game.inventory.size();}
    int InventoryItem(size_t index) const {return g_game.inventory[index];}
    bool WaterBlocksWeapons() const {return PlayerWaterBlocksWeapons();}
};
template<class InputValues>
struct PlayerHeldSelectionOwnedSourcesCpu
{
    const InputValues& inputs;
    const InputValues& State() const {return inputs;}
    bool NavalTestActive() const {return inputs.originalNavalTestActive;}
    size_t InventoryCount() const {return inputs.originalInventoryCount;}
    int InventoryItem(size_t index) const
    {
        if(!inputs.originalSelectedInventoryItem || inputs.originalSelectedInventoryItem->first!=index)
            throw std::runtime_error("Private FP selected inventory source lost its exact held record.");
        return inputs.originalSelectedInventoryItem->second;
    }
    bool WaterBlocksWeapons() const {return PlayerWaterBlocksWeapons();} // Explicit original remaining public gate.
};

template<class OriginalSources>
bool HasPlayerMeleeOriginalCpu(const OriginalSources& sources)
{
    return sources.State().playerEquipment.melee >= 0 && Item(sources.State().playerEquipment.melee).kind == ItemKind::Melee;
}

template<class OriginalSources>
bool HasPlayerRangedOriginalCpu(const OriginalSources& sources)
{
    return sources.State().playerEquipment.ranged >= 0 && Item(sources.State().playerEquipment.ranged).kind == ItemKind::Ranged;
}

template<class OriginalSources>
bool HasPlayerGrappleOriginalCpu(const OriginalSources& sources)
{
    return sources.State().playerEquipment.grapple >= 0 && Item(sources.State().playerEquipment.grapple).kind == ItemKind::Grapple;
}

template<class OriginalSources>
bool IsValidInventorySlotIndexOriginalCpu(const OriginalSources& sources, int slotIndex)
{
    return slotIndex >= 0 && slotIndex < static_cast<int>(sources.InventoryCount());
}

template<class OriginalSources>
const HeldItemSlot& CurrentHeldItemSlotConstOriginalCpu(const OriginalSources& sources)
{
    return sources.State().heldItemSlots[static_cast<size_t>(std::clamp(sources.State().heldItemSlot, 0, PlayerHeldItemSlotCountOriginalCpu(sources.State(),sources.NavalTestActive()) - 1))];
}

template<class OriginalSources>
int HeldItemIndexOriginalCpu(const OriginalSources& sources, const HeldItemSlot& slot)
{
    if (slot.kind == HeldItemSlotKind::EquippedItem)
    {
        return IsValidItemIndex(slot.index) ? slot.index : -1;
    }
    if (slot.kind != HeldItemSlotKind::InventoryItem || !IsValidInventorySlotIndexOriginalCpu(sources, slot.index))
    {
        return -1;
    }
    const int itemIndex = sources.InventoryItem(static_cast<size_t>(slot.index));
    return IsValidItemIndex(itemIndex) ? itemIndex : -1;
}

// Keep the generic source contract above for sparse/private sources. This
// overload must precede dependent callers so default sources use the core.
inline int HeldItemIndexOriginalCpu(const PlayerHeldSelectionDefaultSourcesCpu& sources, const HeldItemSlot& slot)
{
    return PirateHeldSelection::ResolveItemIndex(slot, {
        sources.State().inventory.data(),
        sources.State().inventoryContainer.data(),
        sources.InventoryCount(),
        kItems.size(),
        kInventoryContainerShipChest});
}

template<class OriginalSources>
ItemKind HeldInventoryItemKindOriginalCpu(const OriginalSources& sources, const HeldItemSlot& slot)
{
    const int itemIndex = HeldItemIndexOriginalCpu(sources, slot);
    return itemIndex >= 0 ? Item(itemIndex).kind : ItemKind::TradeGood;
}

template<class OriginalSources>
bool IsPlayerHoldingMeleeWeaponOriginalCpu(const OriginalSources& sources)
{
    return !sources.WaterBlocksWeapons() && HasPlayerMeleeOriginalCpu(sources) && HeldInventoryItemKindOriginalCpu(sources, CurrentHeldItemSlotConstOriginalCpu(sources)) == ItemKind::Melee;
}

template<class OriginalSources>
bool IsPlayerHoldingRangedWeaponOriginalCpu(const OriginalSources& sources)
{
    return !sources.WaterBlocksWeapons() && HasPlayerRangedOriginalCpu(sources) && HeldInventoryItemKindOriginalCpu(sources, CurrentHeldItemSlotConstOriginalCpu(sources)) == ItemKind::Ranged;
}

template<class OriginalSources>
bool IsPlayerHoldingGrappleOriginalCpu(const OriginalSources& sources)
{
    return !sources.WaterBlocksWeapons() && HasPlayerGrappleOriginalCpu(sources) && HeldInventoryItemKindOriginalCpu(sources, CurrentHeldItemSlotConstOriginalCpu(sources)) == ItemKind::Grapple;
}
