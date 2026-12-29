#pragma once
#include "resources/town/generated/gw02_cellar_ladder.h"

// The surface-repair model was independently rechecked at all 170 capsule
// samples. Its 24 ladder parts and generated route are byte-identical to the
// original; only unrelated facade geometry changes the whole-model signature.
// Evidence: town_surface_overlap_b/gw02_ladder_candidate_r1/generated_header_review.json.
inline constexpr uint64_t kTownCellarSurfaceModelSignature = 7488539088360420596ull;

inline const GoldenwakeWorldBuilding* TownCellarLadderBuilding()
{
    if (g_game.flow != GameFlow::Playing || !IsWorldIslandWalk() || !g_townPreview.enabled || !g_townPreview.worldInstance ||
        g_townPreview.worldSeed != g_game.worldSeed ||
        g_townPreview.islandIndex != g_game.activeWorldIslandIndex) return nullptr;
    for (const auto& building : g_goldenwakeWorld.buildings)
        if (building.id == "GW02" && (building.signature == pirate::town_cellar::kModelSignature ||
            building.signature == kTownCellarSurfaceModelSignature))
            return &building;
    return nullptr;
}

inline bool TownCellarLadderActive()
{
    return g_game.townLadder.active && g_game.playerHealth > 0 && g_game.playerHitReactionTimer<=0 &&
        g_game.townLadder.islandIndex == g_game.activeWorldIslandIndex &&
        g_game.townLadder.worldSeed == g_game.worldSeed && TownCellarLadderBuilding();
}

inline XMFLOAT3 TownCellarFoot(const GoldenwakeWorldBuilding& building, size_t index)
{
    const auto& p = pirate::town_cellar::kAscendingFeet[index];
    const auto& island = g_game.islands[static_cast<size_t>(g_game.activeWorldIslandIndex)];
    const float c=std::cos(building.yaw), s=std::sin(building.yaw);
    return {island.position.x+building.position.x+building.scale*(c*p.x+s*p.z),
            building.position.y+building.scale*p.y,
            island.position.z+building.position.z+building.scale*(-s*p.x+c*p.z)};
}

inline float TownLadderDistance(const XMFLOAT3& a,const XMFLOAT3& b)
{
    const float x=a.x-b.x,y=a.y-b.y,z=a.z-b.z;
    return std::sqrt(x*x+y*y+z*z);
}

inline bool TownCellarLadderCanStart(bool ascending, float& distance)
{
    const auto* building=TownCellarLadderBuilding();
    if (!building || g_game.townLadder.active || g_game.playerHealth<=0 ||
        g_game.playerControlLockTimer>0 || g_game.playerClimbingShipLadder ||
        g_game.playerDodgeActive || g_game.playerGrappleActive || g_game.playerGrappleFiring ||
        g_game.playerGrappleRetracting || g_game.playerItemUseActive ||
        g_game.playerMeleeActive || g_game.playerHitReactionTimer>0 || std::abs(g_game.jumpVelocity)>.02f)
        return false;
    const auto foot=TownCellarFoot(*building,ascending?0:pirate::town_cellar::kAscendingFeet.size()-1);
    distance=TownLadderDistance(g_game.captainPosition,foot);
    return distance<=.15f && std::abs(g_game.captainPosition.y-foot.y)<=.05f;
}

inline bool BeginTownCellarLadder(bool ascending)
{
    float distance=0;
    if (!TownCellarLadderCanStart(ascending,distance)) return false;
    auto& traversal=g_game.townLadder;traversal={};traversal.active=true;traversal.ascending=ascending;
    traversal.islandIndex=g_game.activeWorldIslandIndex;traversal.worldSeed=g_game.worldSeed;
    traversal.approachStart=g_game.captainPosition;
    g_game.playerControlLockTimer=.25f;
    g_game.playerRangedAiming=false;g_game.playerGuardActive=false;g_game.playerBowCharging=false;
    g_game.playerBowExplosiveCharging=false;g_game.playerJumpBufferTimer=0;
    g_game.playerAttackInputBufferTimer=0;g_game.playerDodgeInputBufferTimer=0;g_game.playerGuardInputBufferTimer=0;
    g_game.playerPlanarVelocity={};g_game.jumpVelocity=0;
    return true;
}

