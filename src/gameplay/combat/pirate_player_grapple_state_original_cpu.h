#pragma once
// Included after the original collision/boarding/terrain definitions.
// Complete original formulas, branch order, once-only damage and state writes.
// No extra update, cloned GameState, renderer access, Q readiness or draw permit.

template<class Sources>
void CarryPlayerGrappleMomentumOriginalCpu(Sources& sources, bool applyReleaseBoost)
{
    if (!sources.State().playerGrappleActive)
    {
        return;
    }

    XMFLOAT3 velocity = sources.State().playerGrappleVelocity;
    const float speed = Length3D(velocity);
    if (speed <= 0.10f)
    {
        return;
    }

    const PlayerGrappleTuning tuning = BuildPlayerGrappleTuning(PlayerGrappleItem());
    const float grappleMobility = PlayerGrappleMobilityScale();
    if (applyReleaseBoost)
    {
        const XMFLOAT3 forward = CameraForward(sources.State().camera.yaw, std::max(-0.10f, sources.State().camera.pitch) * 0.35f);
        velocity = Add3D(velocity, Scale3D(Normalize3D(forward), tuning.releaseBoost * grappleMobility));
    }
    velocity = ClampLength3D(velocity, (tuning.maxSpeed + (applyReleaseBoost ? 1.2f : 0.4f)) * grappleMobility);

    sources.State().playerKnockbackVelocity = {velocity.x, 0.0f, velocity.z};
    sources.State().jumpVelocity = std::max(sources.State().jumpVelocity, velocity.y);
    sources.State().playerGrappleMomentumTimer = 0.42f;
}

template<class Sources>
void StopPlayerGrappleOriginalCpu(Sources& sources, bool applyReleaseBoost)
{
    PirateLeviathanRider::ClearHook();
    sources.NavalBoarding() = {};
    sources.NavalGrappleShip() = -1;
    if (!sources.State().playerGrappleActive && !sources.State().playerGrappleFiring && !sources.State().playerGrappleRetracting)
    {
        return;
    }

    CarryPlayerGrappleMomentumOriginalCpu(sources, applyReleaseBoost);

    sources.State().playerGrappleActive = false;
    sources.State().playerGrappleFiring = false;
    sources.State().playerGrappleRetracting = false;
    sources.State().playerGrappleStyle = GrappleStyle::None;
    sources.State().playerGrappleFireTimer = 0.0f;
    sources.State().playerGrappleFireDuration = 0.0f;
    sources.State().playerGrappleRetractTimer = 0.0f;
    sources.State().playerGrappleRetractDuration = 0.0f;
    sources.State().playerGrappleTargetUnit = -1;
    sources.State().playerGrappleHitUnit = -1;
    sources.State().playerGrappleHasAnchor = false;
    sources.State().playerGrappleAutoAnchor = false;
    sources.State().playerGrappleHoldRequired = false;
    sources.State().playerGrapplePullsTarget = false;
}

template<class Sources>
void FinishPlayerGrappleCooldownOriginalCpu(Sources& sources)
{
    const ItemDef& grapple = PlayerGrappleItem();
    sources.State().playerGrappleCooldownMax = PlayerGrappleBaseCooldown(grapple, sources.State().playerGrappleDistanceMoved) * PlayerGrappleCooldownWeightScale();
    sources.State().playerGrappleCooldown = sources.State().playerGrappleCooldownMax;
}

template<class Sources>
bool ShouldPlayerGrapplePullUnitOriginalCpu(Sources& sources, const FootUnit& unit, const ItemDef& grapple)
{
    if (unit.kind == FootUnitKind::TrainingDummy)
    {
        return false;
    }

    const float pullPower = 1.42f +
        static_cast<float>(std::max(1, grapple.power)) * 0.038f +
        static_cast<float>(sources.State().playerStats.strength) * 0.030f +
        static_cast<float>(sources.State().playerStats.agility) * 0.014f;
    return PlayerGrappleUnitResistance(unit) <= pullPower;
}

template<class Sources>
bool RefreshPlayerGrappleUnitAnchorOriginalCpu(Sources& sources)
{
    if (PirateLeviathanRider::hook.valid)
    {
        if (!PirateLeviathanRider::RefreshHook(sources.State().playerGrappleAnchor)) return false;
        if (!sources.State().playerGrappleRetracting) sources.State().playerGrappleTip = sources.State().playerGrappleAnchor;
        return true;
    }
    if (NavalRuntimeActive() && sources.NavalGrappleShip() >= 0 && sources.State().playerGrappleTargetUnit < 0)
    {
        const ShipBattleEnemyShip* ship = ActiveShipBattleEnemy(sources.NavalGrappleShip(), sources.State());
        if (!ship || !NavalEnemyDeckEnabled(*ship)) return false;
        sources.State().playerGrappleAnchor = NavalTransformPoint(sources.NavalGrappleLocal(), NavalEnemyWorldMatrix(*ship));
        if (!sources.State().playerGrappleRetracting) sources.State().playerGrappleTip = sources.State().playerGrappleAnchor;
        return true;
    }
    if (!IsValidPlayerGrappleUnitIndex(sources.State().playerGrappleTargetUnit))
    {
        return sources.State().playerGrappleTargetUnit < 0;
    }

    const FootUnit& unit = sources.State().footUnits[static_cast<size_t>(sources.State().playerGrappleTargetUnit)];
    if (!unit.alive)
    {
        return false;
    }

    sources.State().playerGrappleAnchor = PlayerGrappleUnitAnchor(unit);
    if (!sources.State().playerGrappleRetracting)
    {
        sources.State().playerGrappleTip = sources.State().playerGrappleAnchor;
    }
    return true;
}

