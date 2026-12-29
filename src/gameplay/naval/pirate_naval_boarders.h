#pragma once

ULONGLONG g_navalBoardingNextDiagnostic = 0;

// Both crews walk on their existing FootUnit. A single-file bridge has one
// admission at a time; waiting actors stand inside their own deck, not on the
// other crew's landing. No spawned copies, health changes or forced outcomes.
bool NavalBoardingActionInterrupted(const FootUnit& unit)
{
    return !unit.alive || unit.health <= 0 || unit.combatHitStopTimer > 0.0f ||
        unit.hitReactionTimer > 0.0f || unit.staggerTimer > 0.0f || unit.statusTimer > 0.0f ||
        unit.meleeAnim > 0.0f || unit.rangedAnim > 0.0f || unit.windupTimer > 0.0f ||
        unit.specialState != 0 || unit.followGrappleActive || NavalActorRecovering(unit) ||
        std::hypot(unit.knockbackVelocity.x, unit.knockbackVelocity.z) > 0.10f;
}

void NavalBoardingEvent(FootUnit& unit, const char* reason)
{
    if (unit.navalBoardingWaitReason == reason) return;
    unit.navalBoardingWaitReason = reason;
    char detail[256];
    std::snprintf(detail, sizeof(detail), "team=%d crew=%d frame=%d destination=%d bridge=%d progress=%.3f reason=%s",
        static_cast<int>(unit.team), unit.crewIndex, unit.navalFrameShip, unit.navalBoardingDestination,
        unit.navalGangwayShip, unit.navalGangwayProgress, reason);
    WriteRuntimeDiagnostic("boarding_actor", detail);
}

void CancelNavalBoardingOrder(FootUnit& unit)
{
    unit.navalBoardingDestination = -1;
    unit.navalBoardingAdmitted = false;
    unit.navalPath.clear();
    unit.navalRepathTimer = 0.0f;
}

bool NavalBoardingReturning()
{
    return g_navalCommand.intent == NavalSailingIntent::Withdraw || g_navalConnection.releaseRequested ||
        (g_navalTestActive ? g_navalTestStage != NavalTestStage::Battle :
            g_game.shipBattlePhase == ShipBattlePhase::VictoryChoice);
}

XMFLOAT3 NavalBoardingQueuePoint(bool enemyDeck)
{
    XMFLOAT3 point = NavalConnectionDeckPoint(enemyDeck);
    point.x -= (point.x < 0.0f ? -1.0f : 1.0f) * (2.0f * kCrewCapsuleRadius + 0.30f);
    const int ship=enemyDeck ? g_navalConnection.enemy+1 : 0;
    ShipHullLocalSupport(NavalShipHullKind(ship),point, point.y + kNavalCrewStepHeight, point.y);
    return point;
}

bool NavalBoardingLocalThreat(const FootUnit& unit)
{
    if (unit.team == UnitTeam::Enemy) return NavalRaiderHasLocalOpponent(unit);
    return NavalHomeDeckThreatened(unit);
}

