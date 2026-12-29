#pragma once

// Original stage-4 home-port market position only. Source admission, mesh
// factory identity, full object lists and GPU/Frame readiness stay with owners.
#include <DirectXMath.h>

namespace PirateRender
{
inline DirectX::XMFLOAT3 BuildWorldIslandHomePortMarketPositionOriginalCpu(
    const DirectX::XMFLOAT3& islandPosition,float plazaX,float plazaZ,
    float localHeight)
{
    return {islandPosition.x+plazaX,localHeight+0.025f,islandPosition.z+plazaZ};
}
}
