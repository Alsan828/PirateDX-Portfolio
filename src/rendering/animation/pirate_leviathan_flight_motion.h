#pragma once
#include "pirate_leviathan_motion.h"
#include <algorithm>
#include <cmath>
#include <cstddef>

// Original additive flight poses for the existing eight articulated parts.
// This file owns no clock, root displacement, input, water event or aim state.
// A rejected support candidate may sample it again without advancing anything.
namespace PirateColossusTest::FlightMotion
{
using PirateLeviathanMotion::Angles;
using PirateLeviathanMotion::Pose;
static_assert(PirateLeviathanMotion::kPartCount==8);

inline constexpr float PreparationSeconds=.60f;
inline constexpr float LaunchSeconds=1.65f;
inline constexpr float RecoverySeconds=4.0f;

// Part order: body, left fin, right fin, tail root, tail tip, tail fluke,
// head, lower jaw. Positive torso pitch lowers the nose; negative left-fin
// roll raises that fin. Jaw stays neutral so these actions do not open the
// mouth or compete with beam charging.
struct FlightKey { float seconds; Pose pose; };

// Released Space: fins fold back. Held Space blends to the spread below.
inline constexpr Pose FoldedPose{{
    Angles{ .018f,0,0}, Angles{ .030f,-.060f, .170f}, Angles{ .030f, .060f,-.170f},
    Angles{ .016f,0,0}, Angles{ .020f,0,0}, Angles{ .024f,0,0},
    Angles{-.008f,0,0}, Angles{}
}};

inline constexpr Pose GlidePose{{
    Angles{-.008f,0,0}, Angles{-.012f, .040f,-.340f}, Angles{-.012f,-.040f, .340f},
    Angles{ .008f,0,0}, Angles{ .012f,0,0}, Angles{ .018f,0,0},
    Angles{ .008f,0,0}, Angles{}
}};

// The torso/tail lean into descent while held-space fins retain their span.
// Actual downward motion drives this pose, not elapsed airtime.
inline constexpr Pose DescentPose{{
    Angles{ .035f,0,0}, Angles{ .015f,0,0}, Angles{ .015f,0,0},
    Angles{ .022f,0,0}, Angles{ .030f,0,0}, Angles{ .042f,0,0},
    Angles{-.028f,0,0}, Angles{}
}};

// A short visible preload followed by one strong fin/tail downstroke. The
// stroke travels from tail root to fluke before the fins open into the glide.
// These keys are offsets over GlidePose; both ends are exactly neutral.
inline constexpr FlightKey LaunchKeys[]{
    {0.0f,{}},
    {.30f,Pose{{
        Angles{ .045f,0,0}, Angles{ .035f,-.018f,-.110f}, Angles{ .035f, .018f, .110f},
        Angles{ .045f,0,0}, Angles{ .025f,0,0}, Angles{ .010f,0,0},
        Angles{-.025f,0,0}, Angles{}
    }}},
    {PreparationSeconds,Pose{{
        Angles{-.055f,0,0}, Angles{-.045f, .020f, .300f}, Angles{-.045f,-.020f,-.300f},
        Angles{-.105f,0,0}, Angles{-.055f,0,0}, Angles{ .015f,0,0},
        Angles{ .030f,0,0}, Angles{}
    }}},
    {.78f,Pose{{
        Angles{-.075f,0,0}, Angles{-.038f, .014f, .200f}, Angles{-.038f,-.014f,-.200f},
        Angles{-.065f,0,0}, Angles{-.120f,0,0}, Angles{-.075f,0,0},
        Angles{ .042f,0,0}, Angles{}
    }}},
    {1.02f,Pose{{
        Angles{-.045f,0,0}, Angles{-.015f, .010f,-.075f}, Angles{-.015f,-.010f, .075f},
        Angles{-.018f,0,0}, Angles{-.065f,0,0}, Angles{-.135f,0,0},
        Angles{ .024f,0,0}, Angles{}
    }}},
    {1.32f,Pose{{
        Angles{-.015f,0,0}, Angles{ .006f, .004f,-.040f}, Angles{ .006f,-.004f, .040f},
        Angles{ .015f,0,0}, Angles{ .010f,0,0}, Angles{-.045f,0,0},
        Angles{ .008f,0,0}, Angles{}
    }}},
    {LaunchSeconds,{}}
};

// The root continues below its floating height after contact. The chest
// reacts first, then the fins and tail take the load in sequence. Tail-root,
// tip and fluke peaks deliberately arrive at .16, .32 and .54 seconds.
// Around .78 seconds the fins catch the water at the deepest point; a slow
// counterstroke accompanies refloating, then relaxes through the final
// tail follow-through near 3.1 seconds. There is only one settling cycle.
inline constexpr FlightKey LandingKeys[]{
    {0.0f,{}},
    {.16f,Pose{{
        Angles{ .075f,0,0}, Angles{ .018f,-.010f, .075f}, Angles{ .018f, .010f,-.075f},
        Angles{ .110f,0,0}, Angles{ .040f,0,0}, Angles{ .010f,0,0},
        Angles{-.030f,0,0}, Angles{}
    }}},
    {.32f,Pose{{
        Angles{ .085f,0,0}, Angles{ .040f, .012f,-.080f}, Angles{ .040f,-.012f, .080f},
        Angles{ .060f,0,0}, Angles{ .130f,0,0}, Angles{ .075f,0,0},
        Angles{-.045f,0,0}, Angles{}
    }}},
    {.54f,Pose{{
        Angles{ .060f,0,0}, Angles{ .050f, .025f,-.200f}, Angles{ .050f,-.025f, .200f},
        Angles{ .010f,0,0}, Angles{ .075f,0,0}, Angles{ .140f,0,0},
        Angles{-.032f,0,0}, Angles{}
    }}},
    {.78f,Pose{{
        Angles{ .018f,0,0}, Angles{ .035f, .035f,-.280f}, Angles{ .035f,-.035f, .280f},
        Angles{-.045f,0,0}, Angles{ .010f,0,0}, Angles{ .070f,0,0},
        Angles{-.010f,0,0}, Angles{}
    }}},
    {1.25f,Pose{{
        Angles{-.045f,0,0}, Angles{-.040f, .020f, .070f}, Angles{-.040f,-.020f,-.070f},
        Angles{-.080f,0,0}, Angles{-.105f,0,0}, Angles{-.065f,0,0},
        Angles{ .028f,0,0}, Angles{}
    }}},
    {1.90f,Pose{{
        Angles{-.035f,0,0}, Angles{-.018f, .006f, .040f}, Angles{-.018f,-.006f,-.040f},
        Angles{-.018f,0,0}, Angles{-.060f,0,0}, Angles{-.100f,0,0},
        Angles{ .020f,0,0}, Angles{}
    }}},
    {3.10f,Pose{{
        Angles{-.012f,0,0}, Angles{ .006f,-.004f,-.025f}, Angles{ .006f, .004f, .025f},
        Angles{ .016f,0,0}, Angles{ .022f,0,0}, Angles{ .030f,0,0},
        Angles{ .006f,0,0}, Angles{}
    }}},
    {RecoverySeconds,{}}
};

template<std::size_t Count>
inline Pose SampleKeys(const FlightKey (&keys)[Count],float seconds)
{
    static_assert(Count>=2);
    if(!std::isfinite(seconds)||seconds<=keys[0].seconds||seconds>=keys[Count-1].seconds)return {};
    std::size_t segment=1;
    while(segment+1<Count && seconds>keys[segment].seconds)++segment;
    const auto& a=keys[segment-1];const auto& b=keys[segment];
    return PirateLeviathanMotion::Mix(a.pose,b.pose,
        PirateLeviathanMotion::Smooth(a.seconds,b.seconds,seconds));
}

inline Pose Sample(float launchTime,float flightBlend,float descent,float landingTime,float landingStrength,bool inAir)
{
    if(!std::isfinite(launchTime)||!std::isfinite(flightBlend)||!std::isfinite(descent)||
        !std::isfinite(landingTime)||!std::isfinite(landingStrength))return {};
    const float airborne=std::clamp(flightBlend,0.0f,1.0f);
    const float falling=std::clamp(descent,0.0f,1.0f);
    Pose result;
    PirateLeviathanMotion::Add(result,FoldedPose,inAir?1-airborne:0.0f);
    PirateLeviathanMotion::Add(result,GlidePose,airborne);
    PirateLeviathanMotion::Add(result,DescentPose,(inAir?1.0f:airborne)*falling);
    PirateLeviathanMotion::Add(result,SampleKeys(LaunchKeys,launchTime),1.0f);
    PirateLeviathanMotion::Add(result,SampleKeys(LandingKeys,landingTime),
        std::clamp(landingStrength,0.0f,1.0f));

    // Bound overlapping residual blends as well as the individual keys.
    // The caller owns interrupted-action smoothing and final head aiming.
    result.parts[0].pitch=std::clamp(result.parts[0].pitch,-.10f,.10f);
    for(std::size_t fin=1;fin<=2;++fin)
    {
        result.parts[fin].pitch=std::clamp(result.parts[fin].pitch,-.075f,.075f);
        result.parts[fin].yaw=std::clamp(result.parts[fin].yaw,-.08f,.08f);
        result.parts[fin].roll=std::clamp(result.parts[fin].roll,-.40f,.40f);
    }
    for(std::size_t tail=3;tail<=5;++tail)
        result.parts[tail].pitch=std::clamp(result.parts[tail].pitch,-.14f,.14f);
    result.parts[6].pitch=std::clamp(result.parts[6].pitch,-.08f,.08f);
    return result;
}
} // namespace PirateColossusTest::FlightMotion
