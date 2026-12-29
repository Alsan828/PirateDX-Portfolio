#pragma once
#include "resources/world/pirate_goldenwake_street_original_cpu.h"
#include "rendering/scene/pirate_render_original_object_scalars_cpu.h"

namespace PirateRender
{
// The six original assignments at BuildGoldenwakeWorldAssets' street append.
// Object and native Scalars include identical original declarations/initializers.
template<class Object>
inline void ApplyGoldenwakeStreetOriginalObjectCpu64(Object& object,
    const GoldenwakeStreetOriginalObjectCpu& original)
{
    object.position={original.position[0],original.position[1],original.position[2]};
    object.rotation={original.rotation[0],original.rotation[1],original.rotation[2]};
    object.scale={original.scale[0],original.scale[1],original.scale[2]};
    object.collisionOnly=original.collisionOnly;
    object.firstPersonViewmodel=original.firstPersonViewmodel;
    object.directionalShadowDisabled=original.directionalShadowDisabled;
}
inline OriginalObjectMaterializationCpu41 CaptureGoldenwakeStreetOriginalObjectCpu64(
    const GoldenwakeStreetOriginalObjectCpu& original,bool originalThinGlass)
{
    OriginalObjectScalarsCpu42 scalar;
    ApplyGoldenwakeStreetOriginalObjectCpu64(scalar,original);
    return CaptureOriginalObjectMaterializationFromScalarsCpu42(scalar,true,originalThinGlass);
}
} // namespace PirateRender
