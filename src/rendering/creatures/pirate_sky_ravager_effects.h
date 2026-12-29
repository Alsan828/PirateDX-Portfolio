#pragma once
#include "rendering/animation/pirate_sky_ravager_model.h"
#include "pirate_sky_ravager_airflow.h"
#include "diagnostics/performance/pirate_rebuild_observation.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include "pirate_sky_water_directions.h"
#include "gameplay/environment/pirate_ambient_water_ceiling_cpu.h"
#include <optional>

namespace PirateSkyRavager::Effects
{
inline constexpr bool RibbonsEnabled=false;
inline constexpr std::size_t RibbonCount=8,NodeCount=25,CurveSteps=3,TrailCapacity=144;
inline constexpr std::size_t CurveCount=(NodeCount-1)*CurveSteps+1;
inline constexpr float TrailLife=1.15f,SampleStep=1.0f/120.0f;
static_assert(float(TrailCapacity-2)*SampleStep>TrailLife);
struct RibbonSpec {Model::Part part;XMFLOAT3 local;float length,width,phase;};
// Locations lie on the authored body, fin tips, and tail. They use the same
// articulated matrices as the solid plates, rather than independent root offsets.
inline constexpr std::array<RibbonSpec,RibbonCount> specs{{
    {Model::Part::Body,{-.022251044f,.009035984f,.064912823f},.55f,.014f,0},
    {Model::Part::Body,{ .022251044f,.009035984f,.064912823f},.52f,.013f,1.7f},
    {Model::Part::SpineB,{-.011667383f,.001603112f,-.034912088f},.38f,.010f,2.4f},
    {Model::Part::SpineB,{ .012223274f,.000695755f,-.034824004f},.41f,.011f,4.1f},
    {Model::Part::LeftFin,{-.075958369f,-.059676212f,-.152711612f},.48f,.012f,2.9f},
    {Model::Part::RightFin,{ .075958369f,-.059676212f,-.152711612f},.46f,.012f,.8f},
    {Model::Part::TailTip,{-.053912859f,.084297571f,-.174679822f},.30f,.008f,3.6f},
    {Model::Part::TailTip,{ .057632167f,.091737651f,-.172859370f},.33f,.009f,5.2f}
}};
static_assert(PirateSkyRavagerBaseModel::kModelRevision==1,
    "Review eye sockets and streamer surface anchors after a model revision.");
struct Ribbon
{
    std::array<XMFLOAT3,NodeCount> points{},previous{};
    XMFLOAT3 anchor{},rootAcross{};
};
struct TrailPoint {std::array<XMFLOAT3,2> eyes{};float age=0;};
inline std::array<Ribbon,RibbonCount> ribbons{};
inline std::array<TrailPoint,TrailCapacity> trail{};
inline std::size_t trailCount=0;
inline float flutterPhase=0,ripplePhase=0,sampleClock=0,previousStep=SampleStep;
inline float airStrength=0;
inline float boostBlend=0;
inline XMFLOAT3 previousRoot{},flowDirection{};
inline RenderMesh ribbonMesh,trailMesh,eyeMesh;
inline CpuMesh trailStaging,eyeStaging;
inline bool ready=false,seeded=false;
inline constexpr std::size_t RibbonQuads=RibbonCount*(CurveCount-1)*3;
// The current eye socket adds a live endpoint ahead of the sampled history.
inline constexpr std::size_t TrailQuads=2*TrailCapacity*6*2;
inline constexpr std::size_t EyeRows=8,EyeColumns=12;
inline constexpr std::size_t EyeVertices=4*(EyeRows+1)*(EyeColumns+1),EyeIndices=4*EyeRows*EyeColumns*6;
static_assert(RibbonQuads*4<65536&&TrailQuads*4<65536&&EyeVertices<65536);

struct WaterReplaySources : CaptainWaterDefaultSourcesCpu {
    FftOceanCell recorded{};
    FftOceanCell Fft(float,float,float) const {return recorded;}
};
struct WaterDirections : SkyWaterDirectionSources<CaptainWaterDefaultSourcesCpu,kOceanSpectrum.size()> {
    mutable FftOceanCell recorded{};
    mutable std::uint64_t sampleChecks=0,sampleFailures=0;
    mutable std::vector<float> expectedHeights;
    mutable std::size_t replayCursor=0;
    mutable bool replayHeights=false;
    // This object lives for one submission. The first actual mesh sample
    // advances the normal water history before any height bound is read.
    mutable std::optional<AmbientProbeWaveHeights<CaptainWaterDefaultSourcesCpu>> frame;
    mutable bool hasSurfaceSample = false;
    mutable std::optional<float> seaCeiling;

