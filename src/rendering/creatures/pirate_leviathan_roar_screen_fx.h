#pragma once

#include "rendering/animation/pirate_leviathan_roar_motion.h"
#include <algorithm>
#include <cmath>

// Presentation-only response to the accepted entrance clock. No accumulated
// offsets, wall-clock timers, model motion, support or gameplay aim are owned here.
namespace PirateColossusTest::RoarScreenFx
{
inline constexpr float ShakeStrength=1.0f;

struct Frame
{
    float fovDegrees=0,yawRadians=0,pitchRadians=0;
    float flashAlpha=0,edgeAlpha=0;
};

inline float Ease(float begin,float end,float seconds)
{
    const float t=std::clamp((seconds-begin)/(end-begin),0.0f,1.0f);
    return t*t*(3.0f-2.0f*t);
}

inline Frame Sample(float seconds)
{
    Frame frame;
    if(!std::isfinite(seconds) || seconds<0 || seconds>=RoarMotion::Duration)return frame;
    const float voice=seconds-RoarMotion::VoiceStart;
    const float inhale=Ease(.60f,RoarMotion::VoiceStart,seconds)*
        (1-Ease(RoarMotion::VoiceStart,RoarMotion::VoiceStart+.18f,seconds));
    const float burst=Ease(0,.045f,voice)*(1-Ease(.055f,.38f,voice));
    const float held=Ease(0,.18f,voice)*
        (1-Ease(RoarMotion::VoiceEnd-.22f,RoarMotion::VoiceEnd+.18f,seconds));
    const float shock=Ease(0,.035f,voice)*(1-Ease(.10f,.58f,voice));
    const float shake=Ease(0,.08f,voice)*
        (1-Ease(RoarMotion::VoiceEnd-.10f,RoarMotion::VoiceEnd+.38f,seconds))*
        (1-.42f*Ease(.18f,RoarMotion::VoiceEnd-RoarMotion::VoiceStart,voice));

    // Keep the existing pressure flash/FOV. The camera gets a heavier opening
    // kick, uneven 4-7 Hz body tremors and a little fast throat vibration.
    // Every offset comes from the accepted roar clock, after the camera seed:
    // no accumulated shake, extra timer, gameplay aim or world-space translation.
    frame.fovDegrees=-1.4f*inhale+2.8f*burst+1.15f*held;
    frame.yawRadians=ShakeStrength*(.012f*shock*std::sin(voice*23.0f)+
        .0065f*shake*(.72f*std::sin(voice*24.0f)+.28f*std::sin(voice*37.0f))+
        .0018f*shake*std::sin(voice*79.0f));
    frame.pitchRadians=ShakeStrength*(-.021f*shock+.012f*shock*std::sin(voice*27.0f)+
        .0080f*shake*(.70f*std::sin(voice*28.0f)+.30f*std::sin(voice*43.0f))+
        .0018f*shake*std::sin(voice*97.0f));
    frame.flashAlpha=.022f*burst;
    frame.edgeAlpha=.10f*inhale+.065f*held;
    return frame;
}
} // namespace PirateColossusTest::RoarScreenFx
