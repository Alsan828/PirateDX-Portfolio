#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace PirateSkyRavager::TailMotion
{
inline constexpr float Windup=.23f;
inline constexpr float ActiveBegin=Windup;
inline constexpr float ActiveEnd=.76f;
inline constexpr float Duration=1.20f;
inline constexpr float Counterturn=40.0f/180.0f;
struct Pose
{
    // Control applies side * pi * turn to the heading captured at Begin.
    // The negative preparation is a real counterturn, not a camera effect.
    float turn=0,weight=0,bank=0,side=1;
    // Yaw/roll are already signed by side. All channels are cumulative
    // ABSOLUTE spine attitudes relative to the body, not local angles to sum
    // again when the model composes its exact parent-relative bind pivots.
    std::array<float,5> spineYaw{},spinePitch{},spineRoll{};
};
inline float Ease(float value)
{
    const float t=std::clamp(value,0.0f,1.0f);
    return t*t*t*(t*(t*6-15)+10);
}
inline float Rise(float time,float begin,float end)
{return Ease((time-begin)/(end-begin));}

// Pure sampling. Simulation owns time, interruption, the hit window and the
// final heading. Every curve joins with zero first derivative. Sampling the
// completed attack retains turn=1 so its last simulation step can commit 180.
inline Pose Sample(float elapsed,bool attacking,float side=1.0f)
{
    if(!attacking||!std::isfinite(elapsed)||elapsed<0)return {};
    const float t=std::min(elapsed,Duration);
    side=std::isfinite(side)&&side<0?-1.0f:1.0f;
    Pose result;
    result.side=side;
    // Release the torso early, then let its angular momentum ease out while
    // the delayed tail is still uncoiling. The warped quintic stays C2 at
    // both ends and retains the original 180-degree heading/active window.
    const float releasePhase=std::clamp((t-Windup)/(ActiveEnd-Windup),0.0f,1.0f);
    const float fastRelease=Ease(releasePhase*(2-releasePhase));
    result.turn=t<=Windup?-Counterturn*Rise(t,0,Windup):
        -Counterturn+(1+Counterturn)*fastRelease;
    if(t>=ActiveEnd)result.turn=1.0f;
    result.weight=Rise(t,0,.14f)*(1-Rise(t,.80f,Duration));
    result.bank=side*(.15f*Rise(t,0,.18f)*(1-Rise(t,.20f,.36f))-
        .24f*Rise(t,.20f,.36f)*(1-Rise(t,.54f,.84f))+
        .045f*Rise(t,.62f,.84f)*(1-Rise(t,.88f,Duration)));
    float yaw=0,pitch=0,roll=0;
    for(std::size_t joint=0;joint<result.spineYaw.size();++joint)
    {
        const float link=float(joint);
        const float loaded=Rise(t,.010f*link,.18f+.008f*link);
        const float release=Rise(t,.20f+.045f*link,.35f+.045f*link);
        const float followThrough=Rise(t,.45f+.045f*link,.70f+.045f*link);
        const float recover=Rise(t,.84f+.025f*link,1.15f+.008f*link);
        const float coil=loaded*(1-release);
        const float whip=release*(1-followThrough);
        const float recoil=followThrough*(1-recover);
        // These LOCAL contributions are summed exactly once. Release arrives
        // 45 ms later at each link: the front reverses while the rear remains
        // loaded, making an S bend instead of turning one curved rigid rod.
        // Coil/whip are <= .257 rad; recoil <= .083 rad and starts only after
        // that link has fully released. Small lift/twist give the whip depth;
        // the model still bounds the final complete 3D joint to .30 rad.
        yaw+=side*(-(.225f+.008f*link)*coil+(.245f+.003f*link)*whip-
            (.055f+.007f*link)*recoil);
        pitch+=.018f*coil-.024f*whip+.012f*recoil;
        roll+=side*(-.014f*coil+.025f*whip-.010f*recoil);
        result.spineYaw[joint]=yaw;
        result.spinePitch[joint]=pitch;
        result.spineRoll[joint]=roll;
    }
    return result;
}
}
