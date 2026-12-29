#pragma once
#include "rendering/effects/pirate_explosion_wave_fan.h"
#include "pirate_leviathan_beam_water_chain.h"
#include "pirate_leviathan_beam_damage.h"
#include <limits>

// One material burst at a successfully committed pulse contact. Existing
// explosion and leviathan-water simulation own the entire residual lifetime.
namespace PirateColossusTest::BeamImpact
{
static_assert(PirateLeviathanBeamDamage::kMaxPointCount==PirateLeviathanBeamWaterChain::kMaxFollowupCount+1);
static_assert(PirateLeviathanBeamWaterChain::kMaxFollowupCount<=8);
inline float ImpactRadius(float shotRadius)
{return 4.0f+.88f*std::clamp(shotRadius,Beam::BeamRadius,Beam::MaxBeamRadius);}

// Conservative visual broad phase: reject the complete linking membrane if
// ANY nearby solid bounds overlap its corridor, including between wet rays.
// This is intentionally separate from the attack's exact centre-line query.
inline bool RibbonCorridorAwayFromSolids(const XMFLOAT3& from,const XMFLOAT3& to,float radius)
{
    // Include the forward curl, not only the roughly 2R transverse span.
    const float margin=radius*2.50f;
    const XMFLOAT3 lo{std::min(from.x,to.x)-margin,0,std::min(from.z,to.z)-margin};
    const XMFLOAT3 hi{std::max(from.x,to.x)+margin,0,std::max(from.z,to.z)+margin};
    const auto overlaps=[&](const XMFLOAT3& low,const XMFLOAT3& high) {
        return low.x<=hi.x && high.x>=lo.x && low.z<=hi.z && high.z>=lo.z;
    };
    bool nearLand=false;
    const auto land=[&](const auto& mesh) {
        if(!mesh.nodes.empty() && overlaps(mesh.nodes.front().lo,mesh.nodes.front().hi))nearLand=true;
    };
    if(PirateColossusTest::navalForms) {
        if(!BeamCollision::VisitNavalLand(lo,hi,land))return false;
    } else land(BeamCollision::Detail::island);
    if(nearLand)return false;
    const auto ship=[&](ShipHullKind kind,const XMMATRIX& world) {
        const auto& mesh=BeamCollision::Detail::HullFor(kind);
        if(mesh.nodes.empty())return true;
        const auto& bounds=mesh.nodes.front();
        constexpr float extent=(std::numeric_limits<float>::max)();
        XMFLOAT3 low{extent,0,extent},high{-extent,0,-extent};
        for(unsigned corner=0;corner<8;++corner) {
            XMFLOAT3 p;
            XMStoreFloat3(&p,XMVector3TransformCoord(XMVectorSet(
                corner&1?bounds.hi.x:bounds.lo.x,corner&2?bounds.hi.y:bounds.lo.y,
                corner&4?bounds.hi.z:bounds.lo.z,1),world));
            low.x=std::min(low.x,p.x);low.z=std::min(low.z,p.z);
            high.x=std::max(high.x,p.x);high.z=std::max(high.z,p.z);
        }
        return overlaps(low,high);
    };
    if(ship(g_ownShipHullKind,ShipVisualWorldMatrix(g_game.shipPosition,g_game.shipYaw)))return false;
    for(const auto& enemy:g_game.enemyShips)
        if(enemy.active && !NavalEnemyFullySubmerged(enemy) && ship(enemy.hullKind,NavalEnemyWorldMatrix(enemy)))return false;
    return true;
}

inline int ApplyWaterDamage(const XMFLOAT3& point,float radius)
{
    if(g_game.flow!=GameFlow::Playing || g_game.scene!=SceneKind::WorldMap ||
        !IsShipBattleActive() || g_game.shipBattlePhase==ShipBattlePhase::VictoryChoice ||
        !Model::Finite(point) || !std::isfinite(radius) || radius<=0)return 0;
    int total=0;
    for(int index=0;index<kMaxShipBattleEnemyShips;++index) {
        const auto& enemy=g_game.enemyShips[static_cast<std::size_t>(index)];
        if(!enemy.active || enemy.faction!=ShipEncounterFaction::Pirate || enemy.surrendered ||
            IsShipBattleEnemySinking(enemy) || NavalEnemyFullySubmerged(enemy))continue;
        const auto contact=BeamCollision::ClosestWaterHull(enemy,point);
        const int damage=PirateLeviathanBeamDamage::WaterDamage(contact.distance,radius);
        if(damage<=0 || !BeamCollision::WaterDamageLineClear(point,contact.point))continue;
        // The hull entry does not range-test and clamps zero to one. Crew are
        // handled once below, not once again for every nearby damaged ship.
        total+=std::min(enemy.hull,damage);
        DamageEnemyShipHull(index,damage,contact.point,0.0f,true,false);
    }
    const bool worldActors=NavalRuntimeActive();
    const auto actorSource=worldActors?point:ShipVisualWorldToLocal(point,g_game.shipPosition,g_game.shipYaw);
    for(std::size_t index=0;index<g_game.footUnits.size();++index) {
        const auto& unit=g_game.footUnits[index];
        if(!unit.alive || unit.team!=UnitTeam::Enemy)continue;
        if(unit.navalHomeShip>0 && unit.navalHomeShip<=kMaxShipBattleEnemyShips) {
            const auto& owner=g_game.enemyShips[static_cast<std::size_t>(unit.navalHomeShip-1)];
            if(owner.active && (owner.surrendered || owner.faction!=ShipEncounterFaction::Pirate))continue;
        }
        const float distance=Length3D(Sub3D(unit.position,actorSource));
        const int damage=PirateLeviathanBeamDamage::WaterDamage(distance,radius)/2;
        if(damage<=0)continue;
        const auto worldPoint=worldActors?unit.position:
            ShipVisualLocalToWorld(unit.position,g_game.shipPosition,g_game.shipYaw);
        if(!BeamCollision::WaterDamageLineClear(point,worldPoint))continue;
        DamageFootUnit(index,damage,actorSource,2.6f,false,true);
    }
    return total;
}

inline void CollectWaterBursts(float dt,std::vector<BeamWaterBurstRequest>& requests)
{
    auto& pulses=g_game.beamWaterPulses;
    if(g_game.flow!=GameFlow::Playing || g_game.scene!=SceneKind::WorldMap) {pulses.clear();return;}
    if(g_game.pauseMenuOpen || !std::isfinite(dt) || dt<=0)return;
    for(auto& pulse:pulses) {
        if(pulse.worldSeed!=g_game.worldSeed) {pulse.active=false;continue;}
        if(pulse.firstFrame) {pulse.firstFrame=false;continue;}
        pulse.age+=dt;
        const auto plan=PirateLeviathanBeamWaterChain::Make(pulse.radius,
            {std::sin(pulse.yaw),0,std::cos(pulse.yaw)},pulse.seed,pulse.rows);
        if(!plan.valid) {pulse.active=false;continue;}
        while(pulse.next<plan.count && pulse.active) {
            const auto& stage=plan.stages[pulse.next];
            if(pulse.age<stage.delay)break;
            const unsigned stageIndex=pulse.next++;
            // Each ray starts at its own earlier row, never at the sibling
            // beside it. A blocked branch cannot cancel unrelated lanes.
            if(stage.parent<0 ? pulse.originBlocked :
                !(pulse.openMask&(1u<<stage.parent)))continue;
            const auto previous=stage.parent<0?pulse.origin:pulse.points[stage.parent];
            XMFLOAT3 point{pulse.origin.x+stage.offset.x,0,pulse.origin.z+stage.offset.y};
            BeamCollision::Hit blocker;
            bool covered=false,contactVisual=true;
            // A moving live hull can cover the old wet point between stages.
            // Start-inside rays find an exit; seal this contact here instead
            // of letting the pulse travel through the ship's interior.
            for(std::size_t index=0;index<g_game.enemyShips.size();++index) {
                const auto& enemy=g_game.enemyShips[index];
                if(!enemy.active || NavalEnemyFullySubmerged(enemy))continue;
                const auto hull=BeamCollision::ClosestWaterHull(enemy,previous);
                if(hull.distance>1.e-4f)continue;
                blocker.kind=BeamCollision::Kind::EnemyShip;blocker.enemyIndex=static_cast<int>(index);
                blocker.point=hull.point;
                float nx=hull.point.x-previous.x,nz=hull.point.z-previous.z;
                const float length=std::hypot(nx,nz);
                if(length>.001f) {nx/=length;nz/=length;}
                else {nx=-plan.heading.x;nz=-plan.heading.y;}
                point={hull.point.x+nx*.15f,0,hull.point.z+nz*.15f};
                // Exactly on the boundary, the fallback heading may point
                // into the hull. Only show water at a verified exterior point.
                if(BeamCollision::ClosestWaterHull(enemy,point).distance<=1.e-4f)
                    point={hull.point.x-nx*.15f,0,hull.point.z-nz*.15f};
                const bool exterior=BeamCollision::ClosestWaterHull(enemy,point).distance>1.e-4f;
                const float water=ShipPhysicsWaveHeightAt(point.x,point.z,g_game.timeSeconds);
                if(exterior && std::isfinite(water) && ShipWake::WetAt({point.x,point.z})>0 &&
                    ExplosionBubbleSolidHeightAt({point.x,water+.025f,point.z},.025f)<water)point.y=water+.025f;
                else {point=previous;contactVisual=false;}
                covered=true;break;
            }
            if(covered) {
                // A shared anchor swallowed by a moving hull is consumed
                // once, rather than repeated by every child of that anchor.
                if(stage.parent<0)pulse.originBlocked=true;
                else pulse.openMask=static_cast<std::uint8_t>(pulse.openMask&~(1u<<stage.parent));
            }
            const bool clear=!covered && BeamCollision::WaterChainSegmentClear(previous,point,&blocker);
            if(!clear && blocker.kind!=BeamCollision::Kind::EnemyShip)continue;
            const bool visual=contactVisual && pulse.visual && ShipWake::state.initialized &&
                g_game.debugShipWakeWaveFieldEnabled && g_game.debugShipWakeEmissionEnabled &&
                !g_game.debugShipWakeMapFrozen;
            requests.push_back({point,stage.radius,plan.yaw,stage.pressure,stage.seed,visual,pulse.worldSeed});
            // Only the already verified wet parent segment may stretch the
            // presentation. This never creates another damage point or ray.
            if(clear && visual) {
                const float dx=point.x-previous.x,dz=point.z-previous.z;
                const float span=std::hypot(dx,dz);
                bool corridor=std::isfinite(span) && span>.001f &&
                    RibbonCorridorAwayFromSolids(previous,point,stage.radius);
                // The wide linking membrane also needs wet, unobstructed
                // flanks. Query copies only: a failed visual corridor cannot
                // move the authoritative hit or close a damage branch.
                for(int side=-1;side<=1 && corridor;side+=2) {
                    const float width=stage.radius*1.15f*float(side);
                    const float sx=dz/span*width,sz=-dx/span*width;
                    const XMFLOAT3 from{previous.x+sx,previous.y,previous.z+sz};
                    XMFLOAT3 to{point.x+sx,point.y,point.z+sz};
                    corridor=BeamCollision::WaterChainSegmentClear(from,to);
                }
                if(corridor)requests.back().ribbonBack={-dx,0,-dz};
            }
            if(clear) {
                pulse.points[stageIndex]=point;
                pulse.openMask=static_cast<std::uint8_t>(pulse.openMask|(1u<<stageIndex));
            }
        }
        if(pulse.next>=plan.count)pulse.active=false;
    }
    pulses.erase(std::remove_if(pulses.begin(),pulses.end(),[](const auto& pulse){return !pulse.active;}),pulses.end());
}

inline void WaterFan(const BeamCollision::Hit& hit,const XMFLOAT3& incoming,float radius,
    std::uint32_t seed=0)
{
    // Unequal sectors follow the impact footprint; no persistent circle decal.
    // These are the same propagating LEVI packets that support the original ship.
    const float yaw=std::atan2(incoming.x,incoming.z);
    const float speed=std::sqrt(9.81f*radius);
    for(int sector=0;sector<ExplosionWaveFan::Count;++sector) {
        const auto fan=ExplosionWaveFan::Make(yaw,radius,sector,seed);
        const auto out=fan.direction;
        XMFLOAT3 point{hit.point.x+fan.offset.x,hit.point.y,
            hit.point.z+fan.offset.y};
        point.y=Contacts::AmbientHeight(point);
        if(!Model::Finite(point)||!Water::Wet(point))continue;
        ShipWake::Particle wave;
        if(Water::AddWave(point,out,fan.radius,fan.width,
            fan.amplitude/ShipWake::kWaveDisplacementGain,
            fan.wavelength,fan.life,false,&wave))
            Water::BeginSwimBreaker(wave,speed,Model::length,true);
        Water::Foam(point,out,fan.foamWidth,fan.foamRadius,fan.foamEnergy,fan.foamLife);
        // The fuller water footprint keeps the original six airborne groups.
        if((sector&1)!=0)continue;
        const float variation=fan.variation;
        const float forward=std::max(0.0f,out.x*incoming.x+out.y*incoming.z);
        const float power=variation*(.80f+.30f*forward);
        const float angle=std::atan2(out.x,out.y);
        // Large ligaments break into beads and fall under existing gravity.
        // Their finite spawn count is independent of frame rate/beam duration.
        const float outward=speed*(.65f+.30f*forward);
        const XMFLOAT3 velocity{out.x*outward,speed*(1.18f+.26f*variation),out.y*outward};
        point.y+=radius*.10f;
        const float width=radius*(.075f+.035f*variation);
        const float life=std::clamp(2*velocity.y/9.81f+.40f,2.0f,6.8f);
        Water::Spawn(Water::Kind::Tongue,point,velocity,width,width*3.8f,width*.85f,
            life,angle,power);
        Water::Spawn(Water::Kind::Droplet,point,
            {velocity.x*1.18f,velocity.y*.84f,velocity.z*1.18f},
            width*.42f,width*1.3f,width*.38f,life,angle,power*.85f);
    }
}
inline void Emit(const BeamCollision::Hit& hit,const XMFLOAT3& incoming,float shotRadius,unsigned rows)
{
    if(hit.kind==BeamCollision::Kind::None || !std::isfinite(hit.distance)||hit.distance<=.05f || !Model::Finite(hit.point)||
        !Model::Finite(hit.normal)||!Model::Finite(incoming)||!std::isfinite(shotRadius))return;
    const bool water=hit.kind==BeamCollision::Kind::Water;
    const bool ship=hit.kind==BeamCollision::Kind::OwnShip||hit.kind==BeamCollision::Kind::EnemyShip;
    const float radius=ImpactRadius(shotRadius);
    const auto surface=water?ExplosionSurfaceKind::Water:ship?ExplosionSurfaceKind::Wood:ExplosionSurfaceKind::Stone;
    const auto style=water||ship?ExplosionStyle::GroundImpact:ExplosionStyle::RockImpact;
    // Same material flash, pressure shell, seeded fragments, crown and sound
    // as cannon hits. This helper has no damage or projectile transaction.
    const WaterImpactInput waterInput{water?WaterImpactKind::BeamRibbon:WaterImpactKind::SurfaceBlast,incoming};
    SpawnMaterialExplosion(hit.point,1.55f,radius,std::atan2(incoming.x,incoming.z),
        style,hit.normal,0.0f,static_cast<int>(surface),waterInput);
    if(water) {
        // The just-appended event still owns crown/drops/mist. Its directional
        // LEVI packets own water displacement, without two extra cannon rings.
        auto& event=g_game.explosions.back();
        event.waterImpulseApplied=event.waterCollapseApplied=true;
        const auto plan=PirateLeviathanBeamWaterChain::Make(radius,incoming,event.seed,rows);
        if(plan.valid) {
            BeamWaterPulse pulse;
            pulse.origin=event.position;pulse.radius=radius;pulse.yaw=plan.yaw;
            pulse.rows=static_cast<std::uint8_t>(std::clamp(rows,1u,PirateLeviathanBeamWaterChain::kMaxRows));
            pulse.seed=event.seed;pulse.worldSeed=g_game.worldSeed;
            pulse.visual=ShipWake::state.initialized && g_game.debugShipWakeWaveFieldEnabled &&
                g_game.debugShipWakeEmissionEnabled && !g_game.debugShipWakeMapFrozen;
            g_game.beamWaterPulses.push_back(pulse);
        }
        WaterFan(hit,incoming,radius,event.seed);
    }
}
}
