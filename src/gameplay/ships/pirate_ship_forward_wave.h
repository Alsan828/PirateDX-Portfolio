#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include "rendering/water/pirate_ship_wake_sources.h"

// Include after ShipWake's actual State/Particle and terrain wetness query.
// Explicit leviathan and explosion positive, non-radial packets share this profile.
namespace ShipWake::ForwardWave
{
inline constexpr float FrontScale=.60f;
inline bool Applies(const Particle& p)
{return IsSource(p.source) && p.wavelength>0 && p.radialSpeed==0;}

struct Profile
{
    float height=0,alongSlope=0,crossSlope=0;
};
inline Profile Sample(float x,float y,float along,float across)
{
    if(!(along>0 && across>0))return {};
    const float longitudinalScale=(x>=0?FrontScale:1.0f)*along;
    const float q=x/longitudinalScale,v=y/across;
    if(std::abs(q)>=1 || std::abs(v)>=1)return {};
    const float q2=q*q,edge=1-q2,v2=v*v,crossEdge=1-v2*v2;
    const float profile=edge*edge*(1-3*q2),crossProfile=crossEdge*crossEdge;
    const float derivative=-2*q*edge*(5-9*q2);
    const float crossDerivative=-8*v*v2*crossEdge;
    return {profile*crossProfile,derivative*crossProfile/longitudinalScale,
        profile*crossDerivative/across};
}

// The visible crest has a short complete rise-and-collapse cycle. The wake
// record may outlive it, but cannot leave a raised mound after its water falls.
struct Timing {float rise=0,crest=0,end=0;};
inline Timing Timeline(const Particle& p)
{
    if(p.source==SwellSource) {
        // A broad displaced-water packet travels beyond the local breaking
        // sheet. Its centre keeps moving at the wavelength's group speed;
        // expansion and drag already lower the crest during this longer life.
        Timing t;
        t.end=std::min(p.life,36.0f);
        t.rise=std::min(1.35f,t.end*.10f);
        t.crest=std::min(8.5f,t.end*.30f);
        return t;
    }
    const float crossing=p.radius/std::max(.001f,p.groupSpeed);
    const float rise=std::clamp(crossing*.10f,.16f,.38f);
    const float crest=rise+std::clamp(crossing*.12f,.18f,.45f);
    Timing t;
    t.end=std::min(p.life,crest+std::clamp(crossing*.42f,.80f,1.75f));
    t.rise=std::min(rise,t.end*.20f);
    t.crest=std::min(crest,t.end*.40f);
    return t;
}

struct Frame
{
    XMFLOAT2 center{},velocity{};
    float along=0,across=0,alongRate=0,acrossRate=0;
    float amplitude=0,amplitudeRate=0;
    bool valid=false;
};
inline Frame Evaluate(const State& history,const Particle& p,float age,float displacementGain,
    float currentOffsetTime=0.0f,bool applyIslandWetness=true)
{
    Frame f;
    if(!Applies(p)||!std::isfinite(age)||age<0||age>=p.life||
        p.radius<=0||p.width<=0||p.groupSpeed<=0||p.energy<=0)return f;
    const auto timing=Timeline(p);
    if(age>=timing.end || timing.rise<=0 || timing.end<=timing.crest)return f;
    const float driftDecay=std::exp(-age*.35f);
    const float driftIntegral=(1-driftDecay)/.35f;
    // Ship contact derivatives may sample a short distance back in this same
    // history clock. Rendering skips island masking; physical support keeps it.
    f.center={p.origin.x+history.currentOffset.x+history.current.x*currentOffsetTime+p.drift.x*driftIntegral+p.direction.x*p.groupSpeed*age,
        p.origin.y+history.currentOffset.y+history.current.y*currentOffsetTime+p.drift.y*driftIntegral+p.direction.y*p.groupSpeed*age};
    f.velocity={history.current.x+p.drift.x*driftDecay+p.direction.x*p.groupSpeed,
        history.current.y+p.drift.y*driftDecay+p.direction.y*p.groupSpeed};
    f.alongRate=p.groupSpeed*.16f;
    // The displaced water spreads sideways as it falls, instead of keeping
    // a nearly fixed-width solid crest for the whole history lifetime.
    f.acrossRate=.18f+p.groupSpeed*.26f;
    f.along=p.radius+age*f.alongRate;f.across=p.width+age*f.acrossRate;
    const float expansion=p.radius*p.width/(f.along*f.across);
    const float decayRate=p.source==SwellSource?.012f:.065f;
    const float scale=p.energy*std::sqrt(expansion)*std::exp(-age*decayRate)*
        (applyIslandWetness?WetAt(f.center):1.0f)*displacementGain;
    const float riseT=std::clamp(age/timing.rise,0.0f,1.0f);
    const float rise=riseT*riseT*(3-2*riseT);
    const float riseRate=6*riseT*(1-riseT)/timing.rise;
    const float fallSpan=timing.end-timing.crest;
    const float fallT=std::clamp((age-timing.crest)/fallSpan,0.0f,1.0f);
    const float fall=1-fallT*fallT*(3-2*fallT);
    const float fallRate=-6*fallT*(1-fallT)/fallSpan;
    const float envelope=rise*fall;
    f.amplitude=scale*envelope;
    // Exact envelope/expansion derivative is sent to the existing GPU path.
    // Hold only external terrain wetness fixed, as for ordinary radial waves.
    f.amplitudeRate=scale*(riseRate*fall+rise*fallRate-envelope*(decayRate+
        .5f*f.alongRate/f.along+.5f*f.acrossRate/f.across));
    f.valid=std::isfinite(f.center.x)&&std::isfinite(f.center.y)&&
        std::isfinite(f.velocity.x)&&std::isfinite(f.velocity.y)&&
        std::isfinite(f.along)&&std::isfinite(f.across)&&
        std::isfinite(f.amplitude)&&std::isfinite(f.amplitudeRate)&&f.amplitude>=0;
    return f;
}
}
