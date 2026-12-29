#pragma once

// Normal encounters own these transients; diagnostic setup and durable reward
// accounting remain separate. Phase changes must never recreate the actors.
bool g_formalNavalGuardsSpawned = false;
uint32_t g_formalNavalEncounterId = 0;

PirateProgression::EncounterResolved CurrentFormalNavalOutcome(PirateProgression::EncounterOutcome outcome)
{
    PirateProgression::EncounterResolved event;
    event.voyage = g_game.progression.id;
    event.encounter = g_formalNavalEncounterId;
    event.place.worldSeed = g_game.worldSeed; // At sea: island/site remain zero.
    event.outcome = outcome;
    event.temporarySession = g_navalTestActive || PirateControlledCreature::Active() || g_directGameplaySession || g_townGameplayTestActive ||
        g_townVisualLab.enabled || g_game.scene == SceneKind::ActionArena;
    return event;
}

void ClearFormalNavalSession()
{
    ExitPlayerCannon(false);
    CancelCabinMenuForTransition();
    g_navalVoyageActive = false;
    g_formalNavalGuardsSpawned = false;
    g_formalNavalEncounterId = 0;
    g_navalCrewTasks = {};
    g_navalCrewDefenders = {};
    g_navalGuardShips = {};
    g_navalGuardPoints = {};
    g_navalDeckNodes.clear();
    for (auto& tree : g_navalDeckPathTrees) { tree.start = -1; tree.parent.clear(); }
    g_navalDeckPathTreeNext = 0;
    g_navalDeckNavigationStorage={};
    g_navalDeckNavigationShip=0;
    g_navalRepairStatus = NavalRepairStatus::Idle;
    g_navalRepairDispatchTimer = g_navalHelmDispatchTimer = 0.0f;
    ResetNavalDirector();
    g_game.playerClimbingShipLadder = false;
    g_game.playerBoardShipTarget = -1;
}

void EnsureFormalNavalCombatActors()
{
    if (!g_navalVoyageActive || g_navalTestActive || g_formalNavalGuardsSpawned ||
        !NavalRuntimeBattlePhase()) return;
    // A peaceful sighting must not silently acquire hostile deck actors.
    SpawnNavalDeckGuards();
    g_formalNavalGuardsSpawned = true;
}

void BeginFormalNavalSession()
{
    if (g_navalTestActive || g_navalVoyageActive || !IsShipBattleActive()) return;
    CancelCabinMenuForTransition();
    ClearFormalNavalSession();
    g_navalVoyageActive = true;
    // All producers preview the next serial for seed generation; only actual
    // session creation consumes it. Zero remains an invalid event identity.
    if (++g_game.seaEncounter.encounterSerial == 0) ++g_game.seaEncounter.encounterSerial;
    g_formalNavalEncounterId = g_game.seaEncounter.encounterSerial;
    SpawnShipBattleCrew();
    AddWorldShipDeckColliders();
    ResetNavalCrewTasks(true);
    for (FootUnit& unit : g_game.footUnits)
    {
        if (unit.team != UnitTeam::Ally || unit.crewIndex < 0 || unit.crewIndex >= ActiveCrewCount()) continue;
        // Reset already selected an actual walkable support layer.
        PublishNavalActorPose(unit);
        g_game.deckCrewPositions[static_cast<size_t>(unit.crewIndex)] = unit.navalDeckLocal;
    }
    UpdateNavalCaptainLocation();
    EnsureFormalNavalCombatActors();
}

bool CanCompleteFormalNavalSession()
{
    if (!g_navalVoyageActive) return true;
    return g_game.ship.hull > 0 && g_game.playerHealth > 0 &&
        !g_navalBoarding.active && !g_game.playerGrappleFiring &&
        !g_game.playerGrappleRetracting && !HasUnresolvedCrewCasualties() &&
        g_navalConnection.phase == NavalConnectionPhase::None && NavalConnectionCanCastOff();
}

void BeginFormalNavalReturn()
{
    // Securing one helm cannot defeat a second active vessel or live boarders.
    if (HasShipBattleEnemyShipThreats() || HasShipBattleEnemiesAlive() ||
        g_game.ship.hull <= 0 || g_game.playerHealth <= 0) return;
    g_game.shipBattlePhase = ShipBattlePhase::VictoryChoice;
    g_game.shipBattleWon = true;
    for (ShipBattleEnemyShip& enemy : g_game.enemyShips)
    {
        if (!enemy.active || IsShipBattleEnemySinking(enemy)) continue;
        enemy.surrendered = true;
        enemy.worldVelocity = enemy.velocity = {};
        enemy.angularVelocity = 0.0f;
        enemy.reload = 999.0f;
        enemy.grappleLocked = false;
        enemy.grappleTimer = 0.0f;
    }
    for (FootUnit& unit : g_game.footUnits)
        if (unit.team == UnitTeam::Enemy) unit.hostile = false;
    g_navalCommand.focusTarget = g_navalCommand.approachTarget = -1;
    g_navalCommand.intent = NavalSailingIntent::Withdraw;
    g_navalCommand.pickupWaiting = false;
    g_navalCommand.withdrawalYaw = g_game.shipYaw;
    g_navalConnection.releaseRequested = false;
    LogMessage(L"Victory. Return aboard and cast off before choosing the spoils.");
}

void UpdateFormalNavalSession()
{
    if (!g_navalVoyageActive || g_navalTestActive || !IsShipBattleActive()) return;
    EnsureFormalNavalCombatActors();
    if (g_game.shipBattlePhase != ShipBattlePhase::VictoryChoice) return;
    UpdateNavalCaptainLocation();
    g_navalCommand.intent = NavalSailingIntent::Withdraw;
    const bool returned = NavalConnectionCanCastOff();
    g_navalConnection.releaseRequested = returned;
    if (!returned)
    {
        const int target = g_game.playerClimbingShipLadder ? g_game.playerBoardShipTarget - 1 :
            g_navalCaptainLocation.supportedShip - 1;
        if (target >= 0 && target < kMaxShipBattleEnemyShips &&
            (g_navalConnection.phase == NavalConnectionPhase::None || !NavalConnectionTargetValid()))
            StartNavalConnectionToShip(target);
    }
}
