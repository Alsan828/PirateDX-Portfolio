#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <utility>
#include "pirate_sky_ravager_visual_tuning.h"

// Include after the Sky model and shared mist mesh declarations. Contact comes
// from a low-frequency cloud proxy supplied by the controller; this module does
// not sample cloud fields, read a render clock, or create shader/GPU resources.
namespace PirateSkyRavager::CloudWisps
{
inline constexpr std::size_t Capacity=12;
inline constexpr float EnterOccupancy=.065f,StrongOccupancy=.24f,ExitOccupancy=.020f,FastSpeed=55.0f;
struct Particle
{
    XMFLOAT3 position{},inertia{};
    float age=0,duration=2,width=12,aspect=.75f,expansion=1.6f;
    float roll=0,spin=0,opacity=.65f;
    std::uint32_t variant=0;
    bool active=false;
};
inline std::array<Particle,Capacity> particles{};
inline bool ready=false,hasAdvection=false,hasContactSample=false,insideCloud=false,anchorValid=false;
inline XMFLOAT2 previousAdvection{};
inline XMFLOAT3 advectionVelocity{},previousAnchor{};
inline float sampleElapsed=0,exitAge=0,cooldown=0;
inline unsigned enterSamples=0,exitSamples=0,fastSamples=0,extras=0;
inline std::uint32_t randomState=0x6d2b79f5u;

inline bool Finite(const XMFLOAT2& p) {return std::isfinite(p.x)&&std::isfinite(p.y);}
inline bool Finite(const XMFLOAT3& p)
{return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);}
inline float Ease(float value)
{const float t=std::clamp(value,0.0f,1.0f);return t*t*(3-2*t);}
inline float Length(const XMFLOAT3& value)
{return std::sqrt(Model::Dot(value,value));}
inline float Random()
{
    randomState=randomState*1664525u+1013904223u;
    return float(randomState>>8)*(1.0f/16777216.0f);
}

// Pausing or changing cloud parameters invalidates contact and wind baselines,
// but does not erase already detached particles. The first subsequent sample
// establishes a baseline and can never synthesize a cloud-exit event.
inline void Suspend()
{
    hasAdvection=hasContactSample=insideCloud=anchorValid=false;
    previousAdvection={};advectionVelocity={};previousAnchor={};
    sampleElapsed=exitAge=0;enterSamples=exitSamples=fastSamples=extras=0;
}
inline void Reset()
{particles={};Suspend();cooldown=0;randomState=0x6d2b79f5u;}
inline void Initialize() {if(!ready){ready=true;Reset();}}
inline void Clear() {Reset();ready=false;}

inline void MoveParticles(float dt)
{
    // Exact integration for a constant cloud drift plus exponentially decaying
    // inherited velocity. There is no gravity: these are suspended cloud wisps.
    const float decay=std::exp(-1.6f*dt),inertiaTime=(1-decay)/1.6f;
    for(auto& particle:particles)if(particle.active) {
        particle.age+=dt;
        if(particle.age>=particle.duration) {particle.active=false;continue;}
        particle.position=Model::Add(particle.position,
            Model::Add(Model::Mul(advectionVelocity,dt),Model::Mul(particle.inertia,inertiaTime)));
        particle.inertia=Model::Mul(particle.inertia,decay);
        if(!Finite(particle.position)||!Finite(particle.inertia))particle.active=false;
    }
}
inline void Spawn(const XMFLOAT3& anchor,const XMFLOAT3& relativeVelocity,unsigned sequence)
{
    Particle* slot=nullptr;
    for(auto& particle:particles)if(!particle.active) {slot=&particle;break;}
    if(!slot)return; // Never replace a visible cloud to make room for a burst.
    const float speed=Length(relativeVelocity);
    if(!std::isfinite(speed)||speed<FastSpeed)return;
    const auto forward=Model::Mul(relativeVelocity,1/speed);
    auto right=Model::Cross({0,1,0},forward);
    if(Model::Dot(right,right)<1.e-6f)right={1,0,0};
    else right=Model::Unit(right);
    const auto up=Model::Unit(Model::Cross(forward,right));
    const float lateral=(Random()-.5f)*8.0f,vertical=(Random()-.5f)*5.0f;
    const float aft=2.0f+float(sequence%8u)*1.1f+Random()*1.4f;
    Particle particle;
    particle.position=Model::Add(anchor,Model::Add(Model::Mul(forward,-aft),
        Model::Add(Model::Mul(right,lateral),Model::Mul(up,vertical))));
    particle.inertia=Model::Add(Model::Mul(relativeVelocity,.10f),
        Model::Add(Model::Mul(right,lateral*.18f),Model::Mul(up,vertical*.16f)));
    particle.duration=1.8f+Random()*.7f;
    particle.width=12.0f+Random()*6.0f; // Complete card width, not a radius.
    particle.aspect=.66f+Random()*.24f;
    particle.expansion=1.6f+Random()*.2f;
    particle.roll=(Random()-.5f)*.7f;particle.spin=(Random()-.5f)*.22f;
    // The shared card already carries .34 alpha, and the soft-mist shader
    // applies optical thickness/strength before this final per-object fade.
    particle.opacity=.58f+Random()*.18f;
    particle.variant=static_cast<std::uint32_t>(Random()*8.0f);
    particle.active=Finite(particle.position)&&Finite(particle.inertia);
    *slot=particle;
}
inline void Burst(const XMFLOAT3& anchor,const XMFLOAT3& relativeVelocity)
{
    const unsigned amount=6u+static_cast<unsigned>(Random()*3.0f);
    for(unsigned n=0;n<amount;++n)Spawn(anchor,relativeVelocity,n);
    extras=2;exitAge=0;cooldown=.6f;
}