template<class Sources>
void FacePlayerGrappleDirectionOriginalCpu(Sources& sources, const XMFLOAT3& direction)
{
    const float flatLengthSq = direction.x * direction.x + direction.z * direction.z;
    if (flatLengthSq > 0.0004f)
    {
        sources.State().captainYaw = std::atan2(direction.x, direction.z);
    }
}

template<class Sources>
void ReleasePlayerGrappleOriginalCpu(Sources& sources)
{
    sources.NavalBoarding() = {};
    if (!sources.State().playerGrappleActive && !sources.State().playerGrappleFiring)
    {
        return;
    }

    const bool hadAnchor = sources.State().playerGrappleActive && sources.State().playerGrappleHasAnchor;
    if (sources.State().playerGrappleActive)
    {
        RefreshPlayerGrappleUnitAnchorOriginalCpu(sources);
    }
    CarryPlayerGrappleMomentumOriginalCpu(sources, true);

    sources.State().playerGrappleTip = sources.State().playerGrappleActive ? sources.State().playerGrappleAnchor : sources.State().playerGrappleTip;
    const float retractDistance = Length3D(Sub3D(sources.State().playerGrappleTip, sources.MuzzlePosition()));
    const PlayerGrappleTuning tuning = BuildPlayerGrappleTuning(PlayerGrappleItem());
    sources.State().playerGrappleActive = false;
    sources.State().playerGrappleFiring = false;
    sources.State().playerGrappleRetracting = true;
    sources.State().playerGrappleRetractTimer = 0.0f;
    sources.State().playerGrappleRetractDuration = std::clamp(retractDistance / std::max(tuning.hookSpeed * 1.35f, 1.0f), 0.08f, 0.28f);
    sources.State().playerGrappleHasAnchor = hadAnchor;
    sources.State().playerGrappleHoldRequired = false;
    LogMessage(L"Grapple released.");
}

template<class Sources>
void TryUsePlayerGrappleOriginalCpu(Sources& sources)
{
    if (TownCellarLadderActive()) return;
    if (PlayerWaterBlocksWeapons())
    {
        LogMessage(L"Surface before using the grapple.");
        return;
    }
    if (!IsPlayerGrappleSceneAllowed())
    {
        LogMessage(L"Grapple needs room to move.");
        return;
    }
    if (!HasPlayerGrapple())
    {
        LogMessage(L"No grapple equipped.");
        return;
    }
    if (sources.State().playerGrappleActive || sources.State().playerGrappleFiring || sources.State().playerGrappleRetracting)
    {
        return;
    }
    if (sources.State().playerGrappleCooldown > 0.0f)
    {
        sources.State().playerGrappleCooldownFlashTimer = 0.35f;
        LogMessage(L"Grapple is cooling down.");
        return;
    }

    const ItemDef& grapple = PlayerGrappleItem();
    const PlayerGrappleTuning tuning = BuildPlayerGrappleTuning(grapple);
    const float range = PlayerGrappleRange(grapple);
    const XMFLOAT3 origin = sources.MuzzlePosition();
    sources.RebuildCollision();
    XMFLOAT3 aim = Normalize3D(CameraForward(sources.State().camera.yaw, sources.State().camera.pitch));
    if (!sources.State().firstPerson && aim.y < 0.10f)
    {
        aim.y = 0.14f;
        aim = Normalize3D(aim);
    }
    FacePlayerGrappleDirectionOriginalCpu(sources, aim);

    const XMFLOAT3 anchor = Add3D(origin, Scale3D(aim, range));

    const float distance = Length3D(Sub3D(anchor, origin));
    PirateLeviathanRider::ClearHook();
    sources.State().playerGrappleActive = false;
    sources.State().playerGrappleFiring = true;
    sources.State().playerGrappleRetracting = false;
    sources.State().playerGrappleStyle = grapple.grappleStyle;
    sources.State().playerGrappleAnchor = anchor;
    sources.State().playerGrappleStart = PlayerGrapplePosition();
    sources.State().playerGrappleTip = origin;
    sources.State().playerGrappleVelocity = EstimatePlayerGrappleLaunchVelocity();
    sources.State().playerGrappleTimer = 0.0f;
    sources.State().playerGrappleFireTimer = 0.0f;
    sources.State().playerGrappleFireStart = origin;
    sources.State().playerGrappleFireEnd = anchor;
    sources.State().playerGrappleFireDuration = std::clamp(distance / std::max(tuning.hookSpeed, 1.0f), tuning.minFireDuration, tuning.maxFireDuration);
    sources.State().playerGrappleDistanceMoved = 0.0f;
    sources.State().playerGrappleTargetUnit = -1;
    sources.State().playerGrappleHitUnit = -1;
    sources.State().playerGrappleAutoAnchor = false;
    sources.State().playerGrappleHasAnchor = false;
    sources.State().playerGrappleHoldRequired = true;
    sources.State().playerGrapplePullsTarget = false;
    sources.State().playerGrappleRopeLength = std::max(tuning.minRopeLength, distance * tuning.ropeLengthScale);
    sources.State().playerGrappleMaxTime = tuning.maxTime;
    sources.State().heldWeapon = HeldWeaponKind::Grapple;
    sources.State().heldWeaponTimer = 0.90f;
    LogMessage(L"Grapple fired.");
}

