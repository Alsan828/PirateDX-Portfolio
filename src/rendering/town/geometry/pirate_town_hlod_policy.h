#pragma once

#include <cmath>
#include <DirectXMath.h>
#include "rendering/town/lighting/pirate_town_hlod_shadow_policy.h"

// Main-color HLOD choice from an already-computed world-space distance and
// projected pixel scale. The caller owns bounds, camera and mesh resources.
namespace TownHlodPolicy
{
struct MainColorLodInputs
{
    float distance=0,pixelsPerSourceUnit=0;
};
// SAME float/DirectX distance and projected scale from the original Select.
// Callers retain actual Object bounds, model membership and resource eligibility.
inline MainColorLodInputs BuildMainColorLodInputs(
    const DirectX::XMFLOAT3& center,float radius,float boundsScale,
    const DirectX::XMFLOAT3& camera,float focal)
{
    const float distance=TownHlodShadowPolicy::DistanceToSurface(
        DirectX::XMVectorGetX(DirectX::XMVector3Length(DirectX::XMVectorSubtract(
            DirectX::XMLoadFloat3(&center),DirectX::XMLoadFloat3(&camera)))),radius);
    return {distance,boundsScale*focal/std::max(distance,.01f)};
}
inline int SelectMainColorLevel(
    float distance,
    float pixelsPerSourceUnit,
    float mediumError,
    float farError,
    bool hasFarMeshes)
{
    if (distance > 12.f && std::isfinite(pixelsPerSourceUnit) &&
        mediumError * pixelsPerSourceUnit <= 6.f)
    {
        if (hasFarMeshes && distance > 24.f &&
            farError * pixelsPerSourceUnit <= 6.f)
            return 2;
        return 1;
    }
    return 0;
}
}
