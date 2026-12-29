#pragma once
// Shared actual DropItemToWorld numerical recipe. This does not insert a live
// object, transfer inventory, admit native input or assert any GPU completion.
#include <DirectXMath.h>
#include <algorithm>
#include <cstdint>
#include <utility>

namespace PirateInventoryDropOriginalCpu
{
template<class Pickup,class Effect>
struct Recipe { Pickup pickup;Effect effect; };

template<class Pickup,class Effect,class Kind>
inline Recipe<Pickup,Effect> Build(int itemIndex,int charges,std::uint32_t affixes,
    const DirectX::XMFLOAT3& captain,const DirectX::XMFLOAT3& forward,Kind itemKind)
{
    Pickup pickup;
    pickup.kind = itemKind;
    pickup.itemIndex = itemIndex;
    pickup.charges = std::max(0, charges);
    pickup.affixes = affixes;
    pickup.position = {
        captain.x + forward.x * 1.15f,
        captain.y + 0.12f,
        captain.z + forward.z * 1.15f};
    pickup.pickupLockTimer = 1.05f;
    Effect effect{pickup.position, DirectX::XMFLOAT3{0.78f, 0.80f, 0.76f}, 0.0f, 0.36f, 0.90f};
    return {std::move(pickup),std::move(effect)};
}
} // namespace PirateInventoryDropOriginalCpu
