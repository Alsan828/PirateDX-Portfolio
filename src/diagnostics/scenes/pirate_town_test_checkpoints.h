#pragma once

// Included by input_app after normal world collision and movement helpers.
// Inspection placement uses the current loaded scene; it never rebuilds an
// island, moves a ship, substitutes a height map, or pushes through a blocker.
inline bool TownCheckpointHasStaticSupport(const CharacterSupportState& support, float nominalY)
{
    if (!support.supported || !support.primaryHit.walkable || support.supportCoverage < .80f ||
        !std::isfinite(support.resolvedGroundY) || support.resolvedGroundY < nominalY-.85f ||
        support.resolvedGroundY > nominalY+.15f) return false;
    for (const auto& hit : support.probeHits)
    {
        if (!hit.hit) continue;
        if (!std::isfinite(hit.position.y) || hit.position.y < nominalY-.85f) return false;
        if (hit.triangleIndex >= 0 &&
            g_sceneTerrainTriangles[static_cast<size_t>(hit.triangleIndex)].landingShip) return false;
        if (hit.colliderIndex >= 0)
        {
            const auto& collider = SceneColliderAt(static_cast<size_t>(hit.colliderIndex));
            if (collider.ownShip || collider.landingShip || collider.door) return false;
        }
    }
    return true;
}

inline bool TownCheckpointHasClearance(const XMFLOAT3& feet)
{
    if (!PlayerCapsuleHasStepClearanceAt(feet)) return false;
    // A door can currently be open because of the OLD captain position. Treat
    // door volumes conservatively, independent of that proximity predicate.
    TownCollisionCursor candidates;
    size_t index = 0;
    bool clear = true;
    const auto actor = CaptainCapsule();
    while (candidates.Next(feet, actor.radius, index))
    {
        const auto& collider = SceneColliderAt(index);
        if (!collider.door || collider.trigger || !collider.blocksActors ||
            !SceneColliderContainsXZ(collider, feet, actor.radius)) continue;
        if (collider.heightLimited && (feet.y >= collider.centerY+collider.halfY-.02f ||
            feet.y+actor.height <= collider.centerY-collider.halfY)) continue;
        clear = false;
        break;
    }
    candidates.Finish();
    return clear;
}

inline void ResetTownCheckpointMotion()
{
    StopPlayerGrapple(false);
    g_game.playerGrappleVelocity = {};
    g_game.playerGrappleMomentumTimer = 0;
    g_game.jumpVelocity = 0;
    g_game.playerJumpBufferTimer = g_game.playerCoyoteTimer = 0;
    g_game.playerJumpAssistDisplayTimer = 0; g_game.playerJumpAssistKind = 0;
    g_game.playerAirborneTimer = g_game.playerPeakFallSpeed = 0;
    g_game.playerLandingDisplayTimer = g_game.playerLastLandingImpactSpeed = 0;
    g_game.playerLandingKind = 0; g_game.playerWasAirborne = false;
    g_game.playerJumpAnimationActive = false;
    g_game.playerJumpAnimationTimer = g_game.playerLandAnimationTimer = 0;
    g_game.playerPlanarVelocity = {}; g_game.playerKnockbackVelocity = {};
    g_game.playerMovementLeanPitch = g_game.playerMovementLeanRoll = 0;
    g_game.playerMovementDebug = {};
    g_game.playerDodgeActive = false;
    g_game.playerDodgeTimer = g_game.playerDodgeApplied = g_game.playerDodgeInputBufferTimer = 0;
    g_game.playerClimbingShipLadder = false;
    g_game.playerBoardShipTimer = g_game.playerBoardShipDuration = 0;
    g_game.playerShipEdgeExitIntentTimer = 0; g_game.townLadder = {};
    g_game.playerWaterState = PlayerWaterState::SurfaceFloating;
    g_game.playerWaterExhaustionTimer = g_game.playerSwimAnimationBlend = 0;
    g_game.screenWaterSplash = g_game.screenWaterWetness = g_game.screenWaterSide = 0;
    SwimmerWater::Reset();
    g_game.islandSupportContinuity = {};
    g_game.islandSafeGround = {}; // Never recover to a pre-teleport location.
    g_game.playerMoving = false; g_game.playerMoveAnim = 0;
}