template<class Sources>
void UpdatePlayerGrappleFiringOriginalCpu(Sources& sources, float dt)
{
    if (!sources.State().playerGrappleFiring)
    {
        return;
    }
    if (!IsPlayerGrappleSceneAllowed())
    {
        StopPlayerGrappleOriginalCpu(sources, false);
        FinishPlayerGrappleCooldownOriginalCpu(sources);
        return;
    }
    if (sources.State().playerGrappleHoldRequired && !sources.State().keys['Q'])
    {
        ReleasePlayerGrappleOriginalCpu(sources);
        return;
    }

    sources.State().playerGrappleFireTimer += dt;
    const float fireT = Clamp01(sources.State().playerGrappleFireTimer / std::max(sources.State().playerGrappleFireDuration, 0.001f));
    const XMFLOAT3 previousTip = sources.State().playerGrappleTip;
    sources.State().playerGrappleTip = Lerp3D(sources.State().playerGrappleFireStart, sources.State().playerGrappleFireEnd, fireT);
    FacePlayerGrappleDirectionOriginalCpu(sources, Sub3D(sources.State().playerGrappleTip, sources.MuzzlePosition()));
    sources.RebuildCollision();

    XMFLOAT3 unitAnchor{};
    XMFLOAT3 sceneAnchor{};
    int targetUnit = -1;
    const bool hitUnit = sources.UnitHitAlongSegment(previousTip, sources.State().playerGrappleTip, unitAnchor, targetUnit);
    const bool hitScene = sources.SceneHitAlongSegment(previousTip, sources.State().playerGrappleTip, sceneAnchor);
    PirateLeviathanRider::Contact bodyHit;
    const bool hitBody = PirateLeviathanContact::Trace(previousTip, sources.State().playerGrappleTip, bodyHit);
    if (hitUnit || hitScene || hitBody)
    {
        const float unitDistance = hitUnit ? Length3D(Sub3D(unitAnchor, previousTip)) : 999999.0f;
        const float sceneDistance = hitScene ? Length3D(Sub3D(sceneAnchor, previousTip)) : 999999.0f;
        const float bodyDistance = hitBody ? Length3D(Sub3D(bodyHit.point, previousTip)) : 999999.0f;
        const bool useUnit = hitUnit && unitDistance <= sceneDistance && unitDistance <= bodyDistance;
        const bool useBody = hitBody && !useUnit && bodyDistance < sceneDistance;
        const XMFLOAT3 anchor = useUnit ? unitAnchor : useBody ? bodyHit.point : sceneAnchor;
        const ItemDef& grapple = PlayerGrappleItem();
        const PlayerGrappleTuning tuning = BuildPlayerGrappleTuning(grapple);
        bool pullTarget = false;
        if (useUnit && IsValidPlayerGrappleUnitIndex(targetUnit))
        {
            FootUnit& unit = sources.State().footUnits[static_cast<size_t>(targetUnit)];
            AlertPlayerGrappleUnit(unit);
            // In water the rope carries the captain, even for a light target.
            pullTarget = !IsWorldSwimming() && ShouldPlayerGrapplePullUnitOriginalCpu(sources, unit, grapple);
        }
        const float distance = Length3D(Sub3D(anchor, PlayerGrapplePosition()));
        FacePlayerGrappleDirectionOriginalCpu(sources, Sub3D(anchor, PlayerGrapplePosition()));
        sources.State().playerGrappleTip = anchor;
        sources.State().playerGrappleAnchor = anchor;
        sources.State().playerGrappleTargetUnit = useUnit ? targetUnit : -1;
        sources.NavalGrappleShip() = -1;
        if (useBody) PirateLeviathanRider::SetHook(bodyHit);
        else PirateLeviathanRider::ClearHook();
        if (!useUnit && !useBody && NavalRuntimeActive() && NavalEnemyPointSolid(anchor, 0.20f, &sources.NavalGrappleShip()))
            sources.NavalGrappleLocal() = NavalTransformPoint(anchor, XMMatrixInverse(nullptr,
                NavalEnemyWorldMatrix(sources.State().enemyShips[static_cast<size_t>(sources.NavalGrappleShip())])));
        sources.State().playerGrappleHasAnchor = true;
        sources.State().playerGrappleFiring = false;
        sources.State().playerGrappleActive = true;
        sources.State().playerGrappleTimer = 0.0f;
        sources.State().playerGrappleStart = PlayerGrapplePosition();
        sources.State().playerGrapplePullsTarget = pullTarget;
        if (!pullTarget)
        {
            sources.State().playerPlanarVelocity = {0.0f, 0.0f};
        }
        sources.State().playerGrappleVelocity = pullTarget ? XMFLOAT3{0.0f, 0.0f, 0.0f} : EstimatePlayerGrappleLaunchVelocity();
        sources.State().playerGrappleRopeLength = std::max(tuning.minRopeLength, distance * tuning.ropeLengthScale);
        sources.State().playerGrappleMaxTime = pullTarget
            ? std::max(tuning.maxTime, 1.10f + distance / std::max(tuning.maxSpeed * 0.78f, 1.0f))
            : tuning.maxTime;
        LogMessage(pullTarget ? L"Grapple reels the target in." : L"Grapple hooked.");
        return;
    }

    if (fireT < 1.0f)
    {
        sources.State().heldWeapon = HeldWeaponKind::Grapple;
        sources.State().heldWeaponTimer = std::max(sources.State().heldWeaponTimer, 0.18f);
        return;
    }

    const PlayerGrappleTuning tuning = BuildPlayerGrappleTuning(PlayerGrappleItem());
    const float retractDistance = Length3D(Sub3D(sources.State().playerGrappleTip, sources.MuzzlePosition()));
    sources.State().playerGrappleFiring = false;
    sources.State().playerGrappleRetracting = true;
    sources.State().playerGrappleRetractTimer = 0.0f;
    sources.State().playerGrappleRetractDuration = std::clamp(retractDistance / std::max(tuning.hookSpeed * 1.35f, 1.0f), 0.10f, 0.34f);
    sources.State().playerGrappleHoldRequired = false;
    LogMessage(L"Grapple found no anchor.");
}