    float Ceiling() const
    {
        if (validate || replayHeights || !hasSurfaceSample)
            return std::numeric_limits<float>::infinity();
        if (!seaCeiling) {
            const auto generation = SelectOriginalWaterHistoryProducerOwnerCpu()->FftHistory().generation;
            seaCeiling = AmbientSeaHeightCeilingCpu(CaptainWaterDefaultSourcesCpu{}, g_game.timeSeconds,
                AmbientFftAbsCeilingCpu(generation));
        }
        return *seaCeiling;
    }

    float DryDepth(const XMFLOAT3& world) const
    {
        // Each omitted ambient spectrum lookup used to advance this exact
        // FFT history. Preserve updates, generation publication and diagnostics.
        (void)world;
        FftOceanDefaultSourcesOriginalCpu{}.Update(g_game.timeSeconds);
        return -1.0f;
    }

    FftOceanCell Fft(float x,float z,float time) const {
        recorded=CaptainWaterDefaultSourcesCpu::Fft(x,z,time);return recorded;
    }
    float Height(float x,float z,float time) const {
        if(replayHeights){if(replayCursor>=expectedHeights.size()){++sampleFailures;return 0;}
            return expectedHeights[replayCursor++];}
        if (!validate) {
            if (!frame) frame.emplace(time);
            const float height=frame->HeightAt(x,z);
            hasSurfaceSample=true;
            return height;
        }
        const auto actual=OceanSpectrumSampleAtOriginalCpu(*this,x,z,time);
        if(validate) {
            // Replay only the already-observed FFT payload. No second Update,
            // generation publication, or changed request order is introduced.
            WaterReplaySources replay;replay.recorded=recorded;
            const auto expected=OceanSpectrumSampleAtOriginalCpu(replay,x,z,time);
            ++sampleChecks;
            const auto same=[](float a,float b){return std::memcmp(&a,&b,sizeof(float))==0;};
            if(!same(actual.height,expected.height)||!same(actual.slopeX,expected.slopeX)||
               !same(actual.slopeZ,expected.slopeZ)||!same(actual.crest,expected.crest))++sampleFailures;
            expectedHeights.push_back(expected.height);
            return actual.height;
        }
        return actual.height;
    }
};
inline bool waterDirectionsEnabled=true,waterDirectionsValidate=false;
inline std::uint64_t waterDirectionValidationFrames=0,waterDirectionChecks=0,waterDirectionFailures=0,waterSampleChecks=0,waterSampleFailures=0;
inline std::uint64_t waterMeshChecks=0,waterMeshFailures=0;
inline float nextWaterValidationTime=0;

inline float GlowWaterDepth(const XMFLOAT3& world,const WaterDirections* directions=nullptr)
{
    if(SceneRebuildObservation::active)++SceneRebuildObservation::current.skyGlowWaterQueries;
    const float height=directions
        ?directions->Height(world.x,world.z,g_game.timeSeconds)
        :SeaWaveHeightAt(world.x,world.z,g_game.timeSeconds);
    return (std::isfinite(height)?height:0.0f)-world.y;
}

inline XMFLOAT3 Anchor(std::size_t n)
{return Model::Transform(specs[n].local,Model::world[static_cast<std::size_t>(specs[n].part)]);}
inline XMFLOAT3 Back()
{
    const auto& m=Model::world[0];return Model::Unit({-m._31,-m._32,-m._33});
}
inline XMFLOAT3 Across(const XMFLOAT3& reference,const XMFLOAT3& tangent)
{
    auto result=Model::Sub(reference,Model::Mul(tangent,Model::Dot(reference,tangent)));
    if(Model::Dot(result,result)<1.e-6f) {
        const XMFLOAT3 axis=std::abs(tangent.y)<.85f?XMFLOAT3{0,1,0}:XMFLOAT3{1,0,0};
        result=Model::Sub(axis,Model::Mul(tangent,Model::Dot(axis,tangent)));
    }
    return Model::Unit(result);
}
inline void Quad(CpuMesh& mesh,const XMFLOAT3& a,const XMFLOAT3& b,
    const XMFLOAT3& c,const XMFLOAT3& d,const XMFLOAT4& ca,
    const XMFLOAT4& cb,const XMFLOAT4& cc,const XMFLOAT4& cd,bool glow,const XMFLOAT4& depths={},bool writeIndices=true)
{
    const auto base=static_cast<std::uint16_t>(mesh.vertices.size());
    // Flags 11 identify this form's red glow. Positive signed depth feeds its
    // underwater auxiliary layer; the ordinary late pass keeps the full glow.
    const float flag=glow?11.0f:0.0f;
    mesh.vertices.push_back({a,ca,{0,0},{flag,depths.x}});mesh.vertices.push_back({b,cb,{0,1},{flag,depths.y}});
    mesh.vertices.push_back({c,cc,{1,1},{flag,depths.z}});mesh.vertices.push_back({d,cd,{1,0},{flag,depths.w}});
    if (!writeIndices) return; // The trail's immutable GPU indices already contain this quad.
    // Two-sided physical streamers and glow strips, sharing the four vertices.
    const std::array<std::uint16_t,12> local{{0,1,2,0,2,3,2,1,0,3,2,0}};
    for(const auto index:local)mesh.indices.push_back(static_cast<std::uint16_t>(base+index));
}
inline CpuMesh Empty(std::size_t quads)
{
    CpuMesh mesh;mesh.vertices.reserve(quads*4);mesh.indices.reserve(quads*12);
    for(std::size_t n=0;n<quads;++n)Quad(mesh,{},{},{},{},{},{},{},{},false);
    return mesh;
}
inline XMFLOAT3 EyeDirection(std::size_t y,std::size_t x)
{
    const float latitude=DirectX::XM_PI*float(y)/float(EyeRows),longitude=DirectX::XM_2PI*float(x)/float(EyeColumns);
    return {std::sin(latitude)*std::cos(longitude),std::cos(latitude),
        std::sin(latitude)*std::sin(longitude)};
}
inline const auto& EyeUnitDirections()
{
    static const auto directions=[]{
        std::array<XMFLOAT3,(EyeRows+1)*(EyeColumns+1)> result{};
        for(std::size_t y=0;y<=EyeRows;++y)for(std::size_t x=0;x<=EyeColumns;++x)
            result[y*(EyeColumns+1)+x]=EyeDirection(y,x);
        return result;
    }();
    return directions;
}

inline void EyeSurface(CpuMesh& mesh,bool sampleWater,const WaterDirections* directions,bool writeIndices)
{
    SceneRebuildObservation::DetailScope observer(SceneRebuildObservation::DetailStage::SkyEye);
    mesh.vertices.clear();
    mesh.vertices.reserve(EyeVertices);
    if (writeIndices) {mesh.indices.clear();mesh.indices.reserve(EyeIndices);}
    // Both cores and halos share one dynamic stream. Alpha used to be the
    // per-object effectOpacity; baking it per sphere preserves that envelope.
    for(const auto& socket:Model::eyes)for(int halo=0;halo<2;++halo)
    {
        const auto base=static_cast<std::uint16_t>(mesh.vertices.size());
        const float radius=Model::length*(halo?.0080f+.0025f*boostBlend:.0040f+.0005f*boostBlend);
        const float sphereBottom=socket.y-std::abs(radius)*1.00001f;
        const bool entirelyDry=sampleWater && directions && std::isfinite(sphereBottom) &&
            sphereBottom>directions->Ceiling();
        const float opacity=halo?.08f+.12f*boostBlend:.30f+.70f*boostBlend;
        for(std::size_t y=0;y<=EyeRows;++y)for(std::size_t x=0;x<=EyeColumns;++x)
        {
            const auto direction=writeIndices ? EyeDirection(y,x) : EyeUnitDirections()[y*(EyeColumns+1)+x];
            const auto world=Model::Add(socket,Model::Mul(direction,radius));
            mesh.vertices.push_back({Model::Sub(world,Model::root),{3.4f,.085f,.025f,opacity},
                {0,0},{11,entirelyDry?directions->DryDepth(world):(sampleWater?GlowWaterDepth(world,directions):0.0f)}});
        }
        if (!writeIndices) continue;
        for(std::size_t y=0;y<EyeRows;++y)for(std::size_t x=0;x<EyeColumns;++x)
        {
            const auto a=static_cast<std::uint16_t>(base+y*(EyeColumns+1)+x);
            const auto b=static_cast<std::uint16_t>(a+EyeColumns+1);
            for(const auto i:std::array<std::uint16_t,6>{{a,static_cast<std::uint16_t>(a+1),b,
                static_cast<std::uint16_t>(a+1),static_cast<std::uint16_t>(b+1),b}})mesh.indices.push_back(i);
        }
    }
}
inline void Reset()
{
    Airflow::Reset();
    trailCount=0;flutterPhase=ripplePhase=sampleClock=0;previousStep=SampleStep;
    airStrength=boostBlend=0;seeded=false;previousRoot=Model::root;flowDirection={};
    if(!Model::ready)return;
    if constexpr(RibbonsEnabled) {
        const auto back=Back();flowDirection=back;
        for(std::size_t r=0;r<RibbonCount;++r)
        {
            auto& ribbon=ribbons[r];ribbon.anchor=Anchor(r);
            const auto& frame=Model::world[static_cast<std::size_t>(specs[r].part)];
            ribbon.rootAcross=Across(Model::Unit({frame._21,frame._22,frame._23}),back);
            const float segment=Model::length*specs[r].length/float(NodeCount-1);
            for(std::size_t n=0;n<NodeCount;++n)
                ribbon.points[n]=ribbon.previous[n]=Model::Add(ribbon.anchor,Model::Mul(back,segment*float(n)));
        }
    }
    trail[0]={Model::eyes,0};trailCount=1;seeded=true;
}
inline void Initialize()
{
    if(ready)return;
    if constexpr(RibbonsEnabled)ribbonMesh=CreateDynamicRenderMesh(Empty(RibbonQuads));
    trailStaging=Empty(TrailQuads);
    trailMesh=CreateDynamicRenderMesh(trailStaging);
    EyeSurface(eyeStaging,false,nullptr,true);
    eyeMesh=CreateDynamicRenderMesh(eyeStaging);Airflow::Initialize();ready=true;Reset();
}
inline void Clear()
{
    Airflow::Clear();
    ready=seeded=false;ribbonMesh={};trailMesh={};eyeMesh={};ribbons={};trail={};
    trailCount=0;flutterPhase=ripplePhase=sampleClock=airStrength=boostBlend=0;previousStep=SampleStep;
    previousRoot=flowDirection={};
}
inline void AdvanceRibbons(float dt,const XMFLOAT3& velocity,const XMFLOAT3& wind)
{
    const int steps=std::max(1,int(std::ceil(dt*120)));const float h=dt/float(steps);
    const auto air=Model::Sub(wind,velocity);
    const auto desiredFlow=Model::Dot(air,air)>.01f?Model::Unit(air):Back();
    const float desiredStrength=std::clamp(std::sqrt(Model::Dot(air,air))/100.0f,.15f,1.7f);
    std::array<XMFLOAT3,RibbonCount> oldAnchors{},newAnchors{};
    for(std::size_t r=0;r<RibbonCount;++r) {oldAnchors[r]=ribbons[r].anchor;newAnchors[r]=Anchor(r);}
    for(int step=0;step<steps;++step)
    {
        const float response=1-std::exp(-4.5f*h);
        flowDirection=Model::Unit(Model::Add(flowDirection,Model::Mul(Model::Sub(desiredFlow,flowDirection),response)));
        airStrength+=(desiredStrength-airStrength)*response;
        // Integrate frequency instead of multiplying total time by a changing
        // air speed. Acceleration can no longer jump every node's wave phase.
        flutterPhase=std::remainder(flutterPhase+h*(2.8f+airStrength*.8f),DirectX::XM_2PI);
        ripplePhase=std::remainder(ripplePhase+h*(6.2f+airStrength),DirectX::XM_2PI);
        const auto back=flowDirection;
        const auto side=Model::Unit(Model::Cross(back,Across({0,1,0},back)));
        for(std::size_t r=0;r<RibbonCount;++r)
        {
            auto& ribbon=ribbons[r];
            const auto anchor=Model::Add(oldAnchors[r],Model::Mul(Model::Sub(newAnchors[r],oldAnchors[r]),float(step+1)/float(steps)));
            const auto anchorStep=Model::Sub(anchor,ribbon.anchor);
            const float segment=Model::length*specs[r].length/float(NodeCount-1);
            ribbon.anchor=anchor;ribbon.points[0]=ribbon.previous[0]=anchor;
            for(std::size_t n=1;n<NodeCount;++n)
            {
                const float fraction=float(n)/float(NodeCount-1);
                // Carry the near-root fabric with its attachment. The tip
                // retains more inertia, forming a continuous curve in turns.
                const auto carried=Model::Mul(anchorStep,std::exp(-2.3f*fraction));
                ribbon.points[n]=Model::Add(ribbon.points[n],carried);
                ribbon.previous[n]=Model::Add(ribbon.previous[n],carried);
                const float envelope=fraction*fraction*(3-2*fraction);
                const float flutter=std::sin(flutterPhase-fraction*3.8f+specs[r].phase)+
                    .18f*std::sin(ripplePhase-fraction*8.0f+specs[r].phase);
                auto target=Model::Add(anchor,Model::Mul(back,segment*float(n)));
                target=Model::Add(target,Model::Mul(side,flutter*Model::length*.030f*envelope));
                target.y-=Model::length*.035f*fraction*fraction/(1+airStrength);
                const auto old=ribbon.points[n];
                const auto inertia=Model::Mul(Model::Sub(old,ribbon.previous[n]),
                    (h/std::max(previousStep,1.e-5f))*std::exp(-(5.5f-1.5f*fraction)*h));
                const auto acceleration=Model::Mul(Model::Sub(target,old),26.0f-15.0f*fraction);
                ribbon.points[n]=Model::Add(Model::Add(old,inertia),Model::Mul(acceleration,h*h));
                ribbon.previous[n]=old;
            }
            const auto predicted=ribbon.points;
            // Alternating passes avoid accumulating all constraint error at
            // the root. A light bend constraint suppresses individual hinges.
            for(int pass=0;pass<8;++pass)
            {
                ribbon.points[0]=anchor;
                for(std::size_t index=1;index<NodeCount;++index)
                {
                    const std::size_t n=(pass&1)?NodeCount-index:index;
                    const auto delta=Model::Sub(ribbon.points[n],ribbon.points[n-1]);
                    const float distance=std::sqrt(std::max(Model::Dot(delta,delta),1.e-10f));
                    const auto correction=Model::Mul(delta,(distance-segment)/distance);
                    if(n==1)ribbon.points[n]=Model::Sub(ribbon.points[n],correction);
                    else
                    {
                        ribbon.points[n-1]=Model::Add(ribbon.points[n-1],Model::Mul(correction,.5f));
                        ribbon.points[n]=Model::Sub(ribbon.points[n],Model::Mul(correction,.5f));
                    }
                }
                if(pass<6)for(std::size_t n=1;n+1<NodeCount;++n) {
                    const auto midpoint=Model::Mul(Model::Add(ribbon.points[n-1],ribbon.points[n+1]),.5f);
                    ribbon.points[n]=Model::Add(ribbon.points[n],Model::Mul(Model::Sub(midpoint,ribbon.points[n]),.08f));
                }
            }
            ribbon.points[0]=ribbon.previous[0]=anchor;
            for(std::size_t n=1;n<NodeCount;++n) {
                const auto delta=Model::Sub(ribbon.points[n],ribbon.points[n-1]);
                const auto direction=Model::Dot(delta,delta)>1.e-8f?Model::Unit(delta):back;
                ribbon.points[n]=Model::Add(ribbon.points[n-1],Model::Mul(direction,segment));
                // Most constraint correction is positional, not extra energy
                // to fling the fabric forward on the following substep.
                ribbon.previous[n]=Model::Add(ribbon.previous[n],Model::Mul(Model::Sub(ribbon.points[n],predicted[n]),.85f));
            }
            const auto& frame=Model::world[static_cast<std::size_t>(specs[r].part)];
            const auto tangent=Model::Unit(Model::Sub(ribbon.points[1],ribbon.points[0]));
            auto desiredAcross=Across({frame._21,frame._22,frame._23},tangent);
            if(Model::Dot(desiredAcross,ribbon.rootAcross)<0)desiredAcross=Model::Mul(desiredAcross,-1);
            ribbon.rootAcross=Across(Model::Add(ribbon.rootAcross,Model::Mul(Model::Sub(desiredAcross,ribbon.rootAcross),1-std::exp(-8*h))),tangent);
        }
        previousStep=h;
    }
}
inline void Advance(float dt,const XMFLOAT3& velocity,const XMFLOAT3& wind,bool isBoosting)
{
    if(!ready||!Model::ready||!std::isfinite(dt)||dt<=0||!Model::Finite(velocity)||!Model::Finite(wind))return;
    if(!seeded||Model::Dot(Model::Sub(Model::root,previousRoot),Model::Sub(Model::root,previousRoot))>
        Model::length*Model::length*.25f)Reset();
    previousRoot=Model::root;
    dt=std::min(dt,.05f);
    // The controller owns actual boost activation. Rendering only reads this
    // short transition; holding a key alone cannot brighten the eyes/trail.
    const float target=isBoosting?1.0f:0.0f;
    boostBlend=std::clamp(boostBlend+(target-boostBlend)*(1-std::exp(-(isBoosting?12.0f:8.0f)*dt)),0.0f,1.0f);
    Airflow::Advance(dt,velocity,wind,isBoosting);
    if constexpr(RibbonsEnabled)AdvanceRibbons(dt,velocity,wind);
    for(std::size_t n=0;n<trailCount;++n)trail[n].age+=dt;
    while(trailCount>0&&trail[trailCount-1].age>=TrailLife)--trailCount;
    sampleClock+=dt;
    // Controller supplies <=1/120 s poses. A larger external step still adds
    // only one true socket sample, never fabricated positions between turns.
    if(sampleClock>=SampleStep||trailCount==0)
    {
        sampleClock=std::fmod(sampleClock,SampleStep);
        trailCount=std::min(trailCount+1,TrailCapacity);
        for(std::size_t n=trailCount-1;n>0;--n)trail[n]=trail[n-1];
        trail[0]={Model::eyes,0};
    }
}

inline XMFLOAT3 CurvePoint(const Ribbon& ribbon,std::size_t segment,float t)
{
    const auto& a=ribbon.points[segment];const auto& b=ribbon.points[segment+1];
    const auto before=ribbon.points[segment?segment-1:0];
    const auto after=ribbon.points[std::min(segment+2,NodeCount-1)];
    const float length=std::sqrt(Model::Dot(Model::Sub(b,a),Model::Sub(b,a)));
    const auto tangent=[&](const XMFLOAT3& delta) {
        const float size=std::sqrt(Model::Dot(delta,delta));
        return Model::Mul(delta,std::min(.5f,length/std::max(size,1.e-6f)));
    };
    const auto m0=tangent(Model::Sub(b,before)),m1=tangent(Model::Sub(after,a));
    const float t2=t*t,t3=t2*t;
    return Model::Add(Model::Add(Model::Mul(a,2*t3-3*t2+1),Model::Mul(m0,t3-2*t2+t)),
        Model::Add(Model::Mul(b,-2*t3+3*t2),Model::Mul(m1,t3-t2)));
}

inline CpuMesh RibbonSurface()
{
    CpuMesh mesh;mesh.vertices.reserve(RibbonQuads*4);mesh.indices.reserve(RibbonQuads*12);
    for(std::size_t r=0;r<RibbonCount;++r)
    {
        const auto& ribbon=ribbons[r];
        std::array<XMFLOAT3,CurveCount> points{},widths{};
        for(std::size_t n=0;n+1<CurveCount;++n)
            points[n]=CurvePoint(ribbon,n/CurveSteps,float(n%CurveSteps)/float(CurveSteps));
        points.back()=ribbon.points.back();
        auto carriedAcross=ribbon.rootAcross;
        for(std::size_t n=0;n<CurveCount;++n)
        {
            const auto tangent=Model::Unit(Model::Sub(points[std::min(n+1,CurveCount-1)],points[n?n-1:0]));
            // Transport the cross-section along the curve. Reprojecting the
            // body's up axis independently at every node could flip a strip.
            auto across=Across(carriedAcross,tangent);
            if(Model::Dot(across,carriedAcross)<0)across=Model::Mul(across,-1);
            carriedAcross=across;
            const float t=float(n)/float(CurveCount-1);
            const float twist=.22f*std::sin(flutterPhase-t*4+specs[r].phase)*t;
            across=Model::Add(Model::Mul(across,std::cos(twist)),
                Model::Mul(Model::Cross(tangent,across),std::sin(twist)));
            const float taper=(1-t)*(1-t)*.78f+.22f*(1-t);
            widths[n]=Model::Mul(Model::Unit(across),Model::length*specs[r].width*.5f*taper);
        }
        constexpr std::array<float,4> bands{{-1,-.78f,.78f,1}};
        for(std::size_t n=0;n+1<CurveCount;++n)for(std::size_t band=0;band<3;++band)
        {
            const auto a=Model::Sub(points[n],Model::root),b=Model::Sub(points[n+1],Model::root);
            const bool silver=band!=1;
            const XMFLOAT4 color=silver?XMFLOAT4{.56f,.54f,.55f,1}:XMFLOAT4{.14f,.13f,.15f,1};
            Quad(mesh,Model::Add(a,Model::Mul(widths[n],bands[band])),
                Model::Add(a,Model::Mul(widths[n],bands[band+1])),
                Model::Add(b,Model::Mul(widths[n+1],bands[band+1])),
                Model::Add(b,Model::Mul(widths[n+1],bands[band])),color,color,color,color,false);
        }
    }
    return mesh;
}
inline void TrailSurface(CpuMesh& mesh,const XMFLOAT3& eye,const WaterDirections* directions,bool writeIndices)
{
    SceneRebuildObservation::DetailScope observer(SceneRebuildObservation::DetailStage::SkyTrail);
    if(SceneRebuildObservation::active)SceneRebuildObservation::current.skyHistoryPoints+=trailCount;
    mesh.vertices.clear();
    mesh.vertices.reserve(TrailQuads*4);
    if (writeIndices) {mesh.indices.clear();mesh.indices.reserve(TrailQuads*12);}
    constexpr std::array<float,7> across{{-1,-.52f,-.15f,0,.15f,.52f,1}};
    constexpr std::array<float,7> coverage{{0,.30f,.95f,1,.95f,.30f,0}};
    constexpr std::array<float,7> core{{0,0,.8f,1,.8f,0,0}};
    for(std::size_t socket=0;socket<2;++socket)
    {
        std::array<XMFLOAT3,TrailCapacity+1> points{},sides{},others{};
        std::array<float,TrailCapacity+1> lives{};
        // Stitch directly to the current socket even between history samples.
        points[0]=Model::eyes[socket];lives[0]=1;
        std::size_t count=1;
        for(std::size_t n=0;n<trailCount;++n) {
            const auto delta=Model::Sub(trail[n].eyes[socket],points[count-1]);
            if(Model::Dot(delta,delta)<1.e-8f)continue;
            points[count]=trail[n].eyes[socket];
            // A short afterglow at cruise, with a longer wake only under
            // boost. Fade by distance too so high speed never draws a laser.
            const float life=.149f+.255f*boostBlend;
            const auto offset=Model::Sub(points[count],points[0]);
            const float fade=std::max(trail[n].age/life,std::sqrt(Model::Dot(offset,offset))/
                (Model::length*(.094f+.255f*boostBlend)));
            lives[count]=std::clamp(1.f-fade,0.f,1.f);
            if(lives[count++]==0.f)break;
        }
        if(count<2)continue;
        if(SceneRebuildObservation::active)SceneRebuildObservation::current.skyTrailSections+=count;
        for(std::size_t n=0;n<count;++n) {
            const auto tangent=Model::Unit(Model::Sub(points[std::min(n+1,count-1)],points[n?n-1:0]));
            auto side=Model::Cross(tangent,Model::Sub(eye,points[n]));
            if(Model::Dot(side,side)<1.e-6f)side=Across(n?sides[n-1]:XMFLOAT3{0,1,0},tangent);
            side=Model::Unit(side);
            if(n && Model::Dot(side,sides[n-1])<0)side=Model::Mul(side,-1);
            sides[n]=side;others[n]=Model::Unit(Model::Cross(tangent,side));
        }
        std::array<float,TrailCapacity+1> centerDepths{};
        // Keep the first request in its original place so it can publish the
        // FFT generation used by the other sections of this draw.
        centerDepths[0]=GlowWaterDepth(points[0],directions);
        const float halfWidth=Model::length*(.0027f+.0031f*boostBlend);
        std::array<bool,TrailCapacity+1> dry{},skipDepth{};
        const float ceiling=directions?directions->Ceiling():std::numeric_limits<float>::infinity();
        for(std::size_t n=0;n<count;++n) {
            const float axisY=std::max(std::abs(sides[n].y),std::abs(others[n].y));
            const float extent=std::abs(halfWidth)*std::sqrt(lives[n])*axisY;
            const float bottom=points[n].y-extent*1.00001f;
            dry[n]=std::isfinite(bottom) && bottom>ceiling;
        }
        // Neighbours share vertices. Preserve every signed depth of a segment
        // that might cross the surface, including its above-water endpoint.
        for(std::size_t n=0;n<count;++n) {
            skipDepth[n]=dry[n] && (n==0 || dry[n-1]) && (n+1==count || dry[n+1]);
            if(n>0) centerDepths[n]=skipDepth[n]?directions->DryDepth(points[n]):GlowWaterDepth(points[n],directions);
        }
        for(int plane=0;plane<2;++plane)
        {
            struct Section {std::array<XMFLOAT3,7> points{};std::array<float,7> depths{};};
            std::array<Section,TrailCapacity+1> sections{};
            // Adjacent bands/segments reuse these exact positions and water
            // samples. Query each unique cross-section vertex once, including
            // the actual width offset; a centerline depth misses a waterline cut.
            for(std::size_t n=0;n<count;++n)for(std::size_t edge=0;edge<across.size();++edge)
            {
                const auto axis=plane==0?sides[n]:others[n];
                const float width=halfWidth*std::sqrt(lives[n]);
                const auto world=Model::Add(points[n],Model::Mul(axis,width*across[edge]));
                sections[n].points[edge]=Model::Sub(world,Model::root);
                sections[n].depths[edge]=edge==3?centerDepths[n]:(skipDepth[n]?directions->DryDepth(world):GlowWaterDepth(world,directions));
            }
            const auto color=[&](float life,std::size_t edge) {
                const float fade=life*life*(3-2*life);
                const float red=.85f+.30f*core[edge]+boostBlend*(.85f+2.20f*core[edge]);
                const float green=.012f+.015f*core[edge]+boostBlend*(.006f+.105f*core[edge]);
                const float opacity=plane?.08f+.11f*boostBlend:.32f+.34f*boostBlend;
                return XMFLOAT4{red,green,.012f+.013f*boostBlend,fade*coverage[edge]*opacity};
            };
            for(std::size_t n=0;n+1<count;++n)for(std::size_t band=0;band+1<across.size();++band)
            {
                const auto& a=sections[n];const auto& b=sections[n+1];
                Quad(mesh,a.points[band],a.points[band+1],b.points[band+1],b.points[band],
                    color(lives[n],band),color(lives[n],band+1),color(lives[n+1],band+1),color(lives[n+1],band),true,
                    {a.depths[band],a.depths[band+1],b.depths[band+1],b.depths[band]},writeIndices);
            }
        }
    }
}
inline void SubmitPrefix(const CpuMesh& cpu,RenderMesh& gpu,bool glow,std::size_t indexCount,
    const PirateRender::RenderMeshLocalBoundsCpu* checkedBounds=nullptr)
{
    if(!indexCount)return;
    if(indexCount>cpu.indices.size())throw std::logic_error("Sky geometry exceeds its immutable index buffer.");
    SceneRebuildObservation::DetailScope observer(SceneRebuildObservation::DetailStage::SkySubmit);
    if(SceneRebuildObservation::active){SceneRebuildObservation::current.skySubmittedVertices+=cpu.vertices.size();
        SceneRebuildObservation::current.skySubmittedIndices+=indexCount;}
    UpdateDynamicRenderMeshVertices(gpu,cpu);
    gpu.indexCount=static_cast<UINT>(indexCount);gpu.vertexCount=static_cast<UINT>(cpu.vertices.size());
    // Long eye histories can exceed three body lengths during boost. Use the
    // submitted geometry so the far end cannot disappear at a frustum edge.
    const auto bounds=checkedBounds ? *checkedBounds : PirateRender::ComputeRenderMeshLocalBoundsCpu(cpu.vertices);
    gpu.localBoundsCenter=bounds.center;gpu.localBoundsRadius=bounds.radius;
    gpu.localBoundsMinY=bounds.minY;gpu.localBoundsMaxY=bounds.maxY;
    Object object;object.mesh=gpu;object.position=Model::root;
    object.graphicsGroup=PirateGraphics::RenderGroup::Actors;
    object.excludeFromWaterReflection=true;object.directionalShadowDisabled=true;
    object.alphaBlended=glow;object.additiveBlended=glow;object.renderAfterWeather=glow;
    g_dynamicObjects.push_back(std::move(object));
}
inline void Submit(CpuMesh&& cpu,RenderMesh& gpu,bool glow)
{
    SubmitPrefix(cpu,gpu,glow,cpu.indices.size());
}

template<class Build>
inline void SubmitWaterSurface(CpuMesh& actual,RenderMesh& gpu,bool trailQuads,WaterDirections* water,Build build)
{
    build(actual,water,false);
    const auto indexCount=actual.vertices.empty()?std::size_t(0):
        (trailQuads?(actual.vertices.size()/4)*12:actual.indices.size());
    if(!water||!water->validate){SubmitPrefix(actual,gpu,true,indexCount);return;}
    struct ReplayScope {
        WaterDirections& water;bool observing=SceneRebuildObservation::active;
        explicit ReplayScope(WaterDirections& value):water(value){
            SceneRebuildObservation::active=false;water.replayHeights=true;water.replayCursor=0;}
        ~ReplayScope(){water.replayHeights=false;SceneRebuildObservation::active=observing;}
    };
    CpuMesh expected;
    {ReplayScope replay(*water);build(expected,water,true);}
    bool equal=actual.vertices.size()==expected.vertices.size()&&indexCount==expected.indices.size()&&
        indexCount<=actual.indices.size()&&std::equal(expected.indices.begin(),expected.indices.end(),actual.indices.begin())&&
        water->replayCursor==water->expectedHeights.size();
    static_assert(sizeof(Vertex)==44); // All eleven float components, no padding.
    if(equal&&!actual.vertices.empty())equal=std::memcmp(actual.vertices.data(),expected.vertices.data(),actual.vertices.size()*sizeof(Vertex))==0;
    const auto a=PirateRender::ComputeRenderMeshLocalBoundsCpu(actual.vertices);
    const auto e=PirateRender::ComputeRenderMeshLocalBoundsCpu(expected.vertices);
    const std::array<float,6> av{{a.center.x,a.center.y,a.center.z,a.minY,a.maxY,a.radius}};
    const std::array<float,6> ev{{e.center.x,e.center.y,e.center.z,e.minY,e.maxY,e.radius}};
    equal=equal&&std::memcmp(av.data(),ev.data(),sizeof(av))==0;
    ++waterMeshChecks;if(!equal)++waterMeshFailures;
    water->expectedHeights.clear();
    SubmitPrefix(expected,gpu,true,expected.indices.size(),&e); // Submit the original replay on validation frames.
}

inline void AppendObjects(const XMFLOAT3& eye)
{
    if(!ready||!seeded||!Model::ready||!Model::Finite(eye))return;
    SceneRebuildObservation::DetailScope observer(SceneRebuildObservation::DetailStage::SkyEffects);
    // Rendering only projects the committed sample/chain state and uploads
    // vertex streams. Repeated passes cannot age trails or move ribbons.
    if constexpr(RibbonsEnabled)Submit(RibbonSurface(),ribbonMesh,false);
    WaterDirections directions;
    directions.validate=waterDirectionsValidate&&waterDirectionValidationFrames<96&&g_game.timeSeconds>=nextWaterValidationTime;
    auto* water=(waterDirectionsEnabled||directions.validate)?&directions:nullptr;
    SubmitWaterSurface(trailStaging,trailMesh,true,water,[&](CpuMesh& mesh,const WaterDirections* value,bool writeIndices){
        TrailSurface(mesh,eye,value,writeIndices);
    });
    {SceneRebuildObservation::DetailScope airflow(SceneRebuildObservation::DetailStage::SkyAirflow);
        Airflow::AppendObjects(eye);}
    SubmitWaterSurface(eyeStaging,eyeMesh,false,water,[](CpuMesh& mesh,const WaterDirections* value,bool writeIndices){
        EyeSurface(mesh,true,value,writeIndices);
    });
    if(directions.validate){nextWaterValidationTime=g_game.timeSeconds+1.0f;
        ++waterDirectionValidationFrames;waterDirectionChecks+=directions.checks;
        waterDirectionFailures+=directions.failures;waterSampleChecks+=directions.sampleChecks;
        waterSampleFailures+=directions.sampleFailures;}
}
}
