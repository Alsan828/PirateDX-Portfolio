#pragma once
#include "pirate_leviathan_encounter_camera.h"

// Encounter-only feedback. Timers advance in the accepted world simulation,
// and rendering reads a bounded angular frame without changing gameplay aim.
namespace PirateColossusTest::EncounterFeedback
{
inline XMFLOAT3 landingOrigin{};
inline float landingAge=-1,landingPower=0,landingLength=1;
inline float waveAge=-1,wavePower=0,waveSide=0,waveCooldown=0;
inline float previousWater=0;
inline bool waveArmed=true,waterReady=false;

inline void Reset()
{
    landingOrigin={};landingAge=waveAge=-1;landingPower=wavePower=waveSide=waveCooldown=0;
    landingLength=1;previousWater=0;waveArmed=true;waterReady=false;
    EncounterCamera::motion={};
}
inline float RangeGain(const XMFLOAT3& source,const XMFLOAT3& listener,float length)
{
    const auto delta=Model::Sub(source,listener);
    const float distance=std::sqrt(Model::Dot(delta,delta));
    return 1-PirateLeviathanMotion::Smooth(length*.5f,length*6.0f,distance);
}
inline bool OnBoard()
{
    const bool controlled=processingNpc?Encounter::playerControlled:PirateControlledCreature::OwnsPlayer();
    return !controlled && (g_game.mode==PlayerMode::ShipSteering ||
        (g_game.mode==PlayerMode::DeckWalk && CaptainHasOwnShipDeckSupport()));
}
inline void RoarPressure(const XMFLOAT3& origin,float length)
{
    if(!g_game.shipBuoyancyInitialized || !g_game.debugShipWaveHullResponse)return;
    const auto delta=Model::Sub(g_game.shipPosition,origin);
    const float distance=std::sqrt(delta.x*delta.x+delta.z*delta.z);
    const float gain=RangeGain(origin,g_game.shipPosition,length);
    if(distance<.01f || gain<=0)return;
    const auto direction=Model::Mul(delta,1/distance);
    // One small air-pressure kick into the EXISTING damped hull springs.
    // Next ordinary buoyancy step carries the captain and colliders once.
    g_game.shipBuoyancyBobVelocity-=.16f*gain;
    g_game.shipBuoyancyPitchVelocity+=.035f*gain*Model::Dot(direction,ShipForward(g_game.shipYaw));
    g_game.shipBuoyancyRollVelocity-=.045f*gain*Model::Dot(direction,ShipRight(g_game.shipYaw));
}
inline void Landing(const XMFLOAT3& origin,float length,float strength)
{
    landingOrigin=origin;landingLength=length;landingPower=std::clamp(strength,.25f,1.0f);
    landingAge=0;
}
inline float ExternalAt(const OceanQuery::Math& math,const XMFLOAT3& world)
{
    const auto point=OceanQuery::Evaluate(math,{world.x,world.z},g_game.timeSeconds);
    if(!std::isfinite(point.error)||point.error>=.01f)return 0;
    return ShipExternalWave::Displacement(math,point.base,false);
}
inline void Advance(float dt)
{
    if(landingAge>=0) {landingAge+=dt;if(landingAge>1.4f)landingAge=-1;}
    if(waveAge>=0) {waveAge+=dt;if(waveAge>1.8f)waveAge=-1;}
    waveCooldown=std::max(0.0f,waveCooldown-dt);
    // These are the same prepared packets that supported the ship earlier in
    // this step. No estimated travel-time trigger and no second hull update.
    if(!OnBoard() || !ShipExternalWave::Enabled() || ShipExternalWave::Frozen() ||
        ShipExternalWave::packets.empty()) {
        waterReady=false;waveArmed=true;return;
    }
    const auto math=OceanQuery::AtTime(g_game.timeSeconds);
    const auto forward=ShipForward(g_game.shipYaw),right=ShipRight(g_game.shipYaw);
    const float side=pirate::fixed_ship::kWaterlineHalfWidth*.70f*kFixedShipAssetScale;
    const float bow=pirate::fixed_ship::kHullBow*.60f*kFixedShipAssetScale;
    const float stern=pirate::fixed_ship::kHullStern*.60f*kFixedShipAssetScale;
    const auto sample=[&](const XMFLOAT3& axis,float offset) {
        return ExternalAt(math,Model::Add(g_game.shipPosition,Model::Mul(axis,offset)));
    };
    const float center=ExternalAt(math,g_game.shipPosition);
    const float port=sample(right,-side),starboard=sample(right,side);
    const float front=sample(forward,bow),aft=sample(forward,stern);
    const float peak=std::max({std::abs(center),std::abs(port),std::abs(starboard),std::abs(front),std::abs(aft)});
    const float waterSpeed=waterReady?(center-previousWater)/std::max(dt,.001f):0;
    previousWater=center;waterReady=true;
    if(peak<.10f && waveCooldown<=0)waveArmed=true;
    if(waveArmed && waveCooldown<=0 && peak>.22f) {
        waveArmed=false;waveCooldown=3.0f;waveAge=0;
        wavePower=std::clamp(.25f+peak*.28f+std::abs(waterSpeed)*.12f,.25f,1.0f);
        waveSide=std::clamp((starboard-port)/std::max(.1f,side*.16f),-1.0f,1.0f);
    }
}
inline void ResolveCamera()
{
    auto& frame=EncounterCamera::motion;frame={};
    if(!OnBoard())return;
    if(Control::Roaring() && !Control::blocked) {
        const auto roar=RoarScreenFx::Sample(Control::roarTime);
        const float gain=RangeGain(Model::headPosition,g_game.camera.position,Model::length);
        frame.pitch+=roar.pitchRadians*gain;frame.yaw+=roar.yawRadians*gain;
        frame.roll+=roar.yawRadians*gain*.45f;
    }
    if(landingAge>=0) {
        const float age=landingAge;
        const float gain=RangeGain(landingOrigin,g_game.camera.position,landingLength)*landingPower;
        const float envelope=RoarScreenFx::Ease(0,.045f,age)*
            (1-RoarScreenFx::Ease(.25f,1.4f,age))*std::exp(-age*1.4f);
        frame.pitch+=(-.023f*std::exp(-age*4)+.008f*std::sin(age*31))*envelope*gain;
        frame.yaw+=.009f*std::sin(age*24)*envelope*gain;
        frame.roll+=.007f*std::sin(age*17)*envelope*gain;
    }
    if(waveAge>=0) {
        const float jolt=std::sin(waveAge*8.5f)*std::exp(-waveAge*2.1f)*
            RoarScreenFx::Ease(0,.05f,waveAge)*(1-RoarScreenFx::Ease(1.0f,1.8f,waveAge));
        frame.pitch+=.016f*wavePower*jolt;
        frame.roll+=.013f*wavePower*waveSide*jolt;
    }
    frame.pitch=std::clamp(frame.pitch,-.045f,.045f);
    frame.yaw=std::clamp(frame.yaw,-.025f,.025f);
    frame.roll=std::clamp(frame.roll,-.022f,.022f);
}
}
