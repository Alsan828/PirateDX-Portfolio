#pragma once
// COMPLETE original two CPU bodies with only typed source substitutions.
// The original DX11 wrappers retain their exact original global object/model
// sources. A private Naval Start scope uses the full independent original CPU
// ship projection and its actual completed station metadata instead.
namespace PirateShipDeckCollisionOriginal85eaCpu
{
template<class Backend>
void AddShipStationModelColliders(Backend& backend)
{
    for (const ShipStation& station : g_game.shipStations)
    {
        if (OwnShipIsWarship() && station.kind==ShipStationKind::Cannon) continue;
        if (station.area != g_game.shipArea ||
            !IsShipStationAvailableForCurrentHull(station))
        {
            continue;
        }
        AddSceneObjectColliders(backend.MakeStationObject(station));
    }
}

template<class Backend>
void RebuildShipDeckColliders(Backend& backend)
{
    ClearSceneCollision();
    const auto addShipObjects = [](const std::vector<Object>& shipObjects, ShipArea surfaceArea)
    {
        for (const Object& object : shipObjects)
        {
            const bool actionTestFloor =
                g_game.scene == SceneKind::ActionArena &&
                object.mesh.vertexBuffer.Get() == g_actionTestGroundMesh.vertexBuffer.Get() &&
                object.mesh.indexBuffer.Get() == g_actionTestGroundMesh.indexBuffer.Get();
            if (actionTestFloor)
            {
                // The arena floor is the walk plane, not a solid obstacle.
                // Registering its box as a horizontal obstacle traps the
                // captain inside it and makes all WASD movement resolve away.
                continue;
            }
            const bool shipSurface =
                false;
            if (shipSurface)
            {
                AddShipDeckObstacleColliders(object, false, surfaceArea);
            }
            else if (!shipSurface)
            {
                AddSceneObjectColliders(object);
            }
        }
    };
    addShipObjects(backend.ShipObjects(), ShipArea::Deck);
    if (g_game.scene == SceneKind::ActionArena)
    {
        // The arena borrows ShipDeck only for the established walk/combat
        // pipeline. Never leak authored ship station/model collision into it.
        return;
    }
    backend.AddShipStationModelColliders();
}
}
