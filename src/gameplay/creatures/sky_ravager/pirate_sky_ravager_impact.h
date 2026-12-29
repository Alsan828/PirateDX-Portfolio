#pragma once
#include <algorithm>
#include <cmath>
#include <DirectXMath.h>

// A local impact clock, advanced once per eligible gameplay frame. The caller
// subtracts the returned stop time from its simulation budget; this module
// never changes a global time scale or advances from a rendering function.
namespace PirateSkyRavager::Impact
{
inline constexpr float MaxFrameStep=.10f;
inline constexpr float MaxDisplacement=.35f;
inline float stopRemaining=0;
inline float age=0;
inline float duration=0;
inline float strength=0;

inline void Reset()
{stopRemaining=age=duration=strength=0;}

inline void Trigger(float multiplier)
{
    const float weight=std::isfinite(multiplier)?
        std::clamp((multiplier-1.0f)/1.4f,0.0f,1.0f):0.0f;
    stopRemaining=.065f+.025f*weight;
    duration=.24f+.04f*weight;
    strength=.72f+.28f*weight;
    age=0;
}

inline bool Stopped() {return stopRemaining>0;}

// Returns paused real seconds, including a partial final frame. Unconsumed
// stop time survives to the next frame. The shake clock keeps moving while
// movement is stopped, so the impact remains readable during the freeze.
inline float AdvanceFrame(float frameDt)
{
    if(!std::isfinite(frameDt)||frameDt<=0)return 0;
    const float step=std::min(frameDt,MaxFrameStep);
    const float paused=std::min(step,stopRemaining);
    stopRemaining=std::max(0.0f,stopRemaining-paused);
    if(duration>0) {
        age=std::min(duration,age+step);
        if(age>=duration)Reset();
    }
    return paused;
}

inline float Ease(float value)
{
    const float t=std::clamp(value,0.0f,1.0f);
    return t*t*(3.0f-2.0f*t);
}

// Pure local displacement: x is right, y is up, z is forward. There is no
// integration or accumulated camera offset. Both lifetime boundaries are
// exactly zero, including repeated draws and cancellation via Reset().
inline DirectX::XMFLOAT3 Sample()
{
    if(duration<=0||age<=0||age>=duration||strength<=0)return {};
    const float life=age/duration;
    const float envelope=Ease(age/.018f)*(1.0f-life)*(1.0f-life);
    const float waveA=DirectX::XM_2PI*18.0f*age;
    const float waveB=DirectX::XM_2PI*29.0f*age;
    const float pulseTime=std::clamp(age/.085f,0.0f,1.0f);
    // A single smooth shove has zero velocity at its two boundaries; the
    // two fixed frequencies add a small, rapidly damped recoil around it.
    const float impulse=16.0f*pulseTime*pulseTime*(1.0f-pulseTime)*(1.0f-pulseTime);
    DirectX::XMFLOAT3 offset{
        envelope*(.45f*std::sin(waveA)+.20f*std::sin(waveB)),
        .78f*impulse+envelope*(.22f*std::sin(waveA+.65f)+.18f*std::sin(waveB+1.75f)),
        -.26f*impulse};
    const float length=std::sqrt(offset.x*offset.x+offset.y*offset.y+offset.z*offset.z);
    const float scale=MaxDisplacement*strength/std::max(1.0f,length);
    offset.x*=scale;offset.y*=scale;offset.z*=scale;
    return offset;
}

inline DirectX::XMFLOAT3 CameraOffset(float heading)
{
    if(!std::isfinite(heading))return {};
    const auto local=Sample();
    const float s=std::sin(heading),c=std::cos(heading);
    // The flight controller's forward is (sin heading, 0, cos heading).
    return {c*local.x+s*local.z,local.y,-s*local.x+c*local.z};
}
}
