#pragma once

// NB-4: defenders belong to one real deck. Shared humanoid melee remains the
// damage authority; this layer owns attachment, deck navigation and surrender.
struct NavalGuardShipState
{
    int initialCount = 0;
    bool secured = false;
    int raiderIndex = -1;
    int launched = 0;
    float launchDelay = 1.5f;
    float blockedTime = 0.0f;
};
std::array<NavalGuardShipState, kMaxShipBattleEnemyShips> g_navalGuardShips;

bool NavalGuardCanReachCaptain(const FootUnit& unit)
{
    if(PirateControlledCreature::OwnsPlayer())return false;
    if (unit.navalGangwayCrossing || NavalActorRecovering(unit)) return false;
    if (!NavalActorAttached(unit)) return true;
    if (g_navalCaptainLocation.supportedShip == unit.navalFrameShip) return true;
    const XMFLOAT3 local = NavalTransformPoint(CaptainWorldPosition(),
        XMMatrixInverse(nullptr, NavalActorShipMatrix(unit)));
    float y = 0.0f;
    return ShipHullLocalSupport(NavalShipHullKind(unit.navalFrameShip),local, local.y + 0.14f, y) &&
        local.y >= y - 0.14f && local.y - y < 2.0f;
}

bool NavalOverboardExitClear(const XMFLOAT3& from, const XMFLOAT3& to)
{
    const int steps = std::max(1, static_cast<int>(std::ceil(Length2D(from, to) / 0.06f)));
    for (int i = 1; i <= steps; ++i)
    {
        const float t = static_cast<float>(i) / steps;
        const XMFLOAT3 point{from.x + (to.x - from.x) * t, from.y, from.z + (to.z - from.z) * t};
        for (size_t obstacle : g_navalDeckObstacles.Candidates(point))
        {
            const auto& entry = g_navalDeckObstacles.entries[obstacle];
            const auto& box = entry.box;
            if (!box.blocksActors || box.trigger || box.center.y + box.half.y <= point.y + kNavalCrewStepHeight ||
                box.center.y - box.half.y >= point.y + kCrewCapsuleHeight) continue;
            const float dx = point.x - box.center.x, dz = point.z - box.center.z;
            const float x = dx * entry.cosine - dz * entry.sine;
            const float z = dx * entry.sine + dz * entry.cosine;
            if (std::abs(x) < box.half.x + kCrewCapsuleRadius && std::abs(z) < box.half.z + kCrewCapsuleRadius) return false;
        }
    }
    return true;
}

void ConstrainNavalFootActor(FootUnit& unit)
{
    NavalPerformanceTimer timer(g_navalPerformance.guardMs);
    if (unit.navalGangwayCrossing) { ConstrainNavalGangwayActor(unit); return; }
    if (!NavalActorAttached(unit)) return;
    NavalDeckNavigationScope navigation(unit.navalFrameShip);
    XMFLOAT3 candidate = NavalTransformPoint(unit.position, XMMatrixInverse(nullptr, NavalActorShipMatrix(unit)));
    // Step height is measured against the last supported local pose, including
    // authored melee root drive, hit knockback and grapple pulls.
    float support = 0.0f;
    const bool supported = ShipHullLocalSupport(NavalShipHullKind(unit.navalFrameShip),candidate, candidate.y + kNavalCrewStepHeight, support);
    if (unit.alive && (!supported || candidate.y < support - 0.30f) &&
        NavalOverboardExitClear(unit.navalDeckLocal, candidate))
    { DetachNavalActorToWater(unit); return; }
    candidate.y = unit.navalDeckLocal.y;
    if (NavalDeckSegmentClear(unit.navalDeckLocal, candidate) && NavalDeckWalkable(candidate))
        unit.navalDeckLocal = candidate;
    else
    {
        unit.moving = false;
        unit.navalPath.clear();
        unit.knockbackVelocity = {};
    }
    unit.navalDeckYaw = unit.yaw - NavalActorShipYaw(unit);
    PublishNavalActorPose(unit);
}