void UpdateNavalBoardingOrders(float dt)
{
    (void)dt;
    if (!IsShipBattleActive() || (g_navalTestActive && g_navalTestFinished)) return;
    const ULONGLONG now = GetTickCount64();
    const bool diagnosticDue = g_navalTestActive && g_navalTestRunConfig.diagnostics &&
        now >= g_navalBoardingNextDiagnostic;
    if (diagnosticDue)
    {
        g_navalBoardingNextDiagnostic = now + 3000;
        int crossing = 0, assigned = 0, alliedAway = 0, enemyAboard = 0;
        for (const FootUnit& actor : g_game.footUnits)
        {
            if (!actor.alive || actor.health <= 0) continue;
            crossing += actor.navalGangwayCrossing;
            assigned += actor.navalBoardingDestination >= 0;
            alliedAway += actor.team == UnitTeam::Ally && actor.navalFrameShip > 0;
            enemyAboard += actor.team == UnitTeam::Enemy && actor.navalFrameShip == 0;
        }
        char detail[320];
        std::snprintf(detail, sizeof(detail),
            "phase=%d target=%d order=%d control=%d crossing=%d assigned=%d alliedAway=%d enemyAboard=%d return=%d captainFrame=%d",
            static_cast<int>(g_navalConnection.phase), g_navalConnection.enemy, static_cast<int>(g_navalCommand.intent),
            static_cast<int>(g_navalControl.status), crossing, assigned, alliedAway, enemyAboard,
            NavalBoardingReturning(), g_navalCaptainLocation.supportedShip);
        WriteRuntimeDiagnostic("boarding_status", detail);
    }
    for (FootUnit& unit : g_game.footUnits)
    {
        if (unit.navalGangwayCrossing) continue;
        if (unit.navalBoardingDestination >= 0 &&
            (!NavalActorAttached(unit) || !unit.alive || unit.health <= 0 ||
             (unit.team == UnitTeam::Ally && unit.crewLifeState != CrewCombatLifeState::Active) ||
             NavalBoardingLocalThreat(unit))) CancelNavalBoardingOrder(unit);
        // Returning survivors keep their home identity even on an enemy deck.
        if (NavalBoardingReturning() && unit.team == UnitTeam::Ally && unit.alive && unit.health > 0 &&
            NavalActorAttached(unit) && unit.navalFrameShip > 0 && !NavalBoardingLocalThreat(unit))
        {
            if (g_navalConnection.phase == NavalConnectionPhase::None)
                StartNavalConnectionToShip(unit.navalFrameShip - 1);
            if (g_navalConnection.enemy + 1 == unit.navalFrameShip)
                unit.navalBoardingDestination = 0;
        }
        else if (NavalBoardingReturning() && unit.navalBoardingDestination >= 0 &&
            (unit.team == UnitTeam::Enemy || unit.navalBoardingDestination > 0))
            CancelNavalBoardingOrder(unit);
    }
    if (!NavalGangwayOpen()) return;
    const int enemyFrame = g_navalConnection.enemy + 1;
    const bool returning = NavalBoardingReturning();
    // Formal sightings/preparation must not send a crew onto a peaceful ship
    // before the existing encounter transition has enabled deck combat.
    if (!returning && !NavalRuntimeBattlePhase()) return;
    int allyAway = 0;
    bool allyAssigned = false, enemyAssigned = false;
    for (const FootUnit& unit : g_game.footUnits)
    {
        if (!unit.alive || unit.health <= 0) continue;
        if (unit.team == UnitTeam::Ally)
        {
            allyAssigned |= unit.navalBoardingDestination >= 0 || unit.navalGangwayCrossing;
            allyAway += unit.navalFrameShip > 0 || unit.navalGangwayCrossing;
        }
        else if (unit.team == UnitTeam::Enemy)
            enemyAssigned |= unit.navalBoardingDestination >= 0 || unit.navalGangwayCrossing;
    }
    const auto assign = [&](UnitTeam team, int source, int destination)
    {
        NavalDeckNavigationScope navigation(source);
        FootUnit* best = nullptr;
        float nearest = 1e30f;
        int available = 0, interrupted = 0, threatened = 0, reserved = 0, noRoute = 0;
        const XMFLOAT3 queue = NavalBoardingQueuePoint(source > 0);
        for (FootUnit& unit : g_game.footUnits)
        {
            if (unit.team != team || unit.navalFrameShip != source || !NavalActorAttached(unit) ||
                unit.navalBoardingDestination >= 0 || unit.navalWindMage) continue;
            ++available;
            if (NavalBoardingActionInterrupted(unit)) { ++interrupted; continue; }
            if (NavalBoardingLocalThreat(unit)) { ++threatened; continue; }
            if (team == UnitTeam::Enemy && !unit.hostile) continue;
            if (team == UnitTeam::Ally)
            {
                if (unit.crewIndex < 0 || unit.crewIndex >= ActiveCrewCount() ||
                    unit.crewLifeState != CrewCombatLifeState::Active) continue;
                const auto& task = g_navalCrewTasks[static_cast<size_t>(unit.crewIndex)];
                if (task.helm || task.boarding || task.repairSpot >= 0) { ++reserved; continue; }
            }
            NavalCrewTask route;
            route.target = queue;
            if (!NavalDeckWalkable(route.target) || !PlanNavalCrewPath(route, unit.navalDeckLocal)) { ++noRoute; continue; }
            const float distance = Length2D(unit.navalDeckLocal, queue);
            if (distance < nearest) { best = &unit; nearest = distance; }
        }
        if (best)
        {
            best->navalBoardingDestination = destination;
            best->navalBoardingAdmitted = false;
            best->navalPath.clear(); best->navalRepathTimer = 0.0f;
            NavalBoardingEvent(*best, "assigned");
        }
        else if (diagnosticDue)
        {
            char detail[256];
            std::snprintf(detail, sizeof(detail), "team=%d source=%d candidates=%d interrupted=%d threatened=%d reserved=%d noRoute=%d",
                static_cast<int>(team), source, available, interrupted, threatened, reserved, noRoute);
            WriteRuntimeDiagnostic("boarding_dispatch_wait", detail);
        }
    };
    if (!returning && !g_game.enemyShips[static_cast<size_t>(g_navalConnection.enemy)].surrendered)
    {
        if (!enemyAssigned) assign(UnitTeam::Enemy, enemyFrame, 0);
        if (!allyAssigned && allyAway < (g_navalCommand.intent == NavalSailingIntent::Board ? std::max(0, ActiveCrewCount() - 2) : 2) &&
            (g_navalCommand.intent == NavalSailingIntent::Board || g_navalCommand.intent == NavalSailingIntent::Autonomous))
            assign(UnitTeam::Ally, 0, enemyFrame);
    }
}

