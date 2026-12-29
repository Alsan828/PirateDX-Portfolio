#pragma once
#include "resources/ships/generated/pirate_ship_boarding_geometry.generated.h"

// 0 = own ship, 1..N = enemy slots. Geometry, interaction and recovery share
// one ladder owner; the player ship is never a substitute for an enemy frame.
bool NavalLadderShipValid(int ship)
{
    if (g_game.scene != SceneKind::WorldMap) return false;
    if (ship == 0) return g_game.ship.hull > 0;
    return ship > 0 && ship <= kMaxShipBattleEnemyShips &&
        NavalEnemyDeckEnabled(g_game.enemyShips[static_cast<size_t>(ship - 1)]);
}
XMMATRIX NavalLadderShipMatrix(int ship)
{
    return ship == 0 ? ShipVisualWorldMatrix(g_game.shipPosition, g_game.shipYaw) :
        NavalEnemyWorldMatrix(g_game.enemyShips[static_cast<size_t>(ship - 1)]);
}
XMFLOAT3 NavalLadderOffset(int ship, float localY, int side)
{
    if(NavalShipHullKind(ship)==ShipHullKind::Warship)return {};
    if (ship == 0) return ShipSoftLadderBoardingOffset(localY, side);
    // Enemy ladders still render their authored resting curve, independently
    // of the player's deforming rope. Match that mesh, including its arch.
    const float top=pirate::fixed_ship::kBoardingDeck.y+.45f;
    const float bottom=pirate::fixed_ship::kBoardingLower.y-.16f;
    const float u=std::clamp((top-localY/kFixedShipAssetScale)/(top-bottom),0.0f,1.0f);
    const float arch=std::sin(XM_PI*u);
    const XMFLOAT3 source{side*(.24f*u*u+.24f*arch*arch),0,.12f*u*std::sin(3.5f*u)};
    return {source.x * kFixedShipAssetScale, source.y * kFixedShipAssetScale, source.z * kFixedShipAssetScale};
}
float NavalLadderSourceY(int ship, float posedY, int side)
{
    if(NavalShipHullKind(ship)==ShipHullKind::Warship)return posedY;
    return ship == 0 ? ShipSoftLadderSourceLocalY(posedY, side) : posedY;
}
XMFLOAT3 NavalLadderLocal(int ship, int side, float localY)
{
    const auto kind=NavalShipHullKind(ship);
    const XMFLOAT3 lower = ShipHullPoint(kind,ShipHullBoardingLower(kind,side));
    const XMFLOAT3 upper = ShipHullPoint(kind,ShipHullBoardingTop(kind,side));
    const float t = Clamp01((localY - lower.y) / std::max(0.001f, upper.y - lower.y));
    XMFLOAT3 point{lower.x + (upper.x - lower.x) * t,
        lower.y + (upper.y - lower.y) * t, lower.z + (upper.z - lower.z) * t};
    const XMFLOAT3 offset = NavalLadderOffset(ship, point.y, side);
    return {point.x + offset.x, point.y + offset.y, point.z + offset.z};
}
XMFLOAT3 NavalLadderPoint(int ship, int side, float localY)
{
    return NavalTransformPoint(NavalLadderLocal(ship, side, localY), NavalLadderShipMatrix(ship));
}
XMFLOAT3 NavalLadderDeckLocal(int side,int ship=0)
{
    const auto kind=NavalShipHullKind(ship);
    XMFLOAT3 point = ShipHullPoint(kind,ShipHullBoardingDeck(kind,side));
    ShipHullLocalSupport(kind,point, point.y + 0.10f, point.y);
    return point;
}
XMFLOAT3 NavalLadderDeckPoint(int ship, int side)
{
    return NavalTransformPoint(NavalLadderDeckLocal(side,ship), NavalLadderShipMatrix(ship));
}
float NavalLadderTopLocalY(int ship)
{const auto kind=NavalShipHullKind(ship);return ShipHullBoardingTop(kind,1).y*kFixedShipAssetScale;}
float NavalLadderBottomLocalY(int ship)
{const auto kind=NavalShipHullKind(ship);return ShipHullBoardingLower(kind,1).y*kFixedShipAssetScale;}

