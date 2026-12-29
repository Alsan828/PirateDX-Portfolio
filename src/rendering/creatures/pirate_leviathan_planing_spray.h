#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <DirectXMath.h>

// Pure detached-water kinematics and shape only. The simulation chooses the
// real wet birth point and owns its lifetime/touchdown; this helper never
// samples a body, sea, history, renderer or global random stream.
namespace PirateLeviathanPlaningSpray
{
using Point=DirectX::XMFLOAT3;
inline constexpr float kGravity=9.81f;
inline constexpr float kHorizontalDrag=.16f;
inline bool Finite(const Point& value) noexcept
{return std::isfinite(value.x)&&std::isfinite(value.y)&&std::isfinite(value.z);}
inline float Smooth(float value) noexcept
{
    const float t=std::clamp(value,0.0f,1.0f);
    return t*t*(3.0f-2.0f*t);
}
struct StepResult
{
    Point displacement{},velocity{};
};
inline StepResult Step(const Point& velocity,float dt) noexcept
{
    if(!Finite(velocity)||!std::isfinite(dt))return {};
    if(dt<=0)return {{},velocity};
    const float decay=std::exp(-kHorizontalDrag*dt);
    const float travel=-std::expm1(-kHorizontalDrag*dt)/kHorizontalDrag;
    return {{velocity.x*travel,velocity.y*dt-.5f*kGravity*dt*dt,velocity.z*travel},
        {velocity.x*decay,velocity.y-kGravity*dt,velocity.z*decay}};
}

// One simulated mass carries three local lobes. Each lobe first uses a closed
// root/lip pair, then cross-fades to the matching centred closed fragment.
// These are shape samples, not render-created particle births. Separate air
// droplets are authored by the simulation alongside this broad water mass.
struct Lobe
{
    Point center{},root{},hinge{},tip{},tipVelocity{};
    Point fragmentCenter{},fragmentRotation{},fragmentScale{};
    float yaw=0,width=0,heightScale=0,depthScale=0,fold=0;
    float sheetOpacity=0,fragmentOpacity=0,aeration=1;
};
struct ShapeResult
{
    std::array<Lobe,3> lobes{};
};
inline Point Add(const Point& a,const Point& b) noexcept
{return {a.x+b.x,a.y+b.y,a.z+b.z};}
inline Point Rotate(const Point& point,float pitch,float yaw,float roll=0) noexcept
{
    // The same roll, pitch, yaw order as XMMatrixRotationRollPitchYaw.
    const float cr=std::cos(roll),sr=std::sin(roll);
    const float cp=std::cos(pitch),sp=std::sin(pitch);
    const float cy=std::cos(yaw),sy=std::sin(yaw);
    const float x=point.x*cr-point.y*sr,y=point.x*sr+point.y*cr;
    const float up=y*cp-point.z*sp,forward=y*sp+point.z*cp;
    return {x*cy+forward*sy,up,forward*cy-x*sy};
}
template<class Particle>
inline float BreakAge(const Particle& particle,unsigned index) noexcept
{
    if(index>=3||!std::isfinite(particle.phase)||!std::isfinite(particle.duration)||
        particle.duration<=0)return 0;
    const unsigned offset=static_cast<unsigned>(std::abs(std::sin(particle.phase))*2.99f);
    const float order=float((index+offset)%3u);
    const float variation=std::sin(particle.phase+float(index)*2.17f);
    return particle.duration*(.40f+order*.055f+variation*.018f);
}

// Read one local shape at an explicit simulation age. All positions use the
// supplied world-space mass centre; no body transform or mutable clock is read.
template<class Particle>
inline Lobe LobeAt(const Particle& particle,unsigned index,float age) noexcept
{
    Lobe lobe;
    if(index>=3||!Finite(particle.position)||!std::isfinite(age)||
        !std::isfinite(particle.duration)||age<0||particle.duration<=0||
        !std::isfinite(particle.yaw)||!std::isfinite(particle.phase)||
        !std::isfinite(particle.width)||particle.width<=0||
        !std::isfinite(particle.height)||particle.height<=0||
        !std::isfinite(particle.depth)||particle.depth<=0)return lobe;
    const float life=std::clamp(age/particle.duration,0.0f,1.0f);
    const float open=Smooth(age/.16f);
    const float breakLife=BreakAge(particle,index)/particle.duration;
    const float tear=Smooth((life-(breakLife-.045f))/.23f);
    const float detached=Smooth((life-breakLife)/.23f);
    const float compact=Smooth((life-(breakLife+.10f))/.30f);
    const Point outward{std::sin(particle.yaw),0,std::cos(particle.yaw)};
    const Point right{outward.z,0,-outward.x};
    constexpr float offsets[3]={-.34f,.015f,.35f};
    constexpr float widths[3]={.35f,.41f,.31f};
    constexpr float heights[3]={.84f,1.0f,.76f};
    const float variation=std::sin(particle.phase+float(index)*2.17f);
    const float curl=Smooth((life-.055f)/(.31f+variation*.025f));
    const float side=particle.width*(offsets[index]+variation*.018f)*(.86f+tear*.30f);
    const float along=particle.depth*variation*.045f;
    lobe.center={particle.position.x+right.x*side+outward.x*along,
        particle.position.y+particle.height*variation*.025f,
        particle.position.z+right.z*side+outward.z*along};
    lobe.yaw=particle.yaw+variation*.045f;
    lobe.width=particle.width*widths[index]*(.94f+variation*.06f)*
        (.80f+open*.20f)*(1.0f-tear*.14f);
    lobe.heightScale=particle.height*heights[index]*(.94f+variation*.06f)*
        (.30f+open*.70f)*(1.0f-tear*.22f);
    // The lifted base stays broad. Its separately hinged thin lip rolls
    // past vertical before the uneven edge pulls apart into free water.
    lobe.depthScale=particle.depth/.48f*(.94f+variation*.06f)*(.84f+open*.16f);
    lobe.fold=-.08f+curl*(1.96f+variation*.13f);
    lobe.sheetOpacity=.88f*(1.0f-tear);
    lobe.fragmentOpacity=.88f*tear*(1.0f-Smooth((life-.70f)/.23f));
    lobe.aeration=1.02f+tear*.44f;
    lobe.root={lobe.center.x,lobe.center.y-lobe.heightScale*.47f,lobe.center.z};
    lobe.hinge=Add(lobe.root,Rotate({0,lobe.heightScale*.62f,lobe.depthScale*.10f},0,lobe.yaw));
    // LipTip is (0,.32,.38) in the immutable source mesh. Simulation births
    // use exactly this edge, after the same nonuniform scale and curl.
    lobe.tip=Add(lobe.hinge,Rotate({0,lobe.heightScale*.32f,lobe.depthScale*.38f},
        lobe.fold,lobe.yaw));
    lobe.fragmentCenter=Add(lobe.hinge,Rotate({0,lobe.heightScale*.16f,lobe.depthScale*.19f},
        lobe.fold,lobe.yaw));
    lobe.fragmentRotation={lobe.fold+detached*(.50f+variation*.10f),
        lobe.yaw+variation*detached*.14f,variation*detached*.42f};
    // Preserve the footprint while each thin, centred fragment flattens and
    // tumbles. Its handoff centre is identical to the folded attached lip.
    lobe.fragmentScale={lobe.width*(1.0f-compact*.18f),
        lobe.heightScale*(1.0f-compact*.62f),lobe.depthScale*(1.0f-compact*.26f)};
    return lobe;
}

template<class Particle>
inline ShapeResult Shape(const Particle& particle,bool includeTipVelocity=false) noexcept
{
    ShapeResult result;
    if(!std::isfinite(particle.age)||!std::isfinite(particle.duration)||
        particle.age<0||particle.duration<=0)return result;
    auto localParticle=particle;
    localParticle.position={};
    for(unsigned index=0;index<result.lobes.size();++index) {
        auto& lobe=result.lobes[index];
        lobe=LobeAt(particle,index,particle.age);
        // Rendering needs only the pose; differentiate the edge exclusively
        // for the simulation's three one-shot releases.
        if(lobe.width<=0 || !includeTipVelocity)continue;
        // Differentiate only local deformation; the supplied mass centre
        // stays fixed here. The simulation adds its actual world velocity.
        const float delta=std::min(.002f,particle.duration*.001f);
        const float before=std::max(0.0f,particle.age-delta);
        const float after=std::min(particle.duration,particle.age+delta);
        if(after>before) {
            const auto a=LobeAt(localParticle,index,before).tip;
            const auto b=LobeAt(localParticle,index,after).tip;
            const float inverse=1.0f/(after-before);
            lobe.tipVelocity={(b.x-a.x)*inverse,(b.y-a.y)*inverse,(b.z-a.z)*inverse};
            if(!Finite(lobe.tipVelocity))lobe.tipVelocity={};
            const float speed=std::hypot(std::hypot(lobe.tipVelocity.x,lobe.tipVelocity.y),
                lobe.tipVelocity.z);
            const float maximum=std::clamp(std::sqrt(kGravity*particle.height)*2.0f,1.0f,18.0f);
            if(speed>maximum) {
                const float scale=maximum/speed;
                lobe.tipVelocity={lobe.tipVelocity.x*scale,lobe.tipVelocity.y*scale,
                    lobe.tipVelocity.z*scale};
            }
        }
    }
    return result;
}
} // namespace PirateLeviathanPlaningSpray
