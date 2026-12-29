#pragma once

#include "pirate_render_mesh_packet.h"

namespace PirateRender
{
// Values owned by one scene/pass invocation, not references to live globals.
// Common matrices are already transposed. This captures b0 inputs only; light
// buffers, textures, geometry lifetime and the rest of the frame remain separate.
struct MeshFrameInputs
{
    MeshConstants common{};
    DirectX::XMFLOAT4 unlitCloudShadowParams{};
};

// The scene adapter resolves gameplay-dependent effects, audits and material
// selection before constructing this value. World is in CPU matrix convention.
struct MeshObjectInputs
{
    DirectX::XMMATRIX world{};
    DirectX::XMFLOAT4 volumeFogParams{};
    DirectX::XMFLOAT4 sailAnimParams{};
    DirectX::XMFLOAT4 grassInteractionParams{};
    float sailFill = 0.0f;
    float materialSelector = 0.0f;
};
static_assert(std::is_trivially_copyable_v<MeshFrameInputs>);
static_assert(std::is_trivially_copyable_v<MeshObjectInputs>);

// Pure constant construction: no Object, global state, device or callbacks.
// No queue, resource ownership or asynchronous execution is implied.
inline MeshDrawPacket BuildMeshDrawPacket(const MeshFrameInputs& frame,
    const MeshObjectInputs& object, std::uint32_t indexCount, bool sceneLit = true)
{
    MeshDrawPacket packet{};
    packet.indexCount = indexCount;
    packet.sceneLit = sceneLit;
    auto& cb = packet.constants;
    cb = frame.common;
    cb.world = DirectX::XMMatrixTranspose(object.world);
    cb.volumeFogParams = object.volumeFogParams;
    if (!sceneLit)
    {
        cb.sceneLightingParams = {};
        cb.sceneMaterialParams = {};
        cb.rainSurfaceParams = {};
        cb.rainDetailParams = {};
        cb.rainMotionParams = {};
        cb.sceneCloudShadowParams = frame.unlitCloudShadowParams;
    }
    cb.sceneMaterialParams.w = object.materialSelector;
    cb.sceneWindParams.w = object.sailFill;
    cb.sailAnimParams = object.sailAnimParams;
    cb.grassInteractionParams = object.grassInteractionParams;
    return packet;
}
}
