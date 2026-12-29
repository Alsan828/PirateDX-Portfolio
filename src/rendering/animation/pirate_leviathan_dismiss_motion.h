#pragma once
#include "pirate_leviathan_motion.h"
#include <cmath>
#include <iterator>

// Original dismissal poses for the V13 eight-part leviathan. Sampling owns
// no clock, scale, root displacement, control transfer or world event.
// The controller commits the actual supported mesh before advancing time.
namespace PirateColossusTest::DismissMotion
{
using PirateLeviathanMotion::Angles;
using PirateLeviathanMotion::Pose;
static_assert(PirateLeviathanMotion::kPartCount==8);

inline constexpr float Duration=1.45f;
inline constexpr float BlendInSeconds=.24f;
inline constexpr float HeadPitchMaximum=.12f;
inline constexpr float JawMaximum=.06f;

// Same structural interface as RoarMotion::Frame, without a dependency on
// the entrance action. The target is a complete local pose, not an offset.
struct Frame
{
    Pose pose{};
    float jaw=0;    // One independent jaw angle; all keyed jaw parts stay zero.
    float weight=0; // Ordinary accepted pose -> complete dismissal pose.
};
struct Key { float seconds; Pose pose; };

// Order: body, left/right fin, tail root/tip/fluke, head, lower jaw.
// A shallow head bow and a rearward fin sweep collect the silhouette without
// scaling the creature. The rear chain reacts root -> tip -> fluke, then
// levels out before transfer. Positive left-fin roll folds that fin down;
// negative local yaw sweeps it aft. Head/chest angles remain deliberately
// small: there is no animated sinking through the sea floor.
inline constexpr Key Keys[]{
    {0.0f,{}},
    {.24f,Pose{{
        Angles{-.018f,0,0}, Angles{ .025f,-.020f, .055f}, Angles{ .025f, .020f,-.055f},
        Angles{-.045f,0,0}, Angles{-.012f,0,0}, Angles{ .008f,0,0},
        Angles{ .035f,0,0}, Angles{}
    }}},
    {.54f,Pose{{
        Angles{ .018f,0,0}, Angles{ .055f,-.070f, .190f}, Angles{ .055f, .070f,-.190f},
        Angles{-.075f,0,0}, Angles{-.085f,0,0}, Angles{-.025f,0,0},
        Angles{ .085f,0,0}, Angles{}
    }}},
    {.82f,Pose{{
        Angles{ .045f,0,0}, Angles{ .070f,-.110f, .300f}, Angles{ .070f, .110f,-.300f},
        Angles{-.045f,0,0}, Angles{-.100f,0,0}, Angles{-.120f,0,0},
        Angles{ HeadPitchMaximum,0,0}, Angles{}
    }}},
    {1.08f,Pose{{
        Angles{ .035f,0,0}, Angles{ .060f,-.095f, .270f}, Angles{ .060f, .095f,-.270f},
        Angles{-.012f,0,0}, Angles{-.040f,0,0}, Angles{-.075f,0,0},
        Angles{ .100f,0,0}, Angles{}
    }}},
    {1.28f,Pose{{
        Angles{ .025f,0,0}, Angles{ .050f,-.080f, .245f}, Angles{ .050f, .080f,-.245f},
        Angles{ .006f,0,0}, Angles{-.006f,0,0}, Angles{-.020f,0,0},
        Angles{ .085f,0,0}, Angles{}
    }}},
    {Duration,Pose{{
        Angles{ .025f,0,0}, Angles{ .045f,-.075f, .235f}, Angles{ .045f, .075f,-.235f},
        Angles{}, Angles{}, Angles{},
        Angles{ .080f,0,0}, Angles{}
    }}}
};

inline Frame Sample(float seconds)
{
    if(!std::isfinite(seconds)||seconds<=0)return {};
    Frame frame;
    // A completed dismissal HOLDS the collected pose. The controller alone
    // decides when transfer succeeds. Returning a neutral frame here would
    // visibly snap the still-owned leviathan back to idle on a failed exit.
    if(seconds>=Duration) {
        frame.pose=Keys[std::size(Keys)-1].pose;
        frame.weight=1;
        return frame;
    }
    std::size_t segment=1;
    while(segment+1<std::size(Keys)&&seconds>Keys[segment].seconds)++segment;
    const auto& a=Keys[segment-1];const auto& b=Keys[segment];
    frame.pose=PirateLeviathanMotion::Mix(a.pose,b.pose,
        PirateLeviathanMotion::Smooth(a.seconds,b.seconds,seconds));
    frame.weight=PirateLeviathanMotion::Smooth(0,BlendInSeconds,seconds);
    // jaw intentionally remains zero: the existing animated opening blends
    // closed once through this weight, never adds a second jaw rotation.
    return frame;
}
} // namespace PirateColossusTest::DismissMotion