bool ShipBoardingLadderBusy(int ship, int side)
{
    if (g_game.playerClimbingShipLadder && g_game.playerBoardShipTarget == ship &&
        g_game.playerBoardShipSide == side) return true;
    if (NavalConnectionTargetValid() && g_navalConnection.phase >= NavalConnectionPhase::Deploying)
    {
        const int ownSide = g_navalConnection.side < 0.0f ? -1 : 1;
        if ((ship == 0 && side == ownSide) ||
            (ship == g_navalConnection.enemy + 1 && side == -ownSide)) return true;
    }
    for (const FootUnit& unit : g_game.footUnits)
        if (unit.alive && unit.navalRecovery == NavalRecoveryPhase::Climbing &&
            unit.navalHomeShip == ship && unit.navalRecoverySide == side) return true;
    // Do not close a solid gate through someone who is stepping through it.
    const auto gateBox=ShipHullBoardingGateObstacle(NavalShipHullKind(ship),side,false);
    const auto gateSource = gateBox.center;
    const auto gateHalf = gateBox.half;
    const XMFLOAT3 gate{gateSource.x * kFixedShipAssetScale,
        gateSource.y * kFixedShipAssetScale, gateSource.z * kFixedShipAssetScale};
    const XMMATRIX inverse = XMMatrixInverse(nullptr, NavalLadderShipMatrix(ship));
    const auto inGate = [&](const XMFLOAT3& world, float radius, float height)
    {
        const XMFLOAT3 local = NavalTransformPoint(world, inverse);
        return std::abs(local.x - gate.x) < gateHalf.x * kFixedShipAssetScale + radius + 0.08f &&
            std::abs(local.z - gate.z) < gateHalf.z * kFixedShipAssetScale + radius &&
            local.y < gate.y + gateHalf.y * kFixedShipAssetScale &&
            local.y + height > gate.y - gateHalf.y * kFixedShipAssetScale;
    };
    if (!PirateControlledCreature::OwnsPlayer() && inGate(CaptainWorldPosition(), kCaptainCapsuleRadius, kCaptainCapsuleHeight)) return true;
    for (const FootUnit& unit : g_game.footUnits)
        if (unit.alive && unit.navalFrameShip == ship && inGate(unit.position, kCrewCapsuleRadius, kCrewCapsuleHeight)) return true;
    return false;
}

bool SetShipBoardingLadderDeployed(int ship, int side, bool deployed, bool showFailure = false)
{
    if (!NavalLadderShipValid(ship) || (side != -1 && side != 1)) return false;
    if (ShipBoardingLadderDeployed(ship, side) == deployed) return true;
    if (!deployed && ShipBoardingLadderBusy(ship, side))
    {
        if (showFailure) LogMessage(L"Keep the ladder and boarding gate clear before stowing it.");
        return false;
    }
    const size_t index = side < 0 ? 0 : 1;
    if (ship == 0)
    {
        g_game.ownShipBoardingLadderDeployed[index] = deployed;
        AddWorldShipDeckColliders();
    }
    else g_game.enemyShips[static_cast<size_t>(ship - 1)].boardingLadderDeployed[index] = deployed;
    return true;
}

bool FindNavalLadderDeckControl(const XMFLOAT3& actor, int& outShip, int& outSide, float& outDistance)
{
    if (g_game.scene != SceneKind::WorldMap || !IsWorldDeckWalk() ||
        g_game.playerClimbingShipLadder || g_game.jumpVelocity != 0.0f) return false;
    bool found = false;
    float best = 1.55f;
    for (int ship = 0; ship <= kMaxShipBattleEnemyShips; ++ship)
    {
        if (!NavalLadderShipValid(ship)) continue;
        const XMFLOAT3 local = NavalTransformPoint(actor, XMMatrixInverse(nullptr, NavalLadderShipMatrix(ship)));
        float supportY = 0.0f;
        if (!ShipHullLocalSupport(NavalShipHullKind(ship),local, local.y + 0.16f, supportY) || std::abs(local.y - supportY) > 0.20f) continue;
        for (int side : {-1, 1})
        {
            const XMFLOAT3 deck = NavalLadderDeckPoint(ship, side);
            const float distance = Length2D(actor, deck);
            if (distance > best || std::abs(actor.y - deck.y) > 0.45f) continue;
            found = true;
            best = distance;
            outShip = ship;
            outSide = side;
            outDistance = distance;
        }
    }
    return found;
}

