#pragma once
#include "pirate_render_town_preview_scale_original_cpu.h"
#include "pirate_render_goldenwake_gbuild_object_cpu66.h"

namespace PirateRender
{
// Original GREF tavern append uses the real constant, NOT the decoded scale.
template<class Object>
inline void ApplyGoldenwakeGrefOriginalObjectCpu67(Object& object,
    const DirectX::XMFLOAT3& worldPosition,float yaw)
{
    object.position=worldPosition;
    object.rotation={0,yaw,0};
    object.scale={kTownPreviewScale,kTownPreviewScale,kTownPreviewScale};
}
inline OriginalObjectMaterializationCpu41 CaptureGoldenwakeGrefOriginalObjectCpu67(
    const AuthoredStaticSceneInstance& placement,bool actualThinGlass)
{
    OriginalObjectScalarsCpu42 scalar;
    ApplyGoldenwakeGrefOriginalObjectCpu67(scalar,
        {placement.worldPosition[0],placement.worldPosition[1],placement.worldPosition[2]},placement.yaw);
    return CaptureOriginalObjectMaterializationFromScalarsCpu42(scalar,true,actualThinGlass);
}
// Same tiny scalar/pointer/control-block budget, independently charged GREF.
inline constexpr std::size_t kGoldenwakeGrefOriginalFieldBytesCpu67=
    kGoldenwakeGbuildOriginalFieldBytesCpu66;
} // namespace PirateRender
