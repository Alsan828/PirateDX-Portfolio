#pragma once
#include <algorithm>
#include <cmath>
#include <directxmath.h>
#include "gameplay/creatures/leviathan/pirate_leviathan_beam_tuning.h"

// One simulation-committed live light, separate from persistent cloud scars.
namespace PirateBeamLight
{
struct Snapshot
{
    DirectX::XMFLOAT4 startRadius{},endIntensity{},colorCone{};
};
inline Snapshot current{};
inline void Clear(){current={};}
inline bool Finite(const DirectX::XMFLOAT3& p)
{return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);}
inline void Publish(const DirectX::XMFLOAT3& start,const DirectX::XMFLOAT3& end,
    float shotRadius,float envelope)
{
    Clear();
    const float dx=end.x-start.x,dy=end.y-start.y,dz=end.z-start.z;
    const float length2=dx*dx+dy*dy+dz*dz;
    if(!Finite(start)||!Finite(end)||!std::isfinite(length2)||length2<.01f||
       !std::isfinite(shotRadius)||shotRadius<=0||!std::isfinite(envelope)||envelope<=0)return;
    const float power=PirateLeviathanBeamTuning::RadiusPower(shotRadius);
    // The influence reaches beyond the 24 m opened channel into surviving
    // cloud walls. It is bounded and is not the collision/damage radius.
    current.startRadius={start.x,start.y,start.z,48.0f+24.0f*power};
    current.endIntensity={end.x,end.y,end.z,(.90f+1.10f*power)*std::clamp(envelope,0.0f,1.0f)};
    current.colorCone={1.0f,.82f,.48f,0};
}
inline Snapshot Read(){return current;}
}
