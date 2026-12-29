#pragma once

// Runtime attachment is independent of player input mode. Authored deck
// support publishes actual contact here; proximity is not boarding.
enum class NavalCaptainPlace { OwnDeck, EnemyDeck, Gangway, AboveOwnDeck, OwnLadder, EnemyLadder, Water, OffShip };
struct NavalCaptainLocation
{
    NavalCaptainPlace place = NavalCaptainPlace::OffShip;
    int supportedShip = -1;
    XMFLOAT3 worldPosition{};
    XMFLOAT3 shipLocalPosition{};
};
NavalCaptainLocation g_navalCaptainLocation;
int g_navalGrappleShip = -1;
XMFLOAT3 g_navalGrappleLocal{};
struct NavalBoardingMotion
{
    bool active = false;
    int ship = -1;
    int stage = 0;
    float elapsed = 0.0f;
    float retry = 0.0f;
    std::array<XMFLOAT3, 4> points{};
};
NavalBoardingMotion g_navalBoarding;
bool CaptainHasOwnShipDeckSupport();

bool NavalActorAttached(const FootUnit& unit)
{
    return NavalRuntimeActive() && !unit.navalGangwayCrossing && unit.navalFrameShip >= 0 && unit.navalFrameShip <= kMaxShipBattleEnemyShips;
}

XMMATRIX NavalActorShipMatrix(const FootUnit& unit)
{
    return unit.navalFrameShip == 0 ? ShipVisualWorldMatrix(g_game.shipPosition, g_game.shipYaw) :
        NavalEnemyWorldMatrix(g_game.enemyShips[static_cast<size_t>(unit.navalFrameShip - 1)]);
}

float NavalActorShipYaw(const FootUnit& unit)
{
    return unit.navalFrameShip == 0 ? g_game.shipYaw :
        g_game.enemyShips[static_cast<size_t>(unit.navalFrameShip - 1)].yaw;
}

bool NavalActorRecovering(const FootUnit& unit)
{
    return NavalRuntimeActive() && !unit.navalGangwayCrossing && unit.navalHomeShip >= 0 &&
        (unit.navalRecovery != NavalRecoveryPhase::None || unit.navalFrameShip < 0);
}
void DetachNavalActorToWater(FootUnit& unit)
{
    unit.navalGangwayCrossing = false;
    unit.navalGangwayShip = -1;
    unit.navalBoardingDestination = -1;
    unit.navalBoardingAdmitted = false;
    unit.navalFrameShip = -1;
    unit.navalCarrierValid = false;
    unit.navalRecovery = NavalRecoveryPhase::Falling;
    unit.navalRecoverySide = 0;
    unit.navalRecoveryTimer = 0.0f;
    unit.navalFallSpeed = 0.0f;
    unit.navalPath.clear();
    unit.groundHeightValid = false;
    unit.followGrappleActive = false;
    unit.meleeAnim = unit.rangedAnim = unit.windupTimer = 0.0f;
    unit.specialState = 0;
    unit.moving = false;
    if (unit.team == UnitTeam::Ally && unit.crewIndex >= 0 && unit.crewIndex < ActiveCrewCount())
    {
        auto& member = g_game.crewMembers[static_cast<size_t>(unit.crewIndex)];
        member.aboardShip = false;
        member.returningToShip = true;
    }
}

// The caller retains the attachment check before publishing this pose.
void StoreAttachedNavalActorPose(FootUnit& unit, const XMMATRIX& world)
{
    unit.position = NavalTransformPoint(unit.navalDeckLocal, world);
    unit.yaw = unit.navalDeckYaw + NavalActorShipYaw(unit);
    unit.commandPosition = unit.position;
    unit.stableGroundY = unit.position.y;
    unit.lastGroundedPosition = unit.position;
    unit.groundHeightValid = true;
    XMStoreFloat4x4(&unit.navalCarrierWorld, world);
    unit.navalCarrierValid = true;
}

void PublishNavalActorPose(FootUnit& unit)
{
    if (!NavalActorAttached(unit)) return;
    const XMMATRIX world = NavalActorShipMatrix(unit);
    StoreAttachedNavalActorPose(unit, world);
}

