#pragma once
#include "gameplay/creatures/colossus/pirate_colossus_damage.h"
#include "pirate_leviathan_beam_water_chain.h"

#include <algorithm>
#include <cmath>
#include <limits>

// Pure damage budget for one accepted pulse: its captured rows contain one,
// three or six equal contacts. Target selection, occlusion and
// once-per-stage consumption belong to the simulation, never this helper.
namespace PirateLeviathanBeamDamage
{
inline constexpr unsigned kMaxPointCount=PirateLeviathanBeamWaterChain::kMaxPointCount;
inline constexpr int kStageDamage=18;
inline constexpr int DirectDamageForRows(unsigned rows) noexcept
{
    return PirateColossusDamage::ScaleDamage(static_cast<std::int64_t>(kStageDamage)*
        PirateLeviathanBeamWaterChain::PointCount(rows));
}
inline constexpr float kFullDamageRadiusFraction=.20f;

inline float Falloff(float distanceToHull,float blastRadius) noexcept
{
    if(!std::isfinite(distanceToHull)||distanceToHull<0 ||
        !std::isfinite(blastRadius)||blastRadius<=0 || distanceToHull>=blastRadius)return 0;
    if(distanceToHull<=blastRadius*kFullDamageRadiusFraction)return 1;
    const float t=std::clamp((distanceToHull/blastRadius-kFullDamageRadiusFraction)/
        (1-kFullDamageRadiusFraction),0.0f,1.0f);
    return std::clamp(1-t*t*(3-2*t),0.0f,1.0f);
}

inline int WaterDamage(float distanceToHull,float blastRadius) noexcept
{
    const float damage=static_cast<float>(kStageDamage)*Falloff(distanceToHull,blastRadius);
    // Allow weak outer contacts to round to zero. A minimum-one clamp would
    // create a damaging fringe after the continuous footprint has faded out.
    return PirateColossusDamage::ScaleDamage(
        std::clamp(static_cast<int>(std::floor(damage+.5f)),0,kStageDamage));
}

// The caller transforms the water contact into the target's actual local XZ
// frame. These are outer hull half dimensions; a zero corner radius is an
// ordinary rectangle. The returned distance is zero on or inside the hull,
// so a large ship can take a nearby blast without its centre being in range.
inline float DistanceToRoundedHull(float localX,float localZ,float halfWidth,
    float halfLength,float cornerRadius=0) noexcept
{
    if(!std::isfinite(localX)||!std::isfinite(localZ)||
        !std::isfinite(halfWidth)||halfWidth<=0 ||
        !std::isfinite(halfLength)||halfLength<=0 ||
        !std::isfinite(cornerRadius)||cornerRadius<0)
        return std::numeric_limits<float>::infinity();
    const float radius=std::min(cornerRadius,std::min(halfWidth,halfLength));
    const float x=std::max(std::abs(localX)-(halfWidth-radius),0.0f);
    const float z=std::max(std::abs(localZ)-(halfLength-radius),0.0f);
    return std::max(0.0f,std::hypot(x,z)-radius);
}
} // namespace PirateLeviathanBeamDamage
