#pragma once

// Complete original WorldMap HitEffect visits and mesh Objects. Lightning and
// sustained fire have separate volume/discharge owners; no draw is claimed here.
#include "gameplay/inventory/pirate_inventory_drop_transaction_original_cpu.h"
#include "pirate_render_worldmap_foot_actor_primitive_cpu.h"
#include <array>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <vector>

namespace PirateRender
{
enum class WorldHitEffectMeshCpu : std::uint8_t
{
    MeleeSlash, CombatImpactCore, CombatImpactShard, CombatSmokePuff,
    CombatGuardArc, ParryFlash, ParryRing, TrollDustRing, TrollSweepImpact,
    TrollDebris, TrollShockwave, FirstPersonHeavyTrail, Count
};
enum class WorldHitEffectRouteCpu : std::uint8_t
{ Troll, Ranged, Elemental, Combat, General, Fallback };
constexpr std::size_t kWorldHitEffectMeshCountCpu=static_cast<std::size_t>(WorldHitEffectMeshCpu::Count);
constexpr std::size_t kWorldHitEffectMeshBytesCpu=256u*1024u;
constexpr std::size_t kWorldHitEffectVisitBytesCpu=4u*1024u*1024u;
constexpr std::size_t kWorldHitEffectObjectBytesCpu=4u*1024u*1024u;
inline auto& WorldHitEffectGeometryStorageCpu()
{
    static std::array<std::shared_ptr<const SceneHumanPartGeometryCpu>,kWorldHitEffectMeshCountCpu> parts;
    return parts;
}
struct WorldHitEffectInputCpu
{
    DirectX::XMFLOAT3 position{},color{};
    float age=0,duration=0.6f,scale=1,yaw=0;
    bool shipLocal=false;
    int style=0;
};
template<class Effect>
inline WorldHitEffectInputCpu WorldHitEffectInputFromLiveCpu(const Effect& input)
{
    return {input.position,input.color,input.age,input.duration,input.scale,input.yaw,
        input.shipLocal,static_cast<int>(input.style)};
}
// These numbers are checked against the actual gameplay enum by the producer.
inline WorldHitEffectRouteCpu WorldHitEffectRouteForCpu(const WorldHitEffectInputCpu& input)
{
    if(input.style>=10 && input.style<=12)return WorldHitEffectRouteCpu::Troll;
    if(input.style>=3 && input.style<=5)return WorldHitEffectRouteCpu::Ranged;
    if(input.style==8 || input.style==9)return WorldHitEffectRouteCpu::Elemental;
    if(input.style==6 || input.style==7)return WorldHitEffectRouteCpu::Combat;
    if(!input.shipLocal && input.style>=0 && input.style<=2)return WorldHitEffectRouteCpu::General;
    return WorldHitEffectRouteCpu::Fallback;
}
struct WorldHitEffectPlacementCpu : WorldFootActorNonOverrideCpu
{
    WorldHitEffectMeshCpu mesh=WorldHitEffectMeshCpu::CombatImpactCore;
    bool alphaBlended=false,additiveBlended=false,renderAfterWeather=false,excludeFromWaterReflection=false;
};
inline DirectX::XMMATRIX WorldHitEffectWorldCpu(const WorldHitEffectPlacementCpu& object)
{
    // The original ship-local fallback alone retains SetObjectWorldOverride,
    // including the copied Parry ring's unchanged override and updated scale.
    if(object.worldOverride)return DirectX::XMLoadFloat4x4(&*object.worldOverride);
    return WorldFootActorPrimitiveWorldCpu(object);
}
inline OriginalObjectMaterializationCpu41 CaptureWorldHitEffectObjectCpu79p(
    const WorldHitEffectPlacementCpu& placement)
{
    // Literal MaterializeWorldHitEffectOriginalCpu: do NOT recompute a copied
    // ship-local Parry ring override after its later rotation/scale edits.
    OriginalObjectScalarsCpu42 scalar;
    scalar.position=placement.position;scalar.rotation=placement.rotation;scalar.scale=placement.scale;
    scalar.alphaBlended=placement.alphaBlended;scalar.additiveBlended=placement.additiveBlended;
    scalar.renderAfterWeather=placement.renderAfterWeather;
    scalar.excludeFromWaterReflection=placement.excludeFromWaterReflection;
    if(placement.worldOverride){scalar.useWorldOverride=true;scalar.worldOverride=*placement.worldOverride;}
    return CaptureOriginalObjectMaterializationFromScalarsCpu42(scalar,false,false);
}
struct WorldHitEffectOriginalCpu
{
    std::size_t sourceOrdinal=0,emissionOrdinal=0;
    WorldHitEffectPlacementCpu placement;
    std::shared_ptr<const SceneHumanPartGeometryCpu> geometry;
    OriginalObjectMaterializationCpu41 originalObject79p;
};
struct WorldHitEffectVisitCpu
{
    std::size_t sourceOrdinal=0,firstObject=0,objectCount=0;
    WorldHitEffectInputCpu input;
    WorldHitEffectRouteCpu route=WorldHitEffectRouteCpu::Fallback;
    std::uint64_t inventoryWorldDropSerial=0; // Actual effect vector member, never prospective emission ordinal.
    PirateInventoryDropTransactionOriginalCpu::OccurrenceCpu inventoryWorldDropOccurrence;
};
struct WorldHitEffectFrameCpu
{
    bool captured=false;
    std::uint32_t worldSeed=0;
    std::uint64_t characterSceneEpoch=0,renderOwnerSerial=0;
    float simulationTimeSeconds=0,rebuildTimeSeconds=0,gameClockSeconds=0,cameraYaw=0;
    DirectX::XMFLOAT4X4 shipWorld{};
    DirectX::XMFLOAT3 hitSparkRoute{1,1,1},hitSparkShape{1,1,1};
    float hitSparkSize=1;
    std::vector<WorldHitEffectVisitCpu> visits;
    std::vector<WorldHitEffectOriginalCpu> objects;
};
inline std::uint64_t WorldHitEffectFrameSignatureCpu(const WorldHitEffectFrameCpu& frame)
{
    if(!frame.captured)return 0;
    if(!frame.worldSeed || !frame.renderOwnerSerial ||
        frame.visits.size()>kWorldHitEffectVisitBytesCpu/sizeof(WorldHitEffectVisitCpu) ||
        frame.objects.size()>kWorldHitEffectObjectBytesCpu/sizeof(WorldHitEffectOriginalCpu))
        throw std::runtime_error("World HitEffect has no bounded actual complete capture.");
    std::uint64_t hash=14695981039346656037ull;
    const auto add=[&](const auto& value){SceneHumanHashBytesCpu(hash,&value,sizeof(value));};
    const auto scalar=[&](float value){
        if(!std::isfinite(value))throw std::runtime_error("World HitEffect output is nonfinite.");add(value);
    };
    const auto point=[&](const DirectX::XMFLOAT3& value){scalar(value.x);scalar(value.y);scalar(value.z);};
    const auto matrix=[&](const DirectX::XMFLOAT4X4& value){
        for(const auto& row:value.m)for(float component:row)scalar(component);
    };
    add(frame.worldSeed);add(frame.characterSceneEpoch);add(frame.renderOwnerSerial);
    scalar(frame.simulationTimeSeconds);scalar(frame.rebuildTimeSeconds);scalar(frame.gameClockSeconds);
    scalar(frame.cameraYaw);matrix(frame.shipWorld);point(frame.hitSparkShape);
    point(frame.hitSparkRoute);scalar(frame.hitSparkSize);
    add(frame.visits.size());add(frame.objects.size());
    std::size_t cursor=0;
    std::array<std::shared_ptr<const SceneHumanPartGeometryCpu>,kWorldHitEffectMeshCountCpu> selected{};
    for(std::size_t ordinal=0;ordinal<frame.visits.size();++ordinal) {
        const auto& visit=frame.visits[ordinal];const auto& input=visit.input;
        if(visit.sourceOrdinal!=ordinal || visit.firstObject!=cursor || visit.route!=WorldHitEffectRouteForCpu(input) ||
            cursor>frame.objects.size() || visit.objectCount>frame.objects.size()-cursor)
            throw std::runtime_error("World HitEffect original visit/route/order changed.");
        add(ordinal);add(visit.firstObject);add(visit.objectCount);add(visit.route);add(visit.inventoryWorldDropSerial);
        add(PirateInventoryDropTransactionOriginalCpu::SourceSignatureCpu(visit.inventoryWorldDropOccurrence.source));
        add(visit.inventoryWorldDropOccurrence.attemptId);add(visit.inventoryWorldDropOccurrence.successfulDropSerial);
        add(visit.inventoryWorldDropOccurrence.callerRemovalObserved);
        add(PirateInventoryDropTransactionOriginalCpu::OccurrenceSignatureCpu(visit.inventoryWorldDropOccurrence));
        // Color is an original input, not a new mesh tint. Preserve its bits.
        add(input.color.x);add(input.color.y);add(input.color.z);
        point(input.position);scalar(input.age);scalar(input.duration);scalar(input.scale);scalar(input.yaw);
        add(input.shipLocal);add(input.style);
        // LightningHit is genuinely consumed without mesh Objects. Its
        // independent batched discharge is not implemented by this group.
        if(input.style==9 && visit.objectCount)
            throw std::runtime_error("World HitEffect substitutes mesh Objects for lightning discharge.");
        for(std::size_t emission=0;emission<visit.objectCount;++emission) {
            const auto& original=frame.objects[cursor++];const auto& object=original.placement;
            const auto kind=static_cast<std::size_t>(object.mesh);
            if(original.sourceOrdinal!=ordinal || original.emissionOrdinal!=emission || kind>=selected.size() ||
                !original.geometry || !original.geometry->contentHash ||
                WorldHitEffectGeometryStorageCpu()[kind]!=original.geometry ||
                bool(object.worldOverride)!=(visit.route==WorldHitEffectRouteCpu::Fallback && input.shipLocal) ||
                (object.additiveBlended && (!object.alphaBlended || !object.renderAfterWeather)) ||
                object.renderAfterWeather!=object.excludeFromWaterReflection)
                throw std::runtime_error("World HitEffect lost its actual mesh/override/pass source.");
            point(object.position);point(object.rotation);point(object.scale);add(kind);
            add(object.alphaBlended);add(object.additiveBlended);add(object.renderAfterWeather);
            add(object.excludeFromWaterReflection);add(bool(object.worldOverride));
            if(object.worldOverride)matrix(*object.worldOverride);
            if(!SameOriginalObjectMaterializationCpu41(original.originalObject79p,CaptureWorldHitEffectObjectCpu79p(object)))
                throw std::runtime_error("HitEffect lost its complete source-produced Object.");
            VisitOriginalObjectMaterializationCpu41(original.originalObject79p,add);
            add(original.geometry->contentHash);selected[kind]=original.geometry;
        }
    }
    if(cursor!=frame.objects.size())throw std::runtime_error("World HitEffect contains unvisited extra Objects.");
    std::size_t selectedBytes=0;
    for(const auto& geometry:selected) {
        if(!geometry)continue;
        const auto vertexBytes=geometry->vertices.size()*sizeof(MeshVertex);
        const auto indexBytes=geometry->indices.size()*sizeof(std::uint16_t);
        if(!MeshUploadSizeFits(geometry->vertices.size(),geometry->indices.size(),MeshIndexFormat::UInt16) ||
            vertexBytes>kWorldHitEffectMeshBytesCpu || indexBytes>kWorldHitEffectMeshBytesCpu-vertexBytes)
            throw std::runtime_error("World HitEffect original mesh exceeds its 44B/R16 payload.");
        selectedBytes+=vertexBytes+indexBytes;
    }
    if(selectedBytes>kWorldHitEffectMeshCountCpu*kWorldHitEffectMeshBytesCpu)
        throw std::runtime_error("World HitEffect selected unique mesh payload exceeds its bound.");
    return hash?hash:1;
}
} // namespace PirateRender
