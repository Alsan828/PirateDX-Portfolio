#pragma once

// Purchases and quest rewards share the installed ShipStation as the sole
// ownership record. Progression owns payment/reward idempotency, never this API.
enum class NavalCannonInstallResult { Ready, Installed, Unsafe, Full, NoClearMount };

XMFLOAT3 NavalPlayerCannonMount(int slot)
{
    const float side = slot % 2 == 0 ? -1.0f : 1.0f;
    if (OwnShipIsWarship())
    {
        // Every enclosed-deck bore has a corresponding accessible deck work
        // post. Uniform spacing keeps the two interleaved gun decks from
        // asking crew to share nearly coincident standing points.
        static const std::array<XMFLOAT3, 38> posts = []()
        {
            std::array<XMFLOAT3, 38> result{};
            for (int index = 0; index < 38; ++index)
            {
                const float postSide = index % 2 == 0 ? -1.0f : 1.0f;
                // Keep controls forward of the stern castle (-8.10) and its
                // stairs (-8.05), all on the open main deck.
                const float z = (-7.6f + static_cast<float>(index / 2) * (15.2f / 18.0f)) * kFixedShipAssetScale;
                float x = std::max(0.0f, ShipHullDeckHalfWidthAtZ(ShipHullKind::Warship, z) - 0.32f * kFixedShipAssetScale);
                XMFLOAT3 post{postSide * x, 0, z};
                // Decks can narrow above the hull section. Resolve the actual
                // top surface instead of placing a control in mid-air.
                for (int attempt = 0; attempt < 24; ++attempt)
                {
                    post.x = postSide * x;
                    if (ShipHullLocalSupport(ShipHullKind::Warship, post, 5.8f * kFixedShipAssetScale, post.y)) break;
                    x = std::max(0.0f, x - 0.10f * kFixedShipAssetScale);
                }
                result[static_cast<size_t>(index)] = post;
            }
            return result;
        }();
        return posts[static_cast<size_t>(std::clamp(slot, 0, 37))];
    }
    XMFLOAT3 point = FixedShipPoint({side * 1.65f, 1.6f, static_cast<float>(slot / 2) * 1.5f});
    FixedShipLocalSupport(point, 2.0f * kFixedShipAssetScale, point.y);
    return point;
}

// Save reader can validate a candidate state without consulting live ownership.
// Reject relocated/rotated guns; these are the authored mounts, not free builds.
int NavalCannonStationSlot(const ShipStation& station)
{
    if (station.kind != ShipStationKind::Cannon || station.area != ShipArea::Deck || !station.builtIn ||
        !std::isfinite(station.position.x) || !std::isfinite(station.position.y) ||
        !std::isfinite(station.position.z) || !std::isfinite(station.yaw)) return -1;
    for (int slot = 0; slot < ShipCannonSlotLimit(); ++slot)
    {
        const XMFLOAT3 point = NavalPlayerCannonMount(slot);
        const float yaw = (slot % 2 == 0 ? -1.0f : 1.0f) * XM_PIDIV2;
        if (Length2D(point, station.position) < 0.001f && std::abs(point.y - station.position.y) < 0.001f &&
            std::abs(WrapAngle(station.yaw - yaw)) < 0.001f) return slot;
    }
    return -1;
}

NavalCannonInstallResult FindAvailableNavalCannonMount(int& slot)
{
    slot = -1;
    if (g_game.flow != GameFlow::Playing || g_game.ship.hull <= 0 || g_game.playerHealth <= 0 ||
        IsShipBattleActive() || HasActiveCombatThreat() || HasUnresolvedCrewCasualties() ||
        g_navalConnection.phase != NavalConnectionPhase::None || g_game.grappleActive)
        return NavalCannonInstallResult::Unsafe;
    if (MountedCannonCount() >= ShipCannonSlotLimit()) return NavalCannonInstallResult::Full;
    for (int i = 0; i < ShipCannonSlotLimit(); ++i)
    {
        const XMFLOAT3 point = NavalPlayerCannonMount(i);
        const bool occupied = std::any_of(g_game.shipStations.begin(), g_game.shipStations.end(),
            [&point, i](const ShipStation& station)
            {
                // Adjacent authored guns are intentionally closer than the
                // loose furniture clearance; each consumes only its own seat.
                const int cannonSlot = NavalCannonStationSlot(station);
                if (cannonSlot >= 0) return cannonSlot == i;
                return station.area == ShipArea::Deck && Length2D(point, station.position) < 1.25f;
            });
        if (!occupied) { slot = i; return NavalCannonInstallResult::Ready; }
    }
    return NavalCannonInstallResult::NoClearMount;
}

NavalCannonInstallResult CanInstallNavalCannon()
{
    int slot = -1;
    return FindAvailableNavalCannonMount(slot);
}

NavalCannonInstallResult TryInstallNavalCannon()
{
    int slot = -1;
    const auto result = FindAvailableNavalCannonMount(slot);
    if (result != NavalCannonInstallResult::Ready) return result;
    const float side = slot % 2 == 0 ? -1.0f : 1.0f;
    // Allocate the stable ID only when the station was actually inserted.
    ShipStation cannon;
    cannon.kind = ShipStationKind::Cannon;
    cannon.area = ShipArea::Deck;
    cannon.builtIn = true;
    cannon.position = NavalPlayerCannonMount(slot);
    cannon.yaw = side * XM_PIDIV2;
    cannon.stableId = g_game.nextShipStationId;
    g_game.shipStations.push_back(cannon);
    ++g_game.nextShipStationId;
    RefreshMountedCannons();
    g_game.shipPhysics.signature = 0;
    AddWorldShipDeckColliders();
    // Keep loaded island collisions when a town shop installs the weapon.
    if (g_game.scene == SceneKind::ShipDeck) RebuildShipDeckColliders();
    return NavalCannonInstallResult::Installed;
}