bool NavalCrossingStillSupported(const FootUnit& unit)
{
    return NavalGangwayOpen() && g_navalConnection.enemy == unit.navalGangwayShip;
}

void CarryNavalGangwayActor(FootUnit& unit)
{
    if (!NavalCrossingStillSupported(unit)) { DetachNavalActorToWater(unit); return; }
    unit.position = NavalGangwayPoint(unit.navalGangwayProgress, unit.navalGangwayLateral);
    unit.commandPosition = unit.position;
    unit.stableGroundY = unit.position.y;
    unit.lastGroundedPosition = unit.position;
    unit.groundHeightValid = true;
    const XMFLOAT3 destination = NavalGangwayPoint(0.0f, 0.0f);
    const XMFLOAT3 departure = NavalGangwayPoint(1.0f, 0.0f);
    const float direction = unit.navalBoardingDestination == 0 ? 1.0f : -1.0f;
    unit.yaw = std::atan2((destination.x - departure.x) * direction, (destination.z - departure.z) * direction);
}

void ConstrainNavalGangwayActor(FootUnit& unit)
{
    float progress = 0.0f, lateral = 0.0f;
    if (!NavalCrossingStillSupported(unit) || !NavalGangwayCoordinates(unit.position, progress, lateral) ||
        std::abs(lateral) + kCrewCapsuleRadius > NavalConnectionWidth() * 0.5f + 0.01f)
    { DetachNavalActorToWater(unit); return; }
    unit.navalGangwayProgress = progress;
    unit.navalGangwayLateral = lateral;
    CarryNavalGangwayActor(unit);
}

void CarryNavalFootActors()
{
    if (!NavalRuntimeActive()) return;
    for (FootUnit& unit : g_game.footUnits)
    {
        if (unit.navalGangwayCrossing) { CarryNavalGangwayActor(unit); continue; }
        if (!NavalActorAttached(unit)) continue;
        if (unit.alive && unit.navalFrameShip > 0 &&
            IsShipBattleEnemySinking(g_game.enemyShips[static_cast<size_t>(unit.navalFrameShip - 1)]))
        { DetachNavalActorToWater(unit); continue; }
        if (unit.navalCarrierValid)
        {
            // Support validation and carrying read the same published pose.
            // Reuse only within this actor/update; no cross-frame pose cache.
            const XMMATRIX inverseCarrier = XMMatrixInverse(nullptr, XMLoadFloat4x4(&unit.navalCarrierWorld));
            if (unit.alive)
            {
                // A displaced or fallen actor must not be overwritten by
                // their old deck anchor.
                const XMFLOAT3 local = NavalTransformPoint(unit.position, inverseCarrier);
                float support = 0.0f;
                if (!ShipHullLocalSupport(NavalShipHullKind(unit.navalFrameShip),local, local.y + 0.14f, support) || local.y < support - 0.30f)
                { DetachNavalActorToWater(unit); continue; }
            }
            const XMMATRIX currentWorld = NavalActorShipMatrix(unit);
            const XMMATRIX delta = inverseCarrier * currentWorld;
            const float yawDelta = unit.navalDeckYaw + NavalActorShipYaw(unit) - unit.yaw;
            const auto carryBlade = [&](MeleeWeaponSegment& blade)
            {
                if (!blade.valid) return;
                blade.root = NavalTransformPoint(blade.root, delta);
                blade.tip = NavalTransformPoint(blade.tip, delta);
            };
            carryBlade(unit.meleeLogicPrevious);
            carryBlade(unit.meleeLogicCurrent);
            carryBlade(unit.meleeRenderedBlade);
            unit.meleeActionYaw += yawDelta;
            unit.meleeActionOriginYaw += yawDelta;
            unit.deathYaw += yawDelta;
            if (g_navalCaptainLocation.supportedShip == unit.navalFrameShip)
            {
                carryBlade(unit.meleePlayerGuardPrevious);
                carryBlade(unit.meleePlayerGuardCurrent);
                unit.meleePreviousPlayerPosition = NavalTransformPoint(unit.meleePreviousPlayerPosition, delta);
                unit.meleeActionTarget = NavalTransformPoint(unit.meleeActionTarget, delta);
                unit.meleePlayerGuardYaw += yawDelta;
            }
            for (int i = 0; i < unit.weaponTrail.sampleCount; ++i)
            {
                WeaponTrailSample& sample = WeaponTrailSampleAt(unit.weaponTrail, i);
                sample.rootPosition = NavalTransformPoint(sample.rootPosition, delta);
                sample.tipPosition = NavalTransformPoint(sample.tipPosition, delta);
            }
            if (unit.weaponTrail.previousWeaponTransformValid)
                XMStoreFloat4x4(&unit.weaponTrail.previousWeaponTransform,
                    XMLoadFloat4x4(&unit.weaponTrail.previousWeaponTransform) * delta);
            // No ship pose or frame identity changes during the carry above.
            // Keep the publisher's late attachment check and reuse this actor's matrix.
            if (NavalActorAttached(unit))
                StoreAttachedNavalActorPose(unit, currentWorld);
        }
        else
        {
            PublishNavalActorPose(unit);
        }
    }
}

