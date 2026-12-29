#pragma once
#include "pirate_render_original_object_materialization_cpu.h"
namespace PirateRender
{
struct OriginalObjectScalarsCpu42
{
#include "pirate_render_original_object_scalar_fields.h"
};
inline OriginalObjectMaterializationCpu41 MakeOriginalFreshOrdinaryObjectCpu43(
    const DirectX::XMFLOAT3& position,const DirectX::XMFLOAT3& rotation,const DirectX::XMFLOAT3& scale)
{
    // The exact original Object declarations/initializers, shared with real
    // Object storage. The retained 44B/R16 CreateFreshRenderMesh recipe has no
    // authored surface; its complete ordinary material remains in real vertices.
    OriginalObjectScalarsCpu42 scalar;
    scalar.position=position;scalar.rotation=rotation;scalar.scale=scale;
    return CaptureOriginalObjectMaterializationFromScalarsCpu42(scalar,false,false);
}
inline OriginalObjectMaterializationCpu41 MakeOriginalFreshWorldOverrideObjectCpu79o(const DirectX::XMMATRIX& world)
{
    // Actual fresh rigid body/equipment Object + SetObjectWorldOverride.
    // Explicit rotation and Object.scale remain their real initial values.
    OriginalObjectScalarsCpu42 scalar;
    DirectX::XMStoreFloat4x4(&scalar.worldOverride,world);scalar.useWorldOverride=true;
    DirectX::XMStoreFloat3(&scalar.position,DirectX::XMVector3TransformCoord(DirectX::XMVectorZero(),world));
    return CaptureOriginalObjectMaterializationFromScalarsCpu42(scalar,false,false);
}
} // namespace PirateRender
