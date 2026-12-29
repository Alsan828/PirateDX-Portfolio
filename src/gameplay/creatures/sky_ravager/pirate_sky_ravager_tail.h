#pragma once
#include "pirate_sky_ravager_bite.h"
#include "pirate_sky_ravager_tail_motion.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

// One simulation-owned sweep. Visual tail ribbons never determine reach,
// attack timing, occlusion, or damage. Include after the shared world geometry.
namespace PirateSkyRavager::Tail
{
inline constexpr int HullDamage=24,ActorDamage=45;
inline constexpr float Radius=3.0f,SampleSpacing=1.5f,LosRadius=.035f;
// Cover the complete 3 m capsule between adjacent spatial samples, including
// a thin actor grazing its side. The same conservative volume hits blockers.
inline constexpr float QueryRadius=3.092329219f;
inline constexpr std::size_t MaximumSamples=48,MaximumRoster=2048,MaximumNearbyActors=256;
using Points=std::array<XMFLOAT3,5>;
inline bool running=false,queued=false;
inline float elapsed=0,side=1,startHeading=0,windowBegin=0,windowEnd=0;
inline std::array<XMFLOAT3,4> lastHitPoints{};
inline std::size_t hitCount=0;
inline std::uint64_t attackSerial=0;

namespace Detail
{
using Kind=BiteCollision::Kind;
struct ActorIdentity
{
    UnitTeam team=UnitTeam::Enemy;
    FootUnitKind kind=FootUnitKind::Pirate;
    int tier=0,maximumHealth=0,crew=-1,quest=-1,homeShip=-1;
};
struct ShipIdentity
{
    bool active=false;
    ShipEncounterFaction faction=ShipEncounterFaction::Pirate;
    EnemyShipRole role=EnemyShipRole::Assault;
    int tier=0,maximumHull=0;
    float bobSeed=0;
};
struct ActorProxy
{
    std::size_t index=0;
    XMFLOAT3 lower{},upper{},low{},high{};
    float radius=0;
};
struct Contact
{
    BiteCollision::Hit physical;
    int actor=-1;
    std::size_t order=0;
};
inline std::vector<ActorIdentity> actorIdentities;
inline std::vector<bool> actorsHit;
inline std::vector<ActorProxy> nearbyActors;
inline std::array<ShipIdentity,kMaxShipBattleEnemyShips> shipIdentities{};
inline std::array<bool,kMaxShipBattleEnemyShips> shipsHit{};
inline const FootUnit* actorStorage=nullptr;
inline std::uint32_t worldSeed=0;
inline SceneKind scene=SceneKind::WorldMap;
inline std::uint64_t sceneVersion=0;
inline float capturedTime=0;
inline bool captured=false;

inline ActorIdentity Identity(const FootUnit& actor)
{
    return {actor.team,actor.kind,actor.tier,actor.maxHealth,
        actor.crewIndex,actor.sideQuestId,actor.navalHomeShip};
}
inline ShipIdentity Identity(const ShipBattleEnemyShip& ship)
{return {ship.active,ship.faction,ship.role,ship.tier,ship.maxHull,ship.bobSeed};}
inline bool Same(const ActorIdentity& a,const ActorIdentity& b)
{
    return a.team==b.team && a.kind==b.kind && a.tier==b.tier && a.maximumHealth==b.maximumHealth &&
        a.crew==b.crew && a.quest==b.quest && a.homeShip==b.homeShip;
}
inline bool Same(const ShipIdentity& a,const ShipIdentity& b)
{
    return a.active==b.active && a.faction==b.faction && a.role==b.role && a.tier==b.tier &&
        a.maximumHull==b.maximumHull && a.bobSeed==b.bobSeed;
}
inline bool WorldReady()
{
    return PirateColossusTest::RuntimeEnabled() && OwnsPlayer() && Model::ready &&
        BiteCollision::Detail::Shared::ready && g_game.flow==GameFlow::Playing &&
        g_game.scene==SceneKind::WorldMap;
}
inline bool ContextMatches()
{
    if(!captured || !WorldReady() || g_game.worldSeed!=worldSeed || g_game.scene!=scene ||
        g_sceneCollisionVersion!=sceneVersion || !std::isfinite(g_game.timeSeconds) ||
        g_game.timeSeconds+1.e-4f<capturedTime || g_game.footUnits.data()!=actorStorage ||
        g_game.footUnits.size()!=actorIdentities.size())return false;
    for(std::size_t i=0;i<actorIdentities.size();++i)
        if(!Same(actorIdentities[i],Identity(g_game.footUnits[i])))return false;
    for(std::size_t i=0;i<shipIdentities.size();++i)
        if(!Same(shipIdentities[i],Identity(g_game.enemyShips[i])))return false;
    return true;
}
inline void ForgetContext()
{
    captured=false;actorStorage=nullptr;actorIdentities.clear();actorsHit.clear();nearbyActors.clear();
    shipsHit.fill(false);shipIdentities={};worldSeed=0;sceneVersion=0;capturedTime=0;
}
inline bool CaptureContext()
{
    if(!WorldReady() || g_game.footUnits.size()>MaximumRoster || !std::isfinite(g_game.timeSeconds))return false;
    // Units and enemy slots have no generation IDs. A local identity is the
    // attack serial + slot in this unchanged roster, guarded by every immutable
    // identity field. Never carry a hit bit across mutation or a new scene.
    // Same-address replacement with identical fields needs a future spawn ID.
    try {
        actorIdentities.clear();actorIdentities.reserve(g_game.footUnits.size());
        for(const auto& actor:g_game.footUnits)actorIdentities.push_back(Identity(actor));
        actorsHit.assign(actorIdentities.size(),false);nearbyActors.clear();nearbyActors.reserve(MaximumNearbyActors);
    } catch(...) {ForgetContext();return false;}
    for(std::size_t i=0;i<shipIdentities.size();++i)shipIdentities[i]=Identity(g_game.enemyShips[i]);
    shipsHit.fill(false);actorStorage=g_game.footUnits.data();worldSeed=g_game.worldSeed;scene=g_game.scene;
    sceneVersion=g_sceneCollisionVersion;capturedTime=g_game.timeSeconds;captured=true;
    return true;
}
inline XMFLOAT3 Lerp(const XMFLOAT3& a,const XMFLOAT3& b,float t)
{return Model::Add(a,Model::Mul(Model::Sub(b,a),t));}
inline XMFLOAT3 Minimum(const XMFLOAT3& a,const XMFLOAT3& b)
{return {std::min(a.x,b.x),std::min(a.y,b.y),std::min(a.z,b.z)};}
inline XMFLOAT3 Maximum(const XMFLOAT3& a,const XMFLOAT3& b)
{return {std::max(a.x,b.x),std::max(a.y,b.y),std::max(a.z,b.z)};}
inline bool Overlap(const XMFLOAT3& a,const XMFLOAT3& b,const XMFLOAT3& c,const XMFLOAT3& d)
{return a.x<=d.x && b.x>=c.x && a.y<=d.y && b.y>=c.y && a.z<=d.z && b.z>=c.z;}
inline bool PrepareActors(const XMFLOAT3& low,const XMFLOAT3& high)
{
    nearbyActors.clear();
    for(std::size_t i=0;i<g_game.footUnits.size();++i) {
        const auto& actor=g_game.footUnits[i];
        if(!actor.alive || actor.health<=0)continue;
        const auto base=Bite::ActorBase(actor);
        const float radius=FootUnitMeleeCollisionRadius(actor),height=FootUnitMeleeCollisionHeight(actor);
        if(!Model::Finite(base)||!std::isfinite(radius)||!std::isfinite(height)||radius<=0||radius>8||height<=0)return false;
        ActorProxy proxy;proxy.index=i;proxy.radius=radius;
        proxy.lower=Model::Add(base,{0,std::min(radius,height*.5f),0});
        proxy.upper=Model::Add(base,{0,std::max(height-radius,height*.5f),0});
        const XMFLOAT3 expand{radius,radius,radius};
        proxy.low=Model::Sub(Minimum(proxy.lower,proxy.upper),expand);
        proxy.high=Model::Add(Maximum(proxy.lower,proxy.upper),expand);
        if(!Overlap(low,high,proxy.low,proxy.high))continue;
        if(nearbyActors.size()>=MaximumNearbyActors)return false;
        nearbyActors.push_back(proxy);
    }
    return true;
}
inline bool FirstContact(const XMFLOAT3& from,const XMFLOAT3& to,float radius,Contact& output)
{
    output={};bool found=BiteCollision::Sweep(from,to,radius,output.physical);
    const XMFLOAT3 expand{radius,radius,radius};
    const auto low=Model::Sub(Minimum(from,to),expand),high=Model::Add(Maximum(from,to),expand);
    for(const auto& proxy:nearbyActors) {
        if(!Overlap(low,high,proxy.low,proxy.high))continue;
        BiteCollision::Hit candidate;
        if(!BiteCollision::SweepCapsule(from,to,radius,proxy.lower,proxy.upper,proxy.radius,candidate) ||
            (found && candidate.fraction>=output.physical.fraction-1.e-6f))continue;
        output.physical=candidate;output.actor=static_cast<int>(proxy.index);found=true;
    }
    return found;
}
inline bool Matches(const Contact& a,const Contact& b)
{
    if(a.actor>=0)return b.actor==a.actor;
    return b.actor<0 && a.physical.kind==Kind::EnemyShip && b.physical.kind==Kind::EnemyShip &&
        a.physical.enemyIndex==b.physical.enemyIndex;
}
inline bool VisibleFromRoot(const XMFLOAT3& root,const Contact& target)
{
    const auto delta=Model::Sub(target.physical.point,root);
    const float distance=std::sqrt(Model::Dot(delta,delta));
    if(!Model::Finite(root) || !std::isfinite(distance) || distance>120)return false;
    const int count=std::max(1,static_cast<int>(std::ceil(distance/60.0f)));
    for(int i=0;i<count;++i) {
        Contact contact;
        if(FirstContact(Lerp(root,target.physical.point,float(i)/count),
            Lerp(root,target.physical.point,float(i+1)/count),LosRadius,contact))return Matches(target,contact);
    }
    // Candidate generation is never sufficient proof of an unobstructed hit.
    return false;
}
inline bool Hostile(const Contact& contact)
{
    if(contact.actor>=0) {
        const auto& actor=g_game.footUnits[static_cast<std::size_t>(contact.actor)];
        return actor.alive && actor.health>0 && IsHostileToCrew(actor);
    }
    if(contact.physical.kind!=Kind::EnemyShip || contact.physical.enemyIndex<0)return false;
    const auto* ship=ActiveShipBattleEnemy(contact.physical.enemyIndex);
    return ship && ship->faction==ShipEncounterFaction::Pirate && !ship->surrendered &&
        ship->hull>0 && !IsShipBattleEnemySinking(*ship);
}
inline bool AlreadyHit(const Contact& contact)
{
    if(contact.actor>=0)return actorsHit[static_cast<std::size_t>(contact.actor)];
    return shipsHit[static_cast<std::size_t>(contact.physical.enemyIndex)];
}
inline bool Damage(const Contact& contact,const XMFLOAT3& source)
{
    if(contact.actor>=0) {
        const auto i=static_cast<std::size_t>(contact.actor);
        actorsHit[i]=true; // Seal before callbacks can mutate the roster.
        const auto& unit=g_game.footUnits[i];
        const auto actorSource=Bite::LegacyDeck(unit)?ShipVisualWorldToLocal(source,g_game.shipPosition,g_game.shipYaw):source;
        DamageFootUnit(i,PirateColossusDamage::ScaleDamage(ActorDamage),actorSource,3.0f,false,false);
        return true; // Living actors accept this call, including training dummies.
    }
    const auto i=static_cast<std::size_t>(contact.physical.enemyIndex);
    shipsHit[i]=true;
    const int before=g_game.enemyShips[i].hull;
    DamageEnemyShipHull(static_cast<int>(i),PirateColossusDamage::ScaleDamage(HullDamage),contact.physical.point,0.0f,true,false);
    return g_game.enemyShips[i].hull<before;
}
} // namespace Detail

inline void Cancel()
{
    running=queued=false;elapsed=windowBegin=windowEnd=0;hitCount=0;lastHitPoints={};
    Detail::ForgetContext();
}
inline void Reset() {Cancel();side=1;startHeading=0;}
inline bool Begin(float heading,float direction)
{
    if(running || queued || !std::isfinite(heading) || !std::isfinite(direction) || std::abs(direction)<1.e-6f)return false;
    if(!Detail::CaptureContext())return false;
    ++attackSerial;if(!attackSerial)++attackSerial;
    queued=true;elapsed=windowBegin=windowEnd=0;side=direction<0?-1.0f:1.0f;
    startHeading=std::remainder(heading,DirectX::XM_2PI);hitCount=0;lastHitPoints={};
    return true;
}
inline TailMotion::Pose Motion() {return TailMotion::Sample(elapsed,running,side);}
inline void Advance(float dt)
{
    windowBegin=windowEnd=0;hitCount=0;lastHitPoints={};
    if(!std::isfinite(dt) || dt<=0)return;
    if(!running && !queued)return;
    if(dt>.1f || !Detail::ContextMatches()) {Cancel();return;}
    if(queued){queued=false;running=true;elapsed=0;}
    const float before=elapsed;elapsed=std::min(elapsed+dt,TailMotion::Duration);
    if(before<TailMotion::ActiveEnd && elapsed>=TailMotion::ActiveBegin) {
        windowBegin=std::clamp((TailMotion::ActiveBegin-before)/dt,0.0f,1.0f);
        windowEnd=std::clamp((TailMotion::ActiveEnd-before)/dt,0.0f,1.0f);
    }
    if(elapsed>=TailMotion::Duration)running=false;
}
inline bool CommitStep(const Points& previous)
{
    using namespace Detail;
    hitCount=0;lastHitPoints={};
    if(windowEnd<=windowBegin)return false;
    if(!ContextMatches()){Cancel();return false;}
    const auto current=Model::tailPoints;
    Points from{},to{};
    for(std::size_t i=0;i<previous.size();++i) {
        const auto travel=Model::Sub(current[i],previous[i]);
        if(!Model::Finite(previous[i]) || !Model::Finite(current[i]) ||
            Model::Dot(travel,travel)>BiteCollision::MaxStepLength*BiteCollision::MaxStepLength) {Cancel();return false;}
        from[i]=Lerp(previous[i],current[i],windowBegin);to[i]=Lerp(previous[i],current[i],windowEnd);
    }
    XMFLOAT3 low=from[0],high=from[0];
    std::array<int,4> counts{};std::size_t samples=1;
    for(std::size_t i=0;i<from.size();++i) {
        low=Minimum(low,Minimum(from[i],to[i]));high=Maximum(high,Maximum(from[i],to[i]));
        if(i+1==from.size())continue;
        const auto a=Model::Sub(from[i+1],from[i]),b=Model::Sub(to[i+1],to[i]);
        const float length=std::sqrt(std::max(Model::Dot(a,a),Model::Dot(b,b)));
        if(!std::isfinite(length) || length>SampleSpacing*float(MaximumSamples)) {Cancel();return false;}
        counts[i]=std::max(1,static_cast<int>(std::ceil(length/SampleSpacing)));
        samples+=static_cast<std::size_t>(counts[i]);
    }
    if(samples>MaximumSamples){Cancel();return false;}
    // LOS also uses a finite radius around the root/contact line. Include its
    // fringe when retaining actor blockers for the shared immutable snapshot.
    const XMFLOAT3 expand{QueryRadius+LosRadius,QueryRadius+LosRadius,QueryRadius+LosRadius};
    if(!PrepareActors(Model::Sub(low,expand),Model::Add(high,expand))){Cancel();return false;}
    std::array<Contact,MaximumSamples> contacts{};std::size_t count=0,order=0;
    for(std::size_t segment=0;segment<counts.size();++segment) {
        for(int j=segment?1:0;j<=counts[segment];++j,++order) {
            const float u=float(j)/counts[segment];Contact contact;
            if(!FirstContact(Lerp(from[segment],from[segment+1],u),
                Lerp(to[segment],to[segment+1],u),QueryRadius,contact))continue;
            if(!Hostile(contact) || AlreadyHit(contact))continue;
            const auto root=Lerp(from[0],to[0],contact.physical.fraction);
            if(!VisibleFromRoot(root,contact))continue;
            contact.order=order;contacts[count++]=contact;
        }
    }
    // Query one unchanged accepted geometry snapshot, then commit contacts in
    // time order. A kill cannot open a hole for another sample in this step.
    std::sort(contacts.begin(),contacts.begin()+count,[](const Contact& a,const Contact& b) {
        return a.physical.fraction<b.physical.fraction ||
            (a.physical.fraction==b.physical.fraction && a.order<b.order);
    });
    bool applied=false;std::array<XMFLOAT3,4> points{};std::size_t hits=0;
    for(std::size_t i=0;i<count;++i) {
        if(!ContextMatches()){Cancel();break;}
        const auto& contact=contacts[i];
        if(!Hostile(contact) || AlreadyHit(contact))continue;
        const auto root=Lerp(from[0],to[0],contact.physical.fraction);
        if(Damage(contact,root)) {
            applied=true;if(hits<points.size())points[hits++]=contact.physical.point;
        }
        if(!ContextMatches()){Cancel();break;}
    }
    // Preserve feedback for hits already committed if a callback invalidated
    // the roster; cancellation still prevents every remaining hit.
    lastHitPoints=points;hitCount=hits;return applied;
}
} // namespace PirateSkyRavager::Tail
