#pragma once
#include <DirectXMath.h>
#include <cmath>

// Original opening placement INPUT recipe, not a live pose, clock or Start.
// The original entry applies it; native preparation only preloads its full
// island neighborhood and must still observe the genuine once Start later.
struct OriginalNewVoyageSeaApproachInputs83qCpu
{
    int islandIndex=-1;
    DirectX::XMFLOAT3 shipPosition{};
    float shipYaw=0;
};
template<class OriginalIsland>
OriginalNewVoyageSeaApproachInputs83qCpu OriginalNewVoyageSeaApproachInputs83q(
    int islandIndex,const OriginalIsland& island,bool harborTarget)
{
    const float kOpeningSailDistance = harborTarget?25.0f:185.0f;
    const DirectX::XMFLOAT3 shipPosition = {
        island.position.x,
        0.0f,
        island.position.z - island.radius - kOpeningSailDistance};
    const float towardTownX = island.position.x - shipPosition.x;
    const float towardTownZ = island.position.z - shipPosition.z;
    return {islandIndex,shipPosition,std::atan2(towardTownX, towardTownZ)};
}
