#pragma once

#include <DirectXMath.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

// Pure follow-up footprint plan for ONE already committed water contact.
// The caller captures that contact, owns the clock/consumption and validates
// water and intervening solids. This helper cannot read the live head, emit
// an explosion, inflict damage or advance any shared simulation history.
namespace PirateLeviathanBeamWaterChain
{
using Point2=DirectX::XMFLOAT2;
using Point=DirectX::XMFLOAT3;
inline constexpr unsigned kMaxRows=3,kMaxFollowupCount=5,kMaxPointCount=6;
inline constexpr float kMaxRadius=64.0f;

inline unsigned RowsForProgress(float progress) noexcept
{
    if(!std::isfinite(progress))return 1;
    if(progress>=1.0f-1.e-4f)return 3;
    return progress>=.50f?2u:1u;
}
inline constexpr unsigned PointCount(unsigned rows) noexcept
{
    rows=std::clamp(rows,1u,kMaxRows);
    return rows*(rows+1u)/2u;
}
static_assert(PointCount(kMaxRows)==kMaxPointCount&&kMaxFollowupCount+1==kMaxPointCount);

struct Stage
{
    Point2 offset{}; // XZ metres from the immutable first water contact.
    float delay=0,along=0,lateral=0,radius=0,pressure=0;
    std::uint32_t seed=1;
    std::uint8_t row=1; // Zero-based row: the already committed first hit is row 0.
    std::int8_t parent=-1; // -1 is the immutable first hit; others index stages.
};
struct Plan
{
    bool valid=false;
    unsigned count=0;
    Point2 heading{0,1};
    float yaw=0,firstRadius=0,duration=0;
    std::array<Stage,kMaxFollowupCount> stages{};
};

inline std::uint32_t Mix(std::uint32_t seed,unsigned stage,std::uint32_t channel) noexcept
{
    std::uint32_t bits=seed^((stage+1u)*0x9e3779b9u)^(channel*0x85ebca6bu);
    bits^=bits>>16u;bits*=0x7feb352du;
    bits^=bits>>15u;bits*=0x846ca68bu;
    bits^=bits>>16u;
    return bits;
}
inline float Noise(std::uint32_t seed,unsigned stage,std::uint32_t channel) noexcept
{return float(Mix(seed,stage,channel)&0xffffffu)/16777215.0f;}

inline Plan Make(float firstRadius,const Point& incoming,std::uint32_t seed,unsigned rows) noexcept
{
    Plan result;
    rows=std::clamp(rows,1u,kMaxRows);
    if(rows==1)return result; // The first hit already is the entire small shot.
    if(!std::isfinite(firstRadius)||firstRadius<.05f||firstRadius>=kMaxRadius||
        !std::isfinite(incoming.x)||!std::isfinite(incoming.y)||!std::isfinite(incoming.z))return result;
    const float planar=std::hypot(incoming.x,incoming.z);
    // A near-vertical contact has no stable surface propagation direction.
    // Do not invent a camera/body heading or stretch a tiny vector into one.
    if(!std::isfinite(planar)||planar<1.e-4f)return result;
    result.heading={incoming.x/planar,incoming.z/planar};
    const Point2 right{result.heading.y,-result.heading.x};
    result.yaw=std::atan2(result.heading.x,result.heading.y);
    result.firstRadius=firstRadius;
    constexpr float delays[kMaxRows-1]={.16f,.32f};
    constexpr float growth[kMaxRows-1]={1.46f,2.06f};
    constexpr float pressures[kMaxRows-1]={1.24f,1.52f};
    const float finalRadius=std::min(firstRadius*growth[kMaxRows-2],kMaxRadius);
    float previousRadius=firstRadius,along=0;
    unsigned index=0;
    for(unsigned row=1;row<rows;++row) {
        // Remap growth into the available radius budget, rather than
        // clamping both later rows to the same size for a charged shot.
        const float progress=(growth[row-1]-1.0f)/(growth[kMaxRows-2]-1.0f);
        const float radius=firstRadius+(finalRadius-firstRadius)*progress;
        along+=(previousRadius+radius)*.62f;
        // One row shares its complete forward distance and delay. Separate
        // parent links avoid inventing a left/right zigzag propagation path.
        for(unsigned lane=0;lane<=row;++lane,++index) {
            auto& stage=result.stages[index];
            stage.row=static_cast<std::uint8_t>(row);
            stage.parent=static_cast<std::int8_t>(row==1?-1:lane==0?0:lane==1?-1:1);
            stage.radius=radius;stage.delay=delays[row-1];stage.along=along;
            stage.lateral=(float(lane)-float(row)*.5f)*radius*1.25f;
            stage.offset={result.heading.x*along+right.x*stage.lateral,
                result.heading.y*along+right.y*stage.lateral};
            stage.pressure=pressures[row-1];stage.seed=Mix(seed,index,303);
            if(stage.seed==0)stage.seed=1;
        }
        previousRadius=radius;
    }
    result.count=index;
    result.duration=delays[rows-2];
    result.valid=true;
    return result;
}
} // namespace PirateLeviathanBeamWaterChain
