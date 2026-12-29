#pragma once
// Shared assignments from the real ordinary island Object producer. This is
// not a pose/bounds consumer or a second scene emitter.
#include "pirate_render_original_object_scalars_cpu.h"
#include "pirate_render_island_terrain_original_cpu.h"
#include "pirate_render_island_shipwreck_original_cpu.h"
namespace PirateRender
{
template<class Object>
inline void ApplyWorldIslandStaticPoseOriginalCpu62(Object& object,
    const DirectX::XMFLOAT3& position,const DirectX::XMFLOAT3& rotation,
    const DirectX::XMFLOAT3& scale)
{
    object.position=position;object.rotation=rotation;object.scale=scale;
}
template<class Object>
inline void ApplyWorldIslandTerrainObjectOriginalCpu62(Object& object,
    const WorldIslandTerrainOriginalCpu& original)
{
    ApplyWorldIslandStaticPoseOriginalCpu62(object,
        {original.position[0],original.position[1],original.position[2]},
        {original.rotation[0],original.rotation[1],original.rotation[2]},
        {original.scale[0],original.scale[1],original.scale[2]});
    object.excludeFromWaterReflection=original.excludeFromWaterReflection;
    object.collisionOnly=original.collisionOnly;
}
template<class Object>
inline void ApplyWorldIslandShipwreckObjectOriginalCpu62(Object& object,const DirectX::XMFLOAT3& position)
{
    ApplyWorldIslandStaticPoseOriginalCpu62(object,position,
        {0.0f,kWorldIslandShipwreckLandmarkYawCpu,0.0f},
        {kWorldIslandShipwreckLandmarkScaleCpu,kWorldIslandShipwreckLandmarkScaleCpu,kWorldIslandShipwreckLandmarkScaleCpu});
}
template<class Object,class Placement>
inline void ApplyWorldIslandPalmObjectOriginalCpu62(Object& object,const Placement& placement)
{
    ApplyWorldIslandStaticPoseOriginalCpu62(object,placement.position,placement.rotation,placement.scale);
    object.foliageSurface=true;object.windResponsive=true;
    object.foliageWindPhase=placement.foliageWindPhase;
}
template<class Producer>
inline OriginalObjectMaterializationCpu41 CaptureWorldIslandStaticObjectOriginalCpu62(Producer&& produce)
{
    // Identical declarations, types, order and initialization expressions to
    // the actual Object at BuildWorldIslandAssetStage, then its SAME producer
    // assignments. These original 44B/R16 products have no authored surface.
    OriginalObjectScalarsCpu42 object;
    produce(object);
    return CaptureOriginalObjectMaterializationFromScalarsCpu42(object,false,false);
}
} // namespace PirateRender
