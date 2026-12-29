#pragma once

// Complete original Troll rock, monster spell/pool and player throwable mesh
// visits. No simulation, damage, scene culling or full effect pass lives here.
#include "pirate_render_worldmap_foot_actor_primitive_cpu.h"
#include "pirate_render_original_object_materialization_cpu.h"
#include <array>
#include <variant>

namespace PirateRender
{
enum class CombatProjectileMeshCpu : std::uint8_t
{
    Stone, TrollTrail, MonsterSpell, MonsterPool,
    FireBottle, LightningBottle, Grenado, FirePot, PowderFlask,
    ImpactCore, ElectricRing, Count
};
constexpr std::size_t kCombatProjectileMeshCountCpu=static_cast<std::size_t>(CombatProjectileMeshCpu::Count);
constexpr std::size_t kCombatProjectilePartBytesCpu=256u*1024u;
constexpr std::size_t kCombatProjectileFrameBytesCpu=4u*1024u*1024u;
inline auto& CombatProjectileGeometryStorageCpu()
{
    static std::array<std::shared_ptr<const SceneHumanPartGeometryCpu>,kCombatProjectileMeshCountCpu> originals;
    return originals;
}
struct TrollRockRenderInputCpu
{
    DirectX::XMFLOAT3 start{},position{},target{};
    float age=0,duration=0,yaw=0;
};
struct MonsterSpellRenderInputCpu { DirectX::XMFLOAT3 position{}; };
struct MonsterPoolRenderInputCpu
{
    DirectX::XMFLOAT3 position{};
    float age=0,radius=0;
};
struct PlayerThrowableRenderInputCpu
{
    DirectX::XMFLOAT3 position{},fuseTip{};
    int kind=0,itemIndex=-1;
    CombatProjectileMeshCpu mesh=CombatProjectileMeshCpu::Grenado;
    bool authored=false;
};
inline CombatProjectileMeshCpu OriginalPlayerThrowableMeshCpu(int kind) noexcept
{
    switch(kind) {
    case 1:return CombatProjectileMeshCpu::FirePot;
    case 2:return CombatProjectileMeshCpu::PowderFlask;
    case 3:return CombatProjectileMeshCpu::FireBottle;
    case 4:return CombatProjectileMeshCpu::LightningBottle;
    default:return CombatProjectileMeshCpu::Grenado;
    }
}
struct CombatProjectilePlacementCpu : WorldFootActorNonOverrideCpu
{
    OriginalObjectMaterializationCpu41 materialization41;
    CombatProjectileMeshCpu mesh=CombatProjectileMeshCpu::Count;
    bool alphaBlended=false,additiveBlended=false;
};
template<class Object>
inline CombatProjectilePlacementCpu CaptureCombatProjectilePlacementCpu(const Object& object,CombatProjectileMeshCpu kind)
{
    if(object.useWorldOverride || object.waterSpray || object.softWaterParticle || object.renderAfterWeather ||
        object.excludeFromWaterReflection || object.firstPersonViewmodel || object.explosionTransparent ||
        object.effectOpacity!=1 || object.effectAge || object.effectSeed || object.stylizedEffectKind)
        throw std::runtime_error("Combat projectile changed its original ordinary world-space mesh route.");
    CombatProjectilePlacementCpu result;
    result.materialization41=CaptureOriginalObjectMaterializationCpu41(object);
    result.position=object.position;result.rotation=object.rotation;result.scale=object.scale;
    result.mesh=kind;result.alphaBlended=object.alphaBlended;result.additiveBlended=object.additiveBlended;
    return result;
}
struct CombatProjectileVisitCpu
{
    std::size_t sourceOrdinal=0,firstObject=0,objectCount=0;
    std::variant<TrollRockRenderInputCpu,MonsterSpellRenderInputCpu,MonsterPoolRenderInputCpu,PlayerThrowableRenderInputCpu> input;
};
struct CombatProjectileOriginalCpu
{
    std::size_t visitOrdinal=0,emissionOrdinal=0;
    CombatProjectilePlacementCpu placement;
    std::shared_ptr<const SceneHumanPartGeometryCpu> geometry;
};
struct CombatProjectileFrameCpu
{
    bool captured=false;
    std::uint32_t worldSeed=0;
    std::uint64_t characterSceneEpoch=0,renderOwnerSerial=0;
    float simulationTimeSeconds=0,rebuildTimeSeconds=0,gameClockSeconds=0;
    std::array<std::size_t,4> sourceCounts{};
    std::vector<CombatProjectileVisitCpu> visits;
    std::vector<CombatProjectileOriginalCpu> objects;
};
inline std::uint64_t CombatProjectileFrameSignatureCpu(const CombatProjectileFrameCpu& frame)
{
    if(!frame.captured)return 0;
    if(!frame.worldSeed || !frame.renderOwnerSerial ||
        frame.visits.size()>kCombatProjectileFrameBytesCpu/sizeof(CombatProjectileVisitCpu) ||
        frame.objects.size()>kCombatProjectileFrameBytesCpu/sizeof(CombatProjectileOriginalCpu))
        throw std::runtime_error("Combat projectile has no bounded complete actual source.");
    std::uint64_t hash=14695981039346656037ull;
    const auto add=[&](const auto& value){SceneHumanHashBytesCpu(hash,&value,sizeof(value));};
    const auto scalar=[&](float value){if(!std::isfinite(value))throw std::runtime_error("Combat projectile is nonfinite.");add(value);};
    const auto point=[&](const DirectX::XMFLOAT3& value){scalar(value.x);scalar(value.y);scalar(value.z);};
    add(frame.worldSeed);add(frame.characterSceneEpoch);add(frame.renderOwnerSerial);
    scalar(frame.simulationTimeSeconds);scalar(frame.rebuildTimeSeconds);scalar(frame.gameClockSeconds);
    add(frame.visits.size());add(frame.objects.size());
    std::size_t visitCursor=0,objectCursor=0;
    std::array<std::shared_ptr<const SceneHumanPartGeometryCpu>,kCombatProjectileMeshCountCpu> selected{};
    for(std::size_t group=0;group<frame.sourceCounts.size();++group) {
        const auto count=frame.sourceCounts[group];add(count);
        if(visitCursor>frame.visits.size() || count>frame.visits.size()-visitCursor)
            throw std::runtime_error("Combat projectile lost a complete original source group.");
        for(std::size_t ordinal=0;ordinal<count;++ordinal,++visitCursor) {
            const auto& visit=frame.visits[visitCursor];
            const std::size_t expectedCount=group==0 ? 4u : (group==3 ? 2u : 1u);
            if(visit.sourceOrdinal!=ordinal || visit.firstObject!=objectCursor || visit.objectCount!=expectedCount ||
                visit.input.index()!=group || objectCursor>frame.objects.size() || expectedCount>frame.objects.size()-objectCursor)
                throw std::runtime_error("Combat projectile changed its original visit/emission/order.");
            add(group);add(ordinal);add(visit.firstObject);add(visit.objectCount);
            if(group==0) {
                const auto& input=std::get<TrollRockRenderInputCpu>(visit.input);
                point(input.start);point(input.position);point(input.target);scalar(input.age);scalar(input.duration);scalar(input.yaw);
            } else if(group==1)point(std::get<MonsterSpellRenderInputCpu>(visit.input).position);
            else if(group==2) {
                const auto& input=std::get<MonsterPoolRenderInputCpu>(visit.input);
                point(input.position);scalar(input.age);scalar(input.radius);
            } else {
                const auto& input=std::get<PlayerThrowableRenderInputCpu>(visit.input);
                point(input.position);point(input.fuseTip);add(input.kind);add(input.itemIndex);add(input.mesh);add(input.authored);
                if(input.itemIndex<0 || input.mesh!=OriginalPlayerThrowableMeshCpu(input.kind))
                    throw std::runtime_error("Player throwable changed its actual original item/model selection.");
            }
            for(std::size_t emission=0;emission<expectedCount;++emission) {
                const auto& original=frame.objects[objectCursor++];const auto& object=original.placement;
                CombatProjectileMeshCpu expectedMesh;
                if(group==0)expectedMesh=emission ? CombatProjectileMeshCpu::TrollTrail : CombatProjectileMeshCpu::Stone;
                else if(group==1)expectedMesh=CombatProjectileMeshCpu::MonsterSpell;
                else if(group==2)expectedMesh=CombatProjectileMeshCpu::MonsterPool;
                else {
                    const auto& input=std::get<PlayerThrowableRenderInputCpu>(visit.input);
                    expectedMesh=emission ? (input.authored && input.mesh==CombatProjectileMeshCpu::LightningBottle ?
                        CombatProjectileMeshCpu::ElectricRing : CombatProjectileMeshCpu::ImpactCore) : input.mesh;
                }
                const bool expectedAlpha=(group==0 && emission) || group==2;
                const bool expectedAdditive=group==1 || (group==3 && emission);
                const auto kind=static_cast<std::size_t>(object.mesh);
                if(original.visitOrdinal!=visitCursor || original.emissionOrdinal!=emission || object.mesh!=expectedMesh ||
                    kind>=selected.size() || object.worldOverride || object.alphaBlended!=expectedAlpha ||
                    object.additiveBlended!=expectedAdditive || !original.geometry || !original.geometry->contentHash ||
                    CombatProjectileGeometryStorageCpu()[kind]!=original.geometry ||
                    (selected[kind] && selected[kind]!=original.geometry))
                    throw std::runtime_error("Combat projectile changed its actual geometry/world/material source.");
                if(!object.materialization41.captured || object.materialization41.fields.authoredSurface || object.materialization41.thinGlass ||
                    object.materialization41.fields.windResponsive || object.materialization41.fields.foliageSurface)
                    throw std::runtime_error("Shared ordinary emitter full Object/material source is genuinely Missing.");
                VisitOriginalObjectMaterializationCpu41(object.materialization41,[&](const auto& value) {
                    if constexpr(std::is_floating_point_v<std::decay_t<decltype(value)>>)scalar(value);else add(value);
                });
                point(object.position);point(object.rotation);point(object.scale);add(kind);
                add(object.alphaBlended);add(object.additiveBlended);add(original.geometry->contentHash);
                selected[kind]=original.geometry;
            }
        }
    }
    if(visitCursor!=frame.visits.size() || objectCursor!=frame.objects.size())
        throw std::runtime_error("Combat projectile contains unvisited extra sources/Objects.");
    for(const auto& geometry:selected) {
        if(!geometry)continue;
        const auto vertexBytes=geometry->vertices.size()*sizeof(MeshVertex),indexBytes=geometry->indices.size()*sizeof(std::uint16_t);
        if(!MeshUploadSizeFits(geometry->vertices.size(),geometry->indices.size(),MeshIndexFormat::UInt16) ||
            vertexBytes>kCombatProjectilePartBytesCpu || indexBytes>kCombatProjectilePartBytesCpu-vertexBytes)
            throw std::runtime_error("Combat projectile selected original exceeds its 44B/R16 payload.");
    }
    return hash ? hash : 1;
}
} // namespace PirateRender
