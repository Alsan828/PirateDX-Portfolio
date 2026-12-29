#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <directxmath.h>

// A bounded, simulation-owned memory of real firing paths. Rendering only
// reads this state; changing camera or pausing cannot produce/renew a cut.
namespace PirateAtmosphereCut
{
inline constexpr std::size_t Capacity=12;
inline constexpr float Lifetime=12.0f,HoldTime=2.0f;
struct Scar
{
    DirectX::XMFLOAT3 start{},end{};
    float age=Lifetime;
    float radius=0;
    std::uint64_t shot=0;
};
struct Snapshot
{
    std::array<DirectX::XMFLOAT4,Capacity> startRadius{},endStrength{};
    unsigned count=0;
};
inline std::array<Scar,Capacity> scars{};
inline DirectX::XMFLOAT2 previousAdvection{};
inline bool windReady=false;
inline std::uint64_t epoch=0;
inline float clock=0;
inline bool Finite(const DirectX::XMFLOAT3& p)
{return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);}
inline float DistanceSquared(const DirectX::XMFLOAT3& a,const DirectX::XMFLOAT3& b)
{const float x=a.x-b.x,y=a.y-b.y,z=a.z-b.z;return x*x+y*y+z*z;}
inline float Ease(float t)
{t=std::clamp(t,0.0f,1.0f);return t*t*(3.0f-2.0f*t);}
inline void Reset()
{scars={};previousAdvection={};windReady=false;clock=0;++epoch;}
inline void Advance(float dt,const DirectX::XMFLOAT2& lowCloudAdvection)
{
    if(!std::isfinite(dt)||dt<=0)return;
    dt=std::min(dt,.1f);
    clock+=dt;
    const bool validWind=std::isfinite(lowCloudAdvection.x)&&std::isfinite(lowCloudAdvection.y);
    // The low cloud density and temporal reprojection use exactly this scale.
    const float dx=validWind&&windReady?56.0f*(lowCloudAdvection.x-previousAdvection.x):0;
    const float dz=validWind&&windReady?56.0f*(lowCloudAdvection.y-previousAdvection.y):0;
    for(auto& scar:scars)
    {
        if(scar.age>=Lifetime)continue;
        scar.age=std::min(Lifetime,scar.age+dt);
        scar.start.x+=dx;scar.end.x+=dx;scar.start.z+=dz;scar.end.z+=dz;
    }
    if(validWind)previousAdvection=lowCloudAdvection;
    windReady=validWind;
}
inline void Burn(const DirectX::XMFLOAT3& start,const DirectX::XMFLOAT3& end,
                 float firingDt,std::uint64_t shot,float radius)
{
    if(!Finite(start)||!Finite(end)||!std::isfinite(firingDt)||firingDt<=0||
       !std::isfinite(radius)||radius<=.001f||
       DistanceSquared(start,end)<.01f)return;
    Scar* selected=nullptr;
    float closest=144.0f;
    // Refresh a nearly unchanged ray from this release. A real sweep leaves
    // distinct finite paths; it never stretches an old hole through a wall.
    for(auto& scar:scars)
    {
        if(scar.shot!=shot||scar.age>.22f)continue;
        const float separation=std::max(DistanceSquared(start,scar.start),DistanceSquared(end,scar.end));
        if(separation<closest){selected=&scar;closest=separation;}
    }
    if(!selected)
    {
        selected=&*std::max_element(scars.begin(),scars.end(),
            [](const Scar& a,const Scar& b){return a.age<b.age;});
        *selected=Scar{};
    }
    selected->start=start;selected->end=end;selected->age=0;selected->shot=shot;
    // Each real shot owns its width. Refreshing a matching sustained segment
    // may enlarge it, but never resizes unrelated or older shot memories.
    selected->radius=std::max(selected->radius,radius);
    // A valid firing step opens its complete path immediately, including a
    // newly swept direction. Only the residual scar fades after firing ends.
}
inline Snapshot Read()
{
    Snapshot result;
    for(const auto& scar:scars)
    {
        if(scar.age>=Lifetime)continue;
        const float strength=1.0f-Ease((scar.age-HoldTime)/(Lifetime-HoldTime));
        if(strength<=.0001f)continue;
        // Start at the existing fully opened envelope; retain its soft edge
        // and later outward dispersal while the channel naturally refills.
        const float radius=scar.radius+3.0f*Ease(scar.age/Lifetime);
        const unsigned i=result.count++;
        result.startRadius[i]={scar.start.x,scar.start.y,scar.start.z,radius};
        result.endStrength[i]={scar.end.x,scar.end.y,scar.end.z,strength};
    }
    return result;
}
}
