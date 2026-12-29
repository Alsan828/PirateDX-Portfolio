#pragma once

#include "pirate_naval_connection_policy.h"

// One temporary connection per encounter. Ship slots stay stable; this is
// neither save data nor an alternate ship/actor coordinate system.
NavalConnection g_navalConnection;

#include "pirate_naval_gangway_original_cpu.h"

bool NavalConnectionTargetValid()
{
    return NavalConnectionTargetValidOriginalCpu(NavalGangwayDefaultSourcesCpu{});
}

XMFLOAT3 NavalConnectionDeckPoint(bool enemy)
{
    return NavalConnectionDeckPointOriginalCpu(NavalGangwayDefaultSourcesCpu{},enemy);
}

void NavalConnectionEnds(XMFLOAT3& a, XMFLOAT3& b)
{
    NavalConnectionEndsOriginalCpu(NavalGangwayDefaultSourcesCpu{},a,b);
}

float NavalConnectionWidth()
{
    const auto enemyKind=NavalShipHullKind(g_navalConnection.enemy+1);
    return std::min(ShipHullBoardingClearWidth(g_ownShipHullKind),ShipHullBoardingClearWidth(enemyKind))*
        kFixedShipAssetScale*.82f;
}
float NavalConnectionSeparation()
{
    const auto enemyKind=NavalShipHullKind(g_navalConnection.enemy+1);
    const float ownHalf=g_ownShipHullKind==ShipHullKind::Warship ? 3.9f : 2.65f;
    const float enemyHalf=enemyKind==ShipHullKind::Warship ? 3.9f : 2.65f;
    return (ownHalf+enemyHalf+.10f)*kFixedShipAssetScale+.65f;
}
float NavalConnectionLongitudinalOffset()
{
    return (ShipHullBoardingDeck(NavalShipHullKind(g_navalConnection.enemy+1),1).z-
        ShipHullBoardingDeck(g_ownShipHullKind,1).z)*kFixedShipAssetScale;
}

bool NavalGangwayOpen()
{
    return NavalGangwayOpenOriginalCpu(NavalGangwayDefaultSourcesCpu{});
}

bool NavalGangwayCoordinates(const XMFLOAT3& point, float& t, float& lateral)
{
    return NavalGangwayCoordinatesOriginalCpu(NavalGangwayDefaultSourcesCpu{},point,t,lateral);
}

XMFLOAT3 NavalGangwayPoint(float t, float lateral)
{
    return NavalGangwayPointOriginalCpu(NavalGangwayDefaultSourcesCpu{},t,lateral);
}

bool NavalGangwaySupport(const XMFLOAT3& point, float maxY, float& y)
{
    return NavalGangwaySupportOriginalCpu(NavalGangwayDefaultSourcesCpu{},point,maxY,y);
}

bool NavalGangwayPointSolid(const XMFLOAT3& point, float radius)
{
    float t=0.0f, lateral=0.0f;
    return NavalGangwayCoordinates(point,t,lateral) && std::abs(point.y-NavalGangwayPoint(t,lateral).y)<=radius+0.045f;
}

bool NavalConnectionSuppressesFire(int enemy)
{
    // Closing is only a navigation intent; no line or gangway joins the ships.
    // Autonomous approach starts at 32 m, so treating it as boarding silenced
    // both friendly broadside and manual guns long before a transfer could occur.
    // Once line handling starts, retain protection through casting off. Actual
    // friendlies aboard are checked separately by NavalFriendlyAboardEnemy.
    return NavalRuntimeActive() && g_navalConnection.phase >= NavalConnectionPhase::Lines &&
        g_navalConnection.enemy == enemy;
}