bool NavalFriendlyAboardEnemy(int enemyIndex)
{
    if (!NavalRuntimeActive()) return false;
    if (NavalConnectionSuppressesFire(enemyIndex)) return true;
    if (!PirateControlledCreature::OwnsPlayer() && g_game.playerClimbingShipLadder && g_game.playerBoardShipTarget == enemyIndex + 1) return true;
    const int ship = enemyIndex + 1;
    if (!PirateControlledCreature::OwnsPlayer() && (g_navalCaptainLocation.supportedShip == ship ||
        (g_game.playerGrappleActive && g_navalGrappleShip == enemyIndex))) return true;
    // Also protect a jumping captain above the deck, before support reacquires.
    if (!PirateControlledCreature::OwnsPlayer() && enemyIndex >= 0 && enemyIndex < kMaxShipBattleEnemyShips)
    {
        XMFLOAT3 local = NavalTransformPoint(CaptainWorldPosition(),
            XMMatrixInverse(nullptr, NavalEnemyWorldMatrix(g_game.enemyShips[static_cast<size_t>(enemyIndex)])));
        float y = 0.0f;
        if (ShipHullLocalSupport(g_game.enemyShips[static_cast<size_t>(enemyIndex)].hullKind,local,
            local.y + 0.14f, y) && local.y >= y - 0.14f && local.y <= y + 3.0f) return true;
    }
    for (const FootUnit& unit : g_game.footUnits)
        if (unit.team == UnitTeam::Ally && unit.crewLifeState != CrewCombatLifeState::Dead && unit.navalFrameShip == ship) return true;
    return false;
}

void CarryNavalCaptainWithEnemyDeck()
{
    if(PirateControlledCreature::OwnsPlayer())return;
    if (g_game.playerClimbingShipLadder && g_game.playerBoardShipTarget > 0 &&
        NavalLadderShipValid(g_game.playerBoardShipTarget) && g_navalCaptainLocation.place == NavalCaptainPlace::EnemyLadder)
    {
        g_game.captainPosition = NavalTransformPoint(g_navalCaptainLocation.shipLocalPosition,
            NavalLadderShipMatrix(g_game.playerBoardShipTarget));
        g_game.captainY = g_game.captainPosition.y;
        return;
    }
    if (NavalRuntimeActive() && g_navalCaptainLocation.place == NavalCaptainPlace::Gangway &&
        NavalGangwayOpen() && g_game.jumpVelocity == 0.0f && !g_game.playerGrappleActive)
    {
        g_game.captainPosition = NavalGangwayPoint(g_navalCaptainLocation.shipLocalPosition.x, g_navalCaptainLocation.shipLocalPosition.z);
        g_game.captainY = g_game.captainPosition.y;
        g_game.captainLocal = ShipVisualWorldToLocal(g_game.captainPosition, g_game.shipPosition, g_game.shipYaw);
        return;
    }
    const int index = g_navalCaptainLocation.supportedShip - 1;
    if (!NavalRuntimeActive() || index < 0 || index >= kMaxShipBattleEnemyShips ||
        g_game.jumpVelocity != 0.0f || g_game.playerGrappleActive || !IsWorldDeckWalk()) return;
    const ShipBattleEnemyShip& enemy = g_game.enemyShips[static_cast<size_t>(index)];
    if (!NavalEnemyDeckEnabled(enemy)) return;
    g_game.captainPosition = NavalTransformPoint(g_navalCaptainLocation.shipLocalPosition, NavalEnemyWorldMatrix(enemy));
    g_game.captainY = g_game.captainPosition.y;
    g_game.captainLocal = ShipVisualWorldToLocal(g_game.captainPosition, g_game.shipPosition, g_game.shipYaw);
}

