#pragma once

// Actual FootShot render originals, not Projectile/naval shots or trails.
#include "pirate_render_worldmap_foot_actor_cue_cpu.h"
#include "pirate_render_original_object_scalars_cpu.h"
#include <type_traits>
namespace PirateRender
{
enum class WorldFootShotMeshCpu : std::uint8_t { PlayerArrow, EnemyArrow, Firearm, Count };
constexpr std::size_t kWorldFootShotMeshKindsCpu = static_cast<std::size_t>(WorldFootShotMeshCpu::Count);
inline std::size_t WorldFootShotPayloadLimitCpu(WorldFootShotMeshCpu kind)
{
    if (kind >= WorldFootShotMeshCpu::Count)
        throw std::runtime_error("FootShot original producer kind is invalid.");
    return kind == WorldFootShotMeshCpu::Firearm ? 256u * 1024u : 1024u * 1024u;
}
struct WorldFootShotPlacementCpu
{
    WorldFootShotMeshCpu kind = WorldFootShotMeshCpu::Firearm;
    WorldFootActorNonOverrideCpu shot;
    std::optional<WorldFootActorNonOverrideCpu> ember;
    OriginalObjectMaterializationCpu41 shotObject79h;
    std::optional<OriginalObjectMaterializationCpu41> emberObject79h;
};
inline OriginalObjectMaterializationCpu41 CaptureWorldFootShotObjectCpu79h(const WorldFootActorNonOverrideCpu& placement)
{
    if(placement.worldOverride)throw std::runtime_error("Original FootShot cannot acquire a world override.");
    return MakeOriginalFreshOrdinaryObjectCpu43(placement.position,placement.rotation,placement.scale);
}
inline void CaptureWorldFootShotObjectsCpu79h(WorldFootShotPlacementCpu& placement)
{
    placement.shotObject79h=CaptureWorldFootShotObjectCpu79h(placement.shot);
    if(placement.ember)placement.emberObject79h=CaptureWorldFootShotObjectCpu79h(*placement.ember);
    else placement.emberObject79h.reset();
}
struct WorldFootShotGeometryCpu
{
    WorldFootShotMeshCpu kind = WorldFootShotMeshCpu::Firearm;
    std::shared_ptr<const SceneHumanPartGeometryCpu> mesh;
};
template<class Mesh>
inline std::shared_ptr<const WorldFootShotGeometryCpu> CaptureWorldFootShotGeometryCpu(
    WorldFootShotMeshCpu kind, const PreparedRenderMeshCpu<Mesh>& prepared)
{
    WorldFootShotPayloadLimitCpu(kind);
    auto result = std::make_shared<WorldFootShotGeometryCpu>();
    result->kind = kind;
    result->mesh = kind == WorldFootShotMeshCpu::Firearm ? CaptureSceneHumanPartGeometryCpu(prepared)
        : CaptureSceneHumanPartGeometryCpu<1024u * 1024u>(prepared);
    return result;
}
struct WorldFootShotOriginalCpu
{
    std::size_t sourceOrdinal = 0;
    bool arrow = false, enemy = false, explosiveArrow = false;
    WorldFootShotPlacementCpu placement;
    std::shared_ptr<const WorldFootShotGeometryCpu> geometry;
    std::shared_ptr<const WorldFootActorCueGeometryCpu> emberGeometry;
};
template<class Emit>
inline void EmitWorldFootShotOriginalMeshesCpu(const WorldFootShotOriginalCpu& original, Emit&& emit)
{
    const auto append=[&](const auto& geometry,const WorldFootActorNonOverrideCpu& placement,
        std::size_t maximumBytes,const OriginalObjectMaterializationCpu41& full) {
        if(!SameOriginalObjectMaterializationCpu41(full,CaptureWorldFootShotObjectCpu79h(placement)))
            throw std::runtime_error("FootShot main emitter lost its actual complete Object.");
        if constexpr(std::is_invocable_v<Emit&,decltype(geometry),DirectX::XMMATRIX,std::size_t,
            const WorldFootActorNonOverrideCpu*,bool,const OriginalObjectMaterializationCpu41*>)
            emit(geometry,OriginalObjectWorldCpu41(full),maximumBytes,&placement,false,&full);
        else emit(geometry,OriginalObjectWorldCpu41(full),maximumBytes,&placement,false);
    };
    append(original.geometry->mesh,original.placement.shot,WorldFootShotPayloadLimitCpu(original.placement.kind),
        original.placement.shotObject79h);
    if(original.placement.ember)
        append(original.emberGeometry->mesh,*original.placement.ember,WorldFootActorCuePayloadLimitCpu(WorldFootActorCueKindCpu::HitSpark),
            original.placement.emberObject79h.value());
}
} // namespace PirateRender
