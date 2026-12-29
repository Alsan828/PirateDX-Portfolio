#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <utility>
#include "pirate_leviathan_beam_fx_mesh.h"
#include "pirate_leviathan_crown_glow.h"

// Included after the beam simulation/collision and ordinary scene meshes.
// This layer reads one committed path. It never traces, applies damage,
// changes animation, advances time, or creates water contact events.
namespace PirateColossusTest::BeamRender
{
inline RenderMesh coreMesh,haloMesh,chargeRingMesh,chargeSealMesh;
inline RenderMesh pulseLanceMesh,pulseShockRingMesh,pulseBurstMesh,pulseShearMesh;
inline bool ready=false;
inline bool pulseReady=false;

inline float Unit(float value) { return std::clamp(value,0.0f,1.0f); }
inline float Ease(float value) { value=Unit(value);return value*value*(3.0f-2.0f*value); }
inline bool Finite(const XMFLOAT3& point)
{ return std::isfinite(point.x)&&std::isfinite(point.y)&&std::isfinite(point.z); }
inline XMFLOAT3 Add(const XMFLOAT3& a,const XMFLOAT3& b)
{ return {a.x+b.x,a.y+b.y,a.z+b.z}; }
inline XMFLOAT3 Sub(const XMFLOAT3& a,const XMFLOAT3& b)
{ return {a.x-b.x,a.y-b.y,a.z-b.z}; }
inline XMFLOAT3 Mul(const XMFLOAT3& a,float scale)
{ return {a.x*scale,a.y*scale,a.z*scale}; }
inline float Dot(const XMFLOAT3& a,const XMFLOAT3& b)
{ return a.x*b.x+a.y*b.y+a.z*b.z; }
inline XMFLOAT3 Cross(const XMFLOAT3& a,const XMFLOAT3& b)
{ return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
inline bool Normalize(XMFLOAT3& value)
{
    const float square=Dot(value,value);
    if(!std::isfinite(square)||square<1.e-10f)return false;
    value=Mul(value,1.0f/std::sqrt(square));return true;
}
inline bool MeshReady(const RenderMesh& mesh)
{ return mesh.vertexBuffer && mesh.indexBuffer && mesh.indexCount>0; }

inline CpuMesh ChargeSeal()
{
    // A hollow, self-authored rune band. Nothing crosses the centre, so the
    // enlarged charge circle frames the head instead of covering its face.
    // Every vertex stays at local Y=0; this mesh adds no longitudinal ray.
    CpuMesh mesh;
    mesh.vertices.reserve(336);mesh.indices.reserve(504);
    const auto line=[&](float ax,float az,float bx,float bz,float width)
    {
        const float dx=bx-ax,dz=bz-az;
        const float inverse=1.0f/std::sqrt(dx*dx+dz*dz);
        const float sx=-dz*inverse*width,sz=dx*inverse*width;
        const auto base=static_cast<std::uint16_t>(mesh.vertices.size());
        const XMFLOAT3 gold{1,.88f,.56f};
        BeamFxMesh::VertexAt(mesh,ax-sx,0,az-sz,gold,.78f);
        BeamFxMesh::VertexAt(mesh,ax+sx,0,az+sz,gold,.78f);
        BeamFxMesh::VertexAt(mesh,bx-sx,0,bz-sz,gold,.78f);
        BeamFxMesh::VertexAt(mesh,bx+sx,0,bz+sz,gold,.78f);
        BeamFxMesh::Quad(mesh,base,base+1,base+2,base+3);
    };
    constexpr int runes=12;
    for(int rune=0;rune<runes;++rune)
    {
        const float angle=BeamFxMesh::Tau*float(rune)/float(runes);
        const float cosine=std::cos(angle),sine=std::sin(angle);
        const auto stroke=[&](float ar,float at,float br,float bt,float width)
        {
            line(cosine*ar-sine*at,sine*ar+cosine*at,
                cosine*br-sine*bt,sine*br+cosine*bt,width);
        };
        stroke(.71f,0,.79f,0,.004f);
        stroke(.80f,0,.87f,.045f,.004f);
        stroke(.87f,.045f,.94f,0,.004f);
        stroke(.94f,0,.87f,-.045f,.004f);
        stroke(.87f,-.045f,.80f,0,.004f);
        stroke(.84f,0,.90f,0,.003f);
        const float start=angle+.06f,end=angle+BeamFxMesh::Tau/float(runes)-.06f;
        line(std::cos(start)*.99f,std::sin(start)*.99f,
            std::cos(end)*.99f,std::sin(end)*.99f,.0035f);
    }
    // 12 runes * 7 strokes * 4 vertices / 2 triangles: 336 / 168.
    return mesh;
}

inline void Initialize()
{
    if(ready)return;
    coreMesh=CreateRenderMesh(BeamFxMesh::Core());
    haloMesh=CreateRenderMesh(BeamFxMesh::Halo());
    chargeRingMesh=CreateRenderMesh(BeamFxMesh::Focus());
    chargeSealMesh=CreateRenderMesh(ChargeSeal());
    pulseLanceMesh=CreateRenderMesh(BeamFxMesh::PulseLance());
    pulseShockRingMesh=CreateRenderMesh(BeamFxMesh::PulseShockRing());
    pulseBurstMesh=CreateRenderMesh(BeamFxMesh::PulseBurst());
    pulseShearMesh=CreateRenderMesh(BeamFxMesh::PulseShear());
    CrownGlow::Initialize();
    ready=MeshReady(coreMesh)&&MeshReady(haloMesh)&&MeshReady(chargeRingMesh)&&MeshReady(chargeSealMesh);
    pulseReady=MeshReady(pulseLanceMesh)&&MeshReady(pulseShockRingMesh)&&MeshReady(pulseBurstMesh)&&MeshReady(pulseShearMesh);
}

inline void Clear()
{
    ready=false;coreMesh={};haloMesh={};chargeRingMesh={};chargeSealMesh={};
    pulseReady=false;pulseLanceMesh={};pulseShockRingMesh={};pulseBurstMesh={};pulseShearMesh={};
    CrownGlow::Clear();
}

inline void Emit(const RenderMesh& mesh,const XMFLOAT3& origin,
    const XMFLOAT3& right,const XMFLOAT3& up,const XMFLOAT3& forward,
    const XMFLOAT3& scale,float opacity)
{
    if(!MeshReady(mesh)||!Finite(origin)||!Finite(right)||!Finite(up)||!Finite(forward)||
        !Finite(scale)||!std::isfinite(opacity)||opacity<=.002f||
        scale.x<=0||scale.y<=0||scale.z<=0)return;
    Object object;
    object.mesh=mesh;object.position=origin;object.scale=scale;
    object.worldOverride={
        right.x*scale.x,right.y*scale.x,right.z*scale.x,0,
        up.x*scale.y,up.y*scale.y,up.z*scale.y,0,
        forward.x*scale.z,forward.y*scale.z,forward.z*scale.z,0,
        origin.x,origin.y,origin.z,1};
    object.useWorldOverride=true;
    object.effectOpacity=Unit(opacity);
    object.alphaBlended=true;object.additiveBlended=true;
    object.renderAfterWeather=true;object.excludeFromWaterReflection=true;
    object.directionalShadowDisabled=true;
    // This existing late HDR pass reads the scene depth; opaque bodies stop
    // the light. Volumetric cloud attenuation/cutting is a separate phase.
    g_dynamicObjects.push_back(std::move(object));
}

inline bool PathBasis(const XMFLOAT3& axis,XMFLOAT3& side,XMFLOAT3& across)
{
    // A world-oriented frame keeps orbiting the camera from spinning the
    // energy pattern. Crossed sheets and radial sections cover every view.
    side=Cross(axis,std::abs(axis.y)<.95f ? XMFLOAT3{0,1,0} : XMFLOAT3{1,0,0});
    if(!Normalize(side))return false;
    across=Cross(side,axis);return Normalize(across);
}
inline void RotateRadial(const XMFLOAT3& side,const XMFLOAT3& across,float angle,
    XMFLOAT3& spunSide,XMFLOAT3& spunAcross)
{
    const float cosine=std::cos(angle),sine=std::sin(angle);
    spunSide=Add(Mul(side,cosine),Mul(across,sine));
    spunAcross=Add(Mul(side,-sine),Mul(across,cosine));
}

inline void AddChargeSigil(const XMFLOAT3& axis,const XMFLOAT3& side,
    const XMFLOAT3& across,float scale,float charge)
{
    // Match the existing three-second charge clock: I 0..1 s, II 1..2 s,
    // III 2..3 s. New layers fade in over their whole stage with no hard jump.
    const float progress=Unit(Beam::elapsed/Beam::ChargeDuration);
    const float second=Ease((progress-1.0f/3.0f)*3.0f);
    const float third=Ease((progress-2.0f/3.0f)*3.0f);
    const float appear=Ease(Beam::elapsed/.10f);
    // Read the same live radius as a newly accepted shot, including the
    // fivefold maximum width. At 110 m body length: 6 -> 35.64 m main radius,
    // 43.48 m outer radius. The mouth focus stays at only .9 -> 1.3 m radius.
    const float liveRadius=Beam::ChargeRadius();
    // A close shoulder camera is inside the full cinematic seal. Keep a
    // small mouth glow and let the projected contact carry the charge cue.
    const bool shoulder=PiratePrologue::Active() && PiratePrologue::Stage()==7 && !PiratePrologue::Auto();
    const float radius=shoulder?scale*(3.8f+2.2f*charge):12.0f*scale+.95f*(liveRadius-Beam::BeamRadius);
    const float outerRadius=radius*1.22f;
    XMFLOAT3 spunSide,spunAcross;
    RotateRadial(side,across,Beam::elapsed*.55f,spunSide,spunAcross);
    const float coreRadius=scale*(1.8f+.8f*charge);
    Emit(chargeRingMesh,Beam::muzzle,spunSide,axis,spunAcross,
        {coreRadius,1,coreRadius},appear*(.07f+.25f*charge));
    Emit(pulseShockRingMesh,Beam::muzzle,side,axis,across,
        {radius,1,radius},appear*(.20f+.34f*charge+.18f*second+.18f*third));
    if(shoulder)return;
    Emit(pulseShockRingMesh,Beam::muzzle,side,axis,across,
        {outerRadius,1,outerRadius},appear*(.48f*second+.20f*third));
    RotateRadial(side,across,-Beam::elapsed*.26f,spunSide,spunAcross);
    Emit(chargeSealMesh,Beam::muzzle,spunSide,axis,spunAcross,
        {outerRadius,1,outerRadius},appear*.82f*third);
    // Four bounded cached objects at full charge; no particles, extra light,
    // independent timer, hit query, or change to the committed shot path.
}

inline void AddPulseObjects(const XMFLOAT3& axis,const XMFLOAT3& side,
    const XMFLOAT3& across,float distance,float fire)
{
    if(!pulseReady||fire<=.002f)return;
    const float age=Beam::PulseVisualAge();
    if(!std::isfinite(age))return;
    const float radius=Beam::shotRadius;
    // Match the cannon's brief hot flash, then expose the individual energy
    // streaks instead of holding a uniformly bright outer tube for 500 ms.
    const float kick=1-Ease(age/.055f);
    XMFLOAT3 spunSide,spunAcross;
    RotateRadial(side,across,.19f-age*2.0f,spunSide,spunAcross);

    // The first frame already contains the white muzzle crack. Its unequal
    // spears expand during the next 105 ms, entirely in front of the mouth.
    const float launch=Ease(age/.105f);
    const float launchRadius=radius*(.95f+2.40f*launch);
    Emit(pulseBurstMesh,Beam::muzzle,spunSide,axis,spunAcross,
        {launchRadius,1,launchRadius},(1-launch)*.98f);

    // The full accepted path is bright immediately. Then its heel rushes
    // forward to the actual endpoint, leaving no stationary luminous tube.
    const float duration=Beam::FiringDuration();
    const float tailStart=.045f+duration-Beam::PulseDuration;
    const float tailDistance=distance*Ease((age-tailStart)/(duration-tailStart));
    const XMFLOAT3 start=Add(Beam::muzzle,Mul(axis,tailDistance));
    const float visibleLength=distance-tailDistance;
    const float haloRadius=radius*(1.80f+.65f*kick);
    const float coreRadius=radius*(1.15f+.45f*kick);
    Emit(haloMesh,start,spunSide,axis,spunAcross,
        {haloRadius,visibleLength,haloRadius},fire*(.10f+.23f*kick));
    Emit(pulseLanceMesh,start,side,axis,across,
        {coreRadius,visibleLength,coreRadius},fire*.98f);

    // Eight narrow, uneven pressure streaks share one immutable mesh. The
    // short packet races forward once; it cannot advance beyond either end
    // of the accepted visible segment, even when the target is at the mouth.
    const float shearTravel=Ease(age/.130f);
    const float shearLength=std::min(visibleLength,std::max(radius*10.0f,distance*.30f));
    const float shearStart=tailDistance+(visibleLength-shearLength)*shearTravel;
    const XMFLOAT3 shearPoint=Add(Beam::muzzle,Mul(axis,shearStart));
    const float shearRadius=radius*(1.30f+.55f*shearTravel);
    Emit(pulseShearMesh,shearPoint,side,axis,across,
        {shearRadius,shearLength,shearRadius},fire*(1-Ease(age/.160f))*.82f);

    // One compressed air ring races along the committed beam in 65 ms.
    // Its thin edge expands and clears before the full-charge core ends.
    // Planar meshes remain at local Y=0 and never overshoot the hit plane.
    const float travel=Unit(age/.065f),remaining=1-travel;
    const float safeEnd=distance-std::min(.12f,distance*.05f);
    const float travelDistance=std::clamp(safeEnd*(1-remaining*remaining*remaining),0.0f,distance);
    const XMFLOAT3 ringPoint=Add(Beam::muzzle,Mul(axis,travelDistance));
    const float ringRadius=radius*(1.05f+2.20f*Ease(travel));
    Emit(pulseShockRingMesh,ringPoint,side,axis,across,
        {ringRadius,1,ringRadius},(1-Ease(age/.110f))*.62f);

    // At most five launch/path objects. Material impacts are committed once
    // by simulation and outlive this short flash in the shared explosion pool.
}

inline void AddObjects(const XMFLOAT3& eye)
{
    CrownGlow::AddObjects();
    if(!ready||!PirateColossusTest::OwnsPlayer()||PirateColossusTest::inspectSeabed||
        !Finite(eye)||!Finite(Beam::muzzle)||!Finite(Beam::direction)||
        !std::isfinite(Beam::elapsed)||!std::isfinite(Beam::charge)||
        !std::isfinite(Model::length)||!std::isfinite(Beam::shotRadius)||Beam::shotRadius<=0)return;
    const bool charging=Beam::phase==Beam::Phase::Charging;
    const bool firing=Beam::phase==Beam::Phase::Firing;
    const bool pulseFiring=Beam::PulseFiring();
    // A pulse ends with its frozen world path; do not leave a recovery glow
    // attached to a mouth that may already have moved away from that snapshot.
    const bool recovering=Beam::phase==Beam::Phase::Recovery&&
        Beam::shotMode==Beam::FireMode::Sustained;
    if(!charging&&!firing&&!recovering)return;
    if((charging||firing)&&!Beam::pathValid)return;
    const float fire=firing ? Beam::FiringEnvelope() : 0;
    XMFLOAT3 axis=Beam::direction;
    if(!Normalize(axis))return;
    float distance=0;
    if(charging||firing)
    {
        if(!Finite(Beam::path.point))return;
        const XMFLOAT3 delta=Sub(Beam::path.point,Beam::muzzle);
        distance=std::sqrt(Dot(delta,delta));
        if(!std::isfinite(distance)||distance<=.05f)return;
        // The accepted endpoints own both the longitudinal axis and its length.
        axis=Mul(delta,1.0f/distance);
    }
    XMFLOAT3 side,across,spunSide,spunAcross;
    if(!PathBasis(axis,side,across))return;
    if(charging)
    {
        const float scale=std::clamp(Model::length/220.0f,.375f,1.5f);
        const float charge=Unit(Beam::charge);
        AddChargeSigil(axis,side,across,scale,charge);return;
    }
    if(pulseFiring)
    {
        AddPulseObjects(axis,side,across,distance,fire);return;
    }
    const float recover=recovering ? 1-Ease(Beam::elapsed/Beam::RecoveryDuration) : 0;
    // No visual clock advances outside simulation; pausing freezes every layer.
    const float pulse=.96f+.04f*std::sin(Beam::elapsed*19.0f);
    RotateRadial(side,across,-Beam::elapsed*.8f,spunSide,spunAcross);
    // Sustained firing/recovery keep the original focus and the radius
    // committed on LMB-down, never a following charge's changing value.
    const float radius=Beam::shotRadius;
    const float ringRadius=radius*(firing ? .72f : .45f+.20f*recover);
    const float ringPower=fire*.63f+recover*.15f;
    // All focus vertices are in the plane at the mouth. In particular this
    // replaces the old billboard glow whose corners could project behind it.
    Emit(chargeRingMesh,Beam::muzzle,spunSide,axis,spunAcross,
        {ringRadius,1,ringRadius},ringPower*pulse);

    if(!firing||fire<=.002f)return;
    // A pulse flashes the complete committed world path immediately. Sustained
    // fire retains its 100 ms front and 160 ms tail, both inside the same path.
    const float front=pulseFiring ? 1.0f : Ease(Beam::elapsed/.10f);
    const float tail=pulseFiring ? 0.0f :
        Ease((Beam::elapsed-(Beam::FiringDuration()-.16f))/.16f);
    if(front<=tail)return;
    const XMFLOAT3 start=Add(Beam::muzzle,Mul(axis,distance*tail));
    const float visibleLength=distance*(front-tail);
    RotateRadial(side,across,-Beam::elapsed*5.0f,spunSide,spunAcross);
    Emit(haloMesh,start,spunSide,axis,spunAcross,
        {radius*2.1f,visibleLength,radius*2.1f},fire*.32f*pulse);
    Emit(coreMesh,start,side,axis,across,
        {radius,visibleLength,radius},fire*.90f);

    const bool solid=Beam::path.kind==BeamCollision::Kind::Land ||
        Beam::path.kind==BeamCollision::Kind::OwnShip ||
        Beam::path.kind==BeamCollision::Kind::EnemyShip;
    if(solid&&front>.995f)
    {
        // This small disc lies perpendicular to the beam, a little BEFORE
        // the accepted hit plane. Even its corners cannot extend the ray.
        const XMFLOAT3 point=Sub(Beam::path.point,Mul(axis,std::min(.10f,distance*.05f)));
        const float hitRadius=radius*(1.65f+.08f*std::sin(Beam::elapsed*23.0f));
        Emit(chargeRingMesh,point,spunSide,axis,spunAcross,
            {hitRadius,1,hitRadius},fire*.58f);
    }
    // At most four objects (focus + halo + core + solid hit), versus five
    // previously. The same three immutable meshes service every phase.
}
} // namespace PirateColossusTest::BeamRender
