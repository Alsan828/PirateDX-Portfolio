#pragma once
// Complete original NavalDeck Object fields only. Existing FootActor sources
// remain the real pose/geometry owners; this does not sample or create a body.
#include "pirate_render_worldmap_foot_actor_body_cpu.h"
#include "pirate_render_original_object_scalars_cpu.h"
#include <optional>
#include <utility>
namespace PirateRender
{
inline OriginalObjectMaterializationCpu41 BuildWorldNavalDeckOriginalObjectCpu51(
    const DirectX::XMMATRIX& world,const WorldFootActorNonOverrideCpu* placement,
    bool alpha=false,bool additive=false,bool afterWeather=false)
{
    OriginalObjectScalarsCpu42 scalar;
    if(placement) {
        scalar.position=placement->position;scalar.rotation=placement->rotation;scalar.scale=placement->scale;
        if(placement->worldOverride){scalar.useWorldOverride=true;scalar.worldOverride=*placement->worldOverride;}
    } else {
        // Literal SetObjectWorldOverride publishes origin but preserves fresh
        // Object.rotation=(0,0,0) and Object.scale=(1,1,1).
        scalar.useWorldOverride=true;DirectX::XMStoreFloat4x4(&scalar.worldOverride,world);
        DirectX::XMStoreFloat3(&scalar.position,DirectX::XMVector3TransformCoord(DirectX::XMVectorZero(),world));
    }
    scalar.alphaBlended=alpha;scalar.additiveBlended=additive;scalar.renderAfterWeather=afterWeather;
    return CaptureOriginalObjectMaterializationFromScalarsCpu42(scalar,false,false);
}
template<class Object>
inline Object MaterializeWorldNavalDeckActualObjectCpu51(Object object)
{
    // Read EVERY actual emitted Object field; preserve its genuine mesh and
    // authored parent, including a non-rigid DX11 body when selected there.
    const auto full=CaptureOriginalObjectMaterializationCpu41(object);
    return MaterializeOriginalObjectCpu41(std::move(object),full);
}
// Complete NavalDeck fields are built at their existing emission callbacks.
// Retain that value in the original Frame; no whole-roster per-entry lookup.
} // namespace PirateRender
