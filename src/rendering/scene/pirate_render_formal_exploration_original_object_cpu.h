#pragma once
// One shared assignment at the real BuildExplorationIslandContent placement/
// part producer. Initialization is the actual Object scalar declaration source;
// neither geometry bounds nor draw visibility supplies any Object field.
#include "pirate_render_original_object_scalars_cpu.h"
#include <memory>

namespace PirateRender
{
template<class ObjectScalars,class Placement>
inline void AssignFormalExplorationOriginalObjectCpu63(ObjectScalars& object,const Placement& placement)
{
    object.position={placement.position[0],placement.position[1],placement.position[2]};
    object.rotation.y=placement.yaw;
    object.scale={placement.scale,placement.scale,placement.scale};
}
template<class Placement>
inline std::shared_ptr<const OriginalObjectMaterializationCpu41>
CaptureFormalExplorationOriginalObjectCpu63(const Placement& placement,bool thinGlass)
{
    OriginalObjectScalarsCpu42 object;
    AssignFormalExplorationOriginalObjectCpu63(object,placement);
    // The real exploration loader always builds an AuthoredMeshSurface;
    // its thinGlass is the selected actual PTOWN packet, not a guessed flag.
    return std::make_shared<const OriginalObjectMaterializationCpu41>(
        CaptureOriginalObjectMaterializationFromScalarsCpu42(object,true,thinGlass));
}
} // namespace PirateRender
