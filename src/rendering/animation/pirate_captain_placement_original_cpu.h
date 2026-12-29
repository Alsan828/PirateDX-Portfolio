#pragma once
#include <cstdint>
#include <cstddef>
#include <stdexcept>
#include <memory>
#include <utility>
struct CaptainPlacementDefaultSourcesCpu
{
    const GameState& State() const {return g_game;}
    bool LocalCombat() const {return IsLocalCombatScene();}
    bool WorldDeckWalk() const {return IsWorldDeckWalk();}
    bool WorldSwimming() const {return IsWorldSwimming();}
    bool WorldIslandWalk() const {return IsWorldIslandWalk();}
    XMFLOAT3 WorldFromShipLocal() const {return CaptainWorldPositionFromShipLocal();}
    bool GangwaySupport(const XMFLOAT3& p,float y,float& support) const
    {return NavalGangwaySupport(p,y,support);}
    bool EnemyDeckSupport(const XMFLOAT3& p,float y,float& support,int& index) const
    {return NavalEnemyDeckSupport(p,y,support,index);}
    bool InsideShipDeck(const XMFLOAT3& p,float margin) const
    {return IsInsideWorldShipDeckPosition(p,margin);}
    XMFLOAT3 ShipLocalToWorld(const XMFLOAT3& p,const XMFLOAT3& origin,float yaw) const
    {return ShipVisualLocalToWorld(p,origin,yaw);}
    float WaterSurface(const XMFLOAT3& p) const {return PlayerWaterSurfaceY(p);}
};
template<class Sources>
XMFLOAT3 CaptainWorldPositionOriginalCpu(const Sources& sources)
{
    const auto& state=sources.State();
    if (state.mode == PlayerMode::ShipSteering)
    {
        return sources.WorldFromShipLocal();
    }
    if (state.mode == PlayerMode::DeckWalk)
    {
        if (state.scene == SceneKind::ShipDeck)
        {
            return state.captainPosition;
        }
        return state.captainPosition;
    }
    if (state.mode == PlayerMode::IslandWalk || state.mode == PlayerMode::Swimming)
    {
        return state.captainPosition;
    }
    return state.shipPosition;
}
template<class Sources>
XMFLOAT3 CaptainVisualBasePositionOriginalCpu(const Sources& sources)
{
    const auto& state=sources.State();
    XMFLOAT3 position = CaptainWorldPositionOriginalCpu(sources);
    if (sources.LocalCombat())
    {
        position.y = state.captainY + CharacterVisualRootLift(kCaptainVisualScale);
    }
    else if (sources.WorldDeckWalk())
    {
        if (PirateLeviathanRider::OwnsVisual())
        {
            position.y = state.captainPosition.y + CharacterVisualRootLift(kCaptainVisualScale);
            return position;
        }
        float enemyY = 0.0f;
        int enemyIndex = -1;
        if (sources.GangwaySupport(position, position.y + 0.14f, enemyY) ||
            sources.EnemyDeckSupport(position, position.y + 0.14f, enemyY, enemyIndex))
        {
            position.y += CharacterVisualRootLift(kCaptainVisualScale);
            return position;
        }
        if (!sources.InsideShipDeck(position, 0.04f))
        {
            // After walking off the hull the actor remains in the ordinary
            // airborne walk state until water contact. It is no longer owned
            // by the moving ship transform during that fall.
            position.y = state.captainPosition.y + CharacterVisualRootLift(kCaptainVisualScale);
            return position;
        }
        // Deck-plane grounding writes captainLocal.y back to kDeckGroundY.
        // Object-top grounding deliberately keeps the higher local support Y.
        // Do not discard that offset when jumpVelocity becomes zero: doing so
        // rendered a correctly grounded captain back down on the deck on the
        // exact frame they landed on a cabin, helm, rail, or other ship block.
        const float verticalOffset = std::max(0.0f, state.captainLocal.y - kDeckGroundY);
        const XMFLOAT3 visualLocal{
            state.captainLocal.x,
            kDeckGroundY,
            state.captainLocal.z};
        position = sources.ShipLocalToWorld(visualLocal, state.shipPosition, state.shipYaw);
        position.y += verticalOffset + CharacterVisualRootLift(kCaptainVisualScale);
    }
    else if (state.playerClimbingShipLadder)
    {
        // Keep the entry's Swimming or IslandWalk mode until the deck handoff.
        // Do not clamp the climbing visual root back to the waterline.
        position.y = state.captainPosition.y + CharacterVisualRootLift(kCaptainVisualScale);
    }
    else if (sources.WorldSwimming())
    {
        const float waterY = sources.WaterSurface(position);
        const float surfaceY = waterY + kSwimSurfaceOffset;
        if (position.y > surfaceY + 0.03f)
        {
            // Grapples and other preserved-motion entries may put Swimming in
            // an airborne pre-contact phase. Render the actual falling body;
            // never clamp an above-water actor down to the surface.
            position.y += CharacterVisualRootLift(kCaptainVisualScale);
        }
        else
        {
            position.y = std::min(position.y, surfaceY);
        }
    }
    else if (sources.WorldIslandWalk())
    {
        position.y = state.captainPosition.y;
        position.y += CharacterVisualRootLift(kCaptainVisualScale);
    }
    return position;
}
