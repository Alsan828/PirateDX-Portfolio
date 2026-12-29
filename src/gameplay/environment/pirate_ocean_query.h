#pragma once
#include <cstring>
#include "diagnostics/performance/pirate_ship_water_observation.h"
#include "rendering/scene/pirate_render_camera_eye.h"
#include "pirate_ocean_query_math.h"
#include "pirate_ocean_wave_tuning.h"
#include "pirate_ocean_wave_motion.h"

// Ambient geometric ocean only. Ship displacement, hull contact lift and all
// dynamic wake textures are deliberately excluded from both support and impact queries.
namespace OceanQuery
{
struct Frame
{
    Math math{};
    float time=0;
    uint32_t seed=0;
    uint32_t weatherRevision=0;
    std::uint64_t tuningRevision=0,geometryRevision=0,motionRevision=0;
    int preset=0;
    bool valid=false;
};
struct Surface
{
    float height=Math::WorldSeaBaseHeight, gradientX=0,gradientZ=0,verticalSpeed=0,crest=0,inverseError=0;
    XMFLOAT3 normal{0,1,0};
    bool valid=false,innerReference=false;
};
inline Frame current{},previous{};
inline bool showContacts=false;
inline std::uint64_t sequence=0,epoch=0;
inline float supportTargetHeight=0,actualSupportHeight=0;
inline std::uint64_t heightQueries=0;
inline bool Active(){return g_game.flow==GameFlow::Playing&&g_game.scene==SceneKind::WorldMap;}
inline float4 Blend(float4 a,float4 b,float t){return {lerp(a.x,b.x,t),lerp(a.y,b.y,t),lerp(a.z,b.z,t),lerp(a.w,b.w,t)};}
// Rain inspection attenuates ambient geometry, not authored wave settings or
// event waves. The ordinary weather endpoint remains exactly one.
inline float EnvironmentAmplitude(){return lerp(1.f,.20f,Clamp01(DebugRainTestPresetWeight()));}
inline void ApplyTuning(Math& math,const OceanWaveTuning::Frame& tuning)
{
    const float environmentAmplitude=EnvironmentAmplitude();
    const auto pack=[&](const OceanWaveTuning::Settings& s,float phase,
        float4& bands,float4& scales,float4& groups,float4& shape,float4& optics,float4& seed) {
        bands={s.longAmplitude,s.midAmplitude,s.detailAmplitude,s.enabled?1.f:0.f};
        scales={s.longScale,s.midScale,s.detailScale,phase};
        groups={s.groupContrast,s.groupScale,s.directionDegrees*0.0174532925199433f,s.directionality};
        shape={s.crestTightness,s.crestSharpness,s.troughWidth,s.detailDecay};
        optics={s.alignedNormals?1.f:0.f,s.macroNormalWeight,s.crossing,float(s.diagnostic)};
        // w integer bits: 1 joins, 2 round crests, 4 omit Seascape base octave, 8 use original folded tips; fraction: strength / 8 (0..0.25).
        // Weather attenuation and crest joins also apply when enhanced waves are off.
        seed={float(s.seed),s.enabled?s.speed:1.f,environmentAmplitude,
            float((s.smoothCrestJoins?1:0)|(s.roundLongCrests?2:0)|(s.seascapeLongSwell?0:4)|(s.roundSeascapeTips?0:8)) +
                (s.roundLongCrests?s.longCrestStrength*.125f:0.f)};
    };
    pack(tuning.from.values,tuning.fromTime,math.waveTunePreviousBands,math.waveTunePreviousScales,
        math.waveTunePreviousGroups,math.waveTunePreviousShape,math.waveTunePreviousOptics,math.waveTunePreviousSeed);
    pack(tuning.to.values,tuning.toTime,math.waveTuneBands,math.waveTuneScales,
        math.waveTuneGroups,math.waveTuneShape,math.waveTuneOptics,math.waveTuneSeed);
    math.waveTuneTransition={tuning.blend,tuning.transitionStart,tuning.transitionDuration,0.f};
}
inline void BeginFrame()
{
    if(!Active()){current.valid=false;previous.valid=false;return;}
    if(!current.valid||current.seed!=g_game.worldSeed||g_game.timeSeconds<current.time)
        OceanWaveTuning::ResetRuntime(g_game.timeSeconds);
    const auto tuning=OceanWaveTuning::Resolve(g_game.timeSeconds);
    OceanWaveMotion::Update(g_game.timeSeconds);
    if(current.valid&&current.seed==g_game.worldSeed&&current.time==g_game.timeSeconds&&
        current.weatherRevision==g_game.weatherFieldRevision&&current.preset==g_game.debugWeatherPreset&&
        current.tuningRevision==tuning.revision&&current.motionRevision==OceanWaveMotion::revision&&current.math.waveTuneSeed.z==EnvironmentAmplitude())return;
    if(!current.valid||current.time!=g_game.timeSeconds)previous=current;
    Frame frame;frame.time=g_game.timeSeconds;frame.seed=g_game.worldSeed;frame.valid=true;
    frame.weatherRevision=g_game.weatherFieldRevision;frame.preset=g_game.debugWeatherPreset;
    frame.tuningRevision=tuning.revision;frame.geometryRevision=tuning.geometryRevision;
    frame.motionRevision=OceanWaveMotion::revision;
    if(!previous.valid||previous.seed!=frame.seed||frame.time<=previous.time||frame.time-previous.time>.25f||previous.preset!=frame.preset||previous.geometryRevision!=frame.geometryRevision){previous.valid=false;++epoch;}
    const XMFLOAT3 eye=ResolveGameplayRenderEyePosition();
    auto& math=frame.math;
    math.cameraPositionTime={eye.x,eye.y,eye.z,frame.time};
    ApplyTuning(math,tuning);
    {const auto& r=OceanWaveMotion::runtime.rate;const auto& o=OceanWaveMotion::runtime.offset;
        math.waveMotionRate={r[0],r[1],r[2],r[3]};math.waveMotionOffset={o[0],o[1],o[2],o[3]};}
    const auto field=SampleWeatherFieldCpu({eye.x,eye.z});
    const auto cloud=ResolveCloudState(field);
    const auto rain=ResolveRainState(field,cloud);
    const WeatherState weather=WeatherStateAtTime(GameClockSeconds());
    math.waterParams={SeaWaveIntensity(frame.time),rain.precipitation,0,0};
    math.waterLightingParams={LocalWeatherWind(weather),cloud.cloudMass,
        Clamp01(field.convection*.72f+field.instability*.28f),0};
    const auto direction=OceanCarrierDirection();
    const auto flow=OceanCurrentAt(GameClockSeconds());
    math.oceanFlowParams={flow.x,flow.y,direction.x,direction.y};
    const auto storm=g_game.stormOcean.stormIntensity>.001f?g_game.stormOcean:ResolveStormOceanParams(frame.time);
    math.stormSwellData0={direction.x,direction.y,storm.swellWavelength,storm.swellAmplitude};
    math.stormSwellData1={storm.swellSpeed,storm.swellSteepness,storm.stormIntensity,storm.foamBoost};
    const float amplitudeScale=OceanGerstnerAmplitudeScale(frame.time);
    for(int i=0;i<4;++i){const auto wave=ResolvedOceanGerstnerWave(i,frame.time);
        math.gerstnerWaveData0[i]={wave.dirX,wave.dirZ,wave.wavelength,wave.amplitude*amplitudeScale};
        math.gerstnerWaveData1[i]={wave.speed,wave.steepness,wave.phase,0};}
    std::array<float,8> distances;distances.fill(1.e30f);
    for(const auto& island:g_game.islands){
        if(IslandOmittedForOceanInspection(island)||!IsGridCharted(island.gridX,island.gridZ))continue;
        const float dx=island.position.x-eye.x,dz=island.position.z-eye.z,distance=dx*dx+dz*dz;
        const float reach=kWorldSeaMeshHalfSize+island.radius*1.25f+8.f;
        if(distance>reach*reach)continue;
        int insert=-1;float furthest=distance;
        for(int i=0;i<8;++i)if(distance<distances[i]&&distances[i]>furthest){insert=i;furthest=distances[i];}
        if(insert<0)for(int i=0;i<8;++i)if(distance<distances[i]){insert=i;break;}
        if(insert<0)continue;
        distances[insert]=distance;
        const bool cove=PirateGullhook::IsCove(island);
        // Match the fallback sea constants. Both values denote active
        // islands. The second also enables the cove's optical shelf fade,
        // so deep water meets the open ocean before the lookup cuts off.
        math.islandData[insert]={island.position.x,island.position.z,cove?PirateGullhook::WaterRadius:island.radius,cove?2.f:1.f};
        math.islandShapeData[insert]={float(island.seed&255u)*.013f,float((island.seed>>8)&255u)*.021f,
            IsRebuiltGoldenwake(island)?2.f:((IsShipwreckSliceIsland(island)||cove)?1.f:0.f),cove?2.f:IslandCoastProfile(island)};
    }
    current=frame;heightQueries=0;++sequence;
}
inline Math AtTime(float time)
{
    ShipWaterObservation::Add(ShipWaterObservation::Counter::AtTime);
    BeginFrame();Math math=current.math;
    if(previous.valid&&time<current.time){
        ShipWaterObservation::Add(ShipWaterObservation::Counter::PastAtTime);
        const float t=saturate((time-previous.time)/(current.time-previous.time));
        math.waterParams=Blend(previous.math.waterParams,math.waterParams,t);
        math.waterLightingParams=Blend(previous.math.waterLightingParams,math.waterLightingParams,t);
        math.stormSwellData0=Blend(previous.math.stormSwellData0,math.stormSwellData0,t);
        math.stormSwellData1=Blend(previous.math.stormSwellData1,math.stormSwellData1,t);
        // Follow the same weather history as the wave energy, so support
        // velocity includes the gradual rain-preset amplitude transition.
        math.waveTuneSeed.z=lerp(previous.math.waveTuneSeed.z,math.waveTuneSeed.z,t);
        math.waveTunePreviousSeed.z=lerp(previous.math.waveTunePreviousSeed.z,math.waveTunePreviousSeed.z,t);
        for(int i=0;i<4;++i){math.gerstnerWaveData0[i]=Blend(previous.math.gerstnerWaveData0[i],math.gerstnerWaveData0[i],t);
            math.gerstnerWaveData1[i]=Blend(previous.math.gerstnerWaveData1[i],math.gerstnerWaveData1[i],t);}
    }
    return math;
}
namespace ConvergedGerstner {
inline bool enabled=true,validate=false,observe=false;
inline uint64_t calls=0,hits=0,fallbacks=0,checks=0,failures=0;
inline void Reset(){calls=hits=fallbacks=checks=failures=0;}
}
struct Point {float height,crest,error;float2 base;};
template<bool heightOnly>
inline auto EvaluatePoint(const Math& math,float2 world,float time, Math::SpectrumDirections* directions = nullptr)
{
    ++heightQueries;
    ShipWaterObservation::Add(ShipWaterObservation::Counter::OceanEvaluations);
    const float ownership=saturate(1.f-math.waterLightingParams.z*.88f-math.waterParams.y*.46f);
    const float legacy=lerp(.96f,.58f,ownership);
    float2 base=world;
    Math::WaveGroupSample groups{math,base,time};
    float error=0;
    const bool candidate=ConvergedGerstner::enabled;
    bool converged=false;float3 lastFactors{};float4 lastGerstner{};
    // Shared Gerstner displacement is a small smooth horizontal deformation.
    // Solve worldXZ = baseXZ + displacement(baseXZ), and report the actual residual.
    for(int i=0;i<8;++i){
        const auto factors=math.IslandWaveFrequencyFactors(math.SampleNearestIslandWater(base));
        const auto g=math.OceanGerstnerShader(base,time,factors,&groups);
        const float2 residual=base+g.xz()*legacy-world;error=length(residual);
        if(error<.0002f){
            if(candidate){converged=true;lastFactors=factors;lastGerstner=g;}
            break;
        }
        base=base-residual;
        groups.MoveTo(base);
    }
    const auto island=math.SampleNearestIslandWater(base);
    const auto factors=math.IslandWaveFrequencyFactors(island);
    const auto ocean=math.OceanSpectrumShader<heightOnly>(base,time,factors,
        directions && &directions->field == &math ? directions : nullptr,&groups);
    // Only the converged iteration kept this exact base. Keep the original
    // island query (including possible coast loading) and verify its factors.
    // Math, time and wave formulas are unchanged; no inter-query cache exists.
    static_assert(sizeof(float3)==3*sizeof(float)&&sizeof(float4)==4*sizeof(float));
    const bool reuse=converged&&!std::memcmp(&lastFactors,&factors,sizeof(factors))&&
        std::isfinite(lastGerstner.x)&&std::isfinite(lastGerstner.y)&&std::isfinite(lastGerstner.z)&&std::isfinite(lastGerstner.w);
    auto gerstner=reuse?lastGerstner:math.OceanGerstnerShader(base,time,factors,&groups);
    if(ConvergedGerstner::observe){++ConvergedGerstner::calls;
        if(reuse)++ConvergedGerstner::hits;else if(candidate)++ConvergedGerstner::fallbacks;}
    if(reuse&&ConvergedGerstner::validate){
        const auto reference=math.OceanGerstnerShader(base,time,factors);
        ++ConvergedGerstner::checks;
        if(std::memcmp(&gerstner,&reference,sizeof(gerstner)))++ConvergedGerstner::failures;
        gerstner=reference; // validation publishes the freshly computed reference
    }
    error=length(base+gerstner.xz()*legacy-world);
    const auto storm=math.StormWaveShader(base,time,factors.x,&groups);
    const float distance=length(base-math.cameraPositionTime.xz());
    const float detail=math.OceanSeascapeShapedHeight(base,time,4,
        1.f-smoothstep(185.f,430.f,distance),&groups)*lerp(factors.y,factors.z,.42f);
    const float settle=island.active>.5f?(1.f-factors.z)*.035f:0.f;
    // Generated from the shared mesh and complete original sea-object producer.
    // No render-camera curvature belongs to the physical height datum.
    const float height=Math::WorldSeaBaseHeight+(ocean.x+gerstner.y)*legacy+storm.x+detail-settle;
    if constexpr (heightOnly) return height;
    else return Point{height,saturate(max(max(ocean.w,storm.w),gerstner.w)),error,base};
}
inline Point Evaluate(const Math& math,float2 world,float time, Math::SpectrumDirections* directions = nullptr)
{
    return EvaluatePoint<false>(math,world,time,directions);
}
inline float EvaluateHeight(const Math& math,float2 world,float time, Math::SpectrumDirections* directions = nullptr)
{
    return EvaluatePoint<true>(math,world,time,directions);
}
inline float Height(float x,float z,float time)
{
    const float height=EvaluateHeight(AtTime(time),{x,z},time);
    return std::isfinite(height)?height:Math::WorldSeaBaseHeight;
}
inline Surface Sample(float x,float z,float time)
{
    ShipWaterObservation::Add(ShipWaterObservation::Counter::OceanSamples);
    const auto math=AtTime(time);
    Math::SpectrumDirections directions(math);
    const auto p=Evaluate(math,{x,z},time,&directions);
    constexpr float h=.04f,dt=1.f/120.f;
    Surface result;result.height=p.height;result.crest=p.crest;result.inverseError=p.error;
    result.gradientX=(EvaluateHeight(math,{x+h,z},time,&directions)-EvaluateHeight(math,{x-h,z},time,&directions))/(2*h);
    result.gradientZ=(EvaluateHeight(math,{x,z+h},time,&directions)-EvaluateHeight(math,{x,z-h},time,&directions))/(2*h);
    result.verticalSpeed=(p.height-EvaluateHeight(AtTime(time-dt),{x,z},time-dt))/dt;
    const float n=std::sqrt(1+result.gradientX*result.gradientX+result.gradientZ*result.gradientZ);
    result.normal={-result.gradientX/n,1/n,-result.gradientZ/n};
    result.valid=std::isfinite(p.height)&&std::isfinite(n)&&std::isfinite(result.verticalSpeed)&&p.error<.01f;
    const float2 camera{g_game.camera.position.x,g_game.camera.position.z};
    result.innerReference=length(p.base-math.cameraPositionTime.xz())<38.f&&length(p.base-camera)<38.f;
    if(!result.valid){result.height=std::isfinite(p.height)?p.height:Math::WorldSeaBaseHeight;
        result.gradientX=result.gradientZ=result.verticalSpeed=0;result.normal={0,1,0};}
    return result;
}
template<class Buffer> inline void ApplyWaveConstants(Buffer& cb)
{
    if(!Active())return;BeginFrame();const auto& m=current.math;
    cb.waterParams.x=m.waterParams.x;cb.waterParams.y=m.waterParams.y;
    cb.waterLightingParams.x=m.waterLightingParams.x;cb.waterLightingParams.y=m.waterLightingParams.y;cb.waterLightingParams.z=m.waterLightingParams.z;
    cb.oceanFlowParams={m.oceanFlowParams.x,m.oceanFlowParams.y,m.oceanFlowParams.z,m.oceanFlowParams.w};
    cb.stormSwellData0={m.stormSwellData0.x,m.stormSwellData0.y,m.stormSwellData0.z,m.stormSwellData0.w};
    cb.stormSwellData1={m.stormSwellData1.x,m.stormSwellData1.y,m.stormSwellData1.z,m.stormSwellData1.w};
#define PIRATE_COPY_WAVE_TUNING(field) cb.field={m.field.x,m.field.y,m.field.z,m.field.w}
    PIRATE_COPY_WAVE_TUNING(waveTuneBands);PIRATE_COPY_WAVE_TUNING(waveTuneScales);
    PIRATE_COPY_WAVE_TUNING(waveTuneGroups);PIRATE_COPY_WAVE_TUNING(waveTuneShape);
    PIRATE_COPY_WAVE_TUNING(waveTuneOptics);PIRATE_COPY_WAVE_TUNING(waveTuneSeed);
    PIRATE_COPY_WAVE_TUNING(waveTunePreviousBands);PIRATE_COPY_WAVE_TUNING(waveTunePreviousScales);
    PIRATE_COPY_WAVE_TUNING(waveTunePreviousGroups);PIRATE_COPY_WAVE_TUNING(waveTunePreviousShape);
    PIRATE_COPY_WAVE_TUNING(waveTunePreviousOptics);PIRATE_COPY_WAVE_TUNING(waveTunePreviousSeed);
    PIRATE_COPY_WAVE_TUNING(waveTuneTransition);
    PIRATE_COPY_WAVE_TUNING(waveMotionRate);PIRATE_COPY_WAVE_TUNING(waveMotionOffset);
#undef PIRATE_COPY_WAVE_TUNING
    for(int i=0;i<4;++i){const auto a=m.gerstnerWaveData0[i],b=m.gerstnerWaveData1[i];
        cb.gerstnerWaveData0[i]={a.x,a.y,a.z,a.w};cb.gerstnerWaveData1[i]={b.x,b.y,b.z,b.w};}
}
template<class Buffer> inline void ApplyIslands(Buffer& cb)
{
    BeginFrame();for(int i=0;i<8;++i){const auto a=current.math.islandData[i],b=current.math.islandShapeData[i];
        cb.islandData[i]={a.x,a.y,a.z,a.w};cb.islandShapeData[i]={b.x,b.y,b.z,b.w};}
}
}