template<class Sources>
void UpdatePlayerGrappleRetractingOriginalCpu(Sources& sources, float dt)
{
    if (!sources.State().playerGrappleRetracting)
    {
        return;
    }

    sources.State().playerGrappleCooldown = std::max(0.0f, sources.State().playerGrappleCooldown - dt);
    sources.State().playerGrappleRetractTimer += dt;
    sources.State().playerGrappleFireStart = sources.MuzzlePosition();
    const float retractT = Clamp01(sources.State().playerGrappleRetractTimer / std::max(sources.State().playerGrappleRetractDuration, 0.001f));
    sources.State().heldWeapon = HeldWeaponKind::Grapple;
    sources.State().heldWeaponTimer = std::max(sources.State().heldWeaponTimer, 0.12f);

    if (retractT >= 1.0f)
    {
        const bool hadAnchor = sources.State().playerGrappleHasAnchor;
        StopPlayerGrappleOriginalCpu(sources, false);
        if (hadAnchor)
        {
            FinishPlayerGrappleCooldownOriginalCpu(sources);
        }
        else
        {
            sources.State().playerGrappleCooldown = 0.0f;
            sources.State().playerGrappleCooldownMax = 0.0f;
        }
    }
}

template<class Sources>
void ApplyPlayerGrappleDamageIfNeededOriginalCpu(Sources& sources)
{
    if (sources.State().playerGrappleTargetUnit < 0 ||
        sources.State().playerGrappleTargetUnit >= static_cast<int>(sources.State().footUnits.size()) ||
        sources.State().playerGrappleHitUnit == sources.State().playerGrappleTargetUnit)
    {
        return;
    }

    const FootUnit& unit = sources.State().footUnits[static_cast<size_t>(sources.State().playerGrappleTargetUnit)];
    if (!unit.alive)
    {
        return;
    }
    const float distance = Length2D(sources.State().captainPosition, unit.position);
    if (distance > 1.05f)
    {
        return;
    }

    const ItemDef& grapple = PlayerGrappleItem();
    const int damage = std::max(3, grapple.power / 2 + sources.State().playerStats.agility / 2);
    const PlayerGrappleTuning tuning = BuildPlayerGrappleTuning(grapple);
    DamageFootUnit(static_cast<size_t>(sources.State().playerGrappleTargetUnit), damage, sources.State().captainPosition, tuning.damageKnockback, sources.State().playerGrappleStyle == GrappleStyle::Loader);
    sources.State().playerGrappleHitUnit = sources.State().playerGrappleTargetUnit;
}

template<class Sources>
bool MovePlayerGrappleTargetTowardPlayerOriginalCpu(Sources& sources, float dt)
{
    if (!sources.State().playerGrapplePullsTarget)
    {
        return false;
    }
    if (!IsValidPlayerGrappleUnitIndex(sources.State().playerGrappleTargetUnit))
    {
        StopPlayerGrappleOriginalCpu(sources, false);
        FinishPlayerGrappleCooldownOriginalCpu(sources);
        return true;
    }

    FootUnit& unit = sources.State().footUnits[static_cast<size_t>(sources.State().playerGrappleTargetUnit)];
    if (!unit.alive)
    {
        StopPlayerGrappleOriginalCpu(sources, false);
        FinishPlayerGrappleCooldownOriginalCpu(sources);
        return true;
    }

    const ItemDef& grapple = PlayerGrappleItem();
    const PlayerGrappleTuning tuning = BuildPlayerGrappleTuning(grapple);
    const XMFLOAT3 player = PlayerGrapplePosition();
    const float distance = Length2D(unit.position, player);
    const XMFLOAT3 direction = Direction2D(unit.position, player);
    const float resistance = PlayerGrappleUnitResistance(unit);
    const float statBoost = 1.0f + static_cast<float>(sources.State().playerStats.strength + sources.State().playerStats.agility) * 0.010f;
    const float reelSpeed = std::clamp(
        tuning.pullForce * 0.35f * statBoost / std::max(0.65f, resistance),
        4.0f,
        tuning.maxSpeed * 1.05f);
    const float step = std::min(std::max(0.0f, distance - 0.88f), reelSpeed * dt);

    unit.windupTimer = 0.0f;
    unit.panicTimer = 0.0f;
    unit.knockbackVelocity = {0.0f, 0.0f, 0.0f};
    unit.yaw = std::atan2(direction.x, direction.z);
    unit.moving = step > 0.001f;
    if (unit.moving)
    {
        unit.position.x += direction.x * step;
        unit.position.z += direction.z * step;
        unit.moveAnim += dt * (5.0f + reelSpeed * 0.7f);
        if (NavalActorAttached(unit) || IsIslandInteractionScene() || HasLoadedWorldIslandInteractions())
        {
            ResolveFootUnitSceneCollisions(unit, 0.36f);
        }
        else
        {
            unit.position.x = std::clamp(unit.position.x, -29.0f, 29.0f);
            unit.position.z = std::clamp(unit.position.z, -18.8f, 20.5f);
            unit.position.y = IsShipBattleActive() || IsLocalCombatScene() ? DeckGroundY() : GroundY();
            ResolveSceneCollisions(unit.position, CrewCapsule());
        }
    }

    RefreshPlayerGrappleUnitAnchorOriginalCpu(sources);
    FacePlayerGrappleDirectionOriginalCpu(sources, Sub3D(sources.State().playerGrappleAnchor, sources.MuzzlePosition()));
    sources.State().playerGrappleDistanceMoved += step;
    ApplyPlayerGrappleDamageIfNeededOriginalCpu(sources);

    const float updatedDistance = Length2D(unit.position, sources.State().captainPosition);
    const float maxStretchDistance = std::max(tuning.range * 1.12f, sources.State().playerGrappleRopeLength * 1.55f);
    const bool reachedPlayer = updatedDistance <= 1.05f || sources.State().playerGrappleHitUnit == sources.State().playerGrappleTargetUnit;
    const bool overstretched = Length3D(Sub3D(sources.State().playerGrappleAnchor, sources.MuzzlePosition())) > maxStretchDistance;
    if (reachedPlayer || overstretched || sources.State().playerGrappleTimer >= sources.State().playerGrappleMaxTime)
    {
        StopPlayerGrappleOriginalCpu(sources, false);
        FinishPlayerGrappleCooldownOriginalCpu(sources);
    }

    return true;
}

