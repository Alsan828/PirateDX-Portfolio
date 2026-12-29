#pragma once
#include "gameplay/ships/pirate_ship_forward_wave.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

// Include after the real ShipWake history. Ambient OceanQuery stays independent
// of local effects; only explicit explosion packets enter this shared contact
// query. A vessel's own wake and hull contact lift never feed back into it.
namespace ExplosionWaterQuery
{
inline constexpr float DerivativeStep=1.0f/120.0f;
inline bool Enabled()
{
    return OceanQuery::Active() && g_game.debugShipWakeWaveFieldEnabled &&
        ShipWake::state.initialized && ShipWake::state.scene==static_cast<int>(g_game.scene);
}
inline bool HasWaves()
{
    const auto& history=ShipWake::state;
    return Enabled() && (!history.explosionWaves.empty() ||
        (history.mayContainExplosionFans && !history.particles.empty()));
}
struct FanFrame
{
    ShipWake::ForwardWave::Frame wave{};
    XMFLOAT2 direction{};
};
struct HistoryKey
{
    std::uint64_t revision=0;
    double time=-1;

    bool Matches(const ShipWake::State& history) const
    {
        return revision==history.revision && time==history.time;
    }
};
struct FrameCache
{
    HistoryKey key;
    float offset=0;
    std::vector<ShipWake::ExplosionWaveFrame> frames;
    std::vector<FanFrame> fans;
};
inline FrameCache currentFrames;
inline std::array<FrameCache,8> offsetFrames;
inline std::size_t nextOffsetSlot=0;

inline const std::vector<ShipWake::Particle>& FanSources(const ShipWake::State& history)
{
    static HistoryKey key;
    static std::vector<ShipWake::Particle> sources;
    if(key.Matches(history))return sources;

    sources.clear();
    if(history.mayContainExplosionFans) {
        if(NavalSalvoProbe::enabled)NavalSalvoProbe::current.scanned+=history.particles.size();
        for(const auto& particle:history.particles) {
            if(particle.source==ShipWake::ForwardWave::ExplosionSource &&
                ShipWake::ForwardWave::Applies(particle) &&
                std::isfinite(particle.direction.x) && std::isfinite(particle.direction.y))
                sources.push_back(particle);
        }
    }
    // Other systems can remove their own particles. Keep fan copies in history
    // order so those removals cannot invalidate saved indices or change sums.
    key={history.revision,history.time};
    return sources;
}
inline const FrameCache& FramesAt(float time)
{
    const auto& history=ShipWake::state;
    const bool frozen=g_game.debugShipWakeMapFrozen || g_game.pauseMenuOpen;
    const float offset=frozen?0.0f:time-g_game.timeSeconds;
    FrameCache* slot=&currentFrames;
    if(offset!=0.0f) {
        slot=nullptr;
        for(auto& candidate:offsetFrames) {
            if(candidate.key.Matches(history)) {
                if(candidate.offset==offset) {
                    slot=&candidate;
                    break;
                }
            } else if(!slot) {
                slot=&candidate;
            }
        }
        if(!slot) {
            slot=&offsetFrames[nextOffsetSlot];
            nextOffsetSlot=(nextOffsetSlot+1)%offsetFrames.size();
        }
    }
    auto& cache=*slot;
    if(cache.key.Matches(history) && cache.offset==offset) {
        if(NavalSalvoProbe::enabled)++NavalSalvoProbe::current.cacheHits;
        return cache;
    }
    NavalSalvoProbe::Scope observe(NavalSalvoProbe::Stage::FanCache);
    if(NavalSalvoProbe::enabled)++NavalSalvoProbe::current.cacheMisses;
    cache.frames.clear();
    cache.fans.clear();
    for(const auto& wave:history.explosionWaves) {
        const float age=static_cast<float>(history.time-wave.born)+offset;
        if(!std::isfinite(age) || age<0 || age>=wave.life)continue;
        auto frame=ShipWake::EvaluateExplosionWave(wave,age);
        // The renderer evaluates at history.time and integrated currentOffset.
        // Off-time contact queries predict only the requested history interval;
        // a frozen history never acquires artificial wave motion.
        frame.center.x+=history.current.x*offset;
        frame.center.y+=history.current.y*offset;
        if(!std::isfinite(frame.center.x) || !std::isfinite(frame.center.y) ||
            !std::isfinite(frame.radius) || !std::isfinite(frame.width) ||
            !std::isfinite(frame.amplitude) || frame.radius<=0 ||
            frame.width<=0 || frame.amplitude<=0)continue;
        cache.frames.push_back(frame);
    }
    for(const auto& particle:FanSources(history)) {
        const float age=static_cast<float>(history.time-particle.born)+offset;
        // Match the rendered forward packet exactly. Its source has already
        // passed wet-contact validation; sample-site wetness is applied once
        // after summation below, as in the GPU sea mesh.
        const auto frame=ShipWake::ForwardWave::Evaluate(history,particle,age,
            ShipWake::kWaveDisplacementGain,offset,false);
        if(frame.valid && frame.amplitude>0)cache.fans.push_back({frame,particle.direction});
    }
    cache.key={history.revision,history.time};
    cache.offset=offset;
    return cache;
}
inline float Displacement(const OceanQuery::Math& math,OceanQuery::float2 base,float time)
{
    if(!HasWaves() || !std::isfinite(time))return 0;
    double height=0;
    const auto& frames=FramesAt(time);
    for(const auto& frame:frames.frames) {
        const float dx=base.x-frame.center.x,dz=base.y-frame.center.y;
        const float distance=std::sqrt(dx*dx+dz*dz);
        const float q=(distance-frame.radius)/frame.width;
        if(std::abs(q)>=1.0f)continue;
        const float q2=q*q,edge=1.0f-q2;
        // Same signed compact crest/trough as near-wake PSMain's radial path.
        // Explosion frames already hold metres: do not apply ship-wake gain.
        height+=static_cast<double>(frame.amplitude)*(edge*edge*(1.0f-7.0f*q2));
    }
    for(const auto& fan:frames.fans) {
        const auto& frame=fan.wave;
        const float dx=base.x-frame.center.x,dz=base.y-frame.center.y;
        const float along=dx*fan.direction.x+dz*fan.direction.y;
        const float across=dx*fan.direction.y-dz*fan.direction.x;
        const auto profile=ShipWake::ForwardWave::Sample(along,across,frame.along,frame.across);
        height+=static_cast<double>(frame.amplitude)*profile.height;
    }
    if(height==0)return 0;
    const auto coast=math.SampleNearestIslandWater(base);
    const float wet=OceanQuery::lerp(1.0f,OceanQuery::smoothstep(.02f,.80f,coast.waterDepth),coast.active);
    const float edge=kWorldSeaMeshHalfSize-OceanQuery::length(base-math.cameraPositionTime.xz());
    // GPU sampling applies wetness after summing the historical packets, then
    // the camera-centred sea mesh applies its circular patch boundary.
    height*=wet*OceanQuery::smoothstep(12.0f,92.0f,edge);
    return std::isfinite(height) && std::abs(height)<=std::numeric_limits<float>::max()
        ?static_cast<float>(height):0.0f;
}
inline OceanQuery::Point Evaluate(const OceanQuery::Math& math,OceanQuery::float2 world,float time)
{
    auto point=OceanQuery::Evaluate(math,world,time);
    // The visible sea adds the wake before horizontal Gerstner displacement.
    // Reuse its inverse base coordinate, not the displaced world coordinate.
    const double height=static_cast<double>(point.height)+Displacement(math,point.base,time);
    if(std::isfinite(height) && std::abs(height)<=std::numeric_limits<float>::max())
        point.height=static_cast<float>(height);
    return point;
}
inline float Height(float x,float z,float time)
{
    if(!HasWaves())return OceanQuery::Height(x,z,time);
    const auto point=ExplosionWaterQuery::Evaluate(OceanQuery::AtTime(time),{x,z},time);
    return std::isfinite(point.height)?point.height:OceanQuery::Math::WorldSeaBaseHeight;
}
inline OceanQuery::Surface Sample(float x,float z,float time)
{
    if(!HasWaves())return OceanQuery::Sample(x,z,time);
    const auto math=OceanQuery::AtTime(time);
    const auto point=ExplosionWaterQuery::Evaluate(math,{x,z},time);
    constexpr float h=.04f;
    OceanQuery::Surface result;
    result.height=point.height;result.crest=point.crest;result.inverseError=point.error;
    // Differentiate the complete height, including the horizontal inverse and
    // wet/edge masks, so height-only and full contact queries stay consistent.
    result.gradientX=(ExplosionWaterQuery::Evaluate(math,{x+h,z},time).height-ExplosionWaterQuery::Evaluate(math,{x-h,z},time).height)/(2*h);
    result.gradientZ=(ExplosionWaterQuery::Evaluate(math,{x,z+h},time).height-ExplosionWaterQuery::Evaluate(math,{x,z-h},time).height)/(2*h);
    result.verticalSpeed=(point.height-ExplosionWaterQuery::Evaluate(OceanQuery::AtTime(time-DerivativeStep),
        {x,z},time-DerivativeStep).height)/DerivativeStep;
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
