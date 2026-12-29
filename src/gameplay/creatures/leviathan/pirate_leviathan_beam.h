#pragma once
#include "pirate_leviathan_beam_impact.h"

// Included after the committed model, water, and nearest-contact source.
namespace PirateColossusTest::Beam
{
inline BeamCollision::Hit path{};
inline int lastDamage=0;
inline unsigned ShotRows()
{return PirateLeviathanBeamWaterChain::RowsForProgress(shotChargeProgress);}
inline void DiscardStep()
{
    fireStep=damageClock=0;pathValid=false;lastDamage=0;PirateBeamLight::Clear();
    if(PulseFiring())
    {
        // An invalid committed pose/path consumes this pulse. Never retry it
        // from a later position after support or input becomes valid again.
        pulseResolved=true;
        if(held)BeginCharge();
        else {phase=Phase::Recovery;elapsed=0;}
    }
}

inline XMFLOAT3 MouthPosition()
{
    const auto head=static_cast<std::size_t>(Model::Part::Head);
    // Authored mouth coordinates, scaled by the same head bind normalization.
    // This anchor is inside the front mouth, never the crown reference point.
    const float normalization=PirateLeviathanBaseModel::kPartBindOrigins[head].y/.365f;
    return Model::Transform({0,(.373f-.365f)*normalization,(.349f-.188f)*normalization},Model::world[head]);
}
inline void SplashAt(const BeamCollision::Hit& hit)
{
    const float yaw=std::atan2(direction.x,direction.z);
    const XMFLOAT3 across{std::cos(yaw),0,-std::sin(yaw)};
    // A small bounded pair of sheets follows this real world-space impact;
    // it is independent of body-displacement/contact-line wave production.
    for(const float side:{-1.0f,1.0f})
    {
        const auto point=Model::Add(hit.point,Model::Mul(across,side*1.5f));
        Water::Spawn(Water::Kind::Crown,point,Model::Mul(across,side*3),
            5.5f,8.0f,2.0f,.8f,yaw+side*DirectX::XM_PIDIV2,.85f);
        Water::Spawn(Water::Kind::Chunk,point,{across.x*side*6,12,across.z*side*6},
            .8f,1.6f,.7f,2.4f,yaw,.8f);
    }
    Water::Foam(hit.point,{direction.x,direction.z},4.0f,8.0f,.12f,1.5f);
}
inline void ResolveHit()
{
    if(path.kind==BeamCollision::Kind::EnemyShip)
    {
        auto* enemy=ActiveShipBattleEnemy(path.enemyIndex);
        if(enemy && !enemy->surrendered && !IsShipBattleEnemySinking(*enemy))
        {
            // This entry already applies any nearby crew damage once.
            const int damage=shotMode==FireMode::Pulse?PirateLeviathanBeamDamage::DirectDamageForRows(ShotRows()):
                PirateColossusDamage::ScaleDamage(PirateLeviathanBeamDamage::kStageDamage);
            DamageEnemyShipHull(path.enemyIndex,damage,path.point,BeamRadius,true);
            lastDamage+=damage;
        }
    }
    // Retain the archived sustained mode's light contact cadence. The normal
    // pulse owns one independent material impact, not a burst per damage tick.
    else if(path.kind==BeamCollision::Kind::Water) {
        if(shotMode==FireMode::Sustained)SplashAt(path);
        else if(path.distance>.05f)
            lastDamage+=BeamImpact::ApplyWaterDamage(path.point,BeamImpact::ImpactRadius(shotRadius));
    }
}
inline void PublishLight()
{PirateBeamLight::Publish(muzzle,path.point,shotRadius,FiringEnvelope());}
inline void CommitStep()
{
    PirateBeamLight::Clear();
    lastDamage=0;
    if(!OwnsPlayer() || !Model::ready){DiscardStep();return;}
    if(PulseFiring() && pulseResolved)
    {
        // The shot already owns its immutable world-space endpoints. Only
        // the short visual envelope remains; no trace, damage or new scar.
        if(pathValid && fireStep>0)PublishLight();
        return;
    }
    pathValid=false;
    muzzle=MouthPosition();
    XMFLOAT3 axis;
    XMStoreFloat3(&axis,XMVector3TransformNormal(XMVectorSet(0,0,1,0),
        XMLoadFloat4x4(&Model::world[static_cast<std::size_t>(Model::Part::Head)])));
    if(!Model::Finite(muzzle)||!Model::Finite(axis)||Model::Dot(axis,axis)<1.e-6f){DiscardStep();return;}
    direction=Model::Unit(axis);
    if(!Aiming()){DiscardStep();return;}
    if(!BeamCollision::Trace(muzzle,direction,Range,path)){DiscardStep();return;}
    pathValid=true;
    if(phase!=Phase::Firing || fireStep<=0)return;
    PublishLight();
    if(PulseFiring())
    {
        // Seal the transaction before any world consumer sees the event.
        pulseResolved=true;
        PirateAtmosphereCut::Burn(muzzle,path.point,fireStep,releaseId,
            PirateLeviathanBeamTuning::CloudCutRadius(shotRadius));
        BeamImpact::Emit(path,direction,shotRadius,ShotRows());
        ResolveHit();
        return;
    }
    // Original sustained firing remains available: refresh the real path
    // and resolve its 0.1-second damage intervals for the full 1.8 seconds.
    PirateAtmosphereCut::Burn(muzzle,path.point,fireStep,releaseId,
        PirateLeviathanBeamTuning::CloudCutRadius(shotRadius));
    damageClock+=fireStep;
    while(damageClock+1.e-6f>=DamageInterval)
    {
        damageClock=std::max(0.0f,damageClock-DamageInterval);
        ResolveHit();
    }
}
}
