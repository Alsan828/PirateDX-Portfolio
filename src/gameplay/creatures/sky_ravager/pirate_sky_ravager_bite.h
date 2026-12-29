#pragma once
#include "pirate_sky_ravager_bite_collision.h"

// Simulation-only bite transaction. Posing and drawing never start an attack,
// advance its clock, or apply a second hit.
namespace PirateSkyRavager::Bite
{
inline constexpr int HullDamage=32,ActorDamage=65;
inline constexpr float BoostBonus=.65f,DiveBonus=.75f,MaxMultiplier=2.4f;
inline bool running=false,queued=false,buttonDown=false,resolved=false;
inline float elapsed=0,windowBegin=0,windowEnd=0;
inline bool airSnapPending=false;
inline bool windupContact=false,windupBoosting=false;
inline XMFLOAT3 windupVelocity{};
inline int lastDamage=0;
inline float lastMultiplier=1;
struct Contact
{
    bool visible=false,hostile=false,impact=false;
    XMFLOAT3 position{},right{1,0,0},up{0,1,0},forward{0,0,1};
    float age=0,multiplier=1;
};
inline Contact contact;
inline constexpr float ContactLife=.65f;

inline void Cancel()
{running=queued=buttonDown=false;elapsed=windowBegin=windowEnd=0;resolved=airSnapPending=false;
    windupContact=windupBoosting=false;windupVelocity={};}
inline void Reset()
{Cancel();contact={};lastDamage=0;lastMultiplier=1;}
inline void Begin() {if(!running && !queued)queued=true;}
inline void Press()
{
    if(buttonDown)return;
    buttonDown=true;
    Begin();
}
inline void Release() {buttonDown=false;}
inline BiteMotion::Pose Motion() {return BiteMotion::Sample(elapsed,running);}
inline void Advance(float dt)
{
    windowBegin=windowEnd=0;
    airSnapPending=false;
    if(!std::isfinite(dt)||dt<=0)return;
    if(contact.visible) {contact.age+=dt;if(contact.age>=ContactLife)contact.visible=false;}
    if(queued) {
        queued=false;running=true;resolved=false;elapsed=0;lastDamage=0;lastMultiplier=1;contact={};
        windupContact=windupBoosting=false;windupVelocity={};
    }
    if(!running)return;
    const float before=elapsed;
    elapsed=std::min(elapsed+dt,BiteMotion::Duration);
    airSnapPending=!resolved && before<.30f && elapsed>=.30f;
    if(!resolved && before<BiteMotion::ActiveEnd && elapsed>=BiteMotion::ActiveBegin) {
        // Clip this step to the authored contact window. Windup and recovery
        // travel cannot become damage, including at a low display frame rate.
        windowBegin=std::clamp((BiteMotion::ActiveBegin-before)/dt,0.0f,1.0f);
        windowEnd=std::clamp((BiteMotion::ActiveEnd-before)/dt,0.0f,1.0f);
    }
    if(elapsed>=BiteMotion::Duration)running=false;
}
inline float Multiplier(const XMFLOAT3& velocity,bool boosting)
{
    const float planar=std::hypot(velocity.x,velocity.z);
    const float actual=std::hypot(planar,velocity.y);
    if(!std::isfinite(actual))return 1;
    const float boost=boosting?std::clamp((actual-35.0f)/130.0f,0.0f,1.0f):0;
    const float down=std::max(0.0f,-velocity.y);
    const float dive=std::clamp((down-6.0f)/26.0f,0.0f,1.0f)*
        std::clamp((down/std::max(actual,1.0f)-.08f)/.25f,0.0f,1.0f);
    return std::clamp(1+BoostBonus*boost+DiveBonus*dive,1.0f,MaxMultiplier);
}
inline bool LegacyDeck(const FootUnit& unit)
{return unit.skyIslandIndex<0 && g_game.scene==SceneKind::WorldMap && IsShipBattleActive() && !NavalRuntimeActive();}
inline XMFLOAT3 ActorBase(const FootUnit& unit)
{
    if(!LegacyDeck(unit))return unit.position;
    return ShipVisualLocalToWorld({unit.position.x,DeckGroundY(),unit.position.z},g_game.shipPosition,g_game.shipYaw);
}
inline void ContactAt(const BiteCollision::Hit& hit,bool hostile,float multiplier)
{
    contact={};contact.visible=true;contact.hostile=hostile;contact.impact=true;contact.position=hit.point;
    contact.multiplier=multiplier;
    contact.forward=Model::Unit(Model::Sub(Model::biteTip,Model::biteBase));
    const auto& head=Model::world[static_cast<std::size_t>(Model::Part::Head)];
    contact.right=Model::Unit({head._11,head._12,head._13});
    contact.up=Model::Unit(Model::Cross(contact.forward,contact.right));
}
inline void AirSnapAt()
{
    if(!airSnapPending || resolved || !Model::ready)return;
    // This is a visible missed jaw closure, never a hit or damage event.
    BiteCollision::Hit empty;empty.point=Model::biteTip;
    ContactAt(empty,false,1.0f);contact.impact=false;
}
inline bool FirstContact(const XMFLOAT3& from,const XMFLOAT3& to,BiteCollision::Hit& hit,int& actor)
{
    bool found=BiteCollision::Sweep(from,to,Model::BiteRadius,hit);
    actor=-1;
    for(std::size_t i=0;i<g_game.footUnits.size();++i) {
        const auto& unit=g_game.footUnits[i];
        if(!unit.alive||unit.health<=0)continue;
        const auto base=ActorBase(unit);
        const float radius=FootUnitMeleeCollisionRadius(unit),height=FootUnitMeleeCollisionHeight(unit);
        const auto a=Model::Add(base,{0,std::min(radius,height*.5f),0});
        const auto b=Model::Add(base,{0,std::max(height-radius,height*.5f),0});
        BiteCollision::Hit candidate;
        if(!BiteCollision::SweepCapsule(from,to,Model::BiteRadius,a,b,radius,candidate) ||
            (found && candidate.fraction>=hit.fraction-1.e-6f))continue;
        hit=candidate;actor=static_cast<int>(i);found=true;
    }
    return found;
}
inline void TrackWindupContact(bool touching,const XMFLOAT3& incoming,bool boosting)
{
    if(!touching || !running || resolved) {
        windupContact=windupBoosting=false;windupVelocity={};return;
    }
    if(!windupContact && elapsed<BiteMotion::ActiveBegin && Model::Finite(incoming)) {
        // A larger mouth may physically stop during windup. Keep only the
        // first accepted arrival speed while it remains on that same contact.
        windupContact=true;windupBoosting=boosting;windupVelocity=incoming;
    }
}
inline bool CommitStep(const XMFLOAT3& previousTip,const XMFLOAT3& velocity,bool boosting)
{
    if(resolved || windowEnd<=windowBegin || !Model::ready ||
        !Model::Finite(previousTip)||!Model::Finite(Model::biteTip))return false;
    const auto delta=Model::Sub(Model::biteTip,previousTip);
    const auto from=Model::Add(previousTip,Model::Mul(delta,windowBegin));
    const auto to=Model::Add(previousTip,Model::Mul(delta,windowEnd));
    if(Model::Dot(delta,delta)>BiteCollision::MaxStepLength*BiteCollision::MaxStepLength) {Cancel();return false;}
    BiteCollision::Hit hit;int actor=-1;
    if(!FirstContact(from,to,hit,actor))return false;
    // Seal before calling the existing death/sinking transactions. The first
    // solid/actor closes one bite, even if it is a friendly or neutral blocker.
    resolved=true;
    lastMultiplier=Multiplier(windupContact?windupVelocity:velocity,
        boosting && (!windupContact || windupBoosting));
    windupContact=windupBoosting=false;windupVelocity={};
    bool hostile=false,appliedDamage=false;
    if(actor>=0) {
        const auto index=static_cast<std::size_t>(actor);
        const auto& unit=g_game.footUnits[index];
        hostile=IsHostileToCrew(unit) && unit.health>0;
        if(hostile) {
            lastDamage=PirateColossusDamage::ScaleDamage(std::lround(ActorDamage*lastMultiplier));
            const auto source=LegacyDeck(unit)?ShipVisualWorldToLocal(previousTip,g_game.shipPosition,g_game.shipYaw):previousTip;
            DamageFootUnit(index,lastDamage,source,3.0f,lastMultiplier>1.1f,false);
            appliedDamage=true; // Living actors accept this call, including training dummies.
        }
    } else if(hit.kind==BiteCollision::Kind::EnemyShip) {
        const auto* enemy=ActiveShipBattleEnemy(hit.enemyIndex);
        hostile=enemy && enemy->faction==ShipEncounterFaction::Pirate && !enemy->surrendered &&
            enemy->hull>0 && !IsShipBattleEnemySinking(*enemy);
        if(hostile) {
            const int before=enemy->hull;
            lastDamage=PirateColossusDamage::ScaleDamage(std::lround(HullDamage*lastMultiplier));
            // This bite owns an exact first contact, not the cannon's crew
            // blast. Actors are independently tested above against that path.
            DamageEnemyShipHull(hit.enemyIndex,lastDamage,hit.point,0.0f,true,false);
            appliedDamage=static_cast<std::size_t>(hit.enemyIndex)<g_game.enemyShips.size() &&
                g_game.enemyShips[static_cast<std::size_t>(hit.enemyIndex)].hull<before;
        }
    }
    ContactAt(hit,hostile,lastMultiplier);
    return appliedDamage; // One event from this sealed transaction, never from rendering.
}
}
