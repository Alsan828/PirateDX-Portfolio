#pragma once
#include <DirectXMath.h>

namespace PirateRender
{
// Ordinary main color is unclipped. Reflection/underside passes supply their
// own actual signed plane; neither may reuse this main-view policy.
inline DirectX::XMFLOAT2 OrdinaryMainMeshWaterClipCpu() noexcept {return {0.0f,0.0f};}

struct MeshWindWeatherInputsCpu
{
    DirectX::XMFLOAT4 sceneWindParams{},weatherResolveParams{};
};

inline MeshWindWeatherInputsCpu ResolveMeshWindWeatherInputsCpu(
    float strength,float gust,float turbulence,float cloudMassDry,float cloudMassMoist,
    const DirectX::XMFLOAT2& waterClip) noexcept
{
    return {{strength,gust,turbulence,0.0f},{cloudMassDry,cloudMassMoist,waterClip.x,waterClip.y}};
}
} // namespace PirateRender