bool UpdateNavalBoardingMovement(FootUnit& unit, int index, float dt, bool interruptedBeforeClocks)
{
    (void)index;
    if (!unit.navalGangwayCrossing && unit.navalBoardingDestination < 0) return false;
    if (unit.navalGangwayCrossing)
    {
        unit.moving = false;
        if (!NavalCrossingStillSupported(unit) || std::hypot(unit.knockbackVelocity.x, unit.knockbackVelocity.z) > 0.35f)
        { NavalBoardingEvent(unit, "bridge_lost_or_knockback"); DetachNavalActorToWater(unit); return true; }
        if (interruptedBeforeClocks || NavalBoardingActionInterrupted(unit))
        { NavalBoardingEvent(unit, "crossing_reaction"); return false; }
        XMFLOAT3 a,b; NavalConnectionEnds(a,b);
        const bool toEnemy = unit.navalBoardingDestination > 0;
        const float step = dt * kCharacterGroundMoveScale * (unit.slowTimer > 0.0f ? 0.55f : 1.1f) /
            std::max(0.01f, Length2D(a,b));
        const float progress = std::clamp(unit.navalGangwayProgress + (toEnemy ? step : -step), 0.0f, 1.0f);
        const XMFLOAT3 next = NavalGangwayPoint(progress, unit.navalGangwayLateral);
        if (NavalRaiderStepOccupied(unit, next)) { NavalBoardingEvent(unit, "landing_or_bridge_occupied"); return true; }
        const float moved = Length2D(unit.position, next);
        unit.navalGangwayProgress = progress;
        CarryNavalGangwayActor(unit);
        unit.moving = moved > 0.001f; unit.moveAnim += moved * 8.0f;
        if (toEnemy ? progress >= 1.0f : progress <= 0.0f)
        {
            unit.navalGangwayCrossing = false;
            unit.navalFrameShip = unit.navalBoardingDestination;
            NavalDeckNavigationScope navigation(unit.navalFrameShip);
            unit.navalDeckLocal = NavalConnectionDeckPoint(toEnemy);
            ShipHullLocalSupport(NavalShipHullKind(unit.navalFrameShip),unit.navalDeckLocal,
                unit.navalDeckLocal.y + 0.17f, unit.navalDeckLocal.y);
            unit.navalDeckYaw = unit.yaw - NavalActorShipYaw(unit);
            unit.navalGuardPost = NavalBoardingQueuePoint(toEnemy);
            // Idle arrivals use separate deck destinations, not the shared bridge mouth.
            XMFLOAT3 landingPost = unit.navalGuardPost;
            landingPost.x *= 0.35f;
            landingPost.z += (index % 2 ? 1.0f : -1.0f) * (1.1f + 0.45f * static_cast<float>(index % 3));
            if (NavalDeckWalkable(landingPost)) unit.navalGuardPost = landingPost;
            PublishNavalActorPose(unit);
            NavalBoardingEvent(unit, "landed");
            g_navalConnection.boardEnemyNext = unit.team != UnitTeam::Enemy;
            CancelNavalBoardingOrder(unit);
            unit.navalGangwayShip = -1;
        }
        else NavalBoardingEvent(unit, "crossing");
        return true;
    }
    if (!NavalActorAttached(unit)) { CancelNavalBoardingOrder(unit); return false; }
    if (interruptedBeforeClocks || NavalBoardingActionInterrupted(unit) || NavalBoardingLocalThreat(unit))
    { NavalBoardingEvent(unit, "yield_to_combat"); CancelNavalBoardingOrder(unit); return false; }
    if (!NavalGangwayOpen()) { unit.moving = false; NavalBoardingEvent(unit, "waiting_for_open_bridge"); return true; }
    const int enemyFrame = g_navalConnection.enemy + 1;
    if ((unit.navalFrameShip != 0 && unit.navalFrameShip != enemyFrame) ||
        (unit.navalBoardingDestination != 0 && unit.navalBoardingDestination != enemyFrame))
    { CancelNavalBoardingOrder(unit); return false; }
    const bool enemyDeck = unit.navalFrameShip > 0;
    bool busy = false, oppositeWaiting = false;
    for (const FootUnit& other : g_game.footUnits)
    {
        if (&other == &unit || !other.alive || other.health <= 0) continue;
        busy |= other.navalGangwayCrossing || other.navalBoardingAdmitted;
        oppositeWaiting |= other.team != unit.team && other.navalBoardingDestination >= 0;
    }
    const XMFLOAT3 queue = NavalBoardingQueuePoint(enemyDeck);
    if (!unit.navalBoardingAdmitted)
    {
        if (Length2D(unit.navalDeckLocal, queue) > 0.04f)
        {
            MoveNavalGuardOnDeck(unit, NavalTransformPoint(queue, NavalActorShipMatrix(unit)), 1.1f, dt);
            NavalBoardingEvent(unit, unit.moving ? "walking_to_queue" : "queue_route_blocked");
            return true;
        }
        if (busy || (oppositeWaiting && (unit.team == UnitTeam::Enemy) != g_navalConnection.boardEnemyNext))
        { unit.moving = false; NavalBoardingEvent(unit, "waiting_for_bridge_turn"); return true; }
        unit.navalBoardingAdmitted = true;
        unit.navalPath.clear(); unit.navalRepathTimer = 0.0f;
    }
    const XMFLOAT3 entry = NavalConnectionDeckPoint(enemyDeck);
    if (Length2D(unit.navalDeckLocal, entry) > 0.04f)
    {
        MoveNavalGuardOnDeck(unit, NavalTransformPoint(entry, NavalActorShipMatrix(unit)), 1.1f, dt);
        NavalBoardingEvent(unit, unit.moving ? "walking_to_entry" : "entry_route_blocked");
        return true;
    }
    if (NavalRaiderStepOccupied(unit, NavalGangwayPoint(enemyDeck ? 1.0f : 0.0f, 0.0f)))
    { unit.moving = false; NavalBoardingEvent(unit, "entry_occupied"); return true; }
    unit.navalGangwayShip = g_navalConnection.enemy;
    unit.navalGangwayProgress = enemyDeck ? 1.0f : 0.0f;
    unit.navalGangwayLateral = 0.0f;
    unit.navalGangwayCrossing = true; unit.navalFrameShip = -2;
    unit.navalCarrierValid = false; unit.navalPath.clear();
    unit.meleeActionBasisValid = unit.meleeContactBaselineValid = false;
    unit.weaponTrail.emitting = false;
    NavalBoardingEvent(unit, "entered_bridge");
    CarryNavalGangwayActor(unit);
    return true;
}
