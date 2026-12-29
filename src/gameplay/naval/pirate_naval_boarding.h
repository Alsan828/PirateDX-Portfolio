#pragma once

// Included beside grapple movement: a short, cancelable physical transfer,
// never a nearest-ship teleport. All route points belong to the target ship.
void ApplyPlayerLandingFeedback(float impactSpeed);
bool TryLandOnNavalEnemyDeck(const XMFLOAT3& previous, const XMFLOAT3& desired);

bool NavalBoardingCapsuleClear(const XMFLOAT3& feet, bool checkPeople)
{
    constexpr float radius = kCaptainCapsuleRadius;
    const int slices = std::max(1, static_cast<int>(std::ceil(kCaptainCapsuleHeight / (radius * 0.7f))));
    for (int i = 0; i <= slices; ++i)
    {
        const float y = radius + 0.025f + (kCaptainCapsuleHeight - 2.0f * radius) * static_cast<float>(i) / static_cast<float>(slices);
        if (ScenePointHitsSolid({feet.x, feet.y + y, feet.z}, radius)) return false;
    }
    if (checkPeople)
        for (const FootUnit& unit : g_game.footUnits)
            if (unit.alive && std::abs(unit.position.y - feet.y) < kCaptainCapsuleHeight &&
                Length2D(unit.position, feet) < kCaptainCapsuleRadius + kCrewCapsuleRadius + 0.05f) return false;
    return true;
}

bool NavalBoardingSegmentClear(const XMFLOAT3& start, const XMFLOAT3& end, bool checkPeople)
{
    const float distance = Length3D(Sub3D(end, start));
    if (distance > 8.0f) return false; // Never bridge a long gap after a pose discontinuity.
    const int steps = std::max(1, static_cast<int>(std::ceil(distance / 0.07f)));
    for (int i = 1; i <= steps; ++i)
        if (!NavalBoardingCapsuleClear(Lerp3D(start, end, static_cast<float>(i) / static_cast<float>(steps)), checkPeople)) return false;
    return true;
}

bool NavalBoardingFootprint(const XMFLOAT3& feet, int ship)
{
    constexpr float r = kCaptainCapsuleRadius;
    for (const XMFLOAT2 offset : {XMFLOAT2{}, XMFLOAT2{r, 0}, XMFLOAT2{-r, 0}, XMFLOAT2{0, r}, XMFLOAT2{0, -r}})
    {
        const XMFLOAT3 probe{feet.x + offset.x, feet.y, feet.z + offset.y};
        float y = 0.0f;
        int support = -1;
        if (!NavalEnemyDeckSupport(probe, feet.y + 0.18f, y, support) || support != ship || std::abs(y - feet.y) > 0.18f) return false;
    }
    return NavalBoardingCapsuleClear(feet, false);
}

bool NavalEnemyLandingContact(const XMFLOAT3& previous, const XMFLOAT3& desired, XMFLOAT3& contact, int& ship)
{
    float earliest = 2.0f;
    const XMVECTOR start = XMLoadFloat3(&previous), move = XMVectorSubtract(XMLoadFloat3(&desired), start);
    for (int i = 0; i < kMaxShipBattleEnemyShips; ++i)
    {
        const ShipBattleEnemyShip& enemy = g_game.enemyShips[static_cast<size_t>(i)];
        if (!NavalEnemyDeckEnabled(enemy)) continue;
        const XMMATRIX world = NavalEnemyWorldMatrix(enemy);
        const XMFLOAT3 local = NavalTransformPoint(previous, XMMatrixInverse(nullptr, world));
        const float travel = Length3D(Sub3D(desired, previous));
        if (!NavalHullLocalBroadPhase(enemy.hullKind,local,travel)) continue;
        const auto scanTriangles=[&](const auto& triangles) {
        for (const auto& tri : triangles)
        {
            const auto transform=[&](const auto& point) {
                return NavalTransformPoint(ShipHullPoint(enemy.hullKind,{point.x,point.y,point.z}),world);
            };
            const XMFLOAT3 a = transform(tri.a);
            const XMFLOAT3 b = transform(tri.b);
            const XMFLOAT3 c = transform(tri.c);
            XMVECTOR normal = XMVector3Cross(XMVectorSubtract(XMLoadFloat3(&b), XMLoadFloat3(&a)),
                XMVectorSubtract(XMLoadFloat3(&c), XMLoadFloat3(&a)));
            if (XMVectorGetY(normal) < 0.0f) normal = XMVectorNegate(normal);
            const float denominator = XMVectorGetX(XMVector3Dot(normal, move));
            if (denominator >= -0.000001f) continue;
            const float t = XMVectorGetX(XMVector3Dot(normal, XMVectorSubtract(XMLoadFloat3(&a), start))) / denominator;
            if (t < 0.0f || t > 1.0f || t >= earliest) continue;
            XMFLOAT3 candidate = Lerp3D(previous, desired, t);
            float y = 0.0f;
            if (!FixedShipTriangleHeight(candidate, a, b, c, y)) continue;
            candidate.y = y;
            if (!NavalBoardingFootprint(candidate, i) || !NavalBoardingSegmentClear(previous, candidate, false)) continue;
            earliest = t; contact = candidate; ship = i;
        }
        };
        if(enemy.hullKind==ShipHullKind::Warship)scanTriangles(pirate::warship::kSupportTriangles);
        else scanTriangles(pirate::fixed_ship::kSupportTriangles);
    }
    return earliest <= 1.0f;
}

