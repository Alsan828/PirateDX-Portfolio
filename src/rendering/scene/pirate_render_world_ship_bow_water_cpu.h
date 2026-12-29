#pragma once

// Actual AddSimpleEnemyShipWaterFx bow Sheets. These are later water-particle
// pass originals, never inline contact alpha, opaque or shadow casters.
// Capturing CPU sources does not certify a post-water depth copy or GPU draw.
#include "pirate_render_worldmap_foot_actor_primitive_cpu.h"
#include "rendering/water/pirate_render_water_particle_object_inputs_cpu.h"
#include "pirate_render_original_object_scalars_cpu.h"
#include <array>
#include <cstring>
#include <limits>
#include <memory>
#include <stdexcept>

namespace PirateRender
{
inline constexpr std::size_t kWorldShipBowWaterVariantCountCpu=3;
inline constexpr std::size_t kWorldShipBowWaterGeometryBytesCpu=256u*1024u;
struct WorldShipBowWaterGeometryCpu
{
    std::size_t variant=0;
    std::shared_ptr<const SceneHumanPartGeometryCpu> mesh;
};
inline auto& WorldShipBowWaterGeometryStorageCpu()
{
    static std::array<std::shared_ptr<const WorldShipBowWaterGeometryCpu>,kWorldShipBowWaterVariantCountCpu> sources{};
    return sources;
}
template<class Mesh>
inline void StoreWorldShipBowWaterGeometryCpu(std::size_t variant,const PreparedRenderMeshCpu<Mesh>& prepared)
{
    if(variant>=kWorldShipBowWaterVariantCountCpu || prepared.fallbackTriangleAdded)
        throw std::runtime_error("WorldShip bow water has no original selected geometry.");
    auto source=std::make_shared<WorldShipBowWaterGeometryCpu>();
    source->variant=variant;source->mesh=CaptureSceneHumanPartGeometryCpu<kWorldShipBowWaterGeometryBytesCpu>(prepared);
    WorldShipBowWaterGeometryStorageCpu()[variant]=std::move(source);
}
struct WorldShipBowWaterInputCpu
{
    bool sprayEnabled=false, support=false;
    int hull=0,tier=0;
    float sinkingTimer=0,yaw=0,bobSeed=0;
    float simulationTimeSeconds=0,rebuildTimeSeconds=0;
    DirectX::XMFLOAT3 worldPosition{},velocity{},rebuildRenderEye{};
};
struct WorldShipBowWaterOriginalCpu
{
    std::size_t variant=0;
    WorldFootActorNonOverrideCpu placement;
    // Exact sample observed by this original cross (-1,+1), not a requery.
    float waveHeight=0;
    float age=0,kind=0,strength=0,layer=0,lodFade=0;
    WaterParticleObjectInputsCpu meshObjectInputs;
    std::shared_ptr<const WorldShipBowWaterGeometryCpu> geometry;
    OriginalObjectMaterializationCpu41 materialization49;
};
inline OriginalObjectMaterializationCpu41 BuildWorldShipBowWaterOriginalObjectCpu49(
    const WorldShipBowWaterOriginalCpu& original)
{
    OriginalObjectScalarsCpu42 scalar;
    scalar.position=original.placement.position;scalar.rotation=original.placement.rotation;scalar.scale=original.placement.scale;
    scalar.softWaterParticle=true;
    scalar.softParticleAge=original.age;scalar.softParticleKind=original.kind;
    scalar.softParticleStrength=original.strength;scalar.softParticleLayer=original.layer;
    scalar.softParticleLodFade=original.lodFade;
    return CaptureOriginalObjectMaterializationFromScalarsCpu42(scalar,false,false);
}
struct WorldShipBowWaterSourceCpu
{
    WorldShipBowWaterInputCpu input;
    std::vector<WorldShipBowWaterOriginalCpu> objects;
};
inline float WorldShipBowWaterClamp01Cpu(float value) {return std::clamp(value,0.0f,1.0f);}
inline float WorldShipBowWaterSmoothStep01Cpu(float value)
{
    value=WorldShipBowWaterClamp01Cpu(value);
    return value*value*(3.0f-2.0f*value);
}
template<class WaveHeightAt>
inline std::vector<WorldShipBowWaterOriginalCpu> EmitWorldShipBowWaterOriginalsCpu(
    const WorldShipBowWaterInputCpu& input,WaveHeightAt&& waveHeightAt)
{
    using namespace DirectX;
    std::vector<WorldShipBowWaterOriginalCpu> originals;
    // Preserve the original short circuit before querying speed, eye or waves.
    if(!input.sprayEnabled || input.hull<=0 || input.sinkingTimer>0.0f)return originals;
    for(float field:{input.velocity.x,input.velocity.z,input.yaw,input.worldPosition.x,input.worldPosition.z,
        input.rebuildRenderEye.x,input.rebuildRenderEye.z,input.bobSeed,input.simulationTimeSeconds,input.rebuildTimeSeconds})
        if(!std::isfinite(field))throw std::runtime_error("WorldShip bow water selected input is nonfinite.");
    const float localSpeed=std::sqrt(input.velocity.x*input.velocity.x+input.velocity.z*input.velocity.z);
    const float speed01=WorldShipBowWaterClamp01Cpu((localSpeed-0.18f)/3.4f);
    if(speed01<=0.01f)return originals;
    const float enemyWorldYaw=input.yaw;
    const XMFLOAT3 forward{std::sin(enemyWorldYaw),0.0f,std::cos(enemyWorldYaw)};
    const XMFLOAT3 right{std::cos(enemyWorldYaw),0.0f,-std::sin(enemyWorldYaw)};
    const XMFLOAT3 enemyWorld=input.worldPosition;
    const float cameraDx=input.rebuildRenderEye.x-enemyWorld.x;
    const float cameraDz=input.rebuildRenderEye.z-enemyWorld.z;
    const float cameraDistance=std::sqrt(cameraDx*cameraDx+cameraDz*cameraDz);
    const float distanceFade=1.0f-WorldShipBowWaterSmoothStep01Cpu((cameraDistance-72.0f)/34.0f);
    if(distanceFade<=0.01f)return originals;
    const float roleScale=input.support ? 0.86f : 1.0f;
    const float hullHalfLength=input.support ? 3.75f : 4.25f;
    const float variantSeed=input.bobSeed*2.71f+static_cast<float>(input.tier)*1.37f;
    const float atlasEstimate=std::abs(std::floor(variantSeed));
    if(!std::isfinite(atlasEstimate) || atlasEstimate>=static_cast<float>((std::numeric_limits<int>::max)()))
        throw std::runtime_error("WorldShip bow water atlas conversion is invalid.");
    const int atlasVariant=std::clamp(static_cast<int>(atlasEstimate),0,4095);
    const float bowFade=(1.0f-WorldShipBowWaterSmoothStep01Cpu((cameraDistance-26.0f)/22.0f))*speed01;
    if(bowFade>0.01f) {
        const XMFLOAT3 bowCenter{
            enemyWorld.x+forward.x*(hullHalfLength*roleScale-0.10f),0.0f,
            enemyWorld.z+forward.z*(hullHalfLength*roleScale-0.10f)};
        for(float cross:{-1.0f,1.0f}) {
            WorldShipBowWaterOriginalCpu sheet;
            sheet.variant=static_cast<std::size_t>((atlasVariant+(cross>0.0f ? 1 : 0))%3);
            sheet.waveHeight=waveHeightAt(bowCenter.x,bowCenter.z,input.simulationTimeSeconds);
            if(!std::isfinite(sheet.waveHeight))throw std::runtime_error("WorldShip bow water wave sample is nonfinite.");
            sheet.placement.position={bowCenter.x+right.x*cross*0.16f,
                sheet.waveHeight-0.035f,bowCenter.z+right.z*cross*0.16f};
            sheet.placement.rotation={-0.12f-speed01*0.10f,
                enemyWorldYaw+XM_PIDIV2+cross*0.62f,cross*0.05f};
            sheet.placement.scale={(0.58f+speed01*0.54f)*roleScale,
                (0.06f+speed01*0.24f)*roleScale,(0.16f+speed01*0.36f)*roleScale};
            sheet.age=WorldShipBowWaterClamp01Cpu(0.18f+std::fmod(input.rebuildTimeSeconds*0.34f+input.bobSeed*0.17f,0.38f));
            // Original ShipSprayKind::Sheet == 0. Side +1 chooses atlas bank 32.
            sheet.kind=static_cast<float>(static_cast<int>(sheet.variant)*4+(cross>0.0f ? 32 : 0));
            sheet.strength=0.88f+speed01*0.28f;
            sheet.layer=(0.54f+speed01*0.14f)*bowFade;
            sheet.lodFade=bowFade;
            sheet.materialization49=BuildWorldShipBowWaterOriginalObjectCpu49(sheet);
            originals.push_back(sheet);
        }
    }
    return originals;
}
inline bool SameWorldShipBowWaterInputCpu(const WorldShipBowWaterInputCpu& a,const WorldShipBowWaterInputCpu& b)
{
    // Disabled/sinking calls must not start rejecting unused float inputs.
    const std::array<float,5> af{a.sinkingTimer,a.yaw,a.bobSeed,a.simulationTimeSeconds,a.rebuildTimeSeconds};
    const std::array<float,5> bf{b.sinkingTimer,b.yaw,b.bobSeed,b.simulationTimeSeconds,b.rebuildTimeSeconds};
    return a.sprayEnabled==b.sprayEnabled && a.support==b.support && a.hull==b.hull && a.tier==b.tier &&
        !std::memcmp(af.data(),bf.data(),sizeof(af)) &&
        !std::memcmp(&a.worldPosition,&b.worldPosition,sizeof(a.worldPosition)) &&
        !std::memcmp(&a.velocity,&b.velocity,sizeof(a.velocity)) &&
        !std::memcmp(&a.rebuildRenderEye,&b.rebuildRenderEye,sizeof(a.rebuildRenderEye));
}
inline std::uint64_t WorldShipBowWaterSourceSignatureCpu(const WorldShipBowWaterSourceCpu& source,
    const WorldShipBowWaterInputCpu& expectedInput)
{
    if(!SameWorldShipBowWaterInputCpu(source.input,expectedInput) || source.objects.size()>2)
        throw std::runtime_error("WorldShip bow water lost its original call input.");
    std::size_t sampleOrdinal=0;
    const auto expected=EmitWorldShipBowWaterOriginalsCpu(source.input,[&](float,float,float) {
        if(sampleOrdinal>=source.objects.size())throw std::runtime_error("WorldShip bow water omits an original wave sample.");
        return source.objects[sampleOrdinal++].waveHeight;
    });
    if(expected.size()!=source.objects.size() || sampleOrdinal!=source.objects.size())
        throw std::runtime_error("WorldShip bow water count escaped the original emission gate.");
    std::uint64_t hash=14695981039346656037ull;
    const auto add=[&](const auto& value){SceneHumanHashBytesCpu(hash,&value,sizeof(value));};
    const auto add3=[&](const DirectX::XMFLOAT3& value){add(value.x);add(value.y);add(value.z);};
    const auto& input=source.input;
    add(input.sprayEnabled);add(input.support);add(input.hull);add(input.tier);add(input.sinkingTimer);
    add(input.yaw);add(input.bobSeed);add(input.simulationTimeSeconds);add(input.rebuildTimeSeconds);
    add3(input.worldPosition);add3(input.velocity);add3(input.rebuildRenderEye);add(source.objects.size());
    for(std::size_t ordinal=0;ordinal<source.objects.size();++ordinal) {
        const auto& object=source.objects[ordinal];const auto& original=expected[ordinal];
        if(object.variant!=original.variant ||
            std::memcmp(&object.placement.position,&original.placement.position,sizeof(original.placement.position)) ||
            std::memcmp(&object.placement.rotation,&original.placement.rotation,sizeof(original.placement.rotation)) ||
            std::memcmp(&object.placement.scale,&original.placement.scale,sizeof(original.placement.scale)) ||
            object.age!=original.age || object.kind!=original.kind || object.strength!=original.strength ||
            object.layer!=original.layer || object.lodFade!=original.lodFade ||
            !SameOriginalObjectMaterializationCpu41(object.materialization49,original.materialization49) || !object.geometry ||
            object.geometry->variant!=original.variant || !object.geometry->mesh ||
            !object.geometry->mesh->contentHash || object.geometry->mesh->vertices.empty() || object.geometry->mesh->indices.empty())
            throw std::runtime_error("WorldShip bow water original order, pose or particle fields changed.");
        const auto vertexBytes=object.geometry->mesh->vertices.size()*sizeof(MeshVertex);
        const auto indexBytes=object.geometry->mesh->indices.size()*sizeof(std::uint16_t);
        if(vertexBytes>kWorldShipBowWaterGeometryBytesCpu || indexBytes>kWorldShipBowWaterGeometryBytesCpu-vertexBytes)
            throw std::runtime_error("WorldShip bow water geometry exceeds its original-source budget.");
        add(object.variant);add3(object.placement.position);add3(object.placement.rotation);add3(object.placement.scale);
        add(object.waveHeight);add(object.age);add(object.kind);add(object.strength);add(object.layer);add(object.lodFade);
        VisitOriginalObjectMaterializationCpu41(object.materialization49,add);
        add(WaterParticleObjectInputsSignatureCpu(object.meshObjectInputs));
        add(object.geometry->mesh->contentHash);
    }
    return hash ? hash : 1;
}
} // namespace PirateRender
