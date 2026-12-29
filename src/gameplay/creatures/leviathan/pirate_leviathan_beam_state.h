#pragma once
#include <algorithm>
#include <cmath>
#include <directxmath.h>
#include "pirate_leviathan_beam_tuning.h"
#include "rendering/animation/pirate_leviathan_beam_motion.h"
#include "rendering/creatures/pirate_leviathan_beam_light_state.h"

// Test-form ability state. No rendering callback advances these clocks.
namespace PirateColossusTest::Beam
{
enum class Phase { Idle,Charging,Firing,Recovery };
enum class FireMode { Pulse,Sustained };
inline constexpr float ChargeDuration=3.0f,FireDuration=1.8f,RecoveryDuration=.65f;
inline constexpr float PulseDuration=PirateLeviathanBeamTuning::MinPulseSeconds;
inline constexpr float MaxPulseDuration=PirateLeviathanBeamTuning::MaxPulseSeconds;
inline constexpr float BeamRadius=PirateLeviathanBeamTuning::BaseRadius;
inline constexpr float MaxBeamRadius=PirateLeviathanBeamTuning::MaxRadius,Range=1600.0f;
static_assert(RecoveryDuration==BeamMotion::RecoverySeconds);
inline constexpr float DamageInterval=.10f;
inline Phase phase=Phase::Idle;
// Keep the original sustained ability available for later use. Only a new
// accepted LMB request reads mode; an in-flight shot owns its captured mode.
inline FireMode mode=FireMode::Pulse,shotMode=FireMode::Pulse;
inline float elapsed=0,charge=0,aimBlend=0,headYaw=0,headPitch=0,jawOpen=0;
inline float fireStep=0,damageClock=0,shotRadius=BeamRadius;
inline float shotCharge=0,shotChargeProgress=0,shotPulseDuration=PulseDuration;
inline bool held=false,fireQueued=false,pathValid=false,pulseResolved=false;
inline bool headLocked=false;
inline DirectX::XMFLOAT4X4 firingHeadBasis{};
inline DirectX::XMFLOAT3 muzzle{},direction{0,0,1};
inline unsigned long long releaseId=0;
inline bool Aiming(){return phase==Phase::Charging || phase==Phase::Firing;}
inline bool PulseFiring(){return phase==Phase::Firing && shotMode==FireMode::Pulse;}
inline float FiringDuration(){return shotMode==FireMode::Pulse?shotPulseDuration:FireDuration;}
inline void Reset()
{
    PirateBeamLight::Clear();
    phase=Phase::Idle;elapsed=charge=aimBlend=headYaw=headPitch=jawOpen=0;
    fireStep=damageClock=0;shotRadius=BeamRadius;
    shotCharge=shotChargeProgress=0;shotPulseDuration=PulseDuration;headLocked=false;firingHeadBasis={};
    held=fireQueued=pathValid=pulseResolved=false;shotMode=mode;muzzle={};direction={0,0,1};
    BeamMotion::Reset();
}
inline float ChargeRadius(){return BeamRadius+(MaxBeamRadius-BeamRadius)*charge;}
inline void BeginCharge()
{
    PirateBeamLight::Clear();
    phase=Phase::Charging;elapsed=charge=damageClock=0;fireQueued=pathValid=pulseResolved=false;
    headLocked=false;shotCharge=shotChargeProgress=0;shotPulseDuration=PulseDuration;
}
inline void Begin()
{
    held=true;
    if(phase==Phase::Idle || phase==Phase::Recovery)BeginCharge();
}
inline void Fire(const DirectX::XMFLOAT4X4& headWorld)
{
    // One physical LMB-down submits one shot. Clicks during firing are lost,
    // rather than being buffered into the next charge or repeating on hold.
    if(!held || phase!=Phase::Charging || fireQueued || !std::isfinite(charge) ||
        !std::isfinite(elapsed))return;
    for(const auto& row:headWorld.m)for(float value:row)if(!std::isfinite(value))return;
    DirectX::XMFLOAT4X4 basis{};basis._44=1;
    for(int row=0;row<3;++row)
    {
        const float square=headWorld.m[row][0]*headWorld.m[row][0]+
            headWorld.m[row][1]*headWorld.m[row][1]+headWorld.m[row][2]*headWorld.m[row][2];
        if(!std::isfinite(square)||square<1.e-10f)return;
        const float inverse=1/std::sqrt(square);
        for(int column=0;column<3;++column)basis.m[row][column]=headWorld.m[row][column]*inverse;
    }
    // Capture the visible committed head at LMB acceptance, before later
    // mouse messages in the same batch can change the freely orbiting camera.
    firingHeadBasis=basis;headLocked=true;
    shotCharge=std::clamp(charge,0.0f,1.0f);
    shotChargeProgress=std::clamp(elapsed/ChargeDuration,0.0f,1.0f);
    shotPulseDuration=PulseDuration+(MaxPulseDuration-PulseDuration)*shotCharge;
    shotRadius=ChargeRadius();shotMode=mode;fireQueued=true;
}
inline void Release()
{
    held=false;
    // An already accepted left-click remains a shot if RMB-up arrives in the
    // same message batch. Only an uncommitted charge is cancelled by release.
    if(phase==Phase::Charging && !fireQueued)
    {phase=Phase::Idle;elapsed=charge=damageClock=0;pathValid=false;headLocked=false;}
}
inline void Cancel()
{
    PirateBeamLight::Clear();
    held=fireQueued=pathValid=pulseResolved=false;fireStep=damageClock=0;
    headLocked=false;
    if(phase==Phase::Firing){phase=Phase::Recovery;elapsed=0;}
    else if(phase==Phase::Charging){phase=Phase::Idle;elapsed=charge=0;}
}
inline float Ease(float t){t=std::clamp(t,0.0f,1.0f);return t*t*(3-2*t);}
inline float PulseVisualAge()
{
    // Draw the beginning of the accepted simulation interval. Even a long
    // first step must show the launch peak instead of skipping the flash.
    return std::clamp(elapsed-fireStep,0.0f,FiringDuration());
}
inline float FiringEnvelope()
{
    if(phase!=Phase::Firing)return 0;
    if(shotMode==FireMode::Pulse)
    {
        const float duration=FiringDuration();
        const float peakEnd=.025f+duration-PulseDuration;
        const float tail=1-Ease((PulseVisualAge()-peakEnd)/(duration-peakEnd));
        return tail*tail;
    }
    return Ease(elapsed/.055f)*Ease((FireDuration-elapsed)/.16f);
}
inline void Prepare(float dt,float bodyYaw,float aimYaw,float aimPitch)
{
    fireStep=0;
    if(fireQueued)
    {
        fireQueued=false;
        if(phase==Phase::Charging)
        {
            phase=Phase::Firing;++releaseId;
            elapsed=damageClock=0;pulseResolved=false;
        }
    }
    if(phase==Phase::Charging){elapsed=std::min(ChargeDuration,elapsed+dt);charge=Ease(elapsed/ChargeDuration);}
    else if(phase==Phase::Firing)
    {
        fireStep=std::min(dt,std::max(0.0f,FiringDuration()-elapsed));elapsed+=fireStep;
        // Recovery begins on the next step: the final interval still draws
        // and resolves against its committed firing pose and path.
        if(fireStep<=0)
        {
            if(held)BeginCharge();
            else {phase=Phase::Recovery;elapsed=0;}
        }
    }
    else if(phase==Phase::Recovery)
    {elapsed+=dt;if(elapsed>=RecoveryDuration){phase=Phase::Idle;elapsed=charge=0;}}
    if(phase!=Phase::Firing)
    {
        const float weight=1-std::exp(-7.0f*dt);
        aimBlend+=((Aiming()?1.0f:0.0f)-aimBlend)*weight;
        const float yaw=std::clamp(std::remainder(aimYaw-bodyYaw,DirectX::XM_2PI),-.38f,.38f);
        const float pitch=std::clamp(aimPitch,-.32f,.65f);
        headYaw+=(yaw*aimBlend-headYaw)*weight;headPitch+=(pitch*aimBlend-headPitch)*weight;
    }
    const float open=phase==Phase::Charging ? .05f+.18f*charge : phase==Phase::Firing ? .26f : 0;
    jawOpen+=(open-jawOpen)*(1-std::exp(-9.0f*dt));
    BeamMotion::Advance(dt,phase==Phase::Charging,phase==Phase::Firing,
        phase==Phase::Recovery,elapsed,charge);
}
}
