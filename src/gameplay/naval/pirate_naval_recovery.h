#pragma once

// Water routes stay outside conservative hull rectangles. Replan against the
// moving ships, rather than swimming straight through a hull toward a marker.
bool NavalSwimSegmentClear(const XMFLOAT3& from, const XMFLOAT3& to)
{
    for (int ship = 0; ship <= kMaxShipBattleEnemyShips; ++ship)
    {
        if (!NavalLadderShipValid(ship)) continue;
        const XMFLOAT3 origin = ship == 0 ? g_game.shipPosition : g_game.enemyShips[static_cast<size_t>(ship - 1)].worldPosition;
        const float yaw = ship == 0 ? g_game.shipYaw : g_game.enemyShips[static_cast<size_t>(ship - 1)].yaw;
        const auto local = [&](const XMFLOAT3& point)
        {
            const float dx = point.x - origin.x, dz = point.z - origin.z;
            return XMFLOAT2{dx * std::cos(yaw) - dz * std::sin(yaw), dx * std::sin(yaw) + dz * std::cos(yaw)};
        };
        const XMFLOAT2 a = local(from), b = local(to);
        const auto kind=NavalShipHullKind(ship);
        const float half = ShipHullWaterlineHalfWidth(kind) + kCrewCapsuleRadius;
        const float stern = ShipHullStern(kind) - kCrewCapsuleRadius;
        const float bow = ShipHullBow(kind) + kCrewCapsuleRadius;
        // Falling through an open rail may start inside the conservative
        // navigation margin. Permit only outward escape from that overlap.
        if (std::abs(a.x) < half && a.y > stern && a.y < bow)
        {
            const float sideGap = half - std::abs(a.x);
            const float endGap = std::min(a.y - stern, bow - a.y);
            if ((sideGap <= endGap && std::abs(b.x) > std::abs(a.x) && a.x * b.x >= 0.0f) ||
                (endGap < sideGap && ((a.y - stern < bow - a.y && b.y < a.y) ||
                    (a.y - stern >= bow - a.y && b.y > a.y)))) continue;
        }
        float enter = 0.0f, exit = 1.0f;
        const auto clip = [&](float start, float delta, float low, float high)
        {
            if (std::abs(delta) < 0.00001f) return start > low && start < high;
            float t0 = (low - start) / delta, t1 = (high - start) / delta;
            if (t0 > t1) std::swap(t0, t1);
            enter = std::max(enter, t0); exit = std::min(exit, t1);
            return enter < exit;
        };
        if (clip(a.x, b.x - a.x, -half, half) && clip(a.y, b.y - a.y, stern, bow)) return false;
    }
    return true;
}

bool PlanNavalSwimRoute(FootUnit& unit, const XMFLOAT3& target)
{
    std::vector<XMFLOAT3> nodes{unit.position, target};
    for (int ship = 0; ship <= kMaxShipBattleEnemyShips; ++ship)
    {
        if (!NavalLadderShipValid(ship)) continue;
        const float yaw = ship == 0 ? g_game.shipYaw : g_game.enemyShips[static_cast<size_t>(ship - 1)].yaw;
        const XMFLOAT3 origin = ship == 0 ? g_game.shipPosition : g_game.enemyShips[static_cast<size_t>(ship - 1)].worldPosition;
        const auto kind=NavalShipHullKind(ship);
        for (int side : {-1, 1})
            for (float z : {ShipHullStern(kind) - 0.65f, ShipHullBow(kind) + 0.65f})
            {
                const float x = side * (ShipHullWaterlineHalfWidth(kind) + 0.65f);
                nodes.push_back({origin.x + x * std::cos(yaw) + z * std::sin(yaw), unit.position.y,
                    origin.z - x * std::sin(yaw) + z * std::cos(yaw)});
            }
    }
    const size_t count = nodes.size();
    std::vector<float> costs(count, 1e30f);
    std::vector<int> previous(count, -1);
    std::vector<bool> visited(count, false);
    costs[0] = 0.0f;
    for (size_t iteration = 0; iteration < count; ++iteration)
    {
        int best = -1;
        for (size_t i = 0; i < count; ++i)
            if (!visited[i] && costs[i] < 1e29f && (best < 0 || costs[i] < costs[static_cast<size_t>(best)])) best = static_cast<int>(i);
        if (best < 0 || best == 1) break;
        visited[static_cast<size_t>(best)] = true;
        for (size_t i = 0; i < count; ++i)
        {
            if (visited[i] || !NavalSwimSegmentClear(nodes[static_cast<size_t>(best)], nodes[i])) continue;
            const float cost = costs[static_cast<size_t>(best)] + Length2D(nodes[static_cast<size_t>(best)], nodes[i]);
            if (cost < costs[i]) { costs[i] = cost; previous[i] = best; }
        }
    }
    unit.navalPath.clear();
    if (previous[1] < 0) return false;
    for (int node = 1; node != 0; node = previous[static_cast<size_t>(node)]) unit.navalPath.push_back(nodes[static_cast<size_t>(node)]);
    return true;
}

