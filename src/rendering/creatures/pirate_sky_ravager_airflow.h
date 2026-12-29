#pragma once
#include "rendering/animation/pirate_sky_ravager_model.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace PirateSkyRavager::Airflow
{
inline constexpr std::size_t StreakCount=26,WispCount=6,ParticleCount=StreakCount+WispCount;
inline constexpr std::size_t Segments=8,Bands=4,MaxQuads=ParticleCount*Segments*Bands;
static_assert(MaxQuads*4<65536);
struct Particle
{
    XMFLOAT3 center{},velocity{},axis{},bendDirection{};
    float age=0,life=0,length=0,halfWidth=0,bend=0,opacity=0;
    bool active=false,wide=false;
};
inline std::array<Particle,ParticleCount> particles{};
inline RenderMesh mesh;
inline CpuMesh surface;
inline XMFLOAT3 previousRoot{};
inline float boostBlend=0,streakClock=0,wispClock=0;
inline std::uint32_t randomState=0x534B5941u;
inline bool ready=false,seeded=false;

inline float Random01()
{
    randomState^=randomState<<13;randomState^=randomState>>17;randomState^=randomState<<5;
    return float(randomState>>8)*(1.0f/16777216.0f);
}
inline XMFLOAT3 UnitOr(const XMFLOAT3& value,const XMFLOAT3& fallback)
{
    const float squared=Model::Dot(value,value);
    return std::isfinite(squared)&&squared>1.e-8f?Model::Mul(value,1/std::sqrt(squared)):fallback;
}
inline XMFLOAT3 Perpendicular(const XMFLOAT3& reference,const XMFLOAT3& axis)
{
    auto result=Model::Sub(reference,Model::Mul(axis,Model::Dot(reference,axis)));
    if(Model::Dot(result,result)<1.e-6f) {
        const XMFLOAT3 fallback=std::abs(axis.y)<.85f?XMFLOAT3{0,1,0}:XMFLOAT3{1,0,0};
        result=Model::Sub(fallback,Model::Mul(axis,Model::Dot(fallback,axis)));
    }
    return UnitOr(result,{1,0,0});
}
inline float Smooth(float value)
{value=std::clamp(value,0.0f,1.0f);return value*value*(3-2*value);}
inline void Quad(CpuMesh& cpu,const XMFLOAT3& a,const XMFLOAT3& b,
    const XMFLOAT3& c,const XMFLOAT3& d,const XMFLOAT4& ca,const XMFLOAT4& cb,
    const XMFLOAT4& cc,const XMFLOAT4& cd)
{
    const auto base=static_cast<std::uint16_t>(cpu.vertices.size());
    cpu.vertices.push_back({a,ca,{0,0},{8,0}});cpu.vertices.push_back({b,cb,{0,1},{8,0}});
    cpu.vertices.push_back({c,cc,{1,1},{8,0}});cpu.vertices.push_back({d,cd,{1,0},{8,0}});
    for(const auto index:std::array<std::uint16_t,12>{{0,1,2,0,2,3,2,1,0,3,2,0}})
        cpu.indices.push_back(static_cast<std::uint16_t>(base+index));
}
inline void Reset()
{
    particles={};previousRoot={};boostBlend=streakClock=wispClock=0;
    randomState=0x534B5941u;seeded=false;
    surface.vertices.clear();surface.indices.clear();
}
inline void Initialize()
{
    if(ready)return;
    surface.vertices.reserve(MaxQuads*4);surface.indices.reserve(MaxQuads*12);
    // The immutable IB contains the exact quad prefix used by every later upload.
    for(std::size_t q=0;q<MaxQuads;++q)Quad(surface,{},{},{},{},{},{},{},{});
    mesh=CreateDynamicRenderMesh(surface);ready=true;Reset();
}
inline void Clear()
{Reset();ready=false;mesh={};surface={};}

inline void Spawn(bool wide,const XMFLOAT3& origin,const XMFLOAT3& right,
    const XMFLOAT3& up,const XMFLOAT3& forward,const XMFLOAT3& airAxis,
    const XMFLOAT3& wind,float strength)
{
    const std::size_t first=wide?StreakCount:0,last=wide?ParticleCount:StreakCount;
    for(std::size_t n=first;n<last;++n)if(!particles[n].active)
    {
        auto& p=particles[n];p={};p.active=true;p.wide=wide;
        const float side=Random01()<.5f?-1.0f:1.0f;
        const float lateral=(wide?.40f:.31f)+Random01()*(wide?.16f:.20f);
        const float ahead=.16f+Random01()*.46f;
        const float height=-.025f+Random01()*.20f;
        p.center=Model::Add(origin,Model::Mul(Model::Add(Model::Mul(right,side*lateral),
            Model::Add(Model::Mul(up,height),Model::Mul(forward,ahead))),Model::length));
        p.axis=airAxis;
        p.bendDirection=Perpendicular(Model::Add(Model::Mul(right,side),Model::Mul(up,.1f+Random01()*.4f)),airAxis);
        // Air parcels stay in world space after birth; the flying body passes them.
        p.velocity=Model::Add(Model::Mul(wind,.55f),Model::Mul(airAxis,4.0f+Random01()*6.0f));
        p.life=wide?.50f+Random01()*.18f:.30f+Random01()*.22f;
        p.length=Model::length*(wide?.36f+Random01()*.22f:.16f+Random01()*.18f)*(.75f+.25f*strength);
        p.halfWidth=Model::length*(wide?.007f+Random01()*.005f:.0018f+Random01()*.0014f);
        p.bend=Model::length*(wide?.025f+Random01()*.025f:.004f+Random01()*.008f);
        // Store the birth strength so releasing boost does not switch off live lines.
        p.opacity=(wide?.055f+Random01()*.025f:.19f+Random01()*.07f)*boostBlend*strength;
        return;
    }
}
inline void Advance(float dt,const XMFLOAT3& velocity,const XMFLOAT3& wind,bool isBoosting)
{
    if(!ready)return;
    if(!Model::ready||!Model::Finite(Model::root)||!std::isfinite(Model::length)||Model::length<=0) {Reset();return;}
    if(!std::isfinite(dt)||dt<=0||!Model::Finite(velocity)||!Model::Finite(wind))return;
    dt=std::min(dt,.1f);
    const auto displacement=Model::Sub(Model::root,previousRoot);
    if(!seeded||Model::Dot(displacement,displacement)>Model::length*Model::length*.64f) {
        Reset();previousRoot=Model::root;seeded=true;
    }
    const auto& frame=Model::world[0];
    const auto right=UnitOr({frame._11,frame._12,frame._13},{1,0,0});
    const auto up=UnitOr({frame._21,frame._22,frame._23},{0,1,0});
    const auto forward=UnitOr({frame._31,frame._32,frame._33},{0,0,1});
    const auto air=Model::Sub(wind,velocity);
    const float speedSquared=Model::Dot(air,air);
    if(!std::isfinite(speedSquared)) {Reset();return;}
    const auto axis=UnitOr(air,Model::Mul(forward,-1));
    const float strength=std::clamp(std::sqrt(speedSquared)/140.0f,.35f,1.0f);
    const auto rootDelta=Model::Sub(Model::root,previousRoot);
    const int steps=std::max(1,int(std::ceil(dt*120.0f)));
    const float h=dt/float(steps);
    for(int step=0;step<steps;++step)
    {
        boostBlend+=((isBoosting?1.0f:0.0f)-boostBlend)*(1-std::exp(-12.0f*h));
        for(auto& p:particles)if(p.active) {
            p.age+=h;
            if(p.age>=p.life) {p.active=false;continue;}
            p.center=Model::Add(p.center,Model::Mul(p.velocity,h));
            if(!Model::Finite(p.center))p.active=false;
        }
        if(!isBoosting) {streakClock=wispClock=0;continue;}
        const auto origin=Model::Add(previousRoot,Model::Mul(rootDelta,float(step+1)/float(steps)));
        streakClock+=h*48.0f*boostBlend*strength;wispClock+=h*6.0f*boostBlend*strength;
        if(streakClock>=1) {streakClock-=1;Spawn(false,origin,right,up,forward,axis,wind,strength);}
        if(wispClock>=1) {wispClock-=1;Spawn(true,origin,right,up,forward,axis,wind,strength);}
    }
    previousRoot=Model::root;
}

inline void AppendObjects(const XMFLOAT3& eye)
{
    if(!ready||!seeded||!Model::ready||!Model::Finite(Model::root)||!Model::Finite(eye))return;
    surface.vertices.clear();surface.indices.clear();
    constexpr std::array<float,Bands+1> across{{-1,-.35f,0,.35f,1}};
    constexpr std::array<float,Bands+1> coverage{{0,.65f,1,.65f,0}};
    for(const auto& p:particles)if(p.active)
    {
        const float fade=Smooth(p.age/.075f)*Smooth((p.life-p.age)/(p.wide?.20f:.14f));
        const float alpha=p.opacity*fade;
        if(alpha<=.003f)continue;
        std::array<XMFLOAT3,Segments+1> points{},widths{};
        XMFLOAT3 previousAcross{};
        for(std::size_t i=0;i<=Segments;++i)
        {
            const float t=float(i)/float(Segments),angle=DirectX::XM_PI*t;
            const float arc=(i==0||i==Segments)?0.0f:std::sin(angle);
            const auto point=Model::Add(p.center,Model::Add(Model::Mul(p.axis,(t-.5f)*p.length),
                Model::Mul(p.bendDirection,arc*p.bend)));
            const auto tangent=UnitOr(Model::Add(Model::Mul(p.axis,p.length),
                Model::Mul(p.bendDirection,std::cos(angle)*DirectX::XM_PI*p.bend)),p.axis);
            auto widthAxis=UnitOr(Model::Cross(tangent,Model::Sub(eye,point)),Perpendicular(p.bendDirection,tangent));
            if(i&&Model::Dot(widthAxis,previousAcross)<0)widthAxis=Model::Mul(widthAxis,-1);
            previousAcross=widthAxis;
            points[i]=Model::Sub(point,Model::root);
            widths[i]=Model::Mul(widthAxis,p.halfWidth*std::pow(arc,.8f));
        }
        const auto color=[&](std::size_t band) {
            const float core=coverage[band];
            return XMFLOAT4{.47f+.28f*core,.73f+.13f*core,.87f+.08f*core,alpha*core};
        };
        // Each curved strip has a soft cross-section and closes to a leaf tip at both ends.
        // No lifetime, position, random state, or boost state is advanced by rendering.
        for(std::size_t i=0;i<Segments;++i)for(std::size_t band=0;band<Bands;++band)
            Quad(surface,Model::Add(points[i],Model::Mul(widths[i],across[band])),
                Model::Add(points[i],Model::Mul(widths[i],across[band+1])),
                Model::Add(points[i+1],Model::Mul(widths[i+1],across[band+1])),
                Model::Add(points[i+1],Model::Mul(widths[i+1],across[band])),
                color(band),color(band+1),color(band+1),color(band));
    }
    if(surface.indices.empty())return;
    UpdateDynamicRenderMeshVertices(mesh,surface);
    mesh.indexCount=static_cast<UINT>(surface.indices.size());mesh.vertexCount=static_cast<UINT>(surface.vertices.size());
    const auto bounds=PirateRender::ComputeRenderMeshLocalBoundsCpu(surface.vertices);
    mesh.localBoundsCenter=bounds.center;mesh.localBoundsRadius=bounds.radius;
    mesh.localBoundsMinY=bounds.minY;mesh.localBoundsMaxY=bounds.maxY;
    Object object;object.mesh=mesh;object.position=Model::root;
    object.graphicsGroup=PirateGraphics::RenderGroup::Actors;
    object.alphaBlended=object.additiveBlended=object.renderAfterWeather=true;
    object.excludeFromWaterReflection=object.directionalShadowDisabled=true;
    g_dynamicObjects.push_back(std::move(object));
}
}
