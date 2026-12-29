#pragma once
#include "pirate_ship_storm_rig_dx11.h"

namespace ShipStormRig
{
// Called once during the ShipDeck rebuild, before any main/shadow/caster
// traversal. It publishes only visual wind state; it never rewrites the base
// objects' transforms or the WorldMap producer's separately posed copies.
inline void RefreshLocalShip(float fill,float open)
{
    if(g_game.scene!=SceneKind::ShipDeck)return;
    const XMFLOAT3 velocity{g_game.shipVelocity.x,0,g_game.shipVelocity.y};
    // This local scene draws the ship in its fixed deck coordinate system.
    // Convert the world wind by ship heading without adding the WorldMap's
    // visual bob/roll transform to the established stationary deck geometry.
    const auto heading=XMMatrixRotationY(g_game.shipYaw);
    const auto wind=Resolve(g_game.shipPosition,velocity,heading,open,fill,.314159f);
    for(auto& object:g_shipDeckObjects)object.mesh.stormRig=wind;
}
} // namespace ShipStormRig