void MoveNavalGuardOnDeck(FootUnit& unit, const XMFLOAT3& worldTarget, float speed, float dt)
{
    NavalDeckNavigationScope navigation(unit.navalFrameShip);
    NavalPerformanceTimer timer(g_navalPerformance.guardMs);
    unit.navalRepathTimer = std::max(0.0f, unit.navalRepathTimer - dt);
    if (unit.navalRepathTimer <= 0.0f)
    {
        // The existing path already owns the destination until the next plan.
        // In particular, a captain outside the deck must not trigger a full
        // closest-node search for every pursuing actor on every render frame.
        unit.navalRepathTimer = 0.45f;
        XMFLOAT3 target = NavalTransformPoint(worldTarget, XMMatrixInverse(nullptr, NavalActorShipMatrix(unit)));
        if (!NavalDeckWalkable(target))
        {
            const int node = NavalClosestDeckNode(target);
            if (node < 0) { unit.navalPath.clear(); unit.moving = false; return; }
            target = g_navalDeckNodes[static_cast<size_t>(node)].point;
        }
        NavalCrewTask route;
        route.target = target;
        PlanNavalCrewPath(route, unit.navalDeckLocal);
        unit.navalPath = std::move(route.path);
    }
    if (unit.navalPath.empty()) { unit.moving = false; return; }
    const XMFLOAT3 next = unit.navalPath.back();
    const float distance = Length2D(unit.navalDeckLocal, next);
    const float step = std::min(distance, speed * kCharacterGroundMoveScale * dt);
    const XMFLOAT3 direction = Direction2D(unit.navalDeckLocal, next);
    XMFLOAT3 moved{unit.navalDeckLocal.x + direction.x * step, unit.navalDeckLocal.y,
        unit.navalDeckLocal.z + direction.z * step};
    if (!NavalDeckSegmentClear(unit.navalDeckLocal, moved) || !NavalDeckWalkable(moved))
    { unit.navalPath.clear(); unit.moving = false; return; }
    unit.navalDeckLocal = moved;
    unit.moving = step > 0.001f;
    if (unit.moving) unit.navalDeckYaw = std::atan2(direction.x, direction.z);
    unit.moveAnim += step * 8.0f;
    if (distance <= step + 0.005f) unit.navalPath.pop_back();
    PublishNavalActorPose(unit);
}

bool NavalRaiderHasLocalOpponent(const FootUnit& unit)
{
    if (NavalGuardCanReachCaptain(unit) && Length2D(unit.position, CaptainWorldPosition()) < 4.0f) return true;
    for (const FootUnit& other : g_game.footUnits)
        if (other.team == UnitTeam::Ally && other.alive && other.health > 0 &&
            other.navalFrameShip == unit.navalFrameShip && Length2D(unit.position, other.position) < 4.0f) return true;
    return false;
}

bool NavalRaiderStepOccupied(const FootUnit& unit, const XMFLOAT3& next)
{
    const auto intersects = [&](const XMFLOAT3& p, float radius)
    {
        const float dx = next.x - unit.position.x, dz = next.z - unit.position.z;
        const float lengthSq = dx * dx + dz * dz;
        const float t = lengthSq > 0.00001f ? Clamp01(((p.x-unit.position.x)*dx+(p.z-unit.position.z)*dz)/lengthSq) : 0.0f;
        const XMFLOAT3 nearest{unit.position.x+dx*t, unit.position.y+(next.y-unit.position.y)*t, unit.position.z+dz*t};
        return std::abs(p.y-nearest.y) < kCrewCapsuleHeight && Length2D(p, nearest) < radius;
    };
    if (!PirateControlledCreature::OwnsPlayer() && g_game.playerHealth > 0 && intersects(CaptainWorldPosition(), kCrewCapsuleRadius+kCaptainCapsuleRadius+0.06f)) return true;
    for (const FootUnit& other : g_game.footUnits)
        if (&unit != &other && other.alive && other.health > 0 && intersects(other.position, 2.0f*kCrewCapsuleRadius+0.06f)) return true;
    return false;
}

