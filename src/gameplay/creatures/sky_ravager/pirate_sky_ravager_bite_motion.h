#pragma once
#include <algorithm>
#include <cmath>

namespace PirateSkyRavager::BiteMotion
{
inline constexpr float Windup=.18f;
inline constexpr float ActiveBegin=Windup;
inline constexpr float ActiveEnd=.36f;
inline constexpr float Duration=.80f;
struct Pose {float jaw=0,reach=0,coil=0,snap=0;};

inline float Ease(float value)
{
    const float t=std::clamp(value,0.0f,1.0f);
    return t*t*t*(t*(t*6-15)+10);
}
inline float Rise(float time,float begin,float end)
{return Ease((time-begin)/(end-begin));}

// Pure sampling: simulation owns elapsed time, interruption and hit windows.
// Every join has zero first derivative, including the final neutral pose.
inline Pose Sample(float elapsed,bool attacking)
{
    if(!attacking || !std::isfinite(elapsed) || elapsed<0 || elapsed>=Duration)return {};
    Pose result;
    result.jaw=Rise(elapsed,0,Windup)*(1-Rise(elapsed,.20f,.32f));
    result.reach=Rise(elapsed,ActiveBegin,.30f)*(1-Rise(elapsed,.38f,Duration));
    result.coil=Rise(elapsed,0,.12f)*(1-Rise(elapsed,.12f,ActiveEnd));
    result.snap=Rise(elapsed,.20f,.28f)*(1-Rise(elapsed,.28f,ActiveEnd));
    return result;
}
}
