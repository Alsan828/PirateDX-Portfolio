#pragma once

// Game-local coordinates match the authored player ship; enemy poses never
// inherit the player's buoyancy, rudder or sail settings.
constexpr float kNavalSinkingDuration = 12.0f;
float NavalSinkingEase(float t)
{
    t = Clamp01(t);
    return t * t * (3.0f - 2.0f * t);
}
#include "pirate_naval_enemy_support_original_cpu.h"

ShipHullKind NavalShipHullKind(int ship)
{
    return ship>0 && ship<=kMaxShipBattleEnemyShips ?
        g_game.enemyShips[static_cast<size_t>(ship-1)].hullKind : g_ownShipHullKind;
}
bool NavalHullLocalBroadPhase(ShipHullKind kind,const XMFLOAT3& point,float padding=0.0f)
{
    return std::abs(point.x)<=(kind==ShipHullKind::Warship ? 4.5f : 3.8f)*kFixedShipAssetScale+padding &&
        point.z>=ShipHullStern(kind)-0.6f*kFixedShipAssetScale-padding &&
        point.z<=ShipHullBow(kind)+0.6f*kFixedShipAssetScale+padding;
}

float NavalSinkingDepth(const ShipBattleEnemyShip& enemy)
{
    return NavalSinkingDepthOriginalCpu(enemy);
}
bool NavalEnemyFullySubmerged(const ShipBattleEnemyShip& enemy)
{
    return enemy.sinkingTimer >= kNavalSinkingDuration;
}
XMFLOAT3 NavalEnemyRenderRotation(const ShipBattleEnemyShip& enemy)
{
    auto r=NavalEnemyRenderRotationOriginalCpu(NavalEnemyDefaultSupportSourcesCpu{},enemy);
    if(Tidebreak::Active() && &enemy==&g_game.enemyShips[0])Tidebreak::OtherVesselRotation(r);
    else Tidebreak::ApplyStoryPose(enemy,r,true);
    return r;
}
XMFLOAT3 NavalEnemyRenderPosition(const ShipBattleEnemyShip& enemy)
{
    auto p=NavalEnemyRenderPositionOriginalCpu(NavalEnemyDefaultSupportSourcesCpu{},enemy);
    if(Tidebreak::Active() && &enemy==&g_game.enemyShips[0])Tidebreak::OtherVesselPosition(p);
    else Tidebreak::ApplyStoryPose(enemy,p,false);
    return p;
}
XMMATRIX NavalEnemyWorldMatrix(const ShipBattleEnemyShip& enemy)
{
    return NavalEnemyWorldMatrixOriginalCpu(NavalEnemyDefaultSupportSourcesCpu{},enemy);
}
XMFLOAT3 NavalTransformPoint(const XMFLOAT3& p, const XMMATRIX& matrix)
{
    XMFLOAT3 result;
    XMStoreFloat3(&result, XMVector3TransformCoord(XMLoadFloat3(&p), matrix));
    return result;
}
bool NavalEnemyDeckEnabled(const ShipBattleEnemyShip& enemy)
{
    return NavalEnemyDeckEnabledOriginalCpu(NavalEnemyDefaultSupportSourcesCpu{},enemy);
}
ShipHullSupportCache& NavalEnemySupportCache(const ShipBattleEnemyShip& enemy)
{
    static std::array<ShipHullSupportCache,kMaxShipBattleEnemyShips> caches;
    // Callers only pass members of g_game.enemyShips.
    auto& cache=caches[static_cast<size_t>(&enemy-g_game.enemyShips.data())];
    cache.Refresh(enemy.hullKind,NavalEnemyWorldMatrix(enemy));
    return cache;
}

bool NavalEnemyDeckSupport(const XMFLOAT3& position, float maxY, float& outY, int& outIndex)
{
    return NavalEnemyDeckSupportOriginalCpu(NavalEnemyDefaultSupportSourcesCpu{},position,maxY,outY,outIndex);
}

