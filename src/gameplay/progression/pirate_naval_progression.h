#pragma once
#include "pirate_progression_contract.h"

// Read-only provider. Progression owns saving, game-over and durable rewards.
// Until formal sighting can be closed transactionally, keep its old save
// exclusion explicit here rather than claiming a distant contact is saveable.
PirateProgression::NavalSafety CaptureNavalSaveSafety()
{
    PirateProgression::NavalSafety safety;
    const bool active = IsShipBattleActive();
    safety.engaged = active && (g_game.shipBattlePhase == ShipBattlePhase::Combat ||
        g_game.shipBattlePhase == ShipBattlePhase::Boarding);
    safety.threat = active && (g_game.shipBattlePhase == ShipBattlePhase::Sighting ||
        g_game.shipBattlePhase == ShipBattlePhase::Preparation ||
        g_game.shipBattlePhase == ShipBattlePhase::Pursuit);
    safety.connected = g_navalConnection.phase >= NavalConnectionPhase::Lines || g_game.grappleActive;
    safety.recoveringCrew = HasUnresolvedCrewCasualties();
    if (NavalRuntimeActive())
    {
        for (const FootUnit& unit : g_game.footUnits)
            if (unit.team == UnitTeam::Ally && unit.navalHomeShip == 0 &&
                unit.crewLifeState != CrewCombatLifeState::Dead &&
                (!NavalCrewOnHomeDeck(unit) || NavalActorRecovering(unit)))
                safety.recoveringCrew = true;
    }
    safety.settlingOutcome = active &&
        (g_game.shipBattlePhase == ShipBattlePhase::VictoryChoice || g_game.shipBattleScuttling);
    return safety;
}