// newSample is true only for a new controller-owned contact probe (about 30 Hz).
// Other calls only move/age existing particles and pending timers: they cannot
// confirm contact or spawn. Advection is the low-cloud field's absolute phase;
// 56 * its delta is world displacement, never surface wind multiplied by 16.
inline void Advance(float dt,const XMFLOAT3& velocity,const XMFLOAT2& lowCloudAdvection,
    float occupancy,bool newSample,bool sampleValid=true)
{
    if(!ready||!std::isfinite(dt)||dt<=0)return;
    const float step=std::min(dt,.1f);
    sampleElapsed=std::min(sampleElapsed+step,.5f);
    cooldown=std::max(0.0f,cooldown-step);
    if(extras) {exitAge+=step;if(exitAge>.35f)extras=0;}
    bool acceptSample=false,baseline=false;
    XMFLOAT3 anchor{};
    if(newSample) {
        const float interval=sampleElapsed;
        sampleElapsed=0;
        if(!sampleValid||!Finite(lowCloudAdvection)||!Finite(velocity)||!std::isfinite(occupancy)||
            !Model::ready||!Finite(Model::tailPoints.back())) {
            Suspend();
        } else {
            anchor=Model::tailPoints.back();
            const XMFLOAT3 delta{(lowCloudAdvection.x-previousAdvection.x)*56.0f,0,
                (lowCloudAdvection.y-previousAdvection.y)*56.0f};
            const float jump=Length(delta);
            const float anchorJump=anchorValid?Length(Model::Sub(anchor,previousAnchor)):0;
            baseline=!hasAdvection||interval<=1.e-5f||interval>.25f||!std::isfinite(jump)||
                jump>std::max(16.0f,interval*180.0f)||!std::isfinite(anchorJump)||anchorJump>100.0f;
            if(baseline)Suspend();
            else advectionVelocity=Model::Mul(delta,1/interval);
            previousAdvection=lowCloudAdvection;hasAdvection=true;
            previousAnchor=anchor;anchorValid=true;acceptSample=true;
        }
    }
    MoveParticles(step);
    if(!newSample||!acceptSample)return;
    const float value=std::clamp(occupancy,0.0f,1.0f);
    const auto relativeVelocity=Model::Sub(velocity,advectionVelocity);
    const float speed=Length(relativeVelocity);
    if(!std::isfinite(speed)) {Suspend();return;}
    const bool fast=speed>=FastSpeed;
    if(baseline||!hasContactSample) {
        hasContactSample=true;insideCloud=value>=EnterOccupancy;
        enterSamples=exitSamples=fastSamples=extras=0;
        return;
    }
    if(insideCloud) {
        if(!fast)fastSamples=0;
        else if(value>ExitOccupancy)fastSamples=std::min(fastSamples+1u,3u);
        exitSamples=value<=ExitOccupancy?std::min(exitSamples+1u,2u):0;
        if(exitSamples>=2) {
            // Entry already proved real contact. Requiring another pair of
            // fast interior samples would discard a short, genuine crossing.
            const bool carriedCloud=fast&&fastSamples>=1&&cooldown<=0;
            insideCloud=false;enterSamples=exitSamples=fastSamples=0;
            if(carriedCloud)Burst(anchor,relativeVelocity);
        }
    } else {
        // A strong interior sample can establish a short crossing; weak edges
        // still need two consecutive probes. Both require two clear exit
        // samples, and the first sample after any reset remains baseline-only.
        enterSamples=value>=StrongOccupancy?2u:
            value>=EnterOccupancy?std::min(enterSamples+1u,2u):0;
        if(enterSamples)extras=0;
        if(enterSamples>=2) {
            insideCloud=true;enterSamples=exitSamples=0;fastSamples=fast?1u:0u;
        }
        if(extras) {
            if(!fast)extras=0;
            else {
                const float due=extras==2?.12f:.27f;
                if(exitAge>=due&&exitAge<=.35f) {
                    Spawn(anchor,relativeVelocity,extras==2?8u:9u);--extras;
                }
            }
        }
    }
}
inline void AppendObjects(const XMFLOAT3& cameraEye)
{
    const float density=VisualTuning::CloudWispDensity();
    if(density<=0)return;
    if(!ready||!Model::ready||!Finite(cameraEye)||g_game.flow!=GameFlow::Playing||
        g_game.scene!=SceneKind::WorldMap||!g_shipSprayMistMesh.vertexBuffer||
        !g_shipSprayMistMesh.indexBuffer||!g_shipSprayMistMesh.indexCount)return;
    for(const auto& particle:particles)if(particle.active) {
        if(!Finite(particle.position)||particle.duration<=0||particle.age<0||
            particle.age>=particle.duration)continue;
        const float life=std::clamp(particle.age/particle.duration,0.0f,1.0f);
        // A fast chase camera passes the detached tail puffs quickly. Show the
        // soft shape promptly instead of spending that view window fading in.
        // Apply the session concentration at submission, so detached live
        // wisps respond immediately without changing contact or pool size.
        const float opacity=std::clamp(particle.opacity*Ease(particle.age/.035f)*
            (1-Ease((life-.35f)/.65f))*density,0.0f,1.0f);
        if(opacity<=.002f)continue;
        const float growth=1+(particle.expansion-1)*Ease(life);
        const float width=particle.width*growth,height=width*particle.aspect;
        const auto view=Model::Sub(cameraEye,particle.position);
        if(!Finite(view))continue;
        Object object;
        object.mesh=g_shipSprayMistMesh;
        object.position=particle.position;
        object.rotation={-std::atan2(view.y,std::max(.001f,std::hypot(view.x,view.z))),
            std::atan2(view.x,view.z),particle.roll+particle.spin*particle.age};
        object.scale={width,height,1};
        XMFLOAT3 halfUp;
        XMStoreFloat3(&halfUp,XMVector3TransformNormal(XMVectorSet(0,height*.5f,0,0),
            XMMatrixRotationRollPitchYaw(object.rotation.x,object.rotation.y,object.rotation.z)));
        object.position=Model::Sub(object.position,halfUp);
        object.graphicsGroup=PirateGraphics::RenderGroup::Actors;
        object.directionalShadowDisabled=true;object.excludeFromWaterReflection=true;
        object.softWaterParticle=true;
        object.effectSeed=-1.f; // Atmospheric wisp using the soft-depth pass.
        object.softParticleAge=life;
        object.softParticleKind=static_cast<float>(64u+3u+(particle.variant%8u)*4u);
        object.softParticleStrength=1.25f;
        // Existing soft, environment-lit mist mode. Layer 4 selects metre-based
        // depth intersections; it has no sea-height/water-visibility condition.
        object.softParticleLayer=4.0f;
        object.softParticleLodFade=opacity;
        // Keep generic alpha/additive/late flags false. The sorted soft-particle
        // pass owns blending and depth testing; this is never an IsGlow object.
        if(Finite(object.position)&&Finite(object.rotation)&&Finite(object.scale))
            g_dynamicObjects.push_back(std::move(object));
    }
}
}
