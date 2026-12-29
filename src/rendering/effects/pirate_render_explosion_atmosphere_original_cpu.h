#pragma once

// Complete original combat fire-source subset and independent electrical
// explosion batch. Not scene-fire visibility, blade history or a weather pass.
#include "rendering/scene/pirate_render_scene_human_original_cpu.h"
#include "pirate_render_weapon_lightning_mesh_cpu.h"
#include <cstring>
#include <optional>
#include <variant>

namespace PirateRender
{
constexpr std::size_t kExplosionAtmosphereFrameBytesCpu=4u*1024u*1024u;
constexpr std::size_t kExplosionDischargeRibbonCapacityCpu=8192;
struct BurningAreaFireInputCpu
{
    DirectX::XMFLOAT3 position{};
    float age=0,duration=0,radius=0;
};
struct FireHitVolumeInputCpu
{
    DirectX::XMFLOAT3 position{};
    float age=0,duration=0,scale=0,yaw=0;
    int style=0;
};
struct ExplosionAtmosphereInputCpu
{
    DirectX::XMFLOAT3 position{},surfaceNormal{};
    float age=0,radius=0,intensity=0,heat=0,smokeAmount=0;
    std::uint32_t seed=0;
    int style=0,surface=0;
};
template<class Effect>
inline ExplosionAtmosphereInputCpu ExplosionAtmosphereInputFromLiveCpu(const Effect& value)
{
    return {value.position,value.surfaceNormal,value.age,value.radius,value.intensity,
        value.heat,value.smokeAmount,value.seed,static_cast<int>(value.style),static_cast<int>(value.surface)};
}
struct ExplosionFireVolumeCpu
{
    DirectX::XMFLOAT3 position{},endPosition{},bladeSide{},bladeRootLag{},bladeTipLag{};
    DirectX::XMFLOAT2 wind{};
    float radius=0,height=0,intensity=0,extinction=0,smokeIntensity=0,
        desiredStepLength=0,minimumStepLength=0,seed=0,maxSteps=0;
    std::uint32_t shape=0;
    bool townFixture=false,explosionBurst=false;
};
template<class Fire>
inline ExplosionFireVolumeCpu CaptureExplosionFireVolumeCpu(const Fire& value)
{
    return {value.position,value.endPosition,value.bladeSide,value.bladeRootLag,value.bladeTipLag,
        value.wind,value.radius,value.height,value.intensity,value.extinction,value.smokeIntensity,
        value.desiredStepLength,value.minimumStepLength,value.seed,value.maxSteps,
        static_cast<std::uint32_t>(value.shape),value.townFixture,value.explosionBurst};
}
struct ExplosionFireVisitCpu
{
    std::size_t sourceOrdinal=0,firstVolume=0,volumeCount=0;
    std::variant<BurningAreaFireInputCpu,FireHitVolumeInputCpu,ExplosionAtmosphereInputCpu> input;
};
struct ExplosionFireOriginalCpu
{
    std::size_t visitOrdinal=0,lobeOrdinal=0;
    ExplosionFireVolumeCpu volume;
};
struct ExplosionDischargeVisitCpu
{
    std::size_t sourceOrdinal=0;
    ExplosionAtmosphereInputCpu input;
};
struct ExplosionAtmosphereFrameCpu
{
    bool captured=false;
    std::uint32_t worldSeed=0;
    std::uint64_t characterSceneEpoch=0,renderOwnerSerial=0;
    float simulationTimeSeconds=0,rebuildTimeSeconds=0,gameClockSeconds=0,windStrength=0;
    DirectX::XMFLOAT3 gameplayEye{};
    DirectX::XMFLOAT2 windDirection{};
    // Original residual burning -> FireHit -> blast order; no scene quota yet.
    std::array<std::size_t,3> fireSourceCounts{};
    std::vector<ExplosionFireVisitCpu> fireVisits;
    std::vector<ExplosionFireOriginalCpu> fireVolumes;
    // Independent original reverse traversal, not a weapon/impact substitute.
    std::vector<ExplosionDischargeVisitCpu> dischargeVisits;
    WeaponArcObjectPassCpu dischargePass=OriginalWeaponArcObjectPassCpu(false);
    WeaponLightningGeometryCpu discharge;
    std::optional<OriginalObjectMaterializationCpu41> dischargeObject79r;
};
inline bool OriginalExplosionDischargeUploadFitsCpu(const WeaponLightningGeometryCpu& mesh) noexcept
{
    // R16 limits the index domain, not the number of vertices in the VB.
    // This original producer intentionally retains its existing uint16 casts.
    // Do not use the generic static-mesh vertex-count cap, shrink the original
    // 8192 slots or silently replace the retained prefix with R32 indices.
    return mesh.vertices.size()%kWeaponArcVertexPerRibbonCpu==0 &&
        mesh.vertices.size()/kWeaponArcVertexPerRibbonCpu<=kExplosionDischargeRibbonCapacityCpu &&
        mesh.indices.size()==mesh.vertices.size()/kWeaponArcVertexPerRibbonCpu*kWeaponArcIndexPerRibbonCpu &&
        mesh.vertices.size()*sizeof(MeshVertex)<=UINT32_MAX &&
        mesh.indices.size()*sizeof(std::uint16_t)<=UINT32_MAX;
}
inline std::uint64_t ExplosionAtmosphereFrameSignatureCpu(const ExplosionAtmosphereFrameCpu& frame)
{
    if(!frame.captured)return 0;
    if(!frame.worldSeed || !frame.renderOwnerSerial ||
        frame.fireVisits.size()>kExplosionAtmosphereFrameBytesCpu/sizeof(ExplosionFireVisitCpu) ||
        frame.fireVolumes.size()>kExplosionAtmosphereFrameBytesCpu/sizeof(ExplosionFireOriginalCpu) ||
        frame.dischargeVisits.size()>kExplosionAtmosphereFrameBytesCpu/sizeof(ExplosionDischargeVisitCpu) ||
        frame.dischargeVisits.size()!=frame.fireSourceCounts[2])
        throw std::runtime_error("Explosion atmosphere has no bounded complete original source.");
    std::uint64_t hash=14695981039346656037ull;
    const auto add=[&](const auto& value){SceneHumanHashBytesCpu(hash,&value,sizeof(value));};
    const auto scalar=[&](float value){if(!std::isfinite(value))throw std::runtime_error("Explosion atmosphere is nonfinite.");add(value);};
    const auto point=[&](const DirectX::XMFLOAT3& value){scalar(value.x);scalar(value.y);scalar(value.z);};
    const auto explosion=[&](const ExplosionAtmosphereInputCpu& input){
        point(input.position);point(input.surfaceNormal);scalar(input.age);scalar(input.radius);scalar(input.intensity);
        scalar(input.heat);scalar(input.smokeAmount);add(input.seed);add(input.style);add(input.surface);
    };
    add(frame.worldSeed);add(frame.characterSceneEpoch);add(frame.renderOwnerSerial);
    scalar(frame.simulationTimeSeconds);scalar(frame.rebuildTimeSeconds);scalar(frame.gameClockSeconds);
    point(frame.gameplayEye);scalar(frame.windDirection.x);scalar(frame.windDirection.y);scalar(frame.windStrength);
    add(frame.fireVolumes.size());add(frame.dischargeVisits.size());
    const auto& pass=frame.dischargePass;
    if(!pass.alphaBlended || !pass.additiveBlended || !pass.renderAfterWeather ||
        !pass.excludeFromWaterReflection || pass.firstPersonViewmodel)
        throw std::runtime_error("Explosion discharge changed its original late world-space additive pass.");
    add(pass.alphaBlended);add(pass.additiveBlended);add(pass.renderAfterWeather);
    add(pass.excludeFromWaterReflection);add(pass.firstPersonViewmodel);
    std::size_t visitCursor=0,volumeCursor=0;
    for(std::size_t group=0;group<frame.fireSourceCounts.size();++group) {
        const auto count=frame.fireSourceCounts[group];add(count);
        if(visitCursor>frame.fireVisits.size() || count>frame.fireVisits.size()-visitCursor)
            throw std::runtime_error("Explosion fire lost a complete original source group.");
        for(std::size_t ordinal=0;ordinal<count;++ordinal,++visitCursor) {
            const auto& visit=frame.fireVisits[visitCursor];
            if(visit.sourceOrdinal!=ordinal || visit.input.index()!=group || visit.firstVolume!=volumeCursor ||
                volumeCursor>frame.fireVolumes.size() || visit.volumeCount>frame.fireVolumes.size()-volumeCursor)
                throw std::runtime_error("Explosion fire changed its original visit/producer order.");
            add(group);add(ordinal);add(visit.firstVolume);add(visit.volumeCount);
            std::size_t maximumLobes=0;
            if(group==0) {
                const auto& input=std::get<BurningAreaFireInputCpu>(visit.input);
                point(input.position);scalar(input.age);scalar(input.duration);scalar(input.radius);
                maximumLobes=7;
                const bool selected=!(input.age<0 || input.duration<=0 || input.age>=input.duration);
                if(visit.volumeCount!=(selected ? 7u : 0u))
                    throw std::runtime_error("Explosion burning area changed its complete original seven lobes.");
            } else if(group==1) {
                const auto& input=std::get<FireHitVolumeInputCpu>(visit.input);
                point(input.position);scalar(input.age);scalar(input.duration);scalar(input.scale);scalar(input.yaw);add(input.style);
                maximumLobes=5;
                const bool selected=!(input.style!=8 || input.age<0 || input.duration<=0 || input.age>=input.duration);
                if(visit.volumeCount!=(selected ? 5u : 0u))
                    throw std::runtime_error("Explosion FireHit changed its complete original five lobes.");
            } else {
                const auto& input=std::get<ExplosionAtmosphereInputCpu>(visit.input);explosion(input);
                maximumLobes=input.style==1 ? 6u : (input.style==4 || input.style==5 ? 2u : 5u);
                if((input.surface==5 || input.style==2 || input.heat<=0.12f) && visit.volumeCount)
                    throw std::runtime_error("Explosion fire substitutes for excluded water/electrical/cold sources.");
            }
            if(visit.volumeCount>maximumLobes)throw std::runtime_error("Explosion fire added non-original lobes.");
            std::size_t previousLobe=0;
            for(std::size_t emission=0;emission<visit.volumeCount;++emission) {
                const auto& original=frame.fireVolumes[volumeCursor++];const auto& fire=original.volume;
                if(original.visitOrdinal!=visitCursor || original.lobeOrdinal>=maximumLobes ||
                    (emission && original.lobeOrdinal<=previousLobe) ||
                    (group<2 && original.lobeOrdinal!=emission) || fire.shape || fire.townFixture || !fire.explosionBurst)
                    throw std::runtime_error("Explosion fire changed its actual lobe/Plume/quota class.");
                previousLobe=original.lobeOrdinal;add(original.lobeOrdinal);
                point(fire.position);point(fire.endPosition);point(fire.bladeSide);point(fire.bladeRootLag);point(fire.bladeTipLag);
                scalar(fire.wind.x);scalar(fire.wind.y);scalar(fire.radius);scalar(fire.height);scalar(fire.intensity);
                scalar(fire.extinction);scalar(fire.smokeIntensity);scalar(fire.desiredStepLength);scalar(fire.minimumStepLength);
                scalar(fire.seed);scalar(fire.maxSteps);add(fire.shape);add(fire.townFixture);add(fire.explosionBurst);
            }
        }
    }
    if(visitCursor!=frame.fireVisits.size() || volumeCursor!=frame.fireVolumes.size())
        throw std::runtime_error("Explosion fire contains unvisited extra sources/volumes.");
    for(std::size_t ordinal=0;ordinal<frame.dischargeVisits.size();++ordinal) {
        const auto& visit=frame.dischargeVisits[ordinal];
        if(visit.sourceOrdinal!=frame.dischargeVisits.size()-1-ordinal)
            throw std::runtime_error("Explosion discharge changed its original reverse traversal.");
        add(visit.sourceOrdinal);explosion(visit.input);
        const auto& fireInput=std::get<ExplosionAtmosphereInputCpu>(frame.fireVisits[
            frame.fireVisits.size()-frame.fireSourceCounts[2]+visit.sourceOrdinal].input);
        if(std::memcmp(&visit.input.position,&fireInput.position,sizeof(fireInput.position)) ||
            std::memcmp(&visit.input.surfaceNormal,&fireInput.surfaceNormal,sizeof(fireInput.surfaceNormal)) ||
            visit.input.age!=fireInput.age || visit.input.radius!=fireInput.radius || visit.input.intensity!=fireInput.intensity ||
            visit.input.heat!=fireInput.heat || visit.input.smokeAmount!=fireInput.smokeAmount ||
            visit.input.seed!=fireInput.seed || visit.input.style!=fireInput.style || visit.input.surface!=fireInput.surface)
            throw std::runtime_error("Explosion discharge/fire source changed between original producers.");
    }
    const auto& mesh=frame.discharge;
    if(frame.dischargeObject79r.has_value()!=!mesh.vertices.empty())
        throw std::runtime_error("Explosion discharge complete Object presence changed.");
    add(frame.dischargeObject79r.has_value());
    if(frame.dischargeObject79r) {
        if(!SameOriginalObjectMaterializationCpu41(*frame.dischargeObject79r,
            CaptureOriginalWeaponArcObjectCpu79r(false)))
            throw std::runtime_error("Explosion discharge lost its actual complete fresh Object.");
        VisitOriginalObjectMaterializationCpu41(*frame.dischargeObject79r,add);
    }
    if(!OriginalExplosionDischargeUploadFitsCpu(mesh))
        throw std::runtime_error("Explosion discharge exceeded its original 8192 ribbon batch.");
    add(mesh.vertices.size());add(mesh.indices.size());
    for(const auto& vertex:mesh.vertices) {
        point(vertex.position);scalar(vertex.color.x);scalar(vertex.color.y);scalar(vertex.color.z);scalar(vertex.color.w);
        if(vertex.flags.x!=8 || vertex.flags.y || vertex.uv.x || vertex.uv.y)
            throw std::runtime_error("Explosion discharge changed the original clean-emission branch.");
    }
    // Preserve the actual preallocated original R16 prefix, including its
    // uint16 casts at the existing 8192-slot capacity; do not shrink the batch.
    for(std::size_t ribbon=0;ribbon<mesh.vertices.size()/10;++ribbon)
        for(std::size_t column=0;column<4;++column) {
            const auto base=ribbon*10+column;
            const std::array<std::size_t,6> expected{base,base+5,base+6,base,base+6,base+1};
            for(std::size_t index=0;index<6;++index) {
                const auto actual=mesh.indices[ribbon*24+column*6+index];
                if(actual!=static_cast<std::uint16_t>(expected[index]))
                    throw std::runtime_error("Explosion discharge changed its actual original R16 index prefix.");
                add(actual);
            }
        }
    return hash ? hash : 1;
}
} // namespace PirateRender