bool TryStartNavalBoarding(float dt)
{
    g_navalBoarding.retry = std::max(0.0f, g_navalBoarding.retry - dt);
    if (!NavalRuntimeActive() || (g_navalTestActive && !g_navalTestRunConfig.boardingAssist) || g_navalBoarding.active || g_navalBoarding.retry > 0.0f ||
        g_navalGrappleShip < 0 || g_game.playerGrapplePullsTarget || g_game.mode == PlayerMode::ShipSteering ||
        g_navalCaptainLocation.supportedShip >= 0) return false;
    const ShipBattleEnemyShip& enemy = g_game.enemyShips[static_cast<size_t>(g_navalGrappleShip)];
    if (!NavalEnemyDeckEnabled(enemy)) return false;
    NavalDeckNavigationScope navigation(g_navalGrappleShip+1);
    const XMMATRIX world = NavalEnemyWorldMatrix(enemy);
    const XMFLOAT3 start = NavalTransformPoint(g_game.captainPosition, XMMatrixInverse(nullptr, world));
    if (Length3D(Sub3D(start, g_navalGrappleLocal)) > 4.0f) return false;
    g_navalBoarding.retry = 0.35f;
    // Try nearest supported points first, capped to avoid scanning paths to
    // every deck node while pulling along an inaccessible hull surface.
    std::vector<std::pair<float, XMFLOAT3>> candidates;
    for (const NavalDeckNode& node : g_navalDeckNodes)
    {
        if (!node.valid || Length2D(node.point, start) > 2.8f || node.point.y - start.y > 2.5f || start.y - node.point.y > 1.0f) continue;
        if (Length2D(node.point, g_navalGrappleLocal) > 2.6f) continue;
        candidates.push_back({Length2D(node.point, start), node.point});
    }
    std::sort(candidates.begin(), candidates.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (size_t i = 0; i < std::min<size_t>(candidates.size(), 6); ++i)
    {
        const XMFLOAT3 end = candidates[i].second;
        if (!NavalBoardingFootprint(NavalTransformPoint(end, world), g_navalGrappleShip)) continue;
        const float clearance = std::max(start.y, end.y) + 1.35f;
        std::array<XMFLOAT3, 4> route{start, XMFLOAT3{start.x, clearance, start.z}, XMFLOAT3{end.x, clearance, end.z}, end};
        bool clear = true;
        for (int leg = 0; leg < 3; ++leg)
            if (!NavalBoardingSegmentClear(NavalTransformPoint(route[static_cast<size_t>(leg)], world),
                NavalTransformPoint(route[static_cast<size_t>(leg + 1)], world), true)) { clear = false; break; }
        if (!clear) continue;
        g_navalBoarding.active = true;
        g_navalBoarding.ship = g_navalGrappleShip;
        g_navalBoarding.stage = 0;
        g_navalBoarding.elapsed = 0.0f;
        g_navalBoarding.points = route;
        g_game.playerPlanarVelocity = {};
        g_game.playerJumpAnimationActive = true;
        g_game.playerJumpAnimationTimer = 0.0f;
        return true;
    }
    return false;
}

bool UpdateNavalBoardingMotion(float dt)
{
    if (!g_navalBoarding.active) return false;
    const ShipBattleEnemyShip& enemy = g_game.enemyShips[static_cast<size_t>(g_navalBoarding.ship)];
    if (!NavalEnemyDeckEnabled(enemy) || g_game.playerHealth <= 0)
    { StopPlayerGrapple(false); FinishPlayerGrappleCooldown(); return true; }
    const int stage = g_navalBoarding.stage;
    const XMFLOAT3 start = g_navalBoarding.points[static_cast<size_t>(stage)];
    const XMFLOAT3 end = g_navalBoarding.points[static_cast<size_t>(stage + 1)];
    const float duration = std::clamp(Length3D(Sub3D(end, start)) / 4.0f, 0.22f, 0.60f);
    g_navalBoarding.elapsed += dt;
    const float t = Clamp01(g_navalBoarding.elapsed / duration);
    const XMMATRIX world = NavalEnemyWorldMatrix(enemy);
    const XMFLOAT3 desired = NavalTransformPoint(Lerp3D(start, end, t * t * (3.0f - 2.0f * t)), world);
    const XMFLOAT3 previous = g_game.captainPosition;
    if (!NavalBoardingSegmentClear(previous, desired, true))
    { StopPlayerGrapple(false); FinishPlayerGrappleCooldown(); return true; }
    g_game.playerGrappleVelocity = dt > 0.0001f ? Scale3D(Sub3D(desired, previous), 1.0f / dt) : XMFLOAT3{};
    g_game.playerGrappleDistanceMoved += Length3D(Sub3D(desired, previous));
    if (stage == 2 && t >= 1.0f)
    {
        // Tiny continuation through the plane makes contact independent of
        // floating-point endpoint equality. No horizontal relocation here.
        XMFLOAT3 landing = desired; landing.y -= 0.015f;
        if (TryLandOnNavalEnemyDeck(previous, landing)) return true;
        StopPlayerGrapple(false); FinishPlayerGrappleCooldown(); return true;
    }
    g_game.captainPosition = desired;
    g_game.captainY = desired.y;
    g_game.jumpVelocity = g_game.playerGrappleVelocity.y;
    g_game.playerJumpAnimationTimer += dt;
    g_game.playerSwimAnimationBlend = std::max(0.0f, g_game.playerSwimAnimationBlend - dt * 5.0f);
    g_game.playerMoving = true;
    if (t >= 1.0f) { ++g_navalBoarding.stage; g_navalBoarding.elapsed = 0.0f; }
    return true;
}
