#pragma once
#include "pirate_sky_ravager_effects.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

// Observe follows the final posed tail, after gameplay has committed a step.
// Rendering only projects that history; it cannot sweep, hit, or age anything.
namespace PirateSkyRavager::TailRender
{
inline constexpr std::size_t HistoryCapacity=48,FlashCapacity=4,BandCount=6;
inline constexpr std::size_t FlashRays=6,WindLineCount=12,GustCount=6;
inline constexpr std::size_t AirCount=WindLineCount+GustCount,AirSegments=8,AirBands=4,MaxQuads=1024;
inline constexpr float SampleStep=1.0f/120.0f,TrailLife=.32f,FlashLife=.18f,StripWidth=3.2f;
// 336 swept-strip + 52 contact + 576 air quads = 964, including the live tip.
static_assert(HistoryCapacity*(BandCount+1)+FlashCapacity*(FlashRays*2+1)+
    AirCount*AirSegments*AirBands<=MaxQuads);
static_assert(MaxQuads*4<65536);
struct Snapshot {std::array<XMFLOAT3,3> points{};float age=0;bool beginsStrip=false;};
struct Flash {XMFLOAT3 point{};float age=0,power=1;bool active=false;};
struct AirParcel
{
    XMFLOAT3 centre{},velocity{},axis{},bendDirection{};
    float age=0,life=0,length=0,halfWidth=0,bend=0,opacity=0;
    bool active=false,wide=false;
};
inline RenderMesh mesh;
inline bool ready=false,observing=false,liveValid=false,airSeeded=false;
inline std::array<Snapshot,HistoryCapacity> history{};
inline std::array<Flash,FlashCapacity> flashes{};
inline std::array<AirParcel,AirCount> air{};
inline Snapshot live{},previousAir{};
inline std::size_t count=0;
inline float sampleClock=0,windLineClock=0,gustClock=0;
inline std::uint32_t randomState=0x5441494Cu;

inline void Reset()
{
    history={};flashes={};air={};live=previousAir={};count=0;
    sampleClock=windLineClock=gustClock=0;randomState=0x5441494Cu;
    observing=liveValid=airSeeded=false;
}
inline void Initialize()
{
    if(ready)return;
    mesh=CreateDynamicRenderMesh(Effects::Empty(MaxQuads));ready=true;Reset();
}
inline void Clear() {Reset();mesh={};ready=false;}
inline float Ease(float value)
{const float t=std::clamp(value,0.0f,1.0f);return t*t*(3-2*t);}
inline float Distance(const XMFLOAT3& a,const XMFLOAT3& b)
{const auto delta=Model::Sub(a,b);return std::sqrt(Model::Dot(delta,delta));}
inline float Random01()
{
    randomState^=randomState<<13;randomState^=randomState>>17;randomState^=randomState<<5;
    return float(randomState>>8)*(1.0f/16777216.0f);
}
inline XMFLOAT3 Lerp(const XMFLOAT3& a,const XMFLOAT3& b,float t)
{return Model::Add(a,Model::Mul(Model::Sub(b,a),t));}
inline XMFLOAT3 UnitOr(const XMFLOAT3& value,const XMFLOAT3& fallback)
{
    const float square=Model::Dot(value,value);
    return std::isfinite(square)&&square>1.e-8f?Model::Mul(value,1/std::sqrt(square)):fallback;
}
inline void SpawnAir(bool wide,const Snapshot& before,const Snapshot& after,float dt)
{
    const std::size_t first=wide?WindLineCount:0,last=wide?AirCount:WindLineCount;
    std::size_t slot=last;
    for(std::size_t n=first;n<last;++n)if(!air[n].active) {slot=n;break;}
    if(slot==last)return; // A full pool drops births instead of queuing a burst.
    const float along=.20f+.80f*Random01();
    const std::size_t link=along<.5f?0:1;
    const float u=along*2-float(link);
    const auto oldPoint=Lerp(before.points[link],before.points[link+1],u);
    const auto newPoint=Lerp(after.points[link],after.points[link+1],u);
    const auto velocity=Model::Mul(Model::Sub(newPoint,oldPoint),1/dt);
    const float speed=std::sqrt(Model::Dot(velocity,velocity));
    if(!Model::Finite(velocity)||!std::isfinite(speed)||speed<35.0f)return;
    const float strength=std::clamp((speed-35.0f)/200.0f,0.0f,1.0f);
    if(strength<.04f)return;
    auto& parcel=air[slot];parcel={};parcel.active=true;parcel.wide=wide;
    parcel.axis=UnitOr(velocity,{0,0,1});
    // The curve's plane follows the real distal tail, independent of camera
    // yaw, handedness or world up. Only its soft ribbon width faces the eye.
    parcel.bendDirection=Effects::Across(Model::Sub(after.points[0],after.points[2]),parcel.axis);
    parcel.centre=Lerp(oldPoint,newPoint,.20f+.80f*Random01());
    parcel.centre=Model::Add(parcel.centre,Model::Mul(parcel.bendDirection,
        (Random01()-.5f)*(wide?1.2f:.45f)));
    parcel.velocity=Model::Add(Model::Mul(parcel.axis,std::min(speed*.055f,14.0f)),
        Model::Mul(parcel.bendDirection,(Random01()-.5f)*2.0f));
    parcel.life=wide?.40f+.15f*Random01():.25f+.15f*Random01();
    parcel.length=(wide?8.0f+7.0f*Random01():5.0f+5.0f*Random01())*(.70f+.30f*strength);
    parcel.halfWidth=wide?.65f+.55f*Random01():.060f+.070f*Random01();
    parcel.bend=wide?1.0f+1.0f*Random01():.20f+.40f*Random01();
    parcel.opacity=(wide?.11f+.06f*Random01():.40f+.20f*Random01())*strength;
}
inline void ObserveAir(const Snapshot& next,bool emitting,float dt)
{
    if(!std::isfinite(dt)||dt<=0||dt>.1f) {
        airSeeded=false;windLineClock=gustClock=0;return;
    }
    if(!airSeeded) {previousAir=next;airSeeded=true;return;}
    const auto before=previousAir;previousAir=next;
    float maxTravel=0;
    for(std::size_t n=0;n<next.points.size();++n)
        maxTravel=std::max(maxTravel,Distance(next.points[n],before.points[n]));
    if(!std::isfinite(maxTravel)||maxTravel>std::max(12.0f,Model::length*.75f)) {
        air={};windLineClock=gustClock=0;return;
    }
    const float strength=std::clamp((maxTravel/dt-35.0f)/200.0f,0.0f,1.0f);
    if(!emitting||strength<.04f) {windLineClock=gustClock=0;return;}
    windLineClock+=dt*46.0f*strength;gustClock+=dt*14.0f*strength;
    if(windLineClock>=1) {windLineClock=0;SpawnAir(false,before,next,dt);}
    if(gustClock>=1) {gustClock=0;SpawnAir(true,before,next,dt);}
}
inline void Push(const Snapshot& sample)
{
    if(count==HistoryCapacity) {
        for(std::size_t n=1;n<count;++n)history[n-1]=history[n];
        --count;
    }
    history[count++]=sample;
}
inline void Advance(float dt)
{
    if(!ready||!std::isfinite(dt)||dt<=0)return;
    const float step=std::min(dt,.1f);
    std::size_t kept=0;
    for(std::size_t n=0;n<count;++n) {
        auto sample=history[n];sample.age+=step;
        if(sample.age<TrailLife)history[kept++]=sample;
    }
    count=kept;
    if(liveValid) {live.age+=step;if(live.age>=TrailLife)liveValid=false;}
    if(observing)sampleClock=std::min(sampleClock+step,.1f);
    for(auto& flash:flashes)if(flash.active) {
        flash.age+=step;if(flash.age>=FlashLife)flash.active=false;
    }
    for(auto& parcel:air)if(parcel.active) {
        parcel.age+=step;
        if(parcel.age>=parcel.life) {parcel.active=false;continue;}
        // Detached parcels retain a little of the accepted sweep momentum.
        // They never follow a later tail pose, and pauses add no hidden age.
        parcel.centre=Model::Add(parcel.centre,Model::Mul(parcel.velocity,step));
        parcel.velocity=Model::Mul(parcel.velocity,std::exp(-3.0f*step));
        if(!Model::Finite(parcel.centre))parcel.active=false;
    }
}
inline void Observe(bool emitting,float dt)
{
    if(!ready)return;
    if(!Model::ready||!std::isfinite(Model::length)||Model::length<=0) {Reset();return;}
    static_assert(std::tuple_size<decltype(Model::tailPoints)>::value==5);
    Snapshot next;
    for(std::size_t n=0;n<3;++n) {
        next.points[n]=Model::tailPoints[n+2];
        if(!Model::Finite(next.points[n])) {Reset();return;}
    }
    const float span=Distance(next.points[0],next.points[1])+Distance(next.points[1],next.points[2]);
    if(!std::isfinite(span)||span<.01f||span>std::max(5.0f,Model::length*2)) {Reset();return;}
    ObserveAir(next,emitting,dt);
    if(!emitting) {
        // Preserve a last sub-sample at its actual age when emission ends.
        if(observing&&liveValid&&sampleClock>1.e-6f)Push(live);
        observing=liveValid=false;sampleClock=0;return;
    }
    if(liveValid) {
        const float jump=Distance(live.points[2],next.points[2]);
        if(!std::isfinite(jump)||jump>std::max(12.0f,Model::length*1.5f))Reset();
    }
    if(!observing||!liveValid) {
        next.beginsStrip=true;Push(next);sampleClock=0;
    } else if(sampleClock>=SampleStep) {
        Push(next);sampleClock=0;
    }
    // The live endpoint follows every committed substep, even when it is too
    // soon to add a history sample. Do not retain its boundary marker twice.
    live=next;live.beginsStrip=false;liveValid=observing=true;
}
inline void Hit(const XMFLOAT3& point,float multiplier=1.0f)
{
    if(!ready||!Model::Finite(point))return;
    std::size_t slot=0;
    for(std::size_t n=0;n<FlashCapacity;++n) {
        if(!flashes[n].active) {slot=n;break;}
        if(flashes[n].age>flashes[slot].age)slot=n;
    }
    const float weight=std::isfinite(multiplier)?std::clamp((multiplier-1)/1.4f,0.0f,1.0f):0.0f;
    flashes[slot]={point,0,.85f+.15f*weight,true};
}

struct GlowVertex {XMFLOAT3 world{};float depth=0;};
inline GlowVertex Vertex(const XMFLOAT3& point)
{return {point,Effects::GlowWaterDepth(point)};}
inline void Quad(CpuMesh& cpu,const GlowVertex& a,const GlowVertex& b,
    const GlowVertex& c,const GlowVertex& d,const XMFLOAT4& ca,const XMFLOAT4& cb,
    const XMFLOAT4& cc,const XMFLOAT4& cd)
{
    if(cpu.vertices.size()+4>MaxQuads*4)return;
    const auto la=Model::Sub(a.world,Model::root),lb=Model::Sub(b.world,Model::root);
    const auto lc=Model::Sub(c.world,Model::root),ld=Model::Sub(d.world,Model::root);
    if(!Model::Finite(la)||!Model::Finite(lb)||!Model::Finite(lc)||!Model::Finite(ld)||
        !std::isfinite(a.depth)||!std::isfinite(b.depth)||!std::isfinite(c.depth)||!std::isfinite(d.depth))return;
    Effects::Quad(cpu,la,lb,lc,ld,ca,cb,cc,cd,true,{a.depth,b.depth,c.depth,d.depth});
}
// Walk inward along the two actual distal links. This is a swept strip cut
// from the tail's posed curve, never a circular arc around the camera/body.
inline XMFLOAT3 AlongTail(const Snapshot& sample,float fromTip)
{
    for(std::size_t link=2;link>0;--link) {
        const auto& outer=sample.points[link];const auto& inner=sample.points[link-1];
        const float length=Distance(outer,inner);
        if(fromTip<=length&&length>1.e-5f)
            return Model::Add(outer,Model::Mul(Model::Sub(inner,outer),fromTip/length));
        fromTip=std::max(0.0f,fromTip-length);
    }
    return sample.points[0];
}
inline float Fade(float age)
{const float t=std::clamp(1-age/TrailLife,0.0f,1.0f);return t*t*(3-2*t);}
inline XMFLOAT4 BandColour(float age,std::size_t edge)
{
    constexpr std::array<float,BandCount+1> core{{0,.16f,.64f,1,.64f,.16f,0}};
    const float amount=core[edge];
    return {1.65f+.75f*amount,.22f+2.38f*amount,.30f+2.50f*amount,.28f*amount*Fade(age)};
}
inline void Trail(CpuMesh& cpu,const XMFLOAT3& cameraEye)
{
    std::array<Snapshot,HistoryCapacity+1> samples{};
    std::size_t size=count;
    for(std::size_t n=0;n<count;++n)samples[n]=history[n];
    if(liveValid&&observing&&(!count||history[count-1].age>1.e-6f))samples[size++]=live;
    if(size<2)return;
    struct Section {std::array<GlowVertex,BandCount+1> bands{};GlowVertex left{},right{};};
    std::array<Section,HistoryCapacity+1> sections{};
    XMFLOAT3 previousAcross{};
    for(std::size_t n=0;n<size;++n) {
        const auto& sample=samples[n];auto& section=sections[n];
        const float span=Distance(sample.points[0],sample.points[1])+Distance(sample.points[1],sample.points[2]);
        const float width=std::min(StripWidth,span);
        for(std::size_t band=0;band<=BandCount;++band)
            section.bands[band]=Vertex(AlongTail(sample,width*(1-float(band)/float(BandCount))));
        XMFLOAT3 tangent{};
        if(n>0&&!sample.beginsStrip)tangent=Model::Sub(sample.points[2],samples[n-1].points[2]);
        if(n+1<size&&!samples[n+1].beginsStrip)
            tangent=Model::Add(tangent,Model::Sub(samples[n+1].points[2],sample.points[2]));
        if(Model::Dot(tangent,tangent)<1.e-6f)tangent=Model::Sub(sample.points[2],sample.points[1]);
        tangent=Model::Unit(tangent);
        auto across=Model::Cross(tangent,Model::Sub(cameraEye,sample.points[2]));
        if(Model::Dot(across,across)<1.e-6f)across=Effects::Across(Model::Sub(sample.points[1],sample.points[2]),tangent);
        else across=Model::Unit(across);
        if(n>0&&!sample.beginsStrip&&Model::Dot(across,previousAcross)<0)across=Model::Mul(across,-1);
        previousAcross=across;
        // A narrow luminous outer edge keeps the real swept silhouette legible
        // at an oblique view without replacing the broad strip with a billboard.
        section.left=Vertex(Model::Sub(sample.points[2],Model::Mul(across,.14f)));
        section.right=Vertex(Model::Add(sample.points[2],Model::Mul(across,.14f)));
    }
    for(std::size_t n=0;n+1<size;++n) {
        if(samples[n+1].beginsStrip)continue;
        if(Distance(samples[n].points[2],samples[n+1].points[2])<.001f&&
            Distance(samples[n].points[1],samples[n+1].points[1])<.001f)continue;
        const auto& a=sections[n];const auto& b=sections[n+1];
        for(std::size_t band=0;band<BandCount;++band)
            Quad(cpu,a.bands[band],a.bands[band+1],b.bands[band+1],b.bands[band],
                BandColour(samples[n].age,band),BandColour(samples[n].age,band+1),
                BandColour(samples[n+1].age,band+1),BandColour(samples[n+1].age,band));
        const XMFLOAT4 ca{2.4f,2.6f,2.8f,.36f*Fade(samples[n].age)};
        const XMFLOAT4 cb{2.4f,2.6f,2.8f,.36f*Fade(samples[n+1].age)};
        Quad(cpu,a.left,a.right,b.right,b.left,ca,ca,cb,cb);
    }
}
inline void SweepAir(CpuMesh& cpu,const XMFLOAT3& cameraEye)
{
    constexpr std::array<float,AirBands+1> across{{-1,-.35f,0,.35f,1}};
    constexpr std::array<float,AirBands+1> coverage{{0,.65f,1,.65f,0}};
    for(const auto& parcel:air)if(parcel.active)
    {
        const float life=std::clamp(parcel.age/parcel.life,0.0f,1.0f);
        const float opacity=parcel.opacity*Ease(parcel.age/.035f)*
            Ease((parcel.life-parcel.age)/(parcel.wide?.18f:.13f));
        if(opacity<=.003f)continue;
        const float length=parcel.length*(1+.30f*life);
        const float halfWidth=parcel.halfWidth*(parcel.wide?1+.35f*life:1-.20f*life);
        std::array<std::array<GlowVertex,AirBands+1>,AirSegments+1> sections{};
        XMFLOAT3 previousAcross{};
        for(std::size_t n=0;n<=AirSegments;++n)
        {
            const float t=float(n)/float(AirSegments),angle=DirectX::XM_PI*t;
            const float leaf=n==0||n==AirSegments?0.0f:std::sin(angle);
            const auto point=Model::Add(parcel.centre,Model::Add(Model::Mul(parcel.axis,(t-.5f)*length),
                Model::Mul(parcel.bendDirection,leaf*parcel.bend)));
            const auto tangent=UnitOr(Model::Add(Model::Mul(parcel.axis,length),
                Model::Mul(parcel.bendDirection,std::cos(angle)*DirectX::XM_PI*parcel.bend)),parcel.axis);
            auto widthAxis=UnitOr(Model::Cross(tangent,Model::Sub(cameraEye,point)),
                Effects::Across(parcel.bendDirection,tangent));
            if(n&&Model::Dot(widthAxis,previousAcross)<0)widthAxis=Model::Mul(widthAxis,-1);
            previousAcross=widthAxis;
            const auto width=Model::Mul(widthAxis,halfWidth*std::pow(leaf,.80f));
            for(std::size_t band=0;band<=AirBands;++band)
                sections[n][band]=Vertex(Model::Add(point,Model::Mul(width,across[band])));
        }
        const auto colour=[&](std::size_t band) {
            const float core=coverage[band];
            return parcel.wide?XMFLOAT4{.58f+.35f*core,.95f+.25f*core,1.13f+.25f*core,opacity*core}:
                XMFLOAT4{1.75f+.65f*core,2.20f+.50f*core,2.50f+.50f*core,opacity*core};
        };
        // A tapered leaf at each end and soft width bands avoid a solid fan.
        // Cache the shared world/depth vertices; rendering advances no state.
        for(std::size_t n=0;n<AirSegments;++n)for(std::size_t band=0;band<AirBands;++band)
            Quad(cpu,sections[n][band],sections[n][band+1],sections[n+1][band+1],sections[n+1][band],
                colour(band),colour(band+1),colour(band+1),colour(band));
    }
}
inline void Contact(CpuMesh& cpu,const Flash& flash,const XMFLOAT3& cameraEye)
{
    const float life=std::clamp(flash.age/FlashLife,0.0f,1.0f);
    const float opacity=(1-Ease(life))*std::exp(-flash.age*12);
    auto normal=Model::Sub(cameraEye,flash.point);
    normal=Model::Dot(normal,normal)>1.e-6f?Model::Unit(normal):XMFLOAT3{0,0,1};
    const auto right=Effects::Across({1,0,0},normal),up=Model::Unit(Model::Cross(normal,right));
    const auto centre=Model::Add(flash.point,Model::Mul(normal,.04f));
    const auto point=[&](float x,float y) {return Vertex(Model::Add(centre,Model::Add(Model::Mul(right,x),Model::Mul(up,y))));};
    const auto origin=point(0,0);
    const float radius=(.65f+.55f*Ease(flash.age/.025f))*(1-.40f*life)*flash.power;
    for(std::size_t ray=0;ray<FlashRays;++ray) {
        const float angle=DirectX::XM_2PI*float(ray)/float(FlashRays),x=std::cos(angle),y=std::sin(angle);
        for(int core=0;core<2;++core) {
            const float width=(core?.035f:.11f)*(1-life);
            const XMFLOAT4 colour=core?XMFLOAT4{2.8f,2.9f,3.0f,opacity*.85f}:
                XMFLOAT4{2.1f,.42f,.48f,opacity*.42f};
            Quad(cpu,origin,point(x*radius*.28f-y*width,y*radius*.28f+x*width),point(x*radius,y*radius),
                point(x*radius*.28f+y*width,y*radius*.28f-x*width),colour,colour,colour,colour);
        }
    }
    const float core=.16f*(1-life)*flash.power;
    const XMFLOAT4 colour{2.8f,2.9f,3.0f,opacity*.85f};
    Quad(cpu,point(-core,0),point(0,core),point(core,0),point(0,-core),colour,colour,colour,colour);
}
inline void AppendObjects(const XMFLOAT3& cameraEye)
{
    if(!ready||!Model::ready||!Model::Finite(Model::root)||!Model::Finite(cameraEye))return;
    CpuMesh cpu;cpu.vertices.reserve(MaxQuads*4);cpu.indices.reserve(MaxQuads*12);
    Trail(cpu,cameraEye);
    SweepAir(cpu,cameraEye);
    for(const auto& flash:flashes)if(flash.active)Contact(cpu,flash,cameraEye);
    Effects::Submit(std::move(cpu),mesh,true);
}
}
