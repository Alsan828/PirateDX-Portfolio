#pragma once

// Shared prerequisite for directed crew locomotion. False means that a caller
// may ask its own route/occupation owner for movement; it never grants cabin or
// naval-job ownership by itself. FootUnit remains authoritative during combat.
bool NavalCrewMotionInterrupted(const FootUnit& unit)
{
    if (unit.team != UnitTeam::Ally || unit.crewIndex < 0 || unit.crewIndex >= ActiveCrewCount() ||
        !unit.alive || unit.health <= 0 || unit.crewLifeState != CrewCombatLifeState::Active)
        return true;
    if (g_game.crewMembers[static_cast<size_t>(unit.crewIndex)].needsTownRecovery)
        return true;
    // statusTimer is hard control; slow/reload timers alone do not own motion.
    if (!(unit.combatHitStopTimer <= 0.0f && unit.hitReactionTimer <= 0.0f &&
        unit.staggerTimer <= 0.0f && unit.statusTimer <= 0.0f && unit.meleeAnim <= 0.0f &&
        unit.rangedAnim <= 0.0f && unit.windupTimer <= 0.0f)) return true;
    return unit.followGrappleActive || unit.navalGangwayCrossing || NavalActorRecovering(unit) ||
        unit.specialState != 0 ||
        !(std::hypot(unit.knockbackVelocity.x, unit.knockbackVelocity.z) < 0.10f);
}