template<class Sources>
bool ApplyPlayerGrapplePositionOriginalCpu(Sources& sources,
    const XMFLOAT3& previous,
    const XMFLOAT3& desired,
    XMFLOAT3& velocity)
{
    XMFLOAT3 resolved = sources.TerrainMotion(
        previous,
        desired,
        velocity);
    if (sources.State().mode == PlayerMode::ShipSteering && IsShipBattleActive())
    {
        sources.State().captainLocal = {
            std::clamp(resolved.x, -3.0f, 3.0f),
            DeckGroundY(),
            std::clamp(resolved.z, -4.6f, 2.8f)};
        sources.State().captainPosition = ShipVisualLocalToWorld(sources.State().captainLocal, sources.State().shipPosition, sources.State().shipYaw);
        sources.State().captainY = sources.State().captainLocal.y;
        return true;
    }

    if (IsLocalCombatScene())
    {
        RebuildShipDeckColliders();
    }
    else if (IsWorldDeckWalk())
    {
        RefreshWorldMovementCollision(sources.State().autoLoadedWorldIslandIndex);
    }
    else if (IsWorldIslandWalk() && sources.State().activeWorldIslandIndex >= 0)
    {
        if (g_sceneCollisionWorldIslandIndex != sources.State().activeWorldIslandIndex)
        {
            RebuildWorldIslandInteractionColliders(sources.State().activeWorldIslandIndex);
        }
    }
    else if (IsWorldSwimming())
    {
        RefreshWorldMovementCollision(
            HasLoadedWorldIslandInteractions() ? g_loadedWorldIslandInteractions : -1);
    }

    if (PirateLeviathanRider::TryLand(previous, resolved)) return false;
    if ((IsWorldDeckWalk() && TryLandOnNavalEnemyDeck(previous, resolved)) ||
        (!IsWorldDeckWalk() && TryResolveWorldShipDeckBoarding(previous, resolved, true)))
    {
        return false;
    }

    XMFLOAT3 impact{};
    if (SceneSegmentHitsSolid(previous, resolved, kCaptainCollisionRadius * 0.55f, &impact))
    {
        sources.State().playerGrappleVelocity.x *= 0.24f;
        sources.State().playerGrappleVelocity.y = std::min(sources.State().playerGrappleVelocity.y, 0.0f);
        sources.State().playerGrappleVelocity.z *= 0.24f;
        resolved = previous;
        StopPlayerGrappleOriginalCpu(sources, !NavalRuntimeActive() || sources.NavalGrappleShip() < 0);
        FinishPlayerGrappleCooldownOriginalCpu(sources);
        return false;
    }

    const XMFLOAT3 beforeBodyResolve = resolved;
    PirateLeviathanRider::ResolveMotion(previous, resolved);
    const bool bodyBlocked = Length3D(Sub3D(resolved, beforeBodyResolve)) > 0.08f;
    sources.State().captainPosition = resolved;
    sources.State().captainY = resolved.y;
    ResolveSceneCollisions(sources.State().captainPosition, CaptainCapsule());
    if (bodyBlocked)
    {
        velocity = Scale3D(velocity, 0.24f);
        StopPlayerGrappleOriginalCpu(sources, false);
        FinishPlayerGrappleCooldownOriginalCpu(sources);
        return false;
    }
    if (!IsWorldIslandWalk() &&
        TryResolveWorldIslandGrappleLanding(sources.State().captainPosition))
    {
        resolved = sources.State().captainPosition;
    }
    const float groundY = CurrentWalkGroundY();
    if ((IsWorldDeckWalk() || IsWorldIslandWalk() || IsLocalCombatScene()) &&
        previous.y >= groundY - 0.02f &&
        sources.State().captainY < groundY)
    {
        sources.State().captainY = groundY;
        sources.State().captainPosition.y = groundY;
        velocity.y = std::max(0.0f, velocity.y);
    }

    if (IsWorldDeckWalk())
    {
        if (IsInsideWorldShipDeckPosition(sources.State().captainPosition, 0.05f))
        {
            sources.State().captainLocal = ShipVisualWorldToLocal(
                sources.State().captainPosition,
                sources.State().shipPosition,
                sources.State().shipYaw);
        }
        else
        {
            const float waterContactY = PlayerSwimDecisionWaterY(sources.State().captainPosition) +
                kSwimSurfaceOffset + 0.03f;
            if (sources.State().captainPosition.y <= waterContactY)
            {
                EnterWorldSwimming(sources.State().captainPosition, true);
                return false;
            }
        }
    }
    else if (IsWorldIslandWalk())
    {
        const float waterY = PlayerSwimDecisionWaterY(sources.State().captainPosition);
        float walkGroundY = kWorldIslandFallGroundY;
        const bool foundWalkGround = WorldIslandSurfaceSupportAt(
            sources.State().captainPosition,
            kCaptainCollisionRadius,
            std::max(sources.State().captainY, previous.y) + kWorldIslandMaxWalkStepUp,
            walkGroundY);
        if (!foundWalkGround)
        {
            if (sources.State().captainPosition.y <= waterY + kSwimSurfaceOffset + 0.03f)
            {
                EnterWorldSwimming(sources.State().captainPosition, true);
                return false;
            }
            return true;
        }
        if (walkGroundY < waterY - kSwimShoreStandDepth)
        {
            if (sources.State().captainPosition.y <= waterY + kSwimSurfaceOffset + 0.03f)
            {
                EnterWorldSwimming(sources.State().captainPosition, true);
                return false;
            }
            return true;
        }
        if (previous.y >= walkGroundY - 0.02f && sources.State().captainY < walkGroundY)
        {
            sources.State().captainY = walkGroundY;
            sources.State().captainPosition.y = walkGroundY;
            velocity.y = std::max(0.0f, velocity.y);
        }
    }

    return true;
}

