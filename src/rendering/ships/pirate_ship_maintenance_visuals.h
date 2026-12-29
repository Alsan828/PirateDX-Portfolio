#pragma once

void SetObjectWorldOverride(Object& object, const XMMATRIX& world);

inline void AddShipBreachVisuals(bool world)
{
    // Source-space insets follow the deck sheer / hull curvature. Their outline
    // is shared with the ship skin's color, reflection and shadow cutouts.
    static std::vector<RenderMesh> meshes;
    if (meshes.empty())
        meshes = LoadOwnShipFixtureAuthoredMeshesCpu(PirateRender::OwnShipAuthoredFixtureCpu::Breaches);
    const XMMATRIX shipWorld = ShipVisualWorldMatrix(g_game.shipPosition, g_game.shipYaw);
    const auto add = [&](int, std::size_t part, bool, const XMFLOAT3& position)
    {
        Object object;
        object.mesh = meshes[part];
        object=PirateRender::MaterializeOwnShipFixtureFullObjectCpu42(std::move(object),
            PirateRender::MakeOwnShipBreachPlacementCpu(position,kFixedShipAssetScale,world ? &shipWorld : nullptr));
        g_dynamicObjects.push_back(std::move(object));
    };
    static_assert(kHullDamageSpotCount==PirateRender::kOwnShipFixtureBreachCountCpu);
    PirateRender::EmitOwnShipBreachPartsCpu(meshes.size(),[&](std::size_t part)->const std::string& {
        return meshes[part].authoredSurface->sourceName;
    },ShipBreachVisible,ShipRepairNeeded,HullDamageSpotLocal,add);
}
