#pragma once

#include <DirectXMath.h>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include "pirate_render_handles.h"

namespace PirateRender
{
// Shared CPU/HLSL payload. Matrices are already transposed for the existing
// shader convention. DirectXMath is CPU math; this header owns no graphics API
// resources. Preserve the legacy 608-byte prefix; current mesh shaders append
// active precipitation and visual rain controls; older effect/shadow shaders
// read only the prefix.
struct MeshConstants
{
    DirectX::XMMATRIX world;
    DirectX::XMMATRIX view;
    DirectX::XMMATRIX projection;
    DirectX::XMMATRIX lightViewProjection;
    DirectX::XMFLOAT4 cameraPositionTime;
    DirectX::XMFLOAT4 fogColor;
    DirectX::XMFLOAT4 fogParams;
    DirectX::XMFLOAT4 volumeFogParams;
    DirectX::XMFLOAT4 fogSunDirection;
    DirectX::XMFLOAT4 fogSunColorIntensity;
    DirectX::XMFLOAT4 fogAmbientColor;
    DirectX::XMFLOAT4 fogNoiseParams;
    DirectX::XMFLOAT4 fogShadowParams;
    DirectX::XMFLOAT4 fogPhysicalParams;
    DirectX::XMFLOAT4 localLightPositionRadius;
    DirectX::XMFLOAT4 localLightColorIntensity;
    DirectX::XMFLOAT4 localLightParams;
    DirectX::XMFLOAT4 sceneLightDirection;
    DirectX::XMFLOAT4 sceneLightColorIntensity;
    DirectX::XMFLOAT4 sceneLightingParams;
    DirectX::XMFLOAT4 sceneMaterialParams;
    DirectX::XMFLOAT4 sceneCloudShadowParams;
    DirectX::XMFLOAT4 sceneWindParams;
    DirectX::XMFLOAT4 sailAnimParams;
    DirectX::XMFLOAT4 grassInteractionParams;
    DirectX::XMFLOAT4 weatherResolveParams;
    DirectX::XMFLOAT4 rainSurfaceParams;
    DirectX::XMFLOAT4 rainDetailParams;
    DirectX::XMFLOAT4 rainMotionParams;
};

static_assert(std::is_standard_layout_v<MeshConstants>);
static_assert(std::is_trivially_copyable_v<MeshConstants>);
static_assert(sizeof(MeshConstants) == 656u);
static_assert(alignof(MeshConstants) == 16u);
static_assert(offsetof(MeshConstants, world) == 0u);
static_assert(offsetof(MeshConstants, view) == 64u);
static_assert(offsetof(MeshConstants, projection) == 128u);
static_assert(offsetof(MeshConstants, lightViewProjection) == 192u);
static_assert(offsetof(MeshConstants, cameraPositionTime) == 256u);
static_assert(offsetof(MeshConstants, fogColor) == 272u);
static_assert(offsetof(MeshConstants, fogParams) == 288u);
static_assert(offsetof(MeshConstants, volumeFogParams) == 304u);
static_assert(offsetof(MeshConstants, fogSunDirection) == 320u);
static_assert(offsetof(MeshConstants, fogSunColorIntensity) == 336u);
static_assert(offsetof(MeshConstants, fogAmbientColor) == 352u);
static_assert(offsetof(MeshConstants, fogNoiseParams) == 368u);
static_assert(offsetof(MeshConstants, fogShadowParams) == 384u);
static_assert(offsetof(MeshConstants, fogPhysicalParams) == 400u);
static_assert(offsetof(MeshConstants, localLightPositionRadius) == 416u);
static_assert(offsetof(MeshConstants, localLightColorIntensity) == 432u);
static_assert(offsetof(MeshConstants, localLightParams) == 448u);
static_assert(offsetof(MeshConstants, sceneLightDirection) == 464u);
static_assert(offsetof(MeshConstants, sceneLightColorIntensity) == 480u);
static_assert(offsetof(MeshConstants, sceneLightingParams) == 496u);
static_assert(offsetof(MeshConstants, sceneMaterialParams) == 512u);
static_assert(offsetof(MeshConstants, sceneCloudShadowParams) == 528u);
static_assert(offsetof(MeshConstants, sceneWindParams) == 544u);
static_assert(offsetof(MeshConstants, sailAnimParams) == 560u);
static_assert(offsetof(MeshConstants, grassInteractionParams) == 576u);
static_assert(offsetof(MeshConstants, weatherResolveParams) == 592u);
static_assert(offsetof(MeshConstants, rainSurfaceParams) == 608u);
static_assert(offsetof(MeshConstants, rainDetailParams) == 624u);
static_assert(offsetof(MeshConstants, rainMotionParams) == 640u);

// Immediate draw values. HUD can name geometry via a backend-local handle;
// unported draws still use the legacy bridge. This does not own a mesh lease
// or a full frame/pass snapshot, and is not safe for deferred/threaded use.
struct MeshDrawPacket
{
    MeshConstants constants{};
    MeshHandle mesh;
    std::uint32_t indexCount = 0;
    bool sceneLit = true;
};
}