template<class Sources>
void UpdatePlayerGrappleMovementOriginalCpu(Sources& sources, float dt)
{
    sources.State().playerGrappleCooldown = std::max(0.0f, sources.State().playerGrappleCooldown - dt);
    sources.State().playerGrappleCooldownFlashTimer = std::max(
        0.0f,
        sources.State().playerGrappleCooldownFlashTimer - dt);
    if (sources.State().playerGrappleCooldown <= 0.0f)
    {
        sources.State().playerGrappleCooldownMax = 0.0f;
    }
    if (!sources.State().playerGrappleActive)
    {
        return;
    }
    if (!IsPlayerGrappleSceneAllowed())
    {
        StopPlayerGrappleOriginalCpu(sources, false);
        FinishPlayerGrappleCooldownOriginalCpu(sources);
        return;
    }
    if (sources.State().playerGrappleHoldRequired && !sources.State().keys['Q'])
    {
        ReleasePlayerGrappleOriginalCpu(sources);
        return;
    }

    sources.State().playerGrappleTimer += dt;
    if (IsWorldSwimming())
    {
        // A target reel that enters water must also hand movement to the rope.
        if (sources.State().playerGrapplePullsTarget)
        {
            sources.State().playerGrapplePullsTarget = false;
            sources.State().playerGrappleVelocity = {0.0f, 0.0f, 0.0f};
        }
        sources.State().playerSwimAnimationBlend = 0.0f;
        sources.State().playerPlanarVelocity = {0.0f, 0.0f};
    }
    if (MovePlayerGrappleTargetTowardPlayerOriginalCpu(sources, dt))
    {
        return;
    }

    XMFLOAT3 position = PlayerGrapplePosition();
    XMFLOAT3 velocity = sources.State().playerGrappleVelocity;
    if (!RefreshPlayerGrappleUnitAnchorOriginalCpu(sources))
    {
        StopPlayerGrappleOriginalCpu(sources, false);
        FinishPlayerGrappleCooldownOriginalCpu(sources);
        return;
    }
    if (sources.NavalBoarding().active || TryStartNavalBoarding(dt))
    {
        UpdateNavalBoardingMotion(dt);
        return;
    }
    const XMFLOAT3 anchor = sources.State().playerGrappleAnchor;
    const XMFLOAT3 toAnchor = Sub3D(anchor, position);
    const float distance = Length3D(toAnchor);
    const XMFLOAT3 dir = Normalize3D(toAnchor);
    const XMFLOAT3 cameraForward = Normalize3D(CameraForward(sources.State().camera.yaw, sources.State().camera.pitch));
    const XMFLOAT3 cameraRight = ShipRight(sources.State().camera.yaw);
    const float inputForward = (sources.State().keys['W'] ? 1.0f : 0.0f) - (sources.State().keys['S'] ? 1.0f : 0.0f);
    const float inputRight = (sources.State().keys['D'] ? 1.0f : 0.0f) - (sources.State().keys['A'] ? 1.0f : 0.0f);
    XMFLOAT3 inputDir{
        cameraForward.x * inputForward + cameraRight.x * inputRight,
        0.0f,
        cameraForward.z * inputForward + cameraRight.z * inputRight};
    inputDir = Normalize3D(inputDir, {0.0f, 0.0f, 0.0f});
    const XMFLOAT3 ropeFromAnchor = Normalize3D(Sub3D(position, anchor), {0.0f, -1.0f, 0.0f});
    const XMFLOAT3 swingInput = Normalize3D(ProjectOntoPlane(inputDir, ropeFromAnchor), inputDir);

    const ItemDef& grapple = PlayerGrappleItem();
    const PlayerGrappleTuning tuning = BuildPlayerGrappleTuning(grapple);
    const float grappleMobility = PlayerGrappleMobilityScale();
    const float statBoost = 1.0f + static_cast<float>(sources.State().playerStats.agility + sources.State().playerStats.strength) * 0.012f;
    const float maxSpeed = tuning.maxSpeed * std::clamp(0.92f + statBoost * 0.06f, 0.95f, 1.12f) * grappleMobility;

    // Swimming retains movement ownership while emerging, until solid landing.
    // Keep reeling through that transition instead of switching a weak hook
    // back to swing gravity on the first frame above the surface.
    const bool waterReel = IsWorldSwimming();
    if (waterReel)
    {
        // The rope supplies forward motion; allow only a small horizontal
        // correction at the surface, never free swimming or diving. Use the
        // full reel force for water exits; the swing-only 0.18 multiplier and
        // gravity remain in the non-swimming SpiderSwing path below.
        const float closingSpeed = std::max(0.0f, Dot3D(velocity, dir));
        velocity = Scale3D(dir, closingSpeed + tuning.pullForce * statBoost * grappleMobility * dt);
        const float surfaceY = PlayerWaterSurfaceY(position) + kSwimSurfaceOffset;
        if (position.y >= surfaceY - 0.08f && position.y <= surfaceY + 0.08f)
        {
            // Horizontal steering stays perpendicular to the rope's planar
            // heading, so last frame's correction cannot accumulate reel speed
            // or gain a vertical component when the camera looks down.
            const XMFLOAT3 planarRope = Normalize3D(
                {dir.x, 0.0f, dir.z}, {0.0f, 0.0f, 0.0f});
            const XMFLOAT3 surfaceSteer = ProjectOntoPlane(inputDir, planarRope);
            const float steeringSpeed = std::min(kSwimMoveSpeed * 0.30f, maxSpeed * 0.20f);
            velocity = Add3D(velocity, Scale3D(surfaceSteer, steeringSpeed));
        }
    }
    else if (sources.State().playerGrappleStyle == GrappleStyle::Loader)
    {
        velocity = Add3D(velocity, Scale3D(dir, tuning.pullForce * statBoost * grappleMobility * dt));
        velocity = Add3D(velocity, Scale3D(inputDir, tuning.directInputForce * grappleMobility * dt));
    }
    else if (sources.State().playerGrappleStyle == GrappleStyle::SpiderSwing)
    {
        velocity = Add3D(velocity, Scale3D(dir, tuning.pullForce * 0.18f * statBoost * grappleMobility * dt));
        velocity.y -= tuning.gravity * dt;
        if (distance > sources.State().playerGrappleRopeLength)
        {
            const float radialSpeed = Dot3D(velocity, ropeFromAnchor);
            if (radialSpeed > 0.0f)
            {
                velocity = Sub3D(velocity, Scale3D(ropeFromAnchor, radialSpeed));
            }
            const float correction = distance - sources.State().playerGrappleRopeLength;
            velocity = Sub3D(velocity, Scale3D(ropeFromAnchor, std::min(tuning.ropeTension, correction * tuning.ropeTension) * dt));
        }
        velocity = Add3D(velocity, Scale3D(swingInput, tuning.swingInputForce * statBoost * grappleMobility * dt));
        if (inputForward > 0.1f)
        {
            velocity = Add3D(velocity, Scale3D(cameraForward, tuning.forwardAssist * grappleMobility * dt));
        }
    }
    else if (sources.State().playerGrappleStyle == GrappleStyle::Pathfinder)
    {
        velocity = Add3D(velocity, Scale3D(dir, tuning.pullForce * statBoost * grappleMobility * dt));
        velocity = Add3D(velocity, Scale3D(swingInput, tuning.swingInputForce * grappleMobility * dt));
        const XMFLOAT3 tangent = Sub3D(velocity, Scale3D(ropeFromAnchor, Dot3D(velocity, ropeFromAnchor)));
        velocity = Add3D(velocity, Scale3D(Normalize3D(tangent, inputDir), tuning.forwardAssist * grappleMobility * dt));
    }
    else if (sources.State().playerGrappleStyle == GrappleStyle::Titanfall)
    {
        velocity = Add3D(velocity, Scale3D(dir, tuning.pullForce * statBoost * grappleMobility * dt));
        velocity = Add3D(velocity, Scale3D(swingInput, tuning.swingInputForce * grappleMobility * dt));
        velocity = Add3D(velocity, Scale3D(cameraForward, tuning.forwardAssist * grappleMobility * dt));
    }

    if (NavalRuntimeActive() && sources.NavalGrappleShip() >= 0 && distance < 5.0f)
    {
        const XMFLOAT3 carrier = sources.State().enemyShips[static_cast<size_t>(sources.NavalGrappleShip())].worldVelocity;
        XMFLOAT3 relative = Sub3D(velocity, carrier);
        const float closing = Dot3D(relative, dir);
        const float closingLimit = std::clamp((distance - 0.65f) * 2.4f, 1.4f, maxSpeed);
        if (closing > closingLimit) relative = Sub3D(relative, Scale3D(dir, closing - closingLimit));
        velocity = Add3D(relative, carrier);
    }
    // Active self-pulls own movement, so UpdateSwimming is not called.
    // Passive buoyancy prevents sinking; Space/Shift do not swim while latched.
    // Airborne swing physics remain unchanged.
    if (IsWorldSwimming())
    {
        const float surfaceY = PlayerWaterSurfaceY(position) + kSwimSurfaceOffset;
        if (position.y <= surfaceY + 0.03f)
        {
            const float buoyantRise = std::clamp(
                (surfaceY - position.y) * 6.0f, 0.0f, kSwimSurfaceRiseSpeed);
            velocity.y = std::max(velocity.y, buoyantRise);
        }
    }
    velocity = ClampLength3D(velocity, maxSpeed);
    XMFLOAT3 desired = Add3D(position, Scale3D(velocity, dt));
    if (IsWorldSwimming())
    {
        const float waterY = PlayerWaterSurfaceY(desired);
        const float floorY = waterY + kSwimSurfaceOffset;
        // Follow a rising surface while making horizontal corrections, so the
        // captain does not steer into the wave. Already submerged entries still
        // recover continuously rather than teleporting up through solids.
        const float previousSurfaceY = PlayerWaterSurfaceY(position) + kSwimSurfaceOffset;
        const bool atSurface = position.y >= previousSurfaceY - 0.03f;
        desired.y = std::max(desired.y, atSurface ? floorY : std::min(position.y, floorY));
        if (desired.y >= position.y && velocity.y < 0.0f) velocity.y = 0.0f;
        if (position.y < waterY + kSwimMinDepth)
        {
            velocity.y = std::max(velocity.y, kSwimSurfaceRiseSpeed);
            desired.y = position.y + velocity.y * dt;
        }
    }
    if (!ApplyPlayerGrapplePositionOriginalCpu(sources, position, desired, velocity))
    {
        return;
    }

    sources.State().playerGrappleVelocity = velocity;
    sources.State().jumpVelocity = velocity.y;
    sources.State().playerKnockbackVelocity = {0.0f, 0.0f, 0.0f};
    sources.State().playerMoving = true;
    sources.State().playerMoveAnim += dt * (5.5f + Length3D(velocity) * 1.2f);
    const XMFLOAT3 faceDirection = Length3D(velocity) > 0.35f ? velocity : toAnchor;
    FacePlayerGrappleDirectionOriginalCpu(sources, faceDirection);
    sources.State().playerGrappleDistanceMoved += Length3D(Sub3D(sources.State().captainPosition, position));
    ApplyPlayerGrappleDamageIfNeededOriginalCpu(sources);

    const XMFLOAT3 movedSegment = Sub3D(sources.State().captainPosition, position);
    const float movedSegmentLengthSq = Dot3D(movedSegment, movedSegment);
    float closestAnchorDistance = Length3D(Sub3D(anchor, sources.State().captainPosition));
    if (movedSegmentLengthSq > 0.0001f)
    {
        const float closestT = Clamp01(Dot3D(Sub3D(anchor, position), movedSegment) / movedSegmentLengthSq);
        closestAnchorDistance = std::min(closestAnchorDistance, Length3D(Sub3D(anchor, Lerp3D(position, sources.State().captainPosition, closestT))));
    }
    const bool reachedAnchor = std::min(distance, closestAnchorDistance) < 1.05f;
    const float maxStretchDistance = std::max(tuning.range * 1.12f, sources.State().playerGrappleRopeLength * 1.55f);
    const bool overstretched = distance > maxStretchDistance;
    if (reachedAnchor || overstretched)
    {
        StopPlayerGrappleOriginalCpu(sources, true);
        FinishPlayerGrappleCooldownOriginalCpu(sources);
    }
}

