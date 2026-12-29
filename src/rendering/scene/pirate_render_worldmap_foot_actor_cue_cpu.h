#pragma once

// Original cue sources and strict pre-water main selection. This does not certify
// the native alpha/additive/after-weather pipeline or formal materials.
#include "pirate_render_worldmap_foot_actor_primitive_cpu.h"
#include "pirate_render_original_object_scalars_cpu.h"
#include <type_traits>
#include <utility>

namespace PirateRender
{
enum class WorldFootActorCueKindCpu : std::uint8_t
{
    BerserkEye, Parry, WarningHalo, WarningSlash, WarningCore,
    Unblockable, WarningSpark, HitSpark, TrollDanger, TrollShockwave, SoftLock,
    NavalWindMageRing,
    Count
};
constexpr std::size_t kWorldFootActorCueKindsCpu = static_cast<std::size_t>(WorldFootActorCueKindCpu::Count);
constexpr std::size_t kWorldFootActorOpaqueCueKindsCpu = 4; // Eye, HitSpark, Shockwave, opaque Core.
constexpr std::size_t kWorldFootActorMainCueKindsCpu = kWorldFootActorOpaqueCueKindsCpu + 3; // Parry, Danger, naval ring.
inline std::size_t WorldFootActorCuePayloadLimitCpu(WorldFootActorCueKindCpu kind)
{
    if (kind >= WorldFootActorCueKindCpu::Count)
        throw std::runtime_error("FootActor cue payload kind is invalid.");
    return kind == WorldFootActorCueKindCpu::HitSpark ? 1024u * 1024u : 256u * 1024u;
}
struct WorldFootActorCuePlacementCpu : WorldFootActorNonOverrideCpu
{
    WorldFootActorCueKindCpu kind = WorldFootActorCueKindCpu::BerserkEye;
    bool alphaBlended = false, additiveBlended = false, renderAfterWeather = false;
};
struct WorldFootActorCueGeometryCpu
{
    WorldFootActorCueKindCpu kind = WorldFootActorCueKindCpu::BerserkEye;
    std::shared_ptr<const SceneHumanPartGeometryCpu> mesh;
};
struct WorldFootActorCueOriginalCpu
{
    WorldFootActorCuePlacementCpu placement;
    std::shared_ptr<const WorldFootActorCueGeometryCpu> geometry;
    OriginalObjectMaterializationCpu41 originalObject79i;
};
template<class Mesh>
inline std::shared_ptr<const WorldFootActorCueGeometryCpu> CaptureWorldFootActorCueGeometryCpu(
    WorldFootActorCueKindCpu kind, const PreparedRenderMeshCpu<Mesh>& prepared)
{
    if (kind >= WorldFootActorCueKindCpu::Count)
        throw std::runtime_error("FootActor cue producer kind is invalid.");
    auto result = std::make_shared<WorldFootActorCueGeometryCpu>();
    result->kind = kind;
    // HitSpark has the actual editor-aware producer, not a procedural stand-in.
    result->mesh = kind == WorldFootActorCueKindCpu::HitSpark
        ? CaptureSceneHumanPartGeometryCpu<1024u * 1024u>(prepared)
        : CaptureSceneHumanPartGeometryCpu(prepared);
    return result;
}
inline bool WorldFootActorCuePassMatchesOriginalCpu(const WorldFootActorCuePlacementCpu& cue) noexcept
{
    using Kind = WorldFootActorCueKindCpu;
    bool alpha = false, additive = false, afterWeather = false;
    switch (cue.kind)
    {
    case Kind::BerserkEye: case Kind::HitSpark: case Kind::TrollShockwave: break;
    case Kind::Parry: case Kind::TrollDanger: case Kind::NavalWindMageRing: alpha = true; break;
    case Kind::WarningHalo: case Kind::WarningSlash: case Kind::Unblockable:
    case Kind::WarningSpark: case Kind::SoftLock:
        alpha = additive = afterWeather = true; break;
    // The same original WarningCore is opaque for berserk embers, but late
    // additive for attack warnings. Never infer the pass from vertex alpha.
    case Kind::WarningCore:
        return (!cue.alphaBlended && !cue.additiveBlended && !cue.renderAfterWeather) ||
            (cue.alphaBlended && cue.additiveBlended && cue.renderAfterWeather);
    default: return false;
    }
    return cue.alphaBlended == alpha && cue.additiveBlended == additive && cue.renderAfterWeather == afterWeather;
}
inline bool WorldFootActorCueUsesOpaquePassCpu(const WorldFootActorCuePlacementCpu& cue)
{
    if (!WorldFootActorCuePassMatchesOriginalCpu(cue))
        throw std::runtime_error("FootActor cue opaque selection lost its original pass.");
    // In particular, late additive WarningCore must never share the opaque
    // path merely because its geometry is also used by berserk embers.
    return !cue.alphaBlended && !cue.additiveBlended && !cue.renderAfterWeather;
}
inline bool WorldFootActorCueUsesMainPassCpu(const WorldFootActorCuePlacementCpu& cue)
{
    if (!WorldFootActorCuePassMatchesOriginalCpu(cue))
        throw std::runtime_error("FootActor cue main selection lost its original pass.");
    // Parry/Danger alpha Objects occur inline in DrawSceneObjects, with
    // ordinary depth writes, not in the sorted/read-only glass pass.
    return !cue.additiveBlended && !cue.renderAfterWeather;
}
inline OriginalObjectMaterializationCpu41 CaptureWorldFootActorCueObjectCpu79i(const WorldFootActorCuePlacementCpu& placement)
{
    // Literal six assignments from MaterializeFootActorCuePlacements, with
    // the real Object default declarations shared rather than inferred flags.
    if(placement.worldOverride || !WorldFootActorCuePassMatchesOriginalCpu(placement))
        throw std::runtime_error("FootActor cue lost its actual fresh non-override producer.");
    OriginalObjectScalarsCpu42 scalar;
    scalar.position=placement.position;scalar.rotation=placement.rotation;scalar.scale=placement.scale;
    scalar.alphaBlended=placement.alphaBlended;scalar.additiveBlended=placement.additiveBlended;
    scalar.renderAfterWeather=placement.renderAfterWeather;
    return CaptureOriginalObjectMaterializationFromScalarsCpu42(scalar,false,false);
}
inline WorldFootActorCueOriginalCpu MakeWorldFootActorCueOriginalCpu79i(const WorldFootActorCuePlacementCpu& placement,
    std::shared_ptr<const WorldFootActorCueGeometryCpu> geometry)
{
    return {placement,std::move(geometry),CaptureWorldFootActorCueObjectCpu79i(placement)};
}
template<class Emit>
inline void EmitWorldFootActorMainCueCpu79i(const WorldFootActorCueOriginalCpu& cue,Emit&& emit)
{
    if(!SameOriginalObjectMaterializationCpu41(cue.originalObject79i,CaptureWorldFootActorCueObjectCpu79i(cue.placement)))
        throw std::runtime_error("FootActor main cue lost its complete original Object fields.");
    const auto& full=cue.originalObject79i;
    const auto world=OriginalObjectWorldCpu41(full);
    const auto limit=WorldFootActorCuePayloadLimitCpu(cue.placement.kind);
    if constexpr(std::is_invocable_v<Emit&,decltype(cue.geometry->mesh),decltype(world),std::size_t,
        const WorldFootActorNonOverrideCpu*,bool,const OriginalObjectMaterializationCpu41*>)
        emit(cue.geometry->mesh,world,limit,&cue.placement,cue.placement.alphaBlended,&full);
    else emit(cue.geometry->mesh,world,limit,&cue.placement,cue.placement.alphaBlended);
}
} // namespace PirateRender
