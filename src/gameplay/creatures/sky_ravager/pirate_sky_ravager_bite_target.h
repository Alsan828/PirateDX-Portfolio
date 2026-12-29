#pragma once
#include "pirate_sky_ravager_bite.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

// Guidance only. This header never moves an actor, applies damage, or changes
// the bite clock. The controller gates Refresh/Begin behind held predator view
// and calls Advance only for simulated time, never while paused or unfocused.
namespace PirateSkyRavager::BiteTarget
{
inline constexpr float AimRange=400,NearRange=120,DiveRange=280;
inline constexpr float MinimumDrop=20,MinimumDiveAngle=15,MaximumDiveAngle=70;
inline constexpr float Lifetime=2.5f,MaximumTargetTravel=80,QueryRadius=.035f;
inline constexpr float AcquireDegrees=8.0f,RetainDegrees=11.0f;
enum class Kind {None,Ship,Actor};
struct Target
{
    Kind kind=Kind::None;
    int index=-1;
    XMFLOAT3 point{},localPoint{},initialPoint{};
    std::uint32_t worldSeed=0;
    SceneKind scene=SceneKind::WorldMap;
    float capturedTime=0,shipBobSeed=0;
    int tier=0,maximumHealth=0,crewIndex=-1,questId=-1,homeShip=-1;
    FootUnitKind actorKind=FootUnitKind::Pirate;
    const FootUnit* actorStorage=nullptr;
    std::size_t actorCount=0;
};
inline Target selected{},committed{};
inline bool selectedValid=false,selectedReady=false,running=false;
inline float elapsed=0;

namespace Detail
{
struct TraceHit
{
    BiteCollision::Hit physical;
    int actor=-1;
    bool found=false;
};
inline bool GeometryReady()
{return BiteCollision::Detail::Shared::ready;}
inline bool HostileShip(int index)
{
    const auto* ship=ActiveShipBattleEnemy(index);
    return ship && ship->faction==ShipEncounterFaction::Pirate && !ship->surrendered &&
        ship->hull>0 && !IsShipBattleEnemySinking(*ship) && !NavalEnemyFullySubmerged(*ship);
}
inline bool HostileActor(const FootUnit& actor)
{return actor.alive && actor.health>0 && IsHostileToCrew(actor);}
inline XMFLOAT3 Transform(const XMFLOAT3& point,const XMMATRIX& matrix)
{
    XMFLOAT3 result;
    XMStoreFloat3(&result,XMVector3TransformCoord(XMLoadFloat3(&point),matrix));
    return result;
}
inline bool Trace(const XMFLOAT3& from,const XMFLOAT3& to,TraceHit& result)
{
    result={};
    if(!GeometryReady() || !Model::Finite(from) || !Model::Finite(to))return false;
    const auto delta=Model::Sub(to,from);
    const float distance=std::sqrt(Model::Dot(delta,delta));
    if(!std::isfinite(distance) || distance>AimRange+.1f)return false;
    // Stay below the collision helper's 64 m bound, including rounding at
    // far world coordinates. Each actor competes with the same solid hit.
    const int count=std::max(1,static_cast<int>(std::ceil(distance/60.0f)));
    for(int step=0;step<count;++step) {
        const auto a=Model::Add(from,Model::Mul(delta,float(step)/float(count)));
        const auto b=Model::Add(from,Model::Mul(delta,float(step+1)/float(count)));
        TraceHit nearest;
        nearest.found=BiteCollision::Sweep(a,b,QueryRadius,nearest.physical);
        for(std::size_t index=0;index<g_game.footUnits.size();++index) {
            const auto& actor=g_game.footUnits[index];
            // A living friendly is a physical blocker, never an aim target.
            if(!actor.alive || actor.health<=0)continue;
            const auto base=Bite::ActorBase(actor);
            const float radius=FootUnitMeleeCollisionRadius(actor),height=FootUnitMeleeCollisionHeight(actor);
            const auto lower=Model::Add(base,{0,std::min(radius,height*.5f),0});
            const auto upper=Model::Add(base,{0,std::max(height-radius,height*.5f),0});
            BiteCollision::Hit hit;
            if(!BiteCollision::SweepCapsule(a,b,QueryRadius,lower,upper,radius,hit) ||
                (nearest.found && hit.fraction>=nearest.physical.fraction-1.e-6f))continue;
            nearest.physical=hit;nearest.actor=static_cast<int>(index);nearest.found=true;
        }
        if(nearest.found) {result=nearest;return true;}
    }
    return true; // A valid query can have no solid contact; water is ignored.
}
inline bool Matches(const TraceHit& hit,const Target& target)
{
    if(target.kind==Kind::Actor)return hit.actor==target.index;
    return target.kind==Kind::Ship && hit.actor<0 &&
        hit.physical.kind==BiteCollision::Kind::EnemyShip && hit.physical.enemyIndex==target.index;
}
inline bool VisibleFromMouth(const Target& target,const XMFLOAT3& mouth,const XMFLOAT3& point)
{
    TraceHit first;
    if(!Trace(mouth,point,first))return false;
    // An earlier surface of the selected hull is still that target. The
    // separate real bite sweep resolves that nearer physical contact once.
    return !first.found || Matches(first,target);
}
inline bool Eligible(const XMFLOAT3& mouth,const XMFLOAT3& root,const XMFLOAT3& point)
{
    if(!Model::Finite(mouth)||!Model::Finite(root)||!Model::Finite(point))return false;
    const auto delta=Model::Sub(point,mouth);
    const float distance=std::sqrt(Model::Dot(delta,delta));
    if(distance<=NearRange)return true;
    if(distance>DiveRange || root.y-point.y<MinimumDrop)return false;
    const float angle=std::atan2(-delta.y,std::hypot(delta.x,delta.z))*180.0f/DirectX::XM_PI;
    return angle>=MinimumDiveAngle && angle<=MaximumDiveAngle;
}
inline bool Capture(const TraceHit& hit,Target& target)
{
    target={};target.point=target.initialPoint=hit.physical.point;
    target.worldSeed=g_game.worldSeed;target.scene=g_game.scene;target.capturedTime=g_game.timeSeconds;
    if(!Model::Finite(target.point))return false;
    if(hit.actor>=0) {
        const auto index=static_cast<std::size_t>(hit.actor);
        if(index>=g_game.footUnits.size())return false;
        const auto& actor=g_game.footUnits[index];
        if(!HostileActor(actor))return false;
        target.kind=Kind::Actor;target.index=hit.actor;
        target.localPoint=Model::Sub(target.point,Bite::ActorBase(actor));
        target.actorStorage=g_game.footUnits.data();target.actorCount=g_game.footUnits.size();
        target.actorKind=actor.kind;target.tier=actor.tier;target.maximumHealth=actor.maxHealth;
        target.crewIndex=actor.crewIndex;target.questId=actor.sideQuestId;target.homeShip=actor.navalHomeShip;
        return true;
    }
    if(hit.physical.kind!=BiteCollision::Kind::EnemyShip || !HostileShip(hit.physical.enemyIndex))return false;
    const auto& ship=g_game.enemyShips[static_cast<std::size_t>(hit.physical.enemyIndex)];
    XMVECTOR determinant;
    const auto inverse=XMMatrixInverse(&determinant,NavalEnemyWorldMatrix(ship));
    const float value=XMVectorGetX(determinant);
    if(!std::isfinite(value) || std::abs(value)<1.e-10f)return false;
    target.kind=Kind::Ship;target.index=hit.physical.enemyIndex;
    target.localPoint=Transform(target.point,inverse);target.shipBobSeed=ship.bobSeed;
    target.tier=ship.tier;target.maximumHealth=ship.maxHull;
    return Model::Finite(target.localPoint);
}

struct AimFrame
{
    XMFLOAT3 eye{},forward{},right{},up{};
};
struct Candidate
{
    XMFLOAT3 point{};
    float x=0,y=0,score=0,distance=0;
    Kind kind=Kind::None;
    int index=-1;
};
// Two distinct surface directions per screen cell retain alternatives beside
// an occluder. Only the best 16 candidates issue expensive world queries.
inline constexpr int AimCells=5,MaximumConfirmations=16;
struct Candidates
{
    std::array<std::array<Candidate,2>,AimCells*AimCells> cells{};
    AimFrame frame;
    Kind previousKind=Kind::None;
    int previousIndex=-1;
    float acquire=std::tan(AcquireDegrees*DirectX::XM_PI/180.0f);
    float retain=std::tan(RetainDegrees*DirectX::XM_PI/180.0f);
};
inline bool Better(const Candidate& a,const Candidate& b)
{
    return a.kind!=Kind::None && (b.kind==Kind::None || a.score<b.score ||
        (a.score==b.score && a.distance<b.distance));
}
inline void Offer(Candidates& candidates,Kind kind,int index,const XMFLOAT3& point)
{
    if(!Model::Finite(point))return;
    const auto delta=Model::Sub(point,candidates.frame.eye);
    const float depth=Model::Dot(delta,candidates.frame.forward);
    const float distance=std::sqrt(Model::Dot(delta,delta));
    if(depth<=.01f || !std::isfinite(distance) || distance>AimRange)return;
    const float x=Model::Dot(delta,candidates.frame.right)/depth,y=Model::Dot(delta,candidates.frame.up)/depth;
    const float radius=std::hypot(x,y);
    const bool previous=kind==candidates.previousKind && index==candidates.previousIndex;
    if(radius>(previous?candidates.retain:candidates.acquire))return;
    // About one degree of preference prevents tiny aim/ship-wave changes
    // swapping adjacent enemies; a clearly more central enemy still wins.
    Candidate value{point,x,y,std::max(0.0f,radius-(previous?.017455f:0)),distance,kind,index};
    const int column=std::clamp(int((x/candidates.retain+1)*.5f*AimCells),0,AimCells-1);
    const int row=std::clamp(int((y/candidates.retain+1)*.5f*AimCells),0,AimCells-1);
    auto& cell=candidates.cells[static_cast<std::size_t>(row*AimCells+column)];
    for(auto& existing:cell) {
        if(existing.kind==kind && existing.index==index && std::hypot(existing.x-x,existing.y-y)<.006f) {
            if(Better(value,existing))existing=value;
            if(Better(cell[1],cell[0]))std::swap(cell[0],cell[1]);
            return;
        }
    }
    if(Better(value,cell[0])) {cell[1]=cell[0];cell[0]=value;}
    else if(Better(value,cell[1]))cell[1]=value;
}
inline AimFrame LocalFrame(const AimFrame& frame,const XMMATRIX& inverse)
{
    AimFrame local;local.eye=Transform(frame.eye,inverse);
    XMStoreFloat3(&local.forward,XMVector3TransformNormal(XMLoadFloat3(&frame.forward),inverse));
    XMStoreFloat3(&local.right,XMVector3TransformNormal(XMLoadFloat3(&frame.right),inverse));
    XMStoreFloat3(&local.up,XMVector3TransformNormal(XMLoadFloat3(&frame.up),inverse));
    return local;
}
inline bool ConeTouches(const AimFrame& frame,const XMFLOAT3& low,const XMFLOAT3& high,float tangent)
{
    const auto centre=Model::Mul(Model::Add(low,high),.5f),extent=Model::Mul(Model::Sub(high,low),.5f);
    const float radius=std::sqrt(Model::Dot(extent,extent));
    const auto delta=Model::Sub(centre,frame.eye);
    const float distanceSquare=Model::Dot(delta,delta),forward=Model::Dot(delta,frame.forward);
    if(forward+radius<=.01f || distanceSquare>(AimRange+radius)*(AimRange+radius))return false;
    const float across=std::sqrt(std::max(0.0f,distanceSquare-forward*forward));
    return across<=forward*tangent+radius*std::sqrt(1+tangent*tangent);
}
inline void TriangleCandidates(Candidates& candidates,int shipIndex,const AimFrame& local,
    const XMMATRIX& world,const XMFLOAT3& a,const XMFLOAT3& b,const XMFLOAT3& c)
{
    const std::array<XMFLOAT3,3> vertices{a,b,c};
    std::array<XMFLOAT2,3> screen;
    std::array<float,3> depths;
    bool inFront=true;
    for(std::size_t i=0;i<3;++i) {
        const auto delta=Model::Sub(vertices[i],local.eye);depths[i]=Model::Dot(delta,local.forward);
        if(depths[i]<=.01f) {inFront=false;continue;}
        screen[i]={Model::Dot(delta,local.right)/depths[i],Model::Dot(delta,local.up)/depths[i]};
        // Vertices provide alternatives when the closest part of a large
        // deck triangle is hidden behind another solid.
        Offer(candidates,Kind::Ship,shipIndex,Transform(vertices[i],world));
    }
    if(!inFront)return;
    const auto cross=[](const XMFLOAT2& p,const XMFLOAT2& q){return p.x*q.y-p.y*q.x;};
    const XMFLOAT2 ab{screen[1].x-screen[0].x,screen[1].y-screen[0].y};
    const XMFLOAT2 ac{screen[2].x-screen[0].x,screen[2].y-screen[0].y};
    const XMFLOAT2 origin{-screen[0].x,-screen[0].y};
    const float determinant=cross(ab,ac);
    if(std::abs(determinant)>1.e-12f) {
        const float wb=cross(origin,ac)/determinant,wc=cross(ab,origin)/determinant,wa=1-wb-wc;
        if(wa>=0 && wb>=0 && wc>=0) {
            const float denominator=wa/depths[0]+wb/depths[1]+wc/depths[2];
            const auto point=Model::Mul(Model::Add(Model::Mul(a,wa/depths[0]),
                Model::Add(Model::Mul(b,wb/depths[1]),Model::Mul(c,wc/depths[2]))),1/denominator);
            Offer(candidates,Kind::Ship,shipIndex,Transform(point,world));
            return;
        }
    }
    // Perspective-correct closest projected point on every triangle edge.
    // This selects the real silhouette, including the bow/stern of a ship
    // whose centre is outside the acquisition cone.
    for(std::size_t i=0;i<3;++i) {
        const std::size_t j=(i+1)%3;
        const float x=screen[j].x-screen[i].x,y=screen[j].y-screen[i].y;
        const float square=x*x+y*y;
        const float t=square>1.e-12f?std::clamp(-(screen[i].x*x+screen[i].y*y)/square,0.0f,1.0f):0;
        const float weight=t*depths[i]/((1-t)*depths[j]+t*depths[i]);
        const auto point=Model::Add(vertices[i],Model::Mul(Model::Sub(vertices[j],vertices[i]),weight));
        Offer(candidates,Kind::Ship,shipIndex,Transform(point,world));
    }
}
inline void ShipCandidates(Candidates& candidates,int index)
{
    if(!HostileShip(index))return;
    const auto& ship=g_game.enemyShips[static_cast<std::size_t>(index)];
    const auto world=NavalEnemyWorldMatrix(ship);
    XMVECTOR determinant;const auto inverse=XMMatrixInverse(&determinant,world);
    if(!std::isfinite(XMVectorGetX(determinant)) || std::abs(XMVectorGetX(determinant))<1.e-10f)return;
    const auto local=LocalFrame(candidates.frame,inverse);
    const float tangent=candidates.previousKind==Kind::Ship && candidates.previousIndex==index?
        candidates.retain:candidates.acquire;
    const auto& hull=BiteCollision::Detail::Shared::HullFor(ship.hullKind);
    // NavalEnemyWorldMatrix is rigid, so local-space cone/sphere pruning
    // preserves angles and metres. The existing hull BVH bounds the scan.
    std::array<int,128> stack{};int size=hull.nodes.empty()?0:1;
    while(size) {
        const auto& node=hull.nodes[static_cast<std::size_t>(stack[--size])];
        if(!ConeTouches(local,node.lo,node.hi,tangent))continue;
        if(node.count) {
            for(int i=node.first;i<node.first+node.count;++i) {
                const auto& triangle=hull.triangles[static_cast<std::size_t>(i)];
                TriangleCandidates(candidates,index,local,world,triangle.a,triangle.b,triangle.c);
            }
        } else {stack[static_cast<std::size_t>(size++)]=node.left;stack[static_cast<std::size_t>(size++)]=node.right;}
    }
    constexpr std::array<std::array<int,3>,12> faces{{
        {{0,2,3}},{{0,3,1}},{{4,5,7}},{{4,7,6}},{{0,1,5}},{{0,5,4}},
        {{2,6,7}},{{2,7,3}},{{0,4,6}},{{0,6,2}},{{1,3,7}},{{1,7,5}}}};
    for(const auto& obstacle:ShipHullObstacles(ship.hullKind)) {
        const auto centre=ShipHullPoint(ship.hullKind,obstacle.center),half=ShipHullPoint(ship.hullKind,obstacle.half);
        const float radius=std::sqrt(Model::Dot(half,half));
        const XMFLOAT3 extent{radius,radius,radius};
        if(!ConeTouches(local,Model::Sub(centre,extent),Model::Add(centre,extent),tangent))continue;
        std::array<XMFLOAT3,8> corners;
        for(int i=0;i<8;++i)corners[static_cast<std::size_t>(i)]=Model::Add(centre,
            BiteCollision::Detail::RotateYaw({i&1?half.x:-half.x,i&2?half.y:-half.y,i&4?half.z:-half.z},obstacle.yaw));
        for(const auto& face:faces)TriangleCandidates(candidates,index,local,world,
            corners[face[0]],corners[face[1]],corners[face[2]]);
    }
}
inline void ActorCandidates(Candidates& candidates)
{
    for(std::size_t index=0;index<g_game.footUnits.size();++index) {
        const auto& actor=g_game.footUnits[index];if(!HostileActor(actor))continue;
        const auto base=Bite::ActorBase(actor);
        const float radius=FootUnitMeleeCollisionRadius(actor),height=FootUnitMeleeCollisionHeight(actor);
        const float low=std::min(radius,height*.5f),high=std::max(height-radius,height*.5f);
        // Samples on the actual capsule, biased toward the central camera
        // ray. These are only candidates; precise Trace must still hit it.
        for(float t:{0.0f,.5f,1.0f}) {
            const auto axis=Model::Add(base,{0,low+(high-low)*t,0});
            const auto delta=Model::Sub(axis,candidates.frame.eye);
            const auto ray=Model::Add(candidates.frame.eye,Model::Mul(candidates.frame.forward,
                std::clamp(Model::Dot(delta,candidates.frame.forward),0.0f,AimRange)));
            const auto toward=Model::Sub(ray,axis);
            if(Model::Dot(toward,toward)>1.e-10f)
                Offer(candidates,Kind::Actor,static_cast<int>(index),Model::Add(axis,Model::Mul(Model::Unit(toward),radius)));
            Offer(candidates,Kind::Actor,static_cast<int>(index),axis);
        }
    }
}
} // namespace Detail

// Follow retains the captured entity and attachment point. No camera read or
// target selection occurs here, so moving the crosshair cannot redirect a dive.
inline bool Follow(const Target& target,XMFLOAT3& point)
{
    if(target.kind==Kind::None || !Detail::GeometryReady() || target.worldSeed!=g_game.worldSeed ||
        target.scene!=g_game.scene || !std::isfinite(g_game.timeSeconds) ||
        g_game.timeSeconds+1.e-4f<target.capturedTime)return false;
    if(target.kind==Kind::Ship) {
        if(!Detail::HostileShip(target.index))return false;
        const auto& ship=g_game.enemyShips[static_cast<std::size_t>(target.index)];
        // Enemy slots have no generation ID. A new world/slot seed or changed
        // fixed identity cancels instead of silently attaching to a new hull.
        if(ship.bobSeed!=target.shipBobSeed || ship.tier!=target.tier || ship.maxHull!=target.maximumHealth)return false;
        point=Detail::Transform(target.localPoint,NavalEnemyWorldMatrix(ship));
    } else {
        if(target.index<0 || target.actorStorage!=g_game.footUnits.data() ||
            target.actorCount!=g_game.footUnits.size() || static_cast<std::size_t>(target.index)>=g_game.footUnits.size())return false;
        const auto& actor=g_game.footUnits[static_cast<std::size_t>(target.index)];
        // No stable actor ID exists. Conservatively reject roster mutation,
        // including erase/reallocation, then check its immutable identity.
        if(!Detail::HostileActor(actor) || actor.kind!=target.actorKind || actor.tier!=target.tier ||
            actor.maxHealth!=target.maximumHealth || actor.crewIndex!=target.crewIndex ||
            actor.sideQuestId!=target.questId || actor.navalHomeShip!=target.homeShip)return false;
        point=Model::Add(Bite::ActorBase(actor),target.localPoint);
    }
    const auto travel=Model::Sub(point,target.initialPoint);
    return Model::Finite(point) && Model::Dot(travel,travel)<=MaximumTargetTravel*MaximumTargetTravel;
}
inline void Clear()
{
    selected=committed={};selectedValid=selectedReady=running=false;elapsed=0;
}
inline bool Active() {return running;}
inline bool Ready() {return !running && selectedValid && selectedReady;}
inline bool AimPoint(XMFLOAT3& point)
{return running?Follow(committed,point):(selectedValid && Follow(selected,point));}

inline void Refresh(const XMFLOAT3& cameraEye,const XMFLOAT3& cameraForward,
    const XMFLOAT3& mouthTip,const XMFLOAT3& root)
{
    selectedReady=false;
    if(running) {
        selected=committed;selectedValid=Follow(committed,selected.point);
        return;
    }
    const Target previous=selected;
    const bool hadPrevious=selectedValid;
    selected={};selectedValid=false;
    if(!Model::Finite(cameraEye)||!Model::Finite(cameraForward)||!Model::Finite(mouthTip)||!Model::Finite(root) ||
        Model::Dot(cameraForward,cameraForward)<1.e-8f)return;
    if(!Detail::GeometryReady())return;
    const auto direction=Model::Unit(cameraForward);
    Detail::TraceHit hit;
    const auto end=Model::Add(cameraEye,Model::Mul(direction,AimRange));
    // An exact centre hit always wins, without scanning nearby geometry.
    if(!Detail::Trace(cameraEye,end,hit))return;
    if(!(hit.found && Detail::Capture(hit,selected))) {
        Detail::Candidates candidates;candidates.frame.eye=cameraEye;candidates.frame.forward=direction;
        const XMFLOAT3 helper=std::abs(direction.y)>.95f?XMFLOAT3{0,0,1}:XMFLOAT3{0,1,0};
        candidates.frame.right=Model::Unit(Model::Cross(helper,direction));
        candidates.frame.up=Model::Unit(Model::Cross(direction,candidates.frame.right));
        XMFLOAT3 oldPoint;
        if(hadPrevious && Follow(previous,oldPoint)) {
            candidates.previousKind=previous.kind;candidates.previousIndex=previous.index;
            Detail::Offer(candidates,previous.kind,previous.index,oldPoint);
        }
        for(int index=0;index<kMaxShipBattleEnemyShips;++index)Detail::ShipCandidates(candidates,index);
        Detail::ActorCandidates(candidates);
        std::array<Detail::Candidate,Detail::AimCells*Detail::AimCells*2> ordered{};
        std::size_t count=0;
        for(const auto& cell:candidates.cells)for(const auto& value:cell)
            if(value.kind!=Kind::None)ordered[count++]=value;
        std::sort(ordered.begin(),ordered.begin()+count,Detail::Better);
        bool found=false;
        for(std::size_t i=0;i<std::min(count,static_cast<std::size_t>(Detail::MaximumConfirmations));++i) {
            const auto& value=ordered[i];
            if(!Detail::Trace(cameraEye,value.point,hit) || !hit.found)continue;
            Target candidate;
            if(!Detail::Capture(hit,candidate))continue;
            // A nearer enemy may cover a proposed mesh point. Only accept
            // its wider cone if it is the actual retained target, not merely
            // because the proposed point belonged to that previous target.
            const auto delta=Model::Sub(candidate.point,cameraEye);
            const float depth=Model::Dot(delta,direction);
            const float across=std::hypot(Model::Dot(delta,candidates.frame.right),Model::Dot(delta,candidates.frame.up));
            const bool retained=candidate.kind==candidates.previousKind && candidate.index==candidates.previousIndex;
            if(depth<=0 || across>depth*(retained?candidates.retain:candidates.acquire))continue;
            selected=candidate;found=true;break;
        }
        if(!found)return;
    }
    selectedValid=true;
    selectedReady=Detail::Eligible(mouthTip,root,selected.point) &&
        Detail::VisibleFromMouth(selected,mouthTip,selected.point);
}
inline bool Begin()
{
    XMFLOAT3 point;
    if(!Model::ready || !Ready() || !Follow(selected,point) ||
        !Detail::Eligible(Model::biteTip,Model::root,point) ||
        !Detail::VisibleFromMouth(selected,Model::biteTip,point))return false;
    committed=selected;committed.point=committed.initialPoint=point;
    committed.capturedTime=g_game.timeSeconds;elapsed=0;running=true;selectedReady=false;
    return true;
}
inline bool Advance(float dt)
{
    if(!running)return false;
    if(!std::isfinite(dt) || dt<0) {Clear();return false;}
    elapsed+=dt;
    XMFLOAT3 point;
    if(elapsed>=Lifetime || !Follow(committed,point) ||
        !Detail::VisibleFromMouth(committed,Model::biteTip,point)) {Clear();return false;}
    committed.point=point;selected=committed;selectedValid=true;selectedReady=false;
    return true;
}
} // namespace PirateSkyRavager::BiteTarget
