#pragma once
// Game TU only: both complete original battle-start bodies, in original order.
// Backend replaces only deck entry, the whole conditional pointer tail, and
// StartPending's original nested EnterShipBattle call. No native permission.
namespace PirateShipBattleStartOriginal85edCpu
{
template<class Backend>
void EnterShipBattle(Backend& backend, int pirateGridIndex)
{
    if (g_game.shipBattleActive) return;
    CancelCabinMenuForTransition();
    PirateGrid encounterPirate;
    PirateGrid* pirateRecord = nullptr;
    if (pirateGridIndex >= 0 && pirateGridIndex < static_cast<int>(g_game.pirateGrids.size()))
    {
        pirateRecord = &g_game.pirateGrids[static_cast<size_t>(pirateGridIndex)];
    }
    else
    {
        encounterPirate.tier = std::clamp(g_game.seaEncounter.pending.tier, 1, 4);
        encounterPirate.seed = g_game.seaEncounter.pending.seed;
        pirateRecord = &encounterPirate;
        pirateGridIndex = -1;
    }
    PirateGrid& pirate = *pirateRecord;
    if (pirateGridIndex >= 0)
    {
        // Grid contacts are ordinary pirates, never the previous named event.
        g_game.seaEncounter.pending = {};
        g_game.seaEncounter.pending.seed = pirate.seed;
        g_game.seaEncounter.pending.tier = pirate.tier;
        g_game.seaEncounter.pending.faction = ShipEncounterFaction::Pirate;
    }
    if (pirate.defeated)
    {
        backend.EnterDeckWalk();
        return;
    }

    g_game.shipBattleScuttling = false;
    g_game.shipBattleScuttleMessage.clear();
    g_game.shopOpen = false;
    g_game.inventoryOpen = false;

    g_game.shipBattleActive = true;
    g_game.navalHudHidden = false;
    g_game.shipBattlePhase = ShipBattlePhase::Combat;
    g_game.activePirateGridIndex = pirateGridIndex;
    g_game.enemyShipTier = std::clamp(pirate.tier, 1, 4);
    const BroadsideSide assaultSide = (pirate.seed & 1u) == 0u ? BroadsideSide::Port : BroadsideSide::Starboard;
    const bool highTierSupport = g_game.enemyShipTier >= 3 && ((pirate.seed >> 3) & 3u) != 0u;
    const bool bossTierSupport = g_game.enemyShipTier >= 4;
    const int desiredEnemyShips = (highTierSupport || bossTierSupport) ? 2 : 1;
    g_game.enemyShips = {};
    g_game.enemyShipCount = std::clamp(desiredEnemyShips, 1, kMaxShipBattleEnemyShips);
    g_game.boardingEnemyShipIndex = 0;
    g_game.enemyShips[0] = MakeShipBattleEnemyShip(g_game.enemyShipTier, EnemyShipRole::Assault, assaultSide, 0, pirate.seed);
    if (g_game.enemyShipCount > 1)
    {
        const BroadsideSide supportSide = assaultSide == BroadsideSide::Port ? BroadsideSide::Starboard : BroadsideSide::Port;
        g_game.enemyShips[1] = MakeShipBattleEnemyShip(std::max(1, g_game.enemyShipTier - 1), EnemyShipRole::Support, supportSide, 1, pirate.seed ^ 0x5A17u);
    }
    if (pirateGridIndex >= 0)
    {
        // Promote the visible world contact in place, rather than replacing it
        // with a new ship at a fixed offset from the player's bow.
        const XMFLOAT3 contact = PirateGridWorldPosition(pirate);
        for (int i = 0; i < g_game.enemyShipCount; ++i)
        {
            ShipBattleEnemyShip& enemy = g_game.enemyShips[static_cast<size_t>(i)];
            enemy.worldPosition = ShipLocalToWorld({static_cast<float>(i) * 18.0f, 0.0f, 0.0f}, contact, g_game.shipYaw);
            enemy.yaw = std::atan2(g_game.shipPosition.x - enemy.worldPosition.x, g_game.shipPosition.z - enemy.worldPosition.z);
            enemy.position = ShipVisualWorldToLocal(enemy.worldPosition, g_game.shipPosition, g_game.shipYaw);
        }
    }
    SyncPrimaryEnemyShipFields();
    g_game.shipBattleTimer = 0.0f;
    g_game.shipBattleEscapeTimer = 0.0f;
    g_game.selectedBroadsideSide = assaultSide;
    g_game.selectedCannonAmmo = CannonAmmoKind::Round;
    g_game.cannonCommandCooldown = 0.0f;
    g_game.shipBattleBoardersSpawned = false;
    g_game.shipBattleWon = false;
    g_game.shipBattleLost = false;
    g_game.scene = SceneKind::WorldMap;
    g_game.mode = PlayerMode::ShipSteering;
    g_game.shipArea = ShipArea::Deck;
    g_game.firstPerson = false;
    g_game.landedIslandIndex = -1;
    g_game.projectiles.clear();
    g_game.navalCannonDischarges.clear();
    g_game.footUnits.clear();
    g_game.footShots.clear();
    g_game.scenePickups.clear();
    g_game.lootContainers.clear();
    g_game.lootContainerOpen = false;
    g_game.activeLootContainer = -1;
    g_game.sceneRecruits.clear();
    g_game.deckHazards.clear();
    g_game.shipBattleFirePressure = 0.0f;
    g_game.shipBattleArrowWarning = 0.0f;
    g_game.grappleActive = false;
    g_game.grappleCooldown = 0.0f;
    g_game.grappleTimer = 0.0f;
    g_game.grappleDuration = 0.0f;
    g_game.playerGrappleActive = false;
    g_game.playerGrappleFiring = false;
    g_game.playerGrappleRetracting = false;
    g_game.playerGrappleCooldownFlashTimer = 0.0f;
    g_game.playerGrappleTargetUnit = -1;
    g_game.playerGrappleHitUnit = -1;
    g_game.playerGrappleHasAnchor = false;
    g_game.playerGrappleAutoAnchor = false;
    g_game.playerGrappleHoldRequired = false;
    g_game.playerGrapplePullsTarget = false;
    g_game.effects.clear();
    g_game.explosions.clear();
    g_game.explosionParticles.clear();
    ResetRebuiltShipWake();
    g_game.damageNumbers.clear();
    g_game.shipBattleFeedback = {};
    g_game.captainLocal = ShipHelmLocalPosition();
    g_game.captainPosition = CaptainWorldPositionFromShipLocal();
    g_game.captainY = g_game.captainPosition.y;
    g_game.jumpVelocity = 0.0f;
    g_game.camera.pitch = std::min(g_game.camera.pitch, -0.08f);
    if (g_navalTestActive) SpawnShipBattleCrew();
    else if (pirateGridIndex >= 0) BeginFormalNavalSession();
    backend.CaptureBattlePointer();
    LogMessage(g_game.enemyShipCount > 1 ? L"Two pirate ships sighted. Watch both broadsides." : L"Pirate ship sighted. Maneuver to evade or board.");
}

template<class Backend>
void StartPendingShipEncounter(Backend& backend, ShipBattlePhase phase)
{
    if (g_game.shipBattleActive) return; // Creation only; transitions use AdvanceShipEncounterPhase.
    ShipEncounterSpec spec = g_game.seaEncounter.pending;
    spec.tier = std::clamp(spec.tier, 1, 4);
    spec.enemyCount = std::clamp(spec.enemyCount, 1, kMaxShipBattleEnemyShips);

    backend.EnterShipBattle(-1);
    g_game.shipBattlePhase = phase;
    g_game.enemyShipCount = spec.enemyCount;
    if (spec.enemyCount > 1 && !g_game.enemyShips[1].active)
    {
        const BroadsideSide firstSide = g_game.enemyShips[0].side;
        const BroadsideSide supportSide = firstSide == BroadsideSide::Port ? BroadsideSide::Starboard : BroadsideSide::Port;
        g_game.enemyShips[1] = MakeShipBattleEnemyShip(std::max(1, spec.tier - 1), EnemyShipRole::Support, supportSide, 1, spec.seed ^ 0x5A17u);
    }
    for (int i = spec.enemyCount; i < kMaxShipBattleEnemyShips; ++i)
    {
        g_game.enemyShips[static_cast<size_t>(i)] = {};
    }
    for (int i = 0; i < spec.enemyCount; ++i)
    {
        ShipBattleEnemyShip& enemy = g_game.enemyShips[static_cast<size_t>(i)];
        enemy.faction = spec.faction;
        if(PiratePrologue::Active() && PiratePrologue::Stage()>=6 && spec.seed==0x731du)
            enemy.hullKind=ShipHullKind::Warship;
        enemy.namedCaptain = spec.namedCaptainIndex >= 0 && i == 0;
        enemy.tactic = enemy.namedCaptain
            ? EnemyShipTactic::Gunner
            : (spec.seed >> (i * 3) & 1u ? EnemyShipTactic::Raider : EnemyShipTactic::Rusher);
        enemy.maxRigging = 70.0f + static_cast<float>(enemy.tier) * 30.0f;
        enemy.rigging = enemy.maxRigging;
        enemy.morale = 1.0f;
        const float distanceScale = spec.openingDistance / std::max(34.0f, ShipBattleEnemyDistance(enemy));
        enemy.position.x *= distanceScale;
        enemy.position.z *= distanceScale;
        enemy.worldPosition = ShipLocalToWorld(enemy.position, g_game.shipPosition, g_game.shipYaw);
        enemy.worldPosition.y = 0.0f;
        enemy.position = ShipVisualWorldToLocal(enemy.worldPosition, g_game.shipPosition, g_game.shipYaw);
        enemy.yaw = g_game.shipYaw + (enemy.side == BroadsideSide::Port ? XM_PIDIV2 : -XM_PIDIV2);
    }
    SyncPrimaryEnemyShipFields();
    g_game.seaEncounter.choiceOpen = false;
    g_game.seaEncounter.escapeHoldTimer = 0.0f;
    g_game.enemyHelmSecured = false;
    g_game.fireDoctrine = FireDoctrine::Balanced;
    // A world encounter inherits the voyage's damage and loading state.
    // Only constructing an isolated diagnostic preset grants a fresh reset.
    if (g_navalTestActive)
    {
        g_game.portBroadside = {};
        g_game.starboardBroadside = {};
        g_game.playerRigging = g_game.playerMaxRigging;
        g_game.playerFlooding = 0.0f;
    }
    BeginFormalNavalSession();
}
}