void UpdateNavalCaptainLocation()
{
    NavalCaptainLocation next;
    next.worldPosition = CaptainWorldPosition();
    if(PirateControlledCreature::OwnsPlayer()) {
        next.worldPosition=PirateControlledCreature::FocusPosition();
        g_navalCaptainLocation=next;return;
    }
    float enemyY = 0.0f;
    int enemyIndex = -1;
    if (g_game.playerClimbingShipLadder && NavalLadderShipValid(g_game.playerBoardShipTarget))
    {
        next.place = g_game.playerBoardShipTarget == 0 ? NavalCaptainPlace::OwnLadder : NavalCaptainPlace::EnemyLadder;
        next.shipLocalPosition = NavalTransformPoint(next.worldPosition,
            XMMatrixInverse(nullptr, NavalLadderShipMatrix(g_game.playerBoardShipTarget)));
    }
    else if (g_game.jumpVelocity == 0.0f && NavalGangwaySupport(next.worldPosition, next.worldPosition.y + 0.14f, enemyY) &&
        std::abs(next.worldPosition.y - enemyY) <= 0.14f)
    {
        next.place = NavalCaptainPlace::Gangway;
        next.supportedShip = -2;
        NavalGangwayCoordinates(next.worldPosition, next.shipLocalPosition.x, next.shipLocalPosition.z);
    }
    else if (g_game.mode == PlayerMode::ShipSteering || CaptainHasOwnShipDeckSupport())
    {
        next.place = NavalCaptainPlace::OwnDeck;
        next.supportedShip = 0;
    }
    else if (g_game.jumpVelocity == 0.0f && NavalEnemyDeckSupport(next.worldPosition,
        next.worldPosition.y + 0.14f, enemyY, enemyIndex) && std::abs(next.worldPosition.y - enemyY) <= 0.14f)
    {
        next.place = NavalCaptainPlace::EnemyDeck;
        next.supportedShip = enemyIndex + 1;
        next.shipLocalPosition = NavalTransformPoint(next.worldPosition,
            XMMatrixInverse(nullptr, NavalEnemyWorldMatrix(g_game.enemyShips[static_cast<size_t>(enemyIndex)])));
    }
    else if (IsWorldSwimming()) next.place = NavalCaptainPlace::Water;
    else if (IsWorldDeckWalk() && g_game.jumpVelocity != 0.0f)
    {
        float supportY = 0.0f;
        if (FixedShipWorldSupport(next.worldPosition, next.worldPosition.y + 0.05f, supportY) &&
            next.worldPosition.y >= supportY - 0.05f && next.worldPosition.y - supportY < 2.5f)
            next.place = NavalCaptainPlace::AboveOwnDeck;
    }
    if (next.place == NavalCaptainPlace::OwnDeck || next.place == NavalCaptainPlace::AboveOwnDeck ||
        next.place == NavalCaptainPlace::OwnLadder)
        next.shipLocalPosition = ShipVisualWorldToLocal(next.worldPosition, g_game.shipPosition, g_game.shipYaw);
    g_navalCaptainLocation = next;
}

