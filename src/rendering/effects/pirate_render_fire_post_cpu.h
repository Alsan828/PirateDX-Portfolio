#pragma once

// Original post-fire CPU recipe only. This is NOT a complete-source/selection
// certificate, a GPU-content receipt or permission to draw a partial roster.
// GPU owners still retain targets/descriptors/b0 and record real copies/draws.
#include <DirectXMath.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace PirateRender
{
struct OriginalFireBloomPassCpu
{
    std::uint32_t target=0,sourceTarget=0;
    bool sourceIsFire=false;
    DirectX::XMFLOAT4 combustion{};
};
struct OriginalFirePostPlanCpu
{
    float bloomStrength=0;
    std::int32_t compositePadding=24;
    std::array<OriginalFireBloomPassCpu,7> bloomPasses{};
    std::size_t bloomPassCount=0;
    std::uint32_t wideBloomTarget=1,tightBloomTarget=2;
    DirectX::XMFLOAT4 compositeCombustion{};
};

inline OriginalFirePostPlanCpu BuildOriginalFirePostPlanCpu(bool bloomEnabled,float requestedStrength)
{
    OriginalFirePostPlanCpu result;
    // Keep the original clamp and >0 branch, including its floating-point
    // behavior; do not silently introduce new quality/input fallback policy.
    result.bloomStrength=bloomEnabled ? std::clamp(requestedStrength,0.0f,5.0f) : 0.0f;
    if(result.bloomStrength>0.0f)
    {
        constexpr std::array<float,6> offsets{0.5f,1.5f,3.5f,5.5f,8.5f,12.5f};
        constexpr std::array<std::uint32_t,7> targets{0,1,2,0,1,0,1};
        float supportTexels=1.0f;
        for(float offset:offsets) supportTexels+=std::ceil(offset+0.5f);
        result.compositePadding=std::max<std::int32_t>(result.compositePadding,
            static_cast<std::int32_t>(std::ceil(supportTexels*2.0f))+4);
        result.bloomPassCount=targets.size();
        for(std::size_t pass=0;pass<targets.size();++pass)
        {
            auto& row=result.bloomPasses[pass];
            row.target=targets[pass];row.sourceIsFire=pass==0;
            row.sourceTarget=pass==0 ? 0 : targets[pass-1];
            row.combustion={pass==0 ? 1.0f : 0.0f,
                pass==0 ? 0.0f : offsets[pass-1],0.35f,10.0f};
        }
        result.wideBloomTarget=targets.back();
    }
    result.compositeCombustion={result.bloomStrength,0.0f,0.0f,0.0f};
    return result;
}

// Same full-resolution union and clamp as DrawFireVolumes. The caller must
// already have the whole original selected nonempty list at the real eye;
// this function neither authenticates that list nor applies its quotas.
template<class Rect,class Visible>
inline Rect BuildOriginalFireCompositeScissorCpu(const std::vector<Visible>& visible,
    std::uint32_t width,std::uint32_t height,std::int32_t padding)
{
    Rect result{static_cast<std::int32_t>(width),static_cast<std::int32_t>(height),0,0};
    for(const auto& row:visible)
    {
        result.left=std::min<std::int32_t>(result.left,row.scissor.left*2-padding);
        result.top=std::min<std::int32_t>(result.top,row.scissor.top*2-padding);
        result.right=std::max<std::int32_t>(result.right,row.scissor.right*2+padding);
        result.bottom=std::max<std::int32_t>(result.bottom,row.scissor.bottom*2+padding);
    }
    result.left=std::max<std::int32_t>(0,result.left);
    result.top=std::max<std::int32_t>(0,result.top);
    result.right=std::min<std::int32_t>(width,result.right);
    result.bottom=std::min<std::int32_t>(height,result.bottom);
    return result;
}
} // namespace PirateRender
