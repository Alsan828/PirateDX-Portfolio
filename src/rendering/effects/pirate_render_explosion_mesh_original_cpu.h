#pragma once

// Original residue/flash/pressure and non-water particles. Water crown and
// soft-water particles retain their existing owner; no volume/discharge draw.
#include "rendering/scene/pirate_render_worldmap_foot_actor_primitive_cpu.h"
#include "rendering/scene/pirate_render_original_object_materialization_cpu.h"
#include "pirate_cannon_smoke_motion.h"
#include "pirate_explosion_water_bubbles.h"
#include "pirate_explosion_air_splash.h"
#include <array>
#include <cmath>
#include <variant>

namespace PirateRender
{
enum class ExplosionMeshKindCpu : std::uint8_t
{
    StoneTrace, MudTrace, GrassTrace, Flash, ElectricRing, Shockwave,
    StoneDebris, MudDebris, GrassDebris, WoodDebris, MetalDebris,
    SparkTrail, Dust, SmokeOuter, SmokeCore, Count
};
enum class ExplosionMeshStageCpu : std::uint8_t { Residue, Flash, Pressure, Particle };
enum class ExplosionParticleSelectionCpu : std::uint8_t { All, WaterOnly, MeshOnly };
constexpr std::size_t kExplosionMeshKindCountCpu=static_cast<std::size_t>(ExplosionMeshKindCpu::Count);
constexpr std::size_t kExplosionMeshPartBytesCpu=256u*1024u;
constexpr std::size_t kExplosionMeshFrameBytesCpu=4u*1024u*1024u;
inline auto& ExplosionMeshGeometryStorageCpu()
{
    static std::array<std::shared_ptr<const SceneHumanPartGeometryCpu>,kExplosionMeshKindCountCpu> parts;
    return parts;
}
struct ExplosionEffectMeshInputCpu
{
    DirectX::XMFLOAT3 position{},surfaceNormal{},residuePosition{},residueNormal{};
    float age=0,duration=0,radius=0,yaw=0,pressure=0,residueRadius=0;
    std::uint32_t seed=0;
    int style=0,surface=0;
    bool waterOnly=false;
};
template<class Effect>
inline ExplosionEffectMeshInputCpu ExplosionEffectMeshInputFromLiveCpu(const Effect& input)
{
    return {input.position,input.surfaceNormal,input.residuePosition,input.residueNormal,
        input.age,input.duration,input.radius,input.yaw,input.pressure,input.residueRadius,
        input.seed,static_cast<int>(input.style),static_cast<int>(input.surface),input.waterOnly};
}
struct ExplosionParticleMeshInputCpu
{
    DirectX::XMFLOAT3 position{},velocity{},previousPosition{},shape{};
    float age=0,lifetime=0,size=0,rotation=0,seed=0;
    int kind=0,style=0,surface=0;
    PirateCannonSmoke::Motion cannonSmoke;
    DirectX::XMFLOAT3 waterReleaseDirection{};
    float waterReleaseLength=0;
    ExplosionWaterBubbles::Motion waterBubble;
    float waterAeration=0;
    ExplosionAirSplash::Motion airSplash;
};
template<class Particle>
inline ExplosionParticleMeshInputCpu ExplosionParticleMeshInputFromLiveCpu(const Particle& input)
{
    return {input.position,input.velocity,input.previousPosition,input.shape,
        input.age,input.lifetime,input.size,input.rotation,input.seed,
        static_cast<int>(input.kind),static_cast<int>(input.style),static_cast<int>(input.surface),input.cannonSmoke,
        input.waterReleaseDirection,input.waterReleaseLength,input.waterBubble,input.waterAeration,input.airSplash};
}
inline ExplosionMeshKindCpu OriginalExplosionParticleMeshKindCpu(const ExplosionParticleMeshInputCpu& input)
{
    using Kind=ExplosionMeshKindCpu;
    if(input.kind==0) {
        switch(input.surface) {
        case 1:return Kind::MudDebris;case 2:return Kind::GrassDebris;
        case 3:return Kind::WoodDebris;case 4:return Kind::MetalDebris;
        default:return Kind::StoneDebris;
        }
    }
    if(input.kind==1)return Kind::SparkTrail;
    if(input.kind==5 || input.style==4 || input.style==5)return Kind::Dust;
    return input.kind==3 ? Kind::SmokeOuter : Kind::SmokeCore;
}
struct ExplosionMeshPlacementCpu : WorldFootActorNonOverrideCpu
{
    OriginalObjectMaterializationCpu41 materialization41;
    ExplosionMeshKindCpu mesh=ExplosionMeshKindCpu::Count;
    float effectOpacity=1,effectAge=0,effectSeed=0,stylizedEffectKind=0;
    bool alphaBlended=false,additiveBlended=false,renderAfterWeather=false,
        explosionTransparent=false,excludeFromWaterReflection=false;
};
template<class Object>
inline ExplosionMeshPlacementCpu CaptureExplosionMeshPlacementCpu(const Object& object,ExplosionMeshKindCpu kind)
{
    if(object.waterSpray || object.softWaterParticle)
        throw std::runtime_error("Explosion mesh cannot substitute for soft-water particles.");
    ExplosionMeshPlacementCpu result;
    result.materialization41=CaptureOriginalObjectMaterializationCpu41(object);
    result.position=object.position;result.rotation=object.rotation;result.scale=object.scale;result.mesh=kind;
    if(object.useWorldOverride)result.worldOverride=object.worldOverride;
    result.effectOpacity=object.effectOpacity;result.effectAge=object.effectAge;result.effectSeed=object.effectSeed;
    result.stylizedEffectKind=object.stylizedEffectKind;result.alphaBlended=object.alphaBlended;
    result.additiveBlended=object.additiveBlended;result.renderAfterWeather=object.renderAfterWeather;
    result.explosionTransparent=object.explosionTransparent;
    result.excludeFromWaterReflection=object.excludeFromWaterReflection;
    return result;
}
inline DirectX::XMMATRIX ExplosionMeshWorldCpu(const ExplosionMeshPlacementCpu& object)
{
    // Only this original group accepts its actual surface/camera overrides;
    // other non-override producers keep their existing rejection contract.
    if(object.worldOverride)return DirectX::XMLoadFloat4x4(&*object.worldOverride);
    return WorldFootActorPrimitiveWorldCpu(object);
}
struct ExplosionMeshOriginalCpu
{
    std::size_t visitOrdinal=0,emissionOrdinal=0;
    ExplosionMeshStageCpu stage=ExplosionMeshStageCpu::Residue;
    ExplosionMeshPlacementCpu placement;
    std::shared_ptr<const SceneHumanPartGeometryCpu> geometry;
};
struct ExplosionMeshVisitCpu
{
    std::size_t sourceOrdinal=0,firstObject=0,objectCount=0,waterBoundaryEmission=0;
    bool waterVisited=false;
    std::variant<ExplosionEffectMeshInputCpu,ExplosionParticleMeshInputCpu> input;
};
struct ExplosionMeshFrameCpu
{
    bool captured=false;
    std::uint32_t worldSeed=0;
    std::uint64_t characterSceneEpoch=0,renderOwnerSerial=0;
    float simulationTimeSeconds=0,rebuildTimeSeconds=0,gameClockSeconds=0;
    DirectX::XMFLOAT3 gameplayEye{};
    std::array<std::size_t,2> sourceCounts{};
    std::vector<ExplosionMeshVisitCpu> visits;
    std::vector<ExplosionMeshOriginalCpu> objects;
};
inline std::uint64_t ExplosionMeshFrameSignatureCpu(const ExplosionMeshFrameCpu& frame)
{
    if(!frame.captured)return 0;
    if(!frame.worldSeed || !frame.renderOwnerSerial ||
        frame.visits.size()>kExplosionMeshFrameBytesCpu/sizeof(ExplosionMeshVisitCpu) ||
        frame.objects.size()>kExplosionMeshFrameBytesCpu/sizeof(ExplosionMeshOriginalCpu) ||
        frame.sourceCounts[0]>frame.visits.size() || frame.sourceCounts[1]!=frame.visits.size()-frame.sourceCounts[0])
        throw std::runtime_error("Explosion mesh has no bounded complete original traversal.");
    std::uint64_t hash=14695981039346656037ull;
    const auto add=[&](const auto& value){SceneHumanHashBytesCpu(hash,&value,sizeof(value));};
    const auto scalar=[&](float value){if(!std::isfinite(value))throw std::runtime_error("Explosion mesh field is nonfinite.");add(value);};
    const auto point=[&](const DirectX::XMFLOAT3& value){scalar(value.x);scalar(value.y);scalar(value.z);};
    add(frame.worldSeed);add(frame.characterSceneEpoch);add(frame.renderOwnerSerial);
    scalar(frame.simulationTimeSeconds);scalar(frame.rebuildTimeSeconds);scalar(frame.gameClockSeconds);
    point(frame.gameplayEye);add(frame.sourceCounts[0]);add(frame.sourceCounts[1]);add(frame.objects.size());
    std::size_t cursor=0;
    std::array<std::shared_ptr<const SceneHumanPartGeometryCpu>,kExplosionMeshKindCountCpu> selected{};
    for(std::size_t ordinal=0;ordinal<frame.visits.size();++ordinal) {
        const auto& visit=frame.visits[ordinal];const bool particle=ordinal>=frame.sourceCounts[0];
        if(visit.sourceOrdinal!=(particle ? ordinal-frame.sourceCounts[0] : ordinal) ||
            visit.firstObject!=cursor || cursor>frame.objects.size() || visit.objectCount>frame.objects.size()-cursor ||
            visit.objectCount>(particle ? 1u : 3u) || visit.input.index()!=std::size_t(particle))
            throw std::runtime_error("Explosion mesh changed its original visit/order/producer.");
        add(ordinal);add(visit.sourceOrdinal);add(visit.firstObject);add(visit.objectCount);
        add(visit.waterVisited);add(visit.waterBoundaryEmission);
        if(particle) {
            const auto& input=std::get<ExplosionParticleMeshInputCpu>(visit.input);
            point(input.position);point(input.velocity);point(input.previousPosition);point(input.shape);
            scalar(input.age);scalar(input.lifetime);scalar(input.size);scalar(input.rotation);scalar(input.seed);
            add(input.kind);add(input.style);add(input.surface);
            const auto& smoke=input.cannonSmoke;
            add(smoke.phase);point(smoke.axis);point(smoke.side);point(smoke.up);
            scalar(smoke.rollPhase);scalar(smoke.rollRate);scalar(smoke.rollRadius);
            scalar(smoke.drag);scalar(smoke.rise);scalar(smoke.windScale);
            point(input.waterReleaseDirection);scalar(input.waterReleaseLength);
            scalar(input.waterBubble.birthDepth);scalar(input.waterBubble.terminalRise);scalar(input.waterBubble.drag);
            scalar(input.waterBubble.wobblePhase);scalar(input.waterBubble.wobbleRate);scalar(input.waterBubble.wobbleRadius);
            scalar(input.waterAeration);
            add(input.airSplash.kind);add(input.airSplash.splitConsumed);add(input.airSplash.splitSucceeded);
            scalar(input.airSplash.splitAge);scalar(input.airSplash.stretch);scalar(input.airSplash.opacity);
            scalar(input.airSplash.aeration);scalar(input.airSplash.windResponse);
            scalar(input.airSplash.childSizeLimit);
            scalar(input.airSplash.opacityGain);
            scalar(input.airSplash.firstStepSeconds);
            add(input.airSplash.landingProfile);
            if (input.airSplash.kind > ExplosionAirSplash::Class::Mist ||
                (input.airSplash.kind != ExplosionAirSplash::Class::None && input.kind != 6 && input.kind != 7))
                throw std::runtime_error("Airborne water lost its water-drop/mist source.");
            if(smoke.phase>PirateCannonSmoke::Phase::Residual ||
                (smoke.phase!=PirateCannonSmoke::Phase::None &&
                    ((input.kind!=2 && input.kind!=3) || input.style!=3 || input.surface!=4)))
                throw std::runtime_error("Cannon smoke motion lost its powder/muzzle particle source.");
            if(visit.waterVisited || visit.waterBoundaryEmission ||
                ((input.kind==6 || input.kind==7 || input.kind==8 || input.age<0) && visit.objectCount))
                throw std::runtime_error("Explosion mesh substitutes for excluded/water particle visits.");
        } else {
            const auto& input=std::get<ExplosionEffectMeshInputCpu>(visit.input);
            point(input.position);point(input.surfaceNormal);point(input.residuePosition);point(input.residueNormal);
            scalar(input.age);scalar(input.duration);scalar(input.radius);scalar(input.yaw);scalar(input.pressure);scalar(input.residueRadius);
            add(input.seed);add(input.style);add(input.surface);add(input.waterOnly);
            if(visit.waterVisited!=(input.surface==5) || visit.waterBoundaryEmission>1 || visit.waterBoundaryEmission>visit.objectCount)
                throw std::runtime_error("Explosion mesh lost its original water-crown insertion boundary.");
        }
        std::size_t residueCount=0;
        for(std::size_t emission=0;emission<visit.objectCount;++emission) {
            const auto& original=frame.objects[cursor++];const auto& object=original.placement;
            const auto kind=static_cast<std::size_t>(object.mesh);
            if(original.visitOrdinal!=ordinal || original.emissionOrdinal!=emission || kind>=selected.size() ||
                !original.geometry || !original.geometry->contentHash || ExplosionMeshGeometryStorageCpu()[kind]!=original.geometry ||
                (particle ? original.stage!=ExplosionMeshStageCpu::Particle : original.stage>=ExplosionMeshStageCpu::Particle) ||
                (!particle && emission && original.stage<=frame.objects[cursor-2].stage) ||
                object.additiveBlended!=object.renderAfterWeather)
                throw std::runtime_error("Explosion mesh lost its actual stage/geometry/pass source.");
            ExplosionMeshKindCpu expectedKind;
            bool expectedAlpha=false,expectedAdditive=false,expectedTransparent=false,requiredOverride=false;
            float expectedStylized=0;
            if(particle) {
                const auto& input=std::get<ExplosionParticleMeshInputCpu>(visit.input);
                expectedKind=OriginalExplosionParticleMeshKindCpu(input);
                if(input.kind==0) {
                    const float lifeT=std::clamp(input.age/std::max(input.lifetime,0.001f),0.0f,1.0f);
                    expectedAlpha=expectedTransparent=lifeT>0.82f;
                    if(object.worldOverride)throw std::runtime_error("Original explosion debris cannot acquire a world override.");
                } else if(input.kind==1)expectedAdditive=requiredOverride=true;
                else {
                    expectedAlpha=expectedTransparent=requiredOverride=true;
                    expectedStylized=input.cannonSmoke.phase==PirateCannonSmoke::Phase::None
                        ? 2.0f : PirateCannonSmoke::kMaterialKind;
                }
            } else {
                const auto& input=std::get<ExplosionEffectMeshInputCpu>(visit.input);
                if(original.stage==ExplosionMeshStageCpu::Residue) {
                    expectedKind=input.surface==1 ? ExplosionMeshKindCpu::MudTrace :
                        (input.surface==2 ? ExplosionMeshKindCpu::GrassTrace : ExplosionMeshKindCpu::StoneTrace);
                    expectedAlpha=expectedTransparent=true;
                } else if(original.stage==ExplosionMeshStageCpu::Flash) {
                    expectedKind=ExplosionMeshKindCpu::Flash;expectedAdditive=requiredOverride=true;
                } else {
                    if(input.surface==5)throw std::runtime_error("Explosion mesh substitutes a generic ring for water crown.");
                    expectedKind=input.style==2 ? ExplosionMeshKindCpu::ElectricRing : ExplosionMeshKindCpu::Shockwave;
                    expectedAlpha=expectedTransparent=true;
                }
            }
            if(object.mesh!=expectedKind || object.alphaBlended!=expectedAlpha || object.additiveBlended!=expectedAdditive ||
                object.explosionTransparent!=expectedTransparent || object.stylizedEffectKind!=expectedStylized ||
                object.excludeFromWaterReflection || (requiredOverride && !object.worldOverride))
                throw std::runtime_error("Explosion mesh changed its original selected material/pass route.");
            if(original.stage==ExplosionMeshStageCpu::Residue)++residueCount;
            if(!object.materialization41.captured || object.materialization41.fields.authoredSurface || object.materialization41.thinGlass ||
                object.materialization41.fields.windResponsive || object.materialization41.fields.foliageSurface)
                throw std::runtime_error("Shared ordinary emitter full Object/material source is genuinely Missing.");
            VisitOriginalObjectMaterializationCpu41(object.materialization41,[&](const auto& value) {
                if constexpr(std::is_floating_point_v<std::decay_t<decltype(value)>>)scalar(value);else add(value);
            });
            point(object.position);point(object.rotation);point(object.scale);add(original.stage);add(kind);
            scalar(object.effectOpacity);scalar(object.effectAge);scalar(object.effectSeed);scalar(object.stylizedEffectKind);
            add(object.alphaBlended);add(object.additiveBlended);add(object.renderAfterWeather);
            add(object.explosionTransparent);add(object.excludeFromWaterReflection);add(bool(object.worldOverride));
            if(object.worldOverride)for(const auto& row:object.worldOverride->m)for(float value:row)scalar(value);
            add(original.geometry->contentHash);selected[kind]=original.geometry;
        }
        if(!particle && residueCount!=visit.waterBoundaryEmission)
            throw std::runtime_error("Explosion mesh moved residue across the original water-crown boundary.");
    }
    if(cursor!=frame.objects.size())throw std::runtime_error("Explosion mesh contains unvisited extra Objects.");
    for(const auto& geometry:selected) {
        if(!geometry)continue;
        const auto vertexBytes=geometry->vertices.size()*sizeof(MeshVertex),indexBytes=geometry->indices.size()*sizeof(std::uint16_t);
        if(!MeshUploadSizeFits(geometry->vertices.size(),geometry->indices.size(),MeshIndexFormat::UInt16) ||
            vertexBytes>kExplosionMeshPartBytesCpu || indexBytes>kExplosionMeshPartBytesCpu-vertexBytes)
            throw std::runtime_error("Explosion selected mesh exceeds its original 44B/R16 payload.");
    }
    return hash ? hash : 1;
}
} // namespace PirateRender