inline GameState& PlayerGrappleStateDefaultSourcesCpu::State() const {return g_game;}
inline decltype(g_navalBoarding)& PlayerGrappleStateDefaultSourcesCpu::NavalBoarding() const {return g_navalBoarding;}
inline int& PlayerGrappleStateDefaultSourcesCpu::NavalGrappleShip() const {return g_navalGrappleShip;}
inline XMFLOAT3& PlayerGrappleStateDefaultSourcesCpu::NavalGrappleLocal() const {return g_navalGrappleLocal;}
inline XMFLOAT3 PlayerGrappleStateDefaultSourcesCpu::MuzzlePosition() const {return PlayerGrappleMuzzlePosition();}
inline void PlayerGrappleStateDefaultSourcesCpu::RebuildCollision() const {RebuildPlayerGrappleCollision();}
inline bool PlayerGrappleStateDefaultSourcesCpu::UnitHitAlongSegment(
    const XMFLOAT3& from,const XMFLOAT3& to,XMFLOAT3& anchor,int& unitIndex) const
{return FindPlayerGrappleUnitHitAlongSegment(from,to,anchor,unitIndex);}
inline bool PlayerGrappleStateDefaultSourcesCpu::SceneHitAlongSegment(
    const XMFLOAT3& from,const XMFLOAT3& to,XMFLOAT3& anchor) const
{return FindPlayerGrappleSceneHitAlongSegment(from,to,anchor);}
inline XMFLOAT3 PlayerGrappleStateDefaultSourcesCpu::TerrainMotion(
    const XMFLOAT3& previous,const XMFLOAT3& desired,XMFLOAT3& velocity) const
{return ResolveWorldIslandGrappleTerrainMotion(previous,desired,velocity);}