// A release rope remains visible beside the rolled ladder. Its capture point
// stays at the authored side, independently of the hidden soft-ladder pose.
XMFLOAT3 NavalLadderReleaseEntry(int ship, int side, const XMFLOAT3& actor, bool shore)
{
    const auto source = pirate::ship_boarding::kOutsidePullStarboard;
    XMFLOAT3 local{side * source.x * kFixedShipAssetScale,
        source.y * kFixedShipAssetScale, source.z * kFixedShipAssetScale};
    if(NavalShipHullKind(ship)==ShipHullKind::Warship) {
        local=ShipHullPoint(NavalShipHullKind(ship),ShipHullBoardingLower(NavalShipHullKind(ship),side));
        local.x+=side*.12f*kFixedShipAssetScale;
    }
    float low = NavalLadderBottomLocalY(ship), high = NavalLadderTopLocalY(ship);
    const float targetY = shore ? actor.y : PlayerWaterSurfaceY(actor) + kSwimSurfaceOffset;
    for (int i = 0; i < 12; ++i)
    {
        local.y = (low + high) * 0.5f;
        if (NavalTransformPoint(local, NavalLadderShipMatrix(ship)).y < targetY) low = local.y; else high = local.y;
    }
    local.y = (low + high) * 0.5f;
    return NavalTransformPoint(local, NavalLadderShipMatrix(ship));
}
XMFLOAT3 NavalLadderEntry(int ship, int side, const XMFLOAT3& actor, bool shore)
{
    float low = NavalLadderBottomLocalY(ship), high = NavalLadderTopLocalY(ship);
    const XMFLOAT3 bottom = NavalLadderPoint(ship, side, low);
    const float targetY = shore ? actor.y : PlayerWaterSurfaceY(bottom) + kSwimSurfaceOffset;
    for (int i = 0; i < 12; ++i)
    {
        const float mid = (low + high) * 0.5f;
        if (NavalLadderPoint(ship, side, mid).y < targetY) low = mid; else high = mid;
    }
    return NavalLadderPoint(ship, side, (low + high) * 0.5f);
}
bool FindNavalLadderForActor(const XMFLOAT3& actor, float maxDistance, bool shore,
    int& outShip, int& outSide, XMFLOAT3& outSnap, XMFLOAT3& outDeck, int onlyShip = -1,
    bool includeStowed = false)
{
    bool found = false;
    const bool interaction = maxDistance <= kWorldShipBoardingInteractionDistance + 0.01f;
    float best = interaction ? std::min(maxDistance, 0.80f) : maxDistance;
    for (int ship = 0; ship <= kMaxShipBattleEnemyShips; ++ship)
    {
        if ((onlyShip >= 0 && ship != onlyShip) || !NavalLadderShipValid(ship)) continue;
        const XMFLOAT3 local = NavalTransformPoint(actor, XMMatrixInverse(nullptr, NavalLadderShipMatrix(ship)));
        for (int side : {-1, 1})
        {
            const bool deployed = ShipBoardingLadderDeployed(ship, side);
            if (!deployed && !includeStowed) continue;
            const auto pull = pirate::ship_boarding::kOutsidePullStarboard;
            XMFLOAT3 ladder = deployed ? NavalLadderLocal(ship, side, NavalLadderSourceY(ship, local.y, side)) :
                XMFLOAT3{side * pull.x * kFixedShipAssetScale, pull.y * kFixedShipAssetScale, pull.z * kFixedShipAssetScale};
            if(!deployed && NavalShipHullKind(ship)==ShipHullKind::Warship)
                ladder=ShipHullPoint(NavalShipHullKind(ship),ShipHullBoardingLower(NavalShipHullKind(ship),side));
            const float outward = side * (local.x - ladder.x) + 0.50f * kFixedShipAssetScale;
            if (outward < -0.08f || outward > maxDistance) continue;
            const float longitudinal = interaction ?
                ShipHullBoardingClearWidth(NavalShipHullKind(ship)) * kFixedShipAssetScale * 0.5f + 0.10f : maxDistance;
            if (std::abs(local.z - ladder.z) > longitudinal) continue;
            const XMFLOAT3 snap = deployed ? NavalLadderEntry(ship, side, actor, shore) :
                NavalLadderReleaseEntry(ship, side, actor, shore);
            if (interaction && std::abs(actor.y - snap.y) > 0.60f) continue;
            const float distance = Length2D(actor, snap);
            if (distance > best) continue;
            found = true;
            best = distance;
            outShip = ship;
            outSide = side;
            outSnap = snap;
            outDeck = NavalLadderDeckPoint(ship, side);
        }
    }
    return found;
}
