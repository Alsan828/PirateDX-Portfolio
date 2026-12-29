#pragma once

// Complete original explosion crown and water-particle producers only.
// A CPU capture is not a complete cross-producer water pass or a GPU draw.
#include "rendering/water/pirate_render_surface_water_original_cpu.h"
#include "pirate_explosion_water_motion.h"

namespace PirateRender
{
enum class ExplosionWaterGroupCpu : std::uint8_t { Crown, Particle, Count };
enum class ExplosionWaterMeshCpu : std::uint8_t
{ Impact0, Impact1, Impact2, ImpactStream, Droplet, Mist, Bubble, AirSplash, Count };
inline constexpr std::size_t kExplosionWaterGroupCountCpu=2;
inline constexpr std::size_t kExplosionWaterFrameBytesCpu=4u*1024u*1024u;
struct ExplosionWaterOriginalCpu
{
    ExplosionWaterGroupCpu group=ExplosionWaterGroupCpu::Crown;
    ExplosionWaterMeshCpu kind=ExplosionWaterMeshCpu::ImpactStream;
    std::size_t sourceOrdinal=0,lobeOrdinal=0;
    WorldFootActorNonOverrideCpu placement;
    bool useWorldOverride=false,waterSpray=false;
    DirectX::XMFLOAT4X4 worldOverride{};
    float age=0,kindParameter=0,strength=0,layer=0,lodFade=0;
    float effectOpacity=1,effectAge=0,effectSeed=0;
    WaterParticleObjectInputsCpu meshObjectInputs;
    std::shared_ptr<const SceneHumanPartGeometryCpu> geometry;
    OriginalObjectMaterializationCpu41 originalObject79q;
};
struct ExplosionWaterFrameCpu
{
    bool captured=false;
    std::uint32_t worldSeed=0;
    std::uint64_t characterSceneEpoch=0,renderOwnerSerial=0,visitSignature=0;
    float simulationTimeSeconds=0,rebuildTimeSeconds=0,gameClockSeconds=0;
    // This is the gameplay camera used by the original explosion producer,
    // not the previous rebuild eye or an independent diagnostic render eye.
    DirectX::XMFLOAT3 gameplayEye{};
    // Entire live explosion and particle vectors, including every non-water,
    // age/fade-excluded source. No simulation population cap or truncation.
    std::array<std::size_t,kExplosionWaterGroupCountCpu> sourceCounts{},visitCounts{};
    std::vector<ExplosionWaterOriginalCpu> objects;
};
inline std::uint64_t ExplosionWaterFrameSignatureCpu(const ExplosionWaterFrameCpu& frame)
{
    if(!frame.captured)return 0;
    if(!frame.worldSeed || !frame.renderOwnerSerial || !frame.visitSignature ||
        frame.objects.size()>kExplosionWaterFrameBytesCpu/sizeof(ExplosionWaterOriginalCpu))
        throw std::runtime_error("Explosion water has no bounded complete actual capture.");
    std::uint64_t hash=14695981039346656037ull;
    const auto add=[&](const auto& value){SceneHumanHashBytesCpu(hash,&value,sizeof(value));};
    const auto scalar=[&](float value){
        if(!std::isfinite(value))throw std::runtime_error("Explosion water field is nonfinite.");
        add(value);
    };
    const auto point=[&](const DirectX::XMFLOAT3& value){scalar(value.x);scalar(value.y);scalar(value.z);};
    add(frame.worldSeed);add(frame.characterSceneEpoch);add(frame.renderOwnerSerial);add(frame.visitSignature);
    scalar(frame.simulationTimeSeconds);scalar(frame.rebuildTimeSeconds);scalar(frame.gameClockSeconds);
    point(frame.gameplayEye);add(frame.objects.size());
    for(std::size_t group=0;group<kExplosionWaterGroupCountCpu;++group) {
        if(frame.sourceCounts[group]!=frame.visitCounts[group])
            throw std::runtime_error("Explosion water lost its complete live traversal.");
        add(frame.sourceCounts[group]);add(frame.visitCounts[group]);
    }
    for(std::size_t i=0;i<frame.objects.size();++i) {
        const auto& object=frame.objects[i];
        const auto group=static_cast<std::size_t>(object.group);
        if(group>=kExplosionWaterGroupCountCpu || object.kind>=ExplosionWaterMeshCpu::Count ||
            object.sourceOrdinal>=frame.visitCounts[group] || !object.geometry || !object.geometry->contentHash)
            throw std::runtime_error("Explosion water lost its original ordinal/selected geometry.");
        if(i && std::tie(object.group,object.sourceOrdinal,object.lobeOrdinal)<=
            std::tie(frame.objects[i-1].group,frame.objects[i-1].sourceOrdinal,frame.objects[i-1].lobeOrdinal))
            throw std::runtime_error("Explosion water changed its original producer/ordinal/lobe order.");
        const bool particle=object.group==ExplosionWaterGroupCpu::Particle;
        const bool mist=object.kind==ExplosionWaterMeshCpu::Mist || object.kind==ExplosionWaterMeshCpu::Bubble ||
            object.kind==ExplosionWaterMeshCpu::AirSplash;
        if(!object.useWorldOverride || object.waterSpray!=(particle && !mist) ||
            (particle ? (object.lobeOrdinal!=0 || (object.kind!=ExplosionWaterMeshCpu::ImpactStream &&
                object.kind!=ExplosionWaterMeshCpu::Droplet && !mist)) :
                (object.lobeOrdinal>=ExplosionWaterMotion::kObjectCount ||
                    (object.lobeOrdinal<ExplosionWaterMotion::kCrownCount ? object.kind>ExplosionWaterMeshCpu::Impact2 :
                        object.kind!=ExplosionWaterMeshCpu::ImpactStream))))
            throw std::runtime_error("Explosion water changed its original mesh/transform/soft-particle route.");
        add(object.group);add(object.kind);add(object.sourceOrdinal);add(object.lobeOrdinal);
        point(object.placement.position);point(object.placement.rotation);point(object.placement.scale);
        add(object.useWorldOverride);add(object.waterSpray);
        if(object.useWorldOverride)for(const auto& row:object.worldOverride.m)for(float value:row)scalar(value);
        scalar(object.age);scalar(object.kindParameter);scalar(object.strength);scalar(object.layer);scalar(object.lodFade);
        scalar(object.effectOpacity);scalar(object.effectAge);scalar(object.effectSeed);add(object.geometry->contentHash);
        add(WaterParticleObjectInputsSignatureCpu(object.meshObjectInputs));
        RequireOriginalWaterObjectCpu79q(object,true,object.waterSpray,object.useWorldOverride,object.worldOverride);
        if(object.originalObject79q.fields.effectAge!=object.effectAge ||
            object.originalObject79q.fields.effectSeed!=object.effectSeed ||
            object.originalObject79q.fields.effectOpacity!=object.effectOpacity)
            throw std::runtime_error("Explosion water complete Object effect fields changed.");
        VisitOriginalObjectMaterializationCpu41(object.originalObject79q,add);
    }
    return hash ? hash : 1;
}
} // namespace PirateRender