bool NavalCrewLadderOccupied(const FootUnit& unit, int side)
{
    if (g_game.playerClimbingShipLadder && g_game.playerBoardShipTarget == unit.navalHomeShip &&
        g_game.playerBoardShipSide == side) return true;
    const XMFLOAT3 deck = NavalLadderDeckPoint(unit.navalHomeShip, side);
    if (g_navalCaptainLocation.supportedShip == unit.navalHomeShip && g_game.jumpVelocity == 0.0f &&
        Length2D(CaptainWorldPosition(), deck) < kCrewCapsuleRadius + kCaptainCapsuleRadius + 0.12f) return true;
    for (const FootUnit& other : g_game.footUnits)
    {
        if (&other == &unit || !other.alive) continue;
        if (other.navalRecovery == NavalRecoveryPhase::Climbing && other.navalHomeShip == unit.navalHomeShip &&
            other.navalRecoverySide == side) return true;
        if (other.navalFrameShip == unit.navalHomeShip && Length2D(other.position, deck) < kCrewCapsuleRadius * 2.0f + 0.12f) return true;
    }
    return false;
}

bool UpdateNavalOverboardCrew(FootUnit& unit, float dt)
{
    if (!NavalRuntimeActive() || NavalRuntimeFinished() || !unit.alive || unit.health <= 0 || unit.navalHomeShip < 0) return false;
    if (!NavalActorRecovering(unit)) return false;
    if (unit.navalRecovery == NavalRecoveryPhase::None) DetachNavalActorToWater(unit);
    unit.meleeAnim = unit.rangedAnim = unit.windupTimer = 0.0f;
    unit.specialState = 0;
    unit.moving = false;
    const int ship = unit.navalHomeShip;
    const bool validShip = NavalLadderShipValid(ship);
    if (unit.navalRecovery == NavalRecoveryPhase::Climbing &&
        (!validShip || !ShipBoardingLadderDeployed(ship, unit.navalRecoverySide) ||
            std::hypot(unit.knockbackVelocity.x, unit.knockbackVelocity.z) > 0.50f))
        DetachNavalActorToWater(unit);
    const float waterY = PlayerWaterSurfaceY(unit.position) + kSwimSurfaceOffset;
    if (unit.navalRecovery == NavalRecoveryPhase::Falling)
    {
        unit.navalFallSpeed -= 9.8f * dt;
        unit.position.y += unit.navalFallSpeed * dt;
        unit.position.x += unit.knockbackVelocity.x * dt;
        unit.position.z += unit.knockbackVelocity.z * dt;
        const float damping = std::exp(-dt * 3.0f);
        unit.knockbackVelocity.x *= damping; unit.knockbackVelocity.z *= damping;
        if (unit.position.y > waterY) return true;
        unit.position.y = waterY;
        unit.navalRecovery = NavalRecoveryPhase::Swimming;
        unit.navalRepathTimer = 0.0f;
        unit.knockbackVelocity = {};
    }
    if (unit.navalRecovery == NavalRecoveryPhase::Climbing)
    {
        unit.navalRecoveryTimer += dt;
        const float elapsed = unit.navalRecoveryTimer;
        constexpr float mount = 0.56f, grab = 0.30f;
        const float climb = unit.navalRecoveryDuration - mount - grab;
        const int side = unit.navalRecoverySide;
        const XMFLOAT3 entry = NavalLadderLocal(ship, side, unit.navalRecoveryEntryY);
        XMFLOAT3 local{};
        if (elapsed < grab)
            local = LadderLerp(unit.navalRecoveryStartLocal, entry, SmoothStep01(elapsed / grab));
        else if (elapsed < grab + climb)
            local = NavalLadderLocal(ship, side, unit.navalRecoveryEntryY +
                (NavalLadderTopLocalY(ship) - unit.navalRecoveryEntryY) * SmoothStep01((elapsed - grab) / climb));
        else
        {
            if (NavalCrewLadderOccupied(unit, side))
            { unit.navalRecoveryTimer = grab + climb; local = NavalLadderLocal(ship, side, NavalLadderTopLocalY(ship)); }
            else local = LadderLerp(NavalLadderLocal(ship, side, NavalLadderTopLocalY(ship)),
                NavalLadderDeckLocal(side,ship), SmoothStep01(Clamp01((elapsed - grab - climb) / mount)));
        }
        unit.position = NavalTransformPoint(local, NavalLadderShipMatrix(ship));
        const XMFLOAT3 inward = NavalTransformPoint({-static_cast<float>(side), local.y, local.z}, NavalLadderShipMatrix(ship));
        unit.yaw = std::atan2(inward.x - unit.position.x, inward.z - unit.position.z);
        unit.moving = true;
        unit.moveAnim += dt * 4.8f;
        if (unit.navalRecoveryTimer >= unit.navalRecoveryDuration)
        {
            unit.navalFrameShip = ship;
            unit.navalDeckLocal = NavalLadderDeckLocal(side,ship);
            unit.navalDeckYaw = -side * XM_PIDIV2;
            unit.navalRecovery = NavalRecoveryPhase::None;
            unit.navalPath.clear();
            unit.navalRepathTimer = 0.0f;
            unit.moving = false;
            PublishNavalActorPose(unit);
            if (unit.team == UnitTeam::Ally && unit.crewIndex >= 0 && unit.crewIndex < ActiveCrewCount())
            {
                auto& member = g_game.crewMembers[static_cast<size_t>(unit.crewIndex)];
                member.aboardShip = ship == 0;
                member.returningToShip = false;
                g_navalCrewTasks[static_cast<size_t>(unit.crewIndex)] = {};
            }
        }
        return true;
    }
    unit.position.y = waterY;
    // A sunken/removed home never causes a teleport or attachment to another
    // slot. Incapacitated crew remain in the water for the casualty system.
    if (!validShip || (unit.team == UnitTeam::Ally && unit.crewLifeState != CrewCombatLifeState::Active)) return true;
    int hitShip = ship, side = 1;
    XMFLOAT3 entry{}, deck{};
    const bool reachedLadder = FindNavalLadderForActor(unit.position, 0.85f, false, hitShip, side, entry, deck, ship, true);
    if (reachedLadder && !ShipBoardingLadderDeployed(ship, side))
    {
        // The swimmer has physically reached the release rope on its home
        // ship. Lower it first; climbing begins on a subsequent update.
        SetShipBoardingLadderDeployed(ship, side, true);
        unit.navalRepathTimer = 0.0f;
        return true;
    }
    if (reachedLadder && !NavalCrewLadderOccupied(unit, side))
    {
        unit.navalRecovery = NavalRecoveryPhase::Climbing;
        unit.navalRecoverySide = side;
        unit.navalRecoveryTimer = 0.0f;
        unit.navalRecoveryStartLocal = NavalTransformPoint(unit.position, XMMatrixInverse(nullptr, NavalLadderShipMatrix(ship)));
        const XMFLOAT3 entryLocal = NavalTransformPoint(entry, XMMatrixInverse(nullptr, NavalLadderShipMatrix(ship)));
        unit.navalRecoveryEntryY = NavalLadderSourceY(ship, entryLocal.y, side);
        unit.navalRecoveryDuration = 0.86f + std::max(0.78f, (NavalLadderTopLocalY(ship) - unit.navalRecoveryEntryY) / 1.05f);
        unit.navalPath.clear();
        return true;
    }
    unit.navalRepathTimer -= dt;
    if (unit.navalRepathTimer <= 0.0f)
    {
        // Try the closer side first, then the other side if its route is blocked.
        const XMFLOAT3 local = NavalTransformPoint(unit.position, XMMatrixInverse(nullptr, NavalLadderShipMatrix(ship)));
        const int nearSide = local.x < 0.0f ? -1 : 1;
        for (int candidate : {nearSide, -nearSide})
        {
            XMFLOAT3 target = ShipBoardingLadderDeployed(ship, candidate) ?
                NavalLadderEntry(ship, candidate, unit.position, false) :
                NavalLadderReleaseEntry(ship, candidate, unit.position, false);
            const float yaw = ship == 0 ? g_game.shipYaw : g_game.enemyShips[static_cast<size_t>(ship - 1)].yaw;
            target.x += candidate * std::cos(yaw) * 0.48f;
            target.z -= candidate * std::sin(yaw) * 0.48f;
            if (PlanNavalSwimRoute(unit, target)) { unit.navalRecoverySide = candidate; break; }
        }
        unit.navalRepathTimer = 0.45f;
    }
    if (!unit.navalPath.empty())
    {
        const XMFLOAT3 target = unit.navalPath.back();
        const float distance = Length2D(unit.position, target);
        const float step = std::min(distance, dt * 2.8f);
        const XMFLOAT3 direction = Direction2D(unit.position, target);
        XMFLOAT3 next{unit.position.x + direction.x * step, unit.position.y, unit.position.z + direction.z * step};
        if (NavalSwimSegmentClear(unit.position, next))
        {
            unit.position = next;
            unit.position.y = PlayerWaterSurfaceY(next) + kSwimSurfaceOffset;
            unit.yaw = std::atan2(direction.x, direction.z);
            unit.moving = step > 0.001f;
            unit.moveAnim += dt * 4.0f;
            if (distance <= step + 0.02f) unit.navalPath.pop_back();
        }
        else { unit.navalPath.clear(); unit.navalRepathTimer = 0.0f; }
    }
    return true;
}
