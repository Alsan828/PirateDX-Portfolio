#pragma once
#include "pirate_ship_forward_wave.h"
#include "gameplay/environment/pirate_explosion_water_query.h"
#include <limits>

// Ship-only external water support. Never feed a vessel's own wake, or the
// leviathan's displaced water back into its ambient contact producer.
namespace ShipExternalWave
{
inline constexpr float DerivativeStep=1.0f/120.0f;
struct Packet
{
    ShipWake::ForwardWave::Frame now{},past{};
    XMFLOAT2 direction{};
};
inline std::vector<Packet> packets;
inline bool Frozen()
{return g_game.debugShipWakeMapFrozen||g_game.pauseMenuOpen;}
inline bool Enabled()
{
    return OceanQuery::Active() && g_game.debugShipWakeWaveFieldEnabled &&
        ShipWake::state.initialized && ShipWake::state.scene==static_cast<int>(g_game.scene);
}
inline void Prepare()
{
    packets.clear();
    if(!Enabled())return;
    const auto& history=ShipWake::state;
    if(!history.mayContainForwardWaves)return;
    const float pastOffset=Frozen()?0.0f:-DerivativeStep;
    for(const auto& p:history.particles) {
        // Ordinary explosion fans already enter the shared water query below.
        if(p.source==ShipWake::ForwardWave::ExplosionSource)continue;
        if(!ShipWake::ForwardWave::Applies(p)||!std::isfinite(p.direction.x)||!std::isfinite(p.direction.y))continue;
        const float age=static_cast<float>(history.time-p.born);
        Packet packet;
        packet.direction=p.direction;
        packet.now=ShipWake::ForwardWave::Evaluate(history,p,age,ShipWake::kWaveDisplacementGain);
        packet.past=ShipWake::ForwardWave::Evaluate(history,p,age+pastOffset,
            ShipWake::kWaveDisplacementGain,pastOffset);
        if((packet.now.valid&&packet.now.amplitude>0)||(packet.past.valid&&packet.past.amplitude>0))
            packets.push_back(packet);
    }
}
inline float Displacement(const OceanQuery::Math& math,OceanQuery::float2 base,bool past)
{
    double height=0;
    for(const auto& packet:packets) {
        const auto& frame=past?packet.past:packet.now;
        if(!frame.valid||frame.amplitude<=0)continue;
        const float dx=base.x-frame.center.x,dz=base.y-frame.center.y;
        const float along=dx*packet.direction.x+dz*packet.direction.y;
        const float across=dx*packet.direction.y-dz*packet.direction.x;
        // Sample rejects the exact compact support, including its shorter front.
        const auto profile=ShipWake::ForwardWave::Sample(along,across,frame.along,frame.across);
        height+=static_cast<double>(frame.amplitude)*profile.height;
    }
    if(height==0)return 0;
    // Match the mesh's second (sample-site) wet attenuation and circular edge.
    // The first attenuation, at the travelling source, is owned by Evaluate.
    const auto coast=math.SampleNearestIslandWater(base);
    const float wet=OceanQuery::lerp(1.0f,OceanQuery::smoothstep(.02f,.80f,coast.waterDepth),coast.active);
    const float edge=kWorldSeaMeshHalfSize-OceanQuery::length(base-math.cameraPositionTime.xz());
    height*=wet*OceanQuery::smoothstep(12.0f,92.0f,edge);
    // No artistic height cap: preserve all finite overlapping waves. Reject an
    // invalid sum before it can contaminate the ship's persistent spring state.
    return std::isfinite(height)&&std::abs(height)<=std::numeric_limits<float>::max()
        ?static_cast<float>(height):0.0f;
}
inline OceanQuery::Point EvaluateCombined(const OceanQuery::Math& math,OceanQuery::float2 world,float time,bool past=false)
{
    auto point=ExplosionWaterQuery::Evaluate(math,world,time);
    const float external=Displacement(math,point.base,past);
    const double combined=static_cast<double>(point.height)+external;
    if(std::isfinite(combined)&&std::abs(combined)<=std::numeric_limits<float>::max())
        point.height=static_cast<float>(combined);
    return point;
}
inline float Height(float x,float z,float time)
{
    if(packets.empty())return ExplosionWaterQuery::Height(x,z,time);
    const auto point=EvaluateCombined(OceanQuery::AtTime(time),{x,z},time);
    return std::isfinite(point.height)?point.height:OceanQuery::Math::WorldSeaBaseHeight;
}
inline OceanQuery::Surface Sample(float x,float z,float time)
{
    if(packets.empty())return ExplosionWaterQuery::Sample(x,z,time);
    const auto math=OceanQuery::AtTime(time);
    const auto point=EvaluateCombined(math,{x,z},time);
    constexpr float h=.04f;
    OceanQuery::Surface result;
    result.height=point.height;result.crest=point.crest;result.inverseError=point.error;
    // Differentiate the combined height after the horizontal inverse, wetness
    // and patch mask. Height-only and full contact queries cannot disagree.
    result.gradientX=(EvaluateCombined(math,{x+h,z},time).height-EvaluateCombined(math,{x-h,z},time).height)/(2*h);
    result.gradientZ=(EvaluateCombined(math,{x,z+h},time).height-EvaluateCombined(math,{x,z-h},time).height)/(2*h);
    result.verticalSpeed=(point.height-EvaluateCombined(OceanQuery::AtTime(time-DerivativeStep),
        {x,z},time-DerivativeStep,true).height)/DerivativeStep;
    const float n=std::sqrt(1+result.gradientX*result.gradientX+result.gradientZ*result.gradientZ);
    result.normal={-result.gradientX/n,1/n,-result.gradientZ/n};
    result.valid=std::isfinite(point.height)&&std::isfinite(n)&&std::isfinite(result.verticalSpeed)&&point.error<.01f;
    const OceanQuery::float2 camera{g_game.camera.position.x,g_game.camera.position.z};
    result.innerReference=OceanQuery::length(point.base-math.cameraPositionTime.xz())<38.f&&
        OceanQuery::length(point.base-camera)<38.f;
    if(!result.valid) {
        result.height=std::isfinite(point.height)?point.height:OceanQuery::Math::WorldSeaBaseHeight;
        result.gradientX=result.gradientZ=result.verticalSpeed=0;result.normal={0,1,0};
    }
    return result;
}
}