bool NavalEnemyPointSolid(const XMFLOAT3& point, float radius, int* hitShip = nullptr)
{
    for (const ShipBattleEnemyShip& enemy : g_game.enemyShips)
    {
        if (!NavalEnemyDeckEnabled(enemy)) continue;
        const auto& cache = NavalEnemySupportCache(enemy);
        const XMFLOAT3 p = NavalTransformPoint(point, XMLoadFloat4x4(&cache.inverse));
        if (!NavalHullLocalBroadPhase(enemy.hullKind,p,radius)) continue;
        const auto pointHitsBox = [&](const pirate::fixed_ship::Obstacle& box)
        {
            const XMFLOAT3 center = FixedShipPoint(box.center), half = FixedShipPoint(box.half);
            const float dx = p.x - center.x, dz = p.z - center.z;
            const float x = dx * std::cos(box.yaw) - dz * std::sin(box.yaw);
            const float z = dx * std::sin(box.yaw) + dz * std::cos(box.yaw);
            return std::abs(x) <= half.x + radius && std::abs(p.y - center.y) <= half.y + radius &&
                std::abs(z) <= half.z + radius;
        };
        for (const auto& box : ShipHullObstacles(enemy.hullKind))
        {
            if (pointHitsBox(box))
            {
                if (hitShip) *hitShip = static_cast<int>(&enemy - g_game.enemyShips.data());
                return true;
            }
        }
        const int ship = static_cast<int>(&enemy - g_game.enemyShips.data()) + 1;
        for (int side : {-1, 1})
        {
            if (pointHitsBox(ShipHullBoardingGateObstacle(enemy.hullKind,side, ShipBoardingLadderDeployed(ship, side))))
            {
                if (hitShip) *hitShip = static_cast<int>(&enemy - g_game.enemyShips.data());
                return true;
            }
        }
        float deckY = 0.0f;
        if (ShipHullLocalSupport(enemy.hullKind,p, p.y + radius, deckY) && std::abs(p.y - deckY) <= radius)
        {
            if (hitShip) *hitShip = static_cast<int>(&enemy - g_game.enemyShips.data());
            return true;
        }
    }
    return false;
}

void ResolveNavalEnemyActorCollision(XMFLOAT3& position, const ActorCapsule& actor)
{
    for (const ShipBattleEnemyShip& enemy : g_game.enemyShips)
    {
        if (!NavalEnemyDeckEnabled(enemy)) continue;
        const auto& cache = NavalEnemySupportCache(enemy);
        const XMMATRIX world = XMLoadFloat4x4(&cache.pose), inverse = XMLoadFloat4x4(&cache.inverse);
        XMFLOAT3 p = NavalTransformPoint(position, inverse);
        if (!NavalHullLocalBroadPhase(enemy.hullKind,p,actor.radius)) continue;
        const XMFLOAT3 head = NavalTransformPoint({position.x, position.y + actor.height, position.z}, inverse);
        bool changed = false;
        const auto resolveBox = [&](const pirate::fixed_ship::Obstacle& box)
        {
            const XMFLOAT3 center = FixedShipPoint(box.center), half = FixedShipPoint(box.half);
            if (p.y >= center.y + half.y - 0.04f || head.y <= center.y - half.y) return;
            const float c = std::cos(box.yaw), s = std::sin(box.yaw);
            const float dx = p.x - center.x, dz = p.z - center.z;
            const float x = dx * c - dz * s, z = dx * s + dz * c;
            const float px = half.x + actor.radius - std::abs(x), pz = half.z + actor.radius - std::abs(z);
            if (px <= 0.0f || pz <= 0.0f) return;
            const float pushX = px < pz ? (x < 0.0f ? -px : px) : 0.0f;
            const float pushZ = px < pz ? 0.0f : (z < 0.0f ? -pz : pz);
            p.x += pushX * c + pushZ * s;
            p.z += -pushX * s + pushZ * c;
            changed = true;
        };
        for (const auto& box : ShipHullObstacles(enemy.hullKind)) resolveBox(box);
        const int ship = static_cast<int>(&enemy - g_game.enemyShips.data()) + 1;
        for (int side : {-1, 1})
            resolveBox(ShipHullBoardingGateObstacle(enemy.hullKind,side, ShipBoardingLadderDeployed(ship, side)));
        if (changed)
        {
            const XMFLOAT3 resolved = NavalTransformPoint(p, world);
            position.x = resolved.x; position.z = resolved.z;
        }
    }
}
