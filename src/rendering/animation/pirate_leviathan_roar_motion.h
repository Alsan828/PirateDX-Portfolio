#pragma once
#include "pirate_leviathan_motion.h"
#include <cmath>
#include <iterator>

// Original transformation entrance poses for the existing eight-part model.
// Pure sampling only: the accepted controller clock owns action progress,
// control release and the one-shot voice event. No root motion or beam state.
namespace PirateColossusTest::RoarMotion
{
using PirateLeviathanMotion::Angles;
using PirateLeviathanMotion::Pose;
static_assert(PirateLeviathanMotion::kPartCount==8);

inline constexpr float Duration=3.60f;
inline constexpr float VoiceStart=1.10f;
inline constexpr float VoiceEnd=2.50f;
inline constexpr float HeadPitchMinimum=-.55f;
inline constexpr float JawMaximum=.58f;

struct Frame
{
    Pose pose{};
    float jaw=0;    // The only roar jaw rotation, in radians.
    float weight=0; // Blend ordinary pose/aim toward this complete local pose.
};
struct Key { float seconds; Pose pose; float jaw; };

// Order: body, left/right fin, tail root/tip/fluke, head, lower jaw.
// Negative pitch raises the muzzle. All lower-jaw pose entries stay zero:
// the model applies Frame::jaw exactly once, without beam opening added.
// The torso stays within its ordinary -.35 rad bound. Only the roar head
// target needs its own -.55 rad limit (ordinary head motion remains -.09).
// Positive tail compensation progressively levels the rear chain while the
// chest rises, rather than driving the entire tail down with the torso.
inline constexpr Key Keys[]{
    {0.0f,{},0},
    {.30f,Pose{{
        Angles{ .035f,0,0}, Angles{ .030f, .012f,-.100f}, Angles{ .030f,-.012f, .100f},
        Angles{-.020f,0,0}, Angles{-.015f,0,0}, Angles{-.010f,0,0},
        Angles{-.018f,0,0}, Angles{}
    }},.010f},
    {.65f,Pose{{
        Angles{ .055f,0,0}, Angles{ .055f, .035f,-.280f}, Angles{ .055f,-.035f, .280f},
        Angles{-.035f,0,0}, Angles{-.025f,0,0}, Angles{-.015f,0,0},
        Angles{-.060f,0,0}, Angles{}
    }},.035f},
    {.90f,Pose{{
        Angles{-.200f,0,0}, Angles{-.025f, .045f,-.330f}, Angles{-.025f,-.045f, .330f},
        Angles{ .125f,0,0}, Angles{ .060f,0,0}, Angles{ .025f,0,0},
        Angles{-.330f,0,0}, Angles{}
    }},.220f},
    {VoiceStart,Pose{{
        Angles{-.330f,0,0}, Angles{-.065f, .055f,-.360f}, Angles{-.065f,-.055f, .360f},
        Angles{ .200f,0,0}, Angles{ .110f,0,0}, Angles{ .065f,0,0},
        Angles{-.550f,0,0}, Angles{}
    }},.500f},
    {1.42f,Pose{{
        Angles{-.310f,0,0}, Angles{-.050f, .048f,-.330f}, Angles{-.050f,-.048f, .330f},
        Angles{ .190f,0,0}, Angles{ .120f,0,0}, Angles{ .080f,0,0},
        Angles{-.520f,0,0}, Angles{}
    }},JawMaximum},
    {1.85f,Pose{{
        Angles{-.340f,0,0}, Angles{-.065f, .055f,-.350f}, Angles{-.065f,-.055f, .350f},
        Angles{ .200f,0,0}, Angles{ .120f,0,0}, Angles{ .070f,0,0},
        Angles{HeadPitchMinimum,0,0}, Angles{}
    }},.540f},
    {2.25f,Pose{{
        Angles{-.320f,0,0}, Angles{-.050f, .048f,-.330f}, Angles{-.050f,-.048f, .330f},
        Angles{ .190f,0,0}, Angles{ .110f,0,0}, Angles{ .075f,0,0},
        Angles{-.520f,0,0}, Angles{}
    }},.520f},
    {VoiceEnd,Pose{{
        Angles{-.300f,0,0}, Angles{-.040f, .040f,-.290f}, Angles{-.040f,-.040f, .290f},
        Angles{ .180f,0,0}, Angles{ .100f,0,0}, Angles{ .060f,0,0},
        Angles{-.480f,0,0}, Angles{}
    }},.400f},
    {2.90f,Pose{{
        Angles{-.150f,0,0}, Angles{ .015f, .022f,-.180f}, Angles{ .015f,-.022f, .180f},
        Angles{ .100f,0,0}, Angles{ .060f,0,0}, Angles{ .050f,0,0},
        Angles{-.200f,0,0}, Angles{}
    }},.100f},
    {3.25f,Pose{{
        Angles{-.035f,0,0}, Angles{ .020f, .008f,-.055f}, Angles{ .020f,-.008f, .055f},
        Angles{ .030f,0,0}, Angles{ .025f,0,0}, Angles{ .035f,0,0},
        Angles{-.025f,0,0}, Angles{}
    }},0},
    {Duration,{},0}
};

inline Frame Sample(float seconds)
{
    // Invalid, unstarted and completed clips are exactly neutral. Sampling
    // a rejected terrain candidate never advances the animation or audio.
    if(!std::isfinite(seconds)||seconds<=0||seconds>=Duration)return {};
    std::size_t segment=1;
    while(segment+1<std::size(Keys)&&seconds>Keys[segment].seconds)++segment;
    const auto& a=Keys[segment-1];const auto& b=Keys[segment];
    const float t=PirateLeviathanMotion::Smooth(a.seconds,b.seconds,seconds);
    Frame frame;
    // Smoothstep is the existing zero-tangent key-pose interpolation: each
    // interval stays inside its authored angles and joins at zero velocity.
    frame.pose=PirateLeviathanMotion::Mix(a.pose,b.pose,t);
    frame.jaw=a.jaw+(b.jaw-a.jaw)*t;
    frame.weight=PirateLeviathanMotion::Smooth(0,.25f,seconds)*
        (1-PirateLeviathanMotion::Smooth(2.90f,Duration,seconds));
    return frame;
}
} // namespace PirateColossusTest::RoarMotion
