#pragma once
// Shared literal original enemy-deck math; include after NavalSinkingEase.
XMFLOAT3 NavalEnemyRenderRotation(const ShipBattleEnemyShip&);
XMFLOAT3 NavalEnemyRenderPosition(const ShipBattleEnemyShip&);
bool NavalEnemyDeckEnabled(const ShipBattleEnemyShip&);
ShipHullSupportCache& NavalEnemySupportCache(const ShipBattleEnemyShip&);
XMFLOAT3 NavalTransformPoint(const XMFLOAT3&,const XMMATRIX&);
struct NavalEnemyDefaultSupportSourcesCpu
{
    float Time() const {return g_game.timeSeconds;}
    bool RuntimeActive() const {return NavalRuntimeActive();}
    bool RuntimeFinished() const {return NavalRuntimeFinished();}
    SceneKind Scene() const {return g_game.scene;}
    const ShipBattleEnemyShip& Enemy(int i) const {return g_game.enemyShips[static_cast<size_t>(i)];}
    bool Sinking(const ShipBattleEnemyShip& e) const {return IsShipBattleEnemySinking(e);}
    XMFLOAT3 Rotation(const ShipBattleEnemyShip& e) const {return NavalEnemyRenderRotation(e);}
    XMFLOAT3 Position(const ShipBattleEnemyShip& e) const {return NavalEnemyRenderPosition(e);}
    bool DeckEnabled(const ShipBattleEnemyShip& e) const {return NavalEnemyDeckEnabled(e);}
    const ShipHullSupportCache& SupportCache(const ShipBattleEnemyShip& e,int) const
    {return NavalEnemySupportCache(e);}
};
template<class Enemy>
auto NavalEnemyHullKindOriginalCpu(const Enemy& enemy,int)->decltype(enemy.hullKind)
{return enemy.hullKind;}
template<class Enemy>
ShipHullKind NavalEnemyHullKindOriginalCpu(const Enemy&,long)
{return ShipHullKind::Adventurer;}
template<class Enemy>
float NavalSinkingDepthOriginalCpu(const Enemy& enemy)
{
    // Settle during flooding, then pull the hull and the entire rig below water.
    const float pirateDepth=NavalEnemyHullKindOriginalCpu(enemy,0)==ShipHullKind::Warship ? 32.0f : 11.0f;
    return 0.8f * NavalSinkingEase(enemy.sinkingTimer / 3.0f) +
        (enemy.faction == ShipEncounterFaction::Pirate ? pirateDepth : 17.0f) *
        NavalSinkingEase((enemy.sinkingTimer - 2.0f) / 10.0f);
}

template<class Sources,class Enemy>
XMFLOAT3 NavalEnemyRenderRotationOriginalCpu(const Sources& sources, const Enemy& enemy)
{
    const float list = NavalSinkingEase(enemy.sinkingTimer / 6.0f);
    const float pitch = NavalSinkingEase((enemy.sinkingTimer - 1.0f) / 8.0f);
    const float wave = 1.0f - NavalSinkingEase(enemy.sinkingTimer / kNavalSinkingDuration);
    return {std::sin(sources.Time() * 1.15f + enemy.bobSeed) * 0.035f * wave + 0.38f * pitch,
        enemy.yaw, ShipBattleWaveRoll(enemy.bobSeed, sources.Time()) * wave +
        ShipBattleSideSign(enemy.side) * 0.62f * list};
}

template<class Sources,class Enemy>
XMFLOAT3 NavalEnemyRenderPositionOriginalCpu(const Sources& sources, const Enemy& enemy)
{
    return {enemy.worldPosition.x, enemy.worldPosition.y + ShipBattleWaveBob(enemy.bobSeed, sources.Time()) -
        NavalSinkingDepthOriginalCpu(enemy), enemy.worldPosition.z};
}

template<class Sources,class Enemy>
XMMATRIX NavalEnemyWorldMatrixOriginalCpu(const Sources& sources, const Enemy& enemy)
{
    const XMFLOAT3 r = sources.Rotation(enemy), p = sources.Position(enemy);
    return XMMatrixRotationRollPitchYaw(r.x, r.y, r.z) * XMMatrixTranslation(p.x, p.y, p.z);
}

template<class Sources,class Enemy>
bool NavalEnemyDeckEnabledOriginalCpu(const Sources& sources, const Enemy& enemy)
{
    return sources.RuntimeActive() && !sources.RuntimeFinished() && sources.Scene() == SceneKind::WorldMap &&
        enemy.active && enemy.faction == ShipEncounterFaction::Pirate && !sources.Sinking(enemy);
}

template<class Sources>
bool NavalEnemyDeckSupportOriginalCpu(const Sources& sources, const XMFLOAT3& position, float maxY, float& outY, int& outIndex)
{
    bool found = false;
    float best = -1e30f;
    outIndex = -1;
    for (int i = 0; i < kMaxShipBattleEnemyShips; ++i)
    {
        const auto& enemy = sources.Enemy(i);
        if (!sources.DeckEnabled(enemy)) continue;
        const auto& cache = sources.SupportCache(enemy,i);
        const XMFLOAT3 local = NavalTransformPoint(position, XMLoadFloat4x4(&cache.inverse));
        const auto hullKind=NavalEnemyHullKindOriginalCpu(enemy,0);
        const float halfWidth=hullKind==ShipHullKind::Warship ? 4.3f : 3.5f;
        if (std::abs(local.x) > halfWidth * kFixedShipAssetScale ||
            local.z < ShipHullStern(hullKind)-0.5f*kFixedShipAssetScale ||
            local.z > ShipHullBow(hullKind)+0.5f*kFixedShipAssetScale) continue;
        float lowest = 1e30f, shipBest = -1e30f;
        cache.Query(position,maxY,shipBest,lowest);
        // Same one-way support as the player ship; no under-hull promotion.
        if (position.y >= lowest - 0.10f && shipBest > best)
        { best = shipBest; outIndex = i; found = true; }
    }
    if (found) outY = best;
    return found;
}