inline void StepTownGameplayTestCheckpoint(bool previous)
{
    if (!g_townGameplayTestActive && !(g_directGameplaySession && g_directDiagnosticViews)) return;
    g_townGameplayTestAutoWalk = false;
    const auto& points = g_goldenwakeWorld.checkpoints;
    const auto reject = [&](const char* reason)
    {
        g_townGameplayTestCheckpointResult = reason;
        std::wstring message = L"Town checkpoint rejected: ";
        if (g_townGameplayTestCheckpointCursor >= 0 &&
            g_townGameplayTestCheckpointCursor < static_cast<int>(points.size()))
            message += PirateSave::CaptainNameWide(points[g_townGameplayTestCheckpointCursor].name) + L"; ";
        message += PirateSave::CaptainNameWide(reason);
        LogMessage(message.c_str());
    };
    if (points.empty()) { reject("no exported checkpoints"); return; }
    const int count = static_cast<int>(points.size());
    const int cursor = g_townGameplayTestCheckpointCursor;
    const int next = cursor < 0 ? (previous ? count-1 : 0) : (cursor+(previous ? count-1 : 1))%count;
    g_townGameplayTestCheckpointCursor = next;
    const auto it = std::find_if(g_game.islands.begin(), g_game.islands.end(), IsRebuiltGoldenwake);
    if (it == g_game.islands.end()) { reject("Goldenwake unavailable"); return; }
    const int islandIndex = static_cast<int>(it-g_game.islands.begin());
    if (g_game.flow != GameFlow::Playing || g_game.scene != SceneKind::WorldMap ||
        !g_goldenwakeWorld.loaded || g_loadedWorldIslandInteractions != islandIndex ||
        g_sceneCollisionWorldIslandIndex != islandIndex || g_sceneTerrainTriangles.empty())
    { reject("Goldenwake world collision not active; return with F8"); return; }

    // Same transform as AddGoldenwakeWorldColliders: only island X/Z offset.
    // Nominal Y is NOT a license to use the highest roof at these coordinates.
    const auto nominal = points[next].feet;
    XMFLOAT3 feet{it->position.x+nominal.x, nominal.y, it->position.z+nominal.z};
    if (!std::isfinite(feet.x) || !std::isfinite(feet.y) || !std::isfinite(feet.z))
    { reject("nonfinite checkpoint"); return; }
    const auto support = QueryCharacterSupportDiagnostics(feet, kCaptainCapsuleRadius, nominal.y+.15f, 0);
    if (!TownCheckpointHasStaticSupport(support, nominal.y))
    { reject("no stable static support near nominal feet"); return; }
    feet.y = support.resolvedGroundY;
    const float waterY = PlayerSwimDecisionWaterY(feet);
    if (!std::isfinite(waterY) || feet.y <= .02f || feet.y <= waterY+kSwimSurfaceOffset+.03f)
    { reject("checkpoint is at water contact"); return; }
    if (!TownCheckpointHasClearance(feet))
    { reject("captain capsule blocked at checkpoint"); return; }

    // Commit only after all checks. Failure above preserves position, camera,
    // mode, motion and previous successful checkpoint (but stops F9).
    ResetTownCheckpointMotion();
    g_game.mode = PlayerMode::IslandWalk; g_game.shipArea = ShipArea::Deck;
    g_game.landedIslandIndex = g_game.activeWorldIslandIndex = islandIndex;
    g_game.captainPosition = feet; g_game.captainY = feet.y;
    g_navalCaptainLocation = {};
    g_navalCaptainLocation.worldPosition = feet;
    g_game.captainYaw = g_game.desiredFacingYaw = g_game.camera.yaw;
    g_game.firstPerson = true;
    g_game.playerThirdPersonCameraValid = false;
    g_game.camera.position = feet; g_game.camera.position.y += kCaptainEyeHeight;
    g_renderer.cloudHistoryValid = false;
    MarkCurrentGridVisited();
    g_townGameplayTestCheckpoint = next;
    g_townGameplayTestCheckpointResult = "placed";
    const std::wstring message = L"Town checkpoint " + std::to_wstring(next+1) + L"/" +
        std::to_wstring(count) + L": " + PirateSave::CaptainNameWide(points[next].name);
    LogMessage(message.c_str());
}
