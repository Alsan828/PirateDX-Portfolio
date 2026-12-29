#pragma once
#include "pirate_leviathan_motion.h"
#include <algorithm>
#include <cmath>

// Original additive key poses, using the same local-angle Pose/Key contract as
// locomotion. Only Beam::Prepare advances this cache. Pose planning, terrain
// support and rendering read it without advancing or restarting an action.
namespace PirateColossusTest::BeamMotion
{
using PirateLeviathanMotion::Angles;
using PirateLeviathanMotion::Key;
using PirateLeviathanMotion::Pose;
static_assert(PirateLeviathanMotion::kPartCount==8);

// Body, left/right fin, the three tail joints, head, lower jaw. Radians only:
// no root translation, scale, jaw opening or independent aim direction.
// The head counter-rotates the small torso pitch to keep the mouth steady
// while the neck base, fins and tail visibly take up the firing load.
inline constexpr Pose ChargePose{{
    Angles{ .012f,0,0}, Angles{-.012f, .022f, .050f}, Angles{-.012f,-.022f,-.050f},
    Angles{ .022f,0,0}, Angles{ .018f,0,0}, Angles{-.030f,0,0},
    Angles{-.012f,0,0}, Angles{}
}};
inline constexpr Pose SustainPose{{
    Angles{-.006f,0,0}, Angles{-.022f, .032f, .075f}, Angles{-.022f,-.032f,-.075f},
    Angles{ .012f,0,0}, Angles{ .020f,0,0}, Angles{-.018f,0,0},
    Angles{ .006f,0,0}, Angles{}
}};
inline constexpr Pose SettlePose{{
    Angles{ .004f,0,0}, Angles{ .008f,-.010f,-.018f}, Angles{ .008f, .010f, .018f},
    Angles{-.008f,0,0}, Angles{-.014f,0,0}, Angles{ .018f,0,0},
    Angles{-.004f,0,0}, Angles{}
}};

// The initial recoil is caught by the paired fins, then travels down the
// articulated tail. Zero tangents keep every interval bounded by its keys.
inline constexpr Key RecoilKeys[]{
    {0.0f,{},{}},
    {.075f,Pose{{
        Angles{-.018f,0,0}, Angles{-.008f, .010f, .035f}, Angles{-.008f,-.010f,-.035f},
        Angles{ .006f,0,0}, Angles{}, Angles{}, Angles{ .017f,0,0}, Angles{}
    }},{}},
    {.18f,Pose{{
        Angles{-.006f,0,0}, Angles{ .003f, .005f, .018f}, Angles{ .003f,-.005f,-.018f},
        Angles{ .035f,0,0}, Angles{ .022f,0,0}, Angles{ .010f,0,0},
        Angles{ .006f,0,0}, Angles{}
    }},{}},
    {.34f,Pose{{
        Angles{ .003f,0,0}, Angles{ .004f,-.003f,-.008f}, Angles{ .004f, .003f, .008f},
        Angles{ .012f,0,0}, Angles{ .035f,0,0}, Angles{ .045f,0,0},
        Angles{-.003f,0,0}, Angles{}
    }},{}},
    {.55f,{},{}}
};
inline constexpr float RecoverySeconds=.65f;
inline Pose current{};

inline float Ease(float value)
{
    const float t=std::clamp(value,0.0f,1.0f);
    return t*t*(3.0f-2.0f*t);
}
inline Pose Recoil(float seconds)
{
    if(seconds<=0 || seconds>=RecoilKeys[std::size(RecoilKeys)-1].time)return {};
    std::size_t segment=1;
    while(segment+1<std::size(RecoilKeys) && seconds>RecoilKeys[segment].time)++segment;
    const auto& a=RecoilKeys[segment-1];const auto& b=RecoilKeys[segment];
    return PirateLeviathanMotion::Mix(a.pose,b.pose,Ease((seconds-a.time)/(b.time-a.time)));
}
inline void Reset(){current={};}
inline const Pose& Read(){return current;}

inline void Advance(float dt,bool charging,bool firing,bool recovering,float elapsed,float charge)
{
    if(!std::isfinite(dt)||dt<=0 || !std::isfinite(elapsed)||!std::isfinite(charge))return;
    dt=std::min(dt,.1f);
    elapsed=std::max(0.0f,elapsed);charge=std::clamp(charge,0.0f,1.0f);
    Pose target;
    if(charging)
        PirateLeviathanMotion::Add(target,ChargePose,charge);
    else if(firing)
    {
        const float brace=Ease(elapsed/.20f);
        const float effort=.35f+.65f*charge;
        PirateLeviathanMotion::Add(target,ChargePose,charge*(1-brace));
        PirateLeviathanMotion::Add(target,SustainPose,effort*brace);
        PirateLeviathanMotion::Add(target,Recoil(elapsed),effort);
    }
    else if(recovering)
    {
        const float progress=std::clamp(elapsed/RecoverySeconds,0.0f,1.0f);
        const float effort=.35f+.65f*charge;
        PirateLeviathanMotion::Add(target,SustainPose,effort*(1-Ease(progress)));
        // A small counter-motion releases the tail/fin brace before neutral.
        PirateLeviathanMotion::Add(target,SettlePose,effort*4*progress*(1-progress));
    }
    // Interrupted charge/recovery blends from the previous simulation angles;
    // stage changes do not reset a joint, and held buttons own no extra clock.
    const float response=1-std::exp(-(firing?18.0f:charging?8.0f:10.0f)*dt);
    current=PirateLeviathanMotion::Mix(current,target,response);
    if(!charging&&!firing&&!recovering)
    {
        // Ordinary idle is exactly neutral after the release has settled.
        for(auto& part:current.parts)
        {
            if(std::abs(part.pitch)<1.e-5f)part.pitch=0;
            if(std::abs(part.yaw)<1.e-5f)part.yaw=0;
            if(std::abs(part.roll)<1.e-5f)part.roll=0;
        }
    }
}
} // namespace PirateColossusTest::BeamMotion