bool NavalCrewOnHomeDeck(const FootUnit& unit)
{
    if (unit.navalHomeShip != 0 || unit.navalFrameShip != 0 || unit.followGrappleActive) return false;
    float groundY = unit.navalDeckLocal.y;
    return FixedShipLocalSupport(unit.navalDeckLocal, unit.navalDeckLocal.y + 0.17f, groundY) &&
        std::abs(unit.navalDeckLocal.y - groundY) <= 0.17f;
}

bool NavalHomeDeckThreatened(const FootUnit& worker)
{
    for (const FootUnit& enemy : g_game.footUnits)
        if (enemy.alive && enemy.team == UnitTeam::Enemy && enemy.hostile &&
            enemy.health > 0 && !enemy.navalGangwayCrossing &&
            enemy.navalFrameShip == worker.navalFrameShip && Length2D(worker.position, enemy.position) < 1.6f)
            return true;
    return false;
}

bool NavalConnectionCanCastOff()
{
    if (g_navalCaptainLocation.supportedShip != 0 || g_game.jumpVelocity != 0.0f ||
        g_game.playerClimbingShipLadder || g_game.playerGrappleActive) return false;
    for (const FootUnit& unit : g_game.footUnits)
    {
        // Enemy boarders already on the bridge need support too. A release
        // request stops new crossings; it must not drop an existing crosser.
        float t=0.0f, lateral=0.0f;
        const bool onGangway = NavalGangwayCoordinates(unit.position,t,lateral) &&
            std::abs(unit.position.y-NavalGangwayPoint(t,lateral).y)<0.2f;
        const NavalReleaseOccupant occupant{unit.team == UnitTeam::Ally, unit.alive && unit.health > 0,
            unit.crewLifeState == CrewCombatLifeState::Dead, unit.navalFrameShip == 0,
            NavalActorRecovering(unit), unit.navalGangwayCrossing, onGangway};
        if (NavalOccupantBlocksRelease(occupant)) return false;
    }
    return true;
}

bool NavalCaptainAtLines()
{
    if (!NavalConnectionTargetValid() || g_navalCaptainLocation.supportedShip != 0 ||
        g_game.mode == PlayerMode::ShipSteering || g_game.playerHealth <= 0 ||
        g_game.jumpVelocity != 0.0f || g_game.playerGrappleActive || g_game.playerClimbingShipLadder ||
        g_game.playerMeleeActive || g_game.playerRangedAiming || g_game.playerDodgeActive ||
        g_game.playerItemUseActive || g_game.playerRepairing ||
        g_game.playerGuardBreakTimer > 0.0f || g_game.playerParryRecoilTimer > 0.0f ||
        g_game.playerHitReactionTimer > 0.0f || g_game.playerControlLockTimer > 0.0f) return false;
    XMFLOAT3 station = NavalConnectionDeckPoint(false);
    station.x -= g_navalConnection.side * 0.40f;
    station.z -= 0.80f * kFixedShipAssetScale;
    const XMFLOAT3 point = g_navalCaptainLocation.shipLocalPosition;
    return Length2D(point, station) <= 1.25f && std::abs(point.y - station.y) <= 0.35f;
}

const char* NavalCaptainPlaceLabel()
{
    if (g_navalBoarding.active) return g_navalBoarding.stage < 2 ? "CAPTAIN: BOARDING / RELEASE Q TO CANCEL" : "CAPTAIN: LANDING";
    switch (g_navalCaptainLocation.place)
    {
    case NavalCaptainPlace::OwnDeck: return "CAPTAIN: ABOARD";
    case NavalCaptainPlace::EnemyDeck: return "CAPTAIN: ON ENEMY DECK";
    case NavalCaptainPlace::Gangway: return "CAPTAIN: CROSSING GANGWAY";
    case NavalCaptainPlace::AboveOwnDeck: return "CAPTAIN: ABOVE DECK";
    case NavalCaptainPlace::OwnLadder: return "CAPTAIN: CLIMBING ABOARD";
    case NavalCaptainPlace::EnemyLadder: return "CAPTAIN: CLIMBING ENEMY LADDER";
    case NavalCaptainPlace::Water: return "CAPTAIN: IN WATER";
    default: return "CAPTAIN: OFF SHIP";
    }
}
