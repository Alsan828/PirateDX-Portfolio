#pragma once

// Fatal crew damage is permanent. Only surviving actors return with the captain.
void FinalizeAllPermanentCrewDeaths();

bool CrewNeedsTownRecovery(const FootUnit& unit)
{
    return unit.team == UnitTeam::Ally && unit.crewIndex >= 0 && unit.crewIndex < ActiveCrewCount() &&
        g_game.crewMembers[static_cast<size_t>(unit.crewIndex)].needsTownRecovery;
}

void ReturnNavalRescuedActorAboard(FootUnit& unit)
{
    CrewMember& member = g_game.crewMembers[static_cast<size_t>(unit.crewIndex)];
    member.aboardShip = true;
    member.returningToShip = false;
    member.returnTimer = 0.0f;
    member.deckMoving = member.deckClimbingLadder = false;
    unit.navalHomeShip = unit.navalFrameShip = 0;
    unit.navalGangwayCrossing = false;
    unit.navalGangwayShip = -1;
    unit.navalBoardingDestination = -1;
    unit.navalBoardingAdmitted = false;
    unit.navalBoardingWaitReason = nullptr;
    unit.navalRecovery = NavalRecoveryPhase::None;
    unit.navalRecoveryTimer = 0.0f;
    unit.navalCarrierValid = false;
    unit.navalPath.clear();
    unit.followGrappleActive = unit.shipBattleBoarderGrappleActive = false;
    unit.knockbackVelocity = {};
    unit.moving = false;
    unit.navalDeckLocal = {0.0f, DeckGroundY(), 3.3f};
    FixedShipLocalSupport(unit.navalDeckLocal, unit.navalDeckLocal.y + 1.0f, unit.navalDeckLocal.y);
    g_game.deckCrewPositions[static_cast<size_t>(unit.crewIndex)] = unit.navalDeckLocal;
    g_game.deckCrewAreas[static_cast<size_t>(unit.crewIndex)] = ShipArea::Deck;
    unit.position = unit.navalDeckLocal;
    if (NavalRuntimeActive()) PublishNavalActorPose(unit);
    unit.commandPosition = unit.position;
}

bool StabilizeNavalCrewInjury(FootUnit&)
{
    return false; // Kept as a closed legacy boundary for retained static lab contracts.
}

// Called by progression AFTER persisting the captain's dropped bag, BEFORE
// EndShipBattleToMap clears the temporary scene. No victory or save mutation.
bool ResolveNavalCrewForRecovery()
{
    if (g_game.ship.hull <= 0) return false;
    FinalizeAllPermanentCrewDeaths();
    for (FootUnit& unit : g_game.footUnits)
    {
        if (unit.team != UnitTeam::Ally || unit.crewIndex < 0 || unit.crewIndex >= ActiveCrewCount()) continue;
        if (unit.crewLifeState != CrewCombatLifeState::Active || !unit.alive || unit.health <= 0) continue;
        {
            g_game.crewMembers[static_cast<size_t>(unit.crewIndex)].health = unit.health;
            ReturnNavalRescuedActorAboard(unit);
        }
    }
    g_game.playerCrewRescueTarget = -1;
    g_game.playerCrewRescueProgress = g_game.playerCrewRescueDuration = 0.0f;
    g_game.playerCrewRescueUsesBandage = false;
    return true;
}