inline void StopTownCellarLadder()
{
    g_game.townLadder={};g_game.playerPlanarVelocity={};g_game.playerMoving=false;
    if (g_game.playerControlLockTimer<=.2501f) g_game.playerControlLockTimer=0;
    g_game.jumpVelocity=0;
    g_game.playerJumpBufferTimer=0;g_game.playerAttackInputBufferTimer=0;
    g_game.playerDodgeInputBufferTimer=0;g_game.playerGuardInputBufferTimer=0;
}

inline void UpdateTownCellarLadder(float dt)
{
    if (!TownCellarLadderActive()) { StopTownCellarLadder();return; }
    const auto& building=*TownCellarLadderBuilding();auto& traversal=g_game.townLadder;
    constexpr size_t count=pirate::town_cellar::kAscendingFeet.size();
    auto point=[&](size_t i) { return TownCellarFoot(building,traversal.ascending?i:count-1-i); };
    const auto start=point(0);
    g_game.playerControlLockTimer=std::max(g_game.playerControlLockTimer,.25f);g_game.playerPlanarVelocity={};g_game.jumpVelocity=0;
    g_game.captainYaw=building.yaw+kPi;g_game.playerMoving=false;
    if (traversal.approaching)
    {
        traversal.approachTime=std::min(.20f,traversal.approachTime+dt);
        const float t=SmoothStep01(traversal.approachTime/.20f);
        const auto from=traversal.approachStart;
        const XMFLOAT3 target{from.x+(start.x-from.x)*t,from.y+(start.y-from.y)*t,from.z+(start.z-from.z)*t};
        // The short alignment move still obeys ordinary horizontal collision.
        MoveCaptainCapsuleHorizontal({target.x-g_game.captainPosition.x,0,target.z-g_game.captainPosition.z});
        if (Length2D(g_game.captainPosition,target)>.025f) { StopTownCellarLadder();return; }
        g_game.captainPosition.y=target.y;g_game.captainY=target.y;
        if (traversal.approachTime>=.20f) traversal.approaching=false;
        return;
    }
    float total=0;for (size_t i=1;i<count;++i) total+=TownLadderDistance(point(i-1),point(i));
    traversal.distance=std::min(total,traversal.distance+dt*building.scale*.90f);
    float remaining=traversal.distance;XMFLOAT3 position=point(count-1);
    for (size_t i=1;i<count;++i)
    {
        const auto a=point(i-1),b=point(i);const float length=TownLadderDistance(a,b);
        if (remaining<=length)
        {
            const float t=remaining/std::max(.00001f,length);
            position={a.x+(b.x-a.x)*t,a.y+(b.y-a.y)*t,a.z+(b.z-a.z)*t};break;
        }
        remaining-=length;
    }
    // Only this signature-locked, offline-inspected route bypasses the ladder's
    // own solid rungs. Normal gravity/collision resumes at the exact landing.
    g_game.captainPosition=position;g_game.captainY=position.y;
    const float sourceHeight=(position.y-building.position.y)/building.scale;
    traversal.posePhase=(sourceHeight-pirate::town_cellar::kAscendingFeet[1].y)/pirate::town_cellar::kRungSpacing;
    traversal.poseBlend=SmoothStep01(Clamp01(std::min(traversal.distance,total-traversal.distance)/(building.scale*.30f)));
    g_game.playerWasAirborne=false;g_game.playerAirborneTimer=0;g_game.playerPeakFallSpeed=0;
    if (traversal.distance>=total) StopTownCellarLadder();
}
