#pragma once

// The complete ORIGINAL legacy water-effects block in RebuildDynamicScene.
// Not rebuilt splash, swimmer/deck water, other effects or a full water pass.
#include "rendering/scene/pirate_render_worldmap_foot_actor_primitive_cpu.h"
#include "pirate_render_water_particle_object_inputs_cpu.h"
#include <cstring>
#include <tuple>

namespace PirateRender
{
enum class LegacyShipWaterMeshCpu : std::uint8_t { Sheet, Stream, Droplet, Mist, SideLeft, SideRight, Count };
enum class LegacyShipWaterOriginCpu : std::uint8_t { Ribbon, BowRoot, Particle };
enum class LegacyShipWaterVisitCpu : std::uint8_t { Rebuilt, DistanceLod, Emitted };
inline constexpr std::size_t kLegacyShipWaterFramePayloadBytesCpu=4u*1024u*1024u;
inline auto& LegacyShipWaterStaticGeometryCpu()
{
    static std::array<std::shared_ptr<const SceneHumanPartGeometryCpu>,4> sources{};
    return sources;
}
struct LegacyShipWaterOriginalCpu
{
    LegacyShipWaterOriginCpu origin=LegacyShipWaterOriginCpu::Ribbon;
    LegacyShipWaterMeshCpu kind=LegacyShipWaterMeshCpu::Sheet;
    std::size_t sourceOrdinal=0;
    WorldFootActorNonOverrideCpu placement;
    bool softWaterParticle=false,waterSpray=false;
    float age=0,kindParameter=0,strength=0,layer=0,lodFade=0;
    WaterParticleObjectInputsCpu meshObjectInputs;
    std::shared_ptr<const SceneHumanPartGeometryCpu> geometry;
    OriginalObjectMaterializationCpu41 originalObject79q;
};
struct LegacyShipWaterFrameCpu
{
    bool captured=false,rootSectionEnabled=false;
    std::uint32_t worldSeed=0;
    std::uint64_t characterSceneEpoch=0,renderOwnerSerial=0,particleVisitSignature=0;
    float simulationTimeSeconds=0,gameClockSeconds=0,rebuildTimeSeconds=0;
    DirectX::XMFLOAT3 rebuildRenderEye{};
    std::size_t sourceParticleCount=0;
    // Complete traversal, including rebuilt particles skipped by this block.
    std::array<std::size_t,3> particleVisitCounts{};
    std::vector<LegacyShipWaterOriginalCpu> objects;
};
inline std::uint64_t LegacyShipWaterFrameSignatureCpu(const LegacyShipWaterFrameCpu& frame)
{
    if(!frame.captured)return 0;
    constexpr auto maximumObjects=kLegacyShipWaterFramePayloadBytesCpu/sizeof(LegacyShipWaterOriginalCpu);
    if(!frame.worldSeed || !frame.renderOwnerSerial || !frame.particleVisitSignature ||
        frame.objects.size()>maximumObjects ||
        frame.particleVisitCounts[0]>frame.sourceParticleCount ||
        frame.particleVisitCounts[1]>frame.sourceParticleCount-frame.particleVisitCounts[0] ||
        frame.particleVisitCounts[2]!=frame.sourceParticleCount-frame.particleVisitCounts[0]-frame.particleVisitCounts[1])
        throw std::runtime_error("Legacy ship water lost its complete original particle traversal.");
    std::uint64_t hash=14695981039346656037ull;
    const auto add=[&](const auto& value){SceneHumanHashBytesCpu(hash,&value,sizeof(value));};
    const auto scalar=[&](float value){
        if(!std::isfinite(value))throw std::runtime_error("Legacy ship water original field is nonfinite.");
        add(value);
    };
    const auto point=[&](const DirectX::XMFLOAT3& value){scalar(value.x);scalar(value.y);scalar(value.z);};
    add(frame.worldSeed);add(frame.characterSceneEpoch);add(frame.renderOwnerSerial);add(frame.rootSectionEnabled);
    scalar(frame.simulationTimeSeconds);scalar(frame.gameClockSeconds);scalar(frame.rebuildTimeSeconds);
    point(frame.rebuildRenderEye);add(frame.sourceParticleCount);add(frame.particleVisitSignature);
    for(auto count:frame.particleVisitCounts)add(count);
    add(frame.objects.size());
    std::size_t ribbonCount=0,bowRootCount=0,emittedParticles=0,objectsForParticle=0;
    for(std::size_t i=0;i<frame.objects.size();++i) {
        const auto& object=frame.objects[i];
        if(object.kind>=LegacyShipWaterMeshCpu::Count || object.origin>LegacyShipWaterOriginCpu::Particle ||
            !object.geometry || !object.geometry->contentHash)
            throw std::runtime_error("Legacy ship water has no original geometry/producer.");
        if(i && std::tie(object.origin,object.sourceOrdinal)<
            std::tie(frame.objects[i-1].origin,frame.objects[i-1].sourceOrdinal))
            throw std::runtime_error("Legacy ship water source order changed.");
        const auto& geometry=*object.geometry;
        if(object.origin==LegacyShipWaterOriginCpu::Ribbon) {
            if(!frame.rootSectionEnabled || object.sourceOrdinal!=ribbonCount || ribbonCount>=2 ||
                object.kind!=(ribbonCount==0 ? LegacyShipWaterMeshCpu::SideLeft : LegacyShipWaterMeshCpu::SideRight) ||
                object.softWaterParticle || !object.waterSpray || geometry.vertices.size()!=180 || geometry.indices.size()!=270)
                throw std::runtime_error("Legacy side ribbon lost its original ordinal/raw topology.");
            const auto expected=DynamicRibbonOriginalLocalBoundsCpu();
            if(std::memcmp(&geometry.localBounds.center,&expected.center,sizeof(expected.center)) ||
                geometry.localBounds.minY!=expected.minY || geometry.localBounds.maxY!=expected.maxY ||
                geometry.localBounds.radius!=expected.radius)
                throw std::runtime_error("Legacy side ribbon changed its original fixed bounds.");
            ++ribbonCount;
        } else {
            if(!object.softWaterParticle || object.waterSpray || object.kind>LegacyShipWaterMeshCpu::Mist ||
                geometry.vertices.size()!=4 || geometry.indices.size()!=6)
                throw std::runtime_error("Legacy spray card lost its original flags/geometry.");
            if(object.origin==LegacyShipWaterOriginCpu::BowRoot) {
                if(!frame.rootSectionEnabled || object.sourceOrdinal>=2 || object.kind!=LegacyShipWaterMeshCpu::Sheet || ++bowRootCount>4)
                    throw std::runtime_error("Legacy bow root lost its original gate/order.");
            } else {
                if(object.sourceOrdinal>=frame.sourceParticleCount)
                    throw std::runtime_error("Legacy water particle ordinal is outside its live source.");
                if(!i || frame.objects[i-1].origin!=object.origin || frame.objects[i-1].sourceOrdinal!=object.sourceOrdinal) {
                    ++emittedParticles;objectsForParticle=0;
                }
                if(++objectsForParticle>8)throw std::runtime_error("Legacy water particle added non-original layers.");
            }
        }
        add(object.origin);add(object.kind);add(object.sourceOrdinal);
        point(object.placement.position);point(object.placement.rotation);point(object.placement.scale);
        add(object.softWaterParticle);add(object.waterSpray);
        scalar(object.age);scalar(object.kindParameter);scalar(object.strength);scalar(object.layer);scalar(object.lodFade);
        add(WaterParticleObjectInputsSignatureCpu(object.meshObjectInputs));
        add(geometry.contentHash);
        RequireOriginalWaterObjectCpu79q(object,object.softWaterParticle,object.waterSpray,false,{});
        VisitOriginalObjectMaterializationCpu41(object.originalObject79q,add);
    }
    if(ribbonCount!=(frame.rootSectionEnabled ? 2u : 0u) || emittedParticles!=frame.particleVisitCounts[2])
        throw std::runtime_error("Legacy ship water omits an original ribbon or included particle.");
    return hash ? hash : 1;
}
} // namespace PirateRender
