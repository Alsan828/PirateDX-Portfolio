#pragma once
#include "resources/characters/generated/pirate_leviathan_motion.generated.h"
#include <algorithm>
#include <cmath>

// Pure sampling of the project's editable original key poses. This layer has
// no clock or gameplay state: rejected pose candidates cannot advance a clip.
namespace PirateLeviathanMotion
{
inline Angles Mix(const Angles& a,const Angles& b,float weight)
{return {a.pitch+(b.pitch-a.pitch)*weight,a.yaw+(b.yaw-a.yaw)*weight,a.roll+(b.roll-a.roll)*weight};}
inline Pose Mix(const Pose& a,const Pose& b,float weight)
{
    Pose result;
    for(std::size_t part=0;part<kPartCount;++part)result.parts[part]=Mix(a.parts[part],b.parts[part],weight);
    return result;
}
inline void Add(Pose& result,const Pose& delta,float weight)
{
    for(std::size_t part=0;part<kPartCount;++part) {
        result.parts[part].pitch+=delta.parts[part].pitch*weight;
        result.parts[part].yaw+=delta.parts[part].yaw*weight;
        result.parts[part].roll+=delta.parts[part].roll*weight;
    }
}
inline Pose Mirror(const Pose& pose)
{
    Pose result=pose;
    std::swap(result.parts[1],result.parts[2]);
    for(auto& joint:result.parts) {joint.yaw=-joint.yaw;joint.roll=-joint.roll;}
    return result;
}
inline Pose Sample(Clip clip,float progress)
{
    const auto source=View(clip);
    if(!source.keys||source.count<2||!std::isfinite(progress))return {};
    float time=std::clamp(progress,0.0f,1.0f);
    if(source.loop) {time=std::fmod(progress,1.0f);if(time<0)time+=1;}
    std::size_t segment=1;
    while(segment+1<source.count && time>source.keys[segment].time)++segment;
    const auto& a=source.keys[segment-1];const auto& b=source.keys[segment];
    const float span=b.time-a.time,t=std::clamp((time-a.time)/span,0.0f,1.0f);
    const float t2=t*t,t3=t2*t;
    const float h00=2*t3-3*t2+1,h10=t3-2*t2+t,h01=-2*t3+3*t2,h11=t3-t2;
    Pose result;
    for(std::size_t part=0;part<kPartCount;++part) {
        const auto& pa=a.pose.parts[part];const auto& pb=b.pose.parts[part];
        const auto& ta=a.tangent.parts[part];const auto& tb=b.tangent.parts[part];
        result.parts[part]={h00*pa.pitch+h10*span*ta.pitch+h01*pb.pitch+h11*span*tb.pitch,
            h00*pa.yaw+h10*span*ta.yaw+h01*pb.yaw+h11*span*tb.yaw,
            h00*pa.roll+h10*span*ta.roll+h01*pb.roll+h11*span*tb.roll};
    }
    return result;
}
inline float Smooth(float low,float high,float value)
{const float t=std::clamp((value-low)/(high-low),0.0f,1.0f);return t*t*(3-2*t);}
inline Pose Locomotion(float phase,float drive,float forward,float side,float turn,float start,float stop)
{
    const float cycle=phase/6.2831853071795864769f;
    auto swim=Mix(Sample(Clip::SlowSwim,cycle),Sample(Clip::FastSwim,cycle),Smooth(.35f,.9f,drive));
    const float amount=std::max(.0001f,std::abs(forward)+std::abs(side));
    swim=Mix(swim,Sample(Clip::Backstroke,cycle),Smooth(-.2f,.2f,-forward));
    auto lateral=Sample(Clip::SideRight,cycle);if(side<0)lateral=Mirror(lateral);
    swim=Mix(swim,lateral,std::clamp(std::abs(side)/amount,0.0f,1.0f));
    auto result=Mix(Sample(Clip::Idle,cycle),swim,Smooth(0,.7f,drive));
    auto steering=Sample(Clip::TurnRight,cycle);if(turn<0)steering=Mirror(steering);
    Add(result,steering,std::abs(turn));
    // Starting and stopping are bounded neutral-ended additive gestures.
    // Let an interrupted gesture finish while its opposite blends in; never
    // reset a nonzero pose abruptly during rapid accelerate/brake inputs.
    Add(result,Sample(Clip::Start,start),.75f);
    Add(result,Sample(Clip::Stop,stop),.75f);
    return result;
}
} // namespace PirateLeviathanMotion
