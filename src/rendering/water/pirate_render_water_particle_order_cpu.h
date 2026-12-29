#pragma once

// Original DrawWaterInteractionParticles collection and stable order only.
// Eligibility precedes visibility: offscreen originals remain depth consumers.
#include <algorithm>
#include <utility>
#include <vector>
#include <DirectXMath.h>

namespace PirateRender
{
template<class Original,class IsWater,class Visible,class Position>
inline void CollectOriginalWaterParticleOrderCpu(const std::vector<Original>& originals,
    IsWater&& isWater,Visible&& visible,Position&& position,const DirectX::XMMATRIX& view,
    std::vector<std::pair<float,const Original*>>& ordered,bool& hasWaterDepthConsumers)
{
    ordered.clear();hasWaterDepthConsumers=false;
    for(const Original& object:originals) {
        if(!isWater(object))continue;
        hasWaterDepthConsumers=true;
        if(!visible(object))continue;
        const auto originalPosition=position(object);
        const auto center=DirectX::XMVector3TransformCoord(DirectX::XMLoadFloat3(&originalPosition),view);
        ordered.emplace_back(DirectX::XMVectorGetZ(center),&object);
    }
}
template<class Ordered>
inline void SortOriginalWaterParticleOrderCpu(Ordered& ordered,bool enabled)
{
    if(enabled)std::stable_sort(ordered.begin(),ordered.end(),
        [](const auto& a,const auto& b){return a.first>b.first;});
}
} // namespace PirateRender