void SpawnNavalDeckGuards()
{
    g_navalGuardShips = {};
    for (int ship = 0; ship < g_game.enemyShipCount; ++ship)
    {
        const ShipBattleEnemyShip& enemy = g_game.enemyShips[static_cast<size_t>(ship)];
        if (!NavalEnemyDeckEnabled(enemy)) continue;
        NavalDeckNavigationScope navigation(ship+1);
        std::vector<XMFLOAT3> occupied;
        const int guardCount = g_navalTestActive ? g_navalTestRunConfig.enemyGuards : 3;
        for (int slot = 0; slot < guardCount; ++slot)
        {
            XMFLOAT3 desired = FixedShipPoint({slot % 2 ? 0.85f : -0.85f, enemy.hullKind==ShipHullKind::Warship?20.0f:1.6f,
                -0.7f + static_cast<float>(slot / 2) * 1.15f});
            if (!ShipHullLocalSupport(enemy.hullKind,desired,
                (enemy.hullKind==ShipHullKind::Warship?20.0f:2.0f) * kFixedShipAssetScale, desired.y)) continue;
            int best = -1;
            float bestDistance = 1e30f;
            for (int n = 0; n < static_cast<int>(g_navalDeckNodes.size()); ++n)
            {
                const NavalDeckNode& node = g_navalDeckNodes[static_cast<size_t>(n)];
                if (!node.valid || std::abs(node.point.y - desired.y) > kNavalCrewStepHeight) continue;
                bool free = true;
                for (const XMFLOAT3& point : occupied)
                    if (Length2D(point, node.point) < 2.0f * kCrewCapsuleRadius + 0.12f) free = false;
                const float distance = Length2D(node.point, desired);
                if (free && distance < bestDistance) { best = n; bestDistance = distance; }
            }
            if (best < 0) continue;
            FootUnit guard = MakeShipBattleBoarderUnit(slot, enemy);
            guard.navalWindMage = g_navalTestActive && g_navalTestRunConfig.enemyWindMage != 0 && slot == 0;
            guard.navalWindObservedHealth = guard.health;
            guard.kind = FootUnitKind::Pirate;
            guard.ammunition = 0; // First slice: authored melee, no legacy ranged/sabotage AI.
            guard.navalHomeShip = guard.navalFrameShip = ship + 1;
            guard.navalDeckLocal = guard.navalGuardPost = g_navalDeckNodes[static_cast<size_t>(best)].point;
            guard.navalDeckYaw = 0.0f;
            PublishNavalActorPose(guard);
            occupied.push_back(guard.navalDeckLocal);
            g_game.footUnits.push_back(std::move(guard));
            ++g_navalGuardShips[static_cast<size_t>(ship)].initialCount;
        }
    }
}

void UpdateNavalDeckGuardOutcomes()
{
    if (!NavalRuntimeActive() || NavalRuntimeFinished()) return;
    for (int ship = 0; ship < kMaxShipBattleEnemyShips; ++ship)
    {
        ShipBattleEnemyShip& enemy = g_game.enemyShips[static_cast<size_t>(ship)];
        NavalGuardShipState& state = g_navalGuardShips[static_cast<size_t>(ship)];
        int living = 0;
        for (FootUnit& unit : g_game.footUnits)
        {
            if (unit.team != UnitTeam::Enemy || unit.navalHomeShip != ship + 1) continue;
            if (!NavalEnemyDeckEnabled(enemy) && unit.navalFrameShip == ship + 1)
            {
                unit.alive = false;
                unit.health = 0;
                // Attached casualties follow the wreck below the surface.
                // Swimmers already detached from it keep their water position.
                unit.hostile = false;
            }
            if (enemy.surrendered && unit.navalFrameShip == ship + 1) unit.hostile = false;
            // A swimmer cannot fight or climb an enemy ladder in this slice.
            if (NavalActorRecovering(unit)) unit.hostile = false;
            if (unit.alive && unit.health > 0 && unit.hostile) ++living;
        }
        if (state.initialCount == 0 || state.secured || !NavalEnemyDeckEnabled(enemy) || living > 0) continue;
        state.secured = true;
        enemy.surrendered = true;
        enemy.morale = 0.0f;
        enemy.worldVelocity = enemy.velocity = {};
        enemy.angularVelocity = 0.0f;
        enemy.reload = 999.0f;
        enemy.grappleTimer = 0.0f;
        enemy.grappleLocked = false;
        wchar_t message[128]{};
        std::swprintf(message, std::size(message), L"Enemy ship %d secured. Helm and cannons silenced.", ship + 1);
        LogMessage(message);
    }
}
