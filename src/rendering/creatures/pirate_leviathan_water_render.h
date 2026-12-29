#pragma once

#include <algorithm>
#include <array>
#include <stdexcept>
#include <cmath>
#include <cstdint>
#include <utility>
#include "pirate_leviathan_planing_spray.h"
#include "rendering/effects/pirate_explosion_whitewater_shader.h"

// Include after the Water simulation header and the ordinary scene mesh
// declarations. The pool owns every world-space birth/trajectory/lifetime;
// this layer never samples the leviathan or moves a particle with its body.
namespace PirateColossusTest::WaterRender
{
inline float Unit(float value) { return std::clamp(value,0.0f,1.0f); }
inline float Ease(float value) { value=Unit(value);return value*value*(3.0f-2.0f*value); }
inline bool Finite(const XMFLOAT3& point)
{ return std::isfinite(point.x)&&std::isfinite(point.y)&&std::isfinite(point.z); }

template<class Particle>
inline bool VisibleLifetime(const Particle& particle)
{
    return particle.active && Finite(particle.position) && Finite(particle.velocity) &&
        std::isfinite(particle.age) && std::isfinite(particle.duration) &&
        std::isfinite(particle.width) && std::isfinite(particle.height) &&
        std::isfinite(particle.depth) && std::isfinite(particle.yaw) &&
        std::isfinite(particle.phase) && std::isfinite(particle.intensity) &&
        particle.age>=0.0f && particle.duration>0.0f && particle.age<particle.duration &&
        particle.width>0.0f && particle.height>0.0f && particle.depth>0.0f && particle.intensity>0.0f;
}

template<class Particle>
inline Object BaseObject(const Particle& particle,float life,float opacity,int appearanceKind)
{
    Object object;
    object.position=particle.position;
    object.rotation.y=particle.yaw;
    object.softWaterParticle=true;
    object.effectAge=particle.age;
    object.effectSeed=particle.phase+32.f;
    object.softParticleAge=life;
    // Bit 6 selects the existing environment-lit whitewater recipe. The low
    // bits keep the existing atlas class/variant; no emissive/additive path.
    object.softParticleKind=static_cast<float>(64+appearanceKind+
        (static_cast<unsigned>(particle.variant)%8u)*4u);
    object.softParticleStrength=std::clamp(.72f+particle.intensity*.34f,.5f,1.45f);
    object.softParticleLayer=1.0f;
    object.softParticleLodFade=Unit(opacity);
    return object;
}

inline bool MeshReady(const RenderMesh& mesh)
{ return mesh.vertexBuffer && mesh.indexBuffer && mesh.indexCount>0; }

inline std::array<RenderMesh,3> crestRootMeshes,crestLipMeshes,crestFragmentMeshes;
inline bool crestReady=false;
inline void Clear()
{crestReady=false;crestRootMeshes={};crestLipMeshes={};crestFragmentMeshes={};}
inline void Initialize()
{
    if(crestReady)return;
    Clear();
    for(int variant=0;variant<3;++variant) {
        crestRootMeshes[variant]=CreateRenderMesh(BreakerMesh::Root(variant));
        crestLipMeshes[variant]=CreateRenderMesh(BreakerMesh::Lip(variant));
        crestFragmentMeshes[variant]=CreateRenderMesh(BreakerMesh::Fragment(variant));
        if(!MeshReady(crestRootMeshes[variant])||!MeshReady(crestLipMeshes[variant])||
            !MeshReady(crestFragmentMeshes[variant])) {
            Clear();throw std::runtime_error("Leviathan breaking-wave meshes could not be prepared.");
        }
    }
    crestReady=true;
}

inline void Append(Object object)
{
    if(MeshReady(object.mesh) && Finite(object.position) && Finite(object.rotation) &&
        Finite(object.scale) && object.scale.x>0 && object.scale.y>0 && object.scale.z>0 &&
        object.softParticleLodFade>.002f)
        g_dynamicObjects.push_back(std::move(object));
}

template<class Particle>
inline void Curtain(const Particle& particle,float life,float opacity)
{
    const float opening=Ease(particle.age/.14f);
    const float collapse=Ease((life-.30f)/.70f);
    // Each birth is a broken set of narrow, uneven fingers rather than one
    // opaque panel spanning a whole fin. Gaps remain present at every age.
    constexpr float offsets[3]={-.35f,.015f,.36f};
    constexpr float widths[3]={.25f,.30f,.22f};
    constexpr float heights[3]={.78f,1.0f,.64f};
    const float rightX=std::cos(particle.yaw),rightZ=-std::sin(particle.yaw);
    for(unsigned strip=0;strip<3;++strip)
    {
        const float variation=std::sin(particle.phase+strip*2.17f);
        Object object=BaseObject(particle,life,opacity*.70f,0);
        object.mesh=g_shipImpactWaterMeshes[(static_cast<unsigned>(particle.variant)+strip)%
            g_shipImpactWaterMeshes.size()];
        const float lateral=particle.width*offsets[strip];
        object.position.x+=rightX*lateral;
        object.position.z+=rightZ*lateral;
        object.position.y+=particle.height*(strip==1 ? .025f : .0f)*opening;
        object.rotation.x=-.10f+collapse*.34f+variation*.035f;
        object.rotation.z=variation*(.06f+collapse*.11f);
        const float width=particle.width*widths[strip]*(.78f+opening*.22f);
        const float height=std::min(particle.height*heights[strip],width*4.0f)*
            (.32f+opening*.68f)*(1.0f-collapse*.78f);
        object.scale={width/.96f,std::max(.025f,height),
            particle.depth*(.34f+strip*.075f)*(1.0f+collapse*.35f)};
        Append(std::move(object));
    }
}

template<class Particle>
inline void Crown(const Particle& particle,float life,float opacity)
{
    const float opening=Ease(particle.age/.12f);
    const float collapse=Ease((life-.24f)/.76f);
    Object object=BaseObject(particle,life,opacity*.82f,0);
    object.mesh=g_shipImpactWaterMeshes[static_cast<unsigned>(particle.variant)%
        g_shipImpactWaterMeshes.size()];
    // One pool record is one sheet along an exposed contact segment. Its
    // position/normal comes from the mesh cut; rendering invents no ring.
    object.rotation.x=-.10f+collapse*.34f;
    object.rotation.z=std::sin(particle.phase)*(.05f+collapse*.12f);
    object.scale={particle.width/.96f*(.70f+opening*.30f+collapse*.17f),
        particle.height*(.30f+opening*.70f)*(1.0f-collapse*.73f),
        particle.depth*(.64f+opening*.36f)*(1.0f+collapse*.32f)};
    Append(std::move(object));
}

template<class Particle>
inline void DetachedWater(const Particle& particle,float life,float opacity,bool droplet)
{
    Object object=BaseObject(particle,life,opacity*(droplet ? .72f : .82f),droplet ? 2 : 1);
    object.mesh=g_shipImpactStreamMesh;
    const float horizontal=std::hypot(particle.velocity.x,particle.velocity.z);
    const float speed=std::hypot(horizontal,particle.velocity.y);
    const XMFLOAT3 axis=speed>.001f
        ? XMFLOAT3{particle.velocity.x/speed,particle.velocity.y/speed,particle.velocity.z/speed}
        : XMFLOAT3{0,1,0};
    object.rotation={speed>.001f ? std::atan2(horizontal,particle.velocity.y) : 0.0f,
        horizontal>.001f ? std::atan2(particle.velocity.x,particle.velocity.z) : particle.yaw,0};
    const float width=particle.width*(1.0f+life*(droplet ? -.10f : .15f));
    const float height=std::min(particle.height,width*(droplet ? 5.0f : 2.8f));
    // The immutable stream spans Y=[0,1]. The simulation position is its
    // centre, so orient and offset the root without changing that trajectory.
    object.position={particle.position.x-axis.x*height*.5f,
        particle.position.y-axis.y*height*.5f,particle.position.z-axis.z*height*.5f};
    object.scale={width/.84f,height,std::min(particle.depth,width*1.5f)/.84f};
    Append(std::move(object));
}

template<class Particle>
inline void Tongue(const Particle& particle,float life,float opacity)
{
    if(!Finite(particle.birthVelocity))return;
    const float horizontal=std::hypot(particle.birthVelocity.x,particle.birthVelocity.z);
    const float speed=std::hypot(horizontal,particle.birthVelocity.y);
    if(speed<=.001f)return;
    // As in storm crest spray, the water finger keeps its birth direction at
    // the ballistic apex. Gravity moves its centre; it cannot flip the mesh.
    const XMFLOAT3 axis{particle.birthVelocity.x/speed,particle.birthVelocity.y/speed,
        particle.birthVelocity.z/speed};
    const XMFLOAT3 rotation{std::atan2(horizontal,particle.birthVelocity.y),
        horizontal>.001f?std::atan2(particle.birthVelocity.x,particle.birthVelocity.z):particle.yaw,0};
    const float tear=Ease((life-.28f)/.48f);
    const float width=particle.width*(.88f+tear*.12f);
    const float span=std::min(particle.height,particle.width*4.2f);
    // Two initially overlapping lobes contract into separated, rounded beads.
    // Their shape centres remain on the immutable birth axis, independent of
    // camera orientation and of the sign of the current vertical velocity.
    for(unsigned bead=0;bead<2;++bead)
    {
        Object object=BaseObject(particle,life,opacity*.82f,1);
        object.mesh=g_shipImpactStreamMesh;object.rotation=rotation;
        const float height=span*.60f*(1-tear)+width*.88f*tear;
        const float offset=span*(bead==0?-.24f:.24f)*(1-tear*.16f)-height*.5f;
        object.position={particle.position.x+axis.x*offset,
            particle.position.y+axis.y*offset,particle.position.z+axis.z*offset};
        object.scale={width/.84f,std::max(.025f,height),
            std::min(particle.depth,width*1.15f)/.84f};
        Append(std::move(object));
    }
}

template<class Particle>
inline void Drain(const Particle& particle,float life,float opacity)
{
    if(!Finite(particle.birthVelocity))return;
    const float horizontal=std::hypot(particle.birthVelocity.x,particle.birthVelocity.z);
    const float yaw=horizontal>.001f
        ? std::atan2(particle.birthVelocity.x,particle.birthVelocity.z):particle.yaw;
    const float lean=std::clamp(horizontal/(horizontal+std::abs(particle.birthVelocity.y)+1)*.32f,.04f,.28f);
    const XMFLOAT3 axis{std::sin(yaw)*lean,-std::sqrt(1-lean*lean),std::cos(yaw)*lean};
    const XMFLOAT3 rotation{std::acos(axis.y),yaw,0};
    const XMFLOAT3 right{std::cos(yaw),0,-std::sin(yaw)};
    const float stretch=Ease(life/.40f),tear=Ease((life-.42f)/.36f);
    // Water drains downward even while its detached centre still rises. The
    // birth direction cannot flip at the apex or follow the departing body.
    for(unsigned strip=0;strip<2;++strip)
    {
        const float variation=std::sin(particle.phase+strip*2.17f);
        const float side=particle.width*(strip==0?-.25f:.25f);
        const XMFLOAT3 center{particle.position.x+right.x*side,
            particle.position.y+particle.width*variation*.08f,particle.position.z+right.z*side};
        // At full tear this entire shape has exact zero opacity.
        if(tear!=1.0f)
        {
            const float width=particle.width*(strip==0?.30f:.26f)*(1-tear*.62f);
            const float span=std::min(particle.height*(strip==0?.88f:1.0f),particle.width*4.8f);
            const float height=span*(.35f+stretch*.65f)*(1-tear*.72f);
            Object tongue=BaseObject(particle,life,opacity*.74f*(1-tear),1);
            tongue.mesh=g_shipImpactStreamMesh;tongue.rotation=rotation;
            tongue.position={center.x-axis.x*height*.5f,center.y-axis.y*height*.5f,
                center.z-axis.z*height*.5f};
            tongue.scale={width/.84f,std::max(.025f,height),
                std::min(particle.depth*(strip==0?.42f:.36f),width)/.84f};
            Append(std::move(tongue));
        }

        // Cross-fade at exactly the same two shape centres. These are purely
        // local shapes of one simulated water mass, not new particle births.
        // Before tearing, the bead is also rejected by Append's fade gate.
        if(tear!=0.0f)
        {
            const float beadWidth=particle.width*(strip==0?.29f:.25f);
            const float beadHeight=beadWidth*(.92f+.08f*variation);
            Object bead=BaseObject(particle,life,opacity*.78f*tear,2);
            bead.mesh=g_shipImpactStreamMesh;bead.rotation=rotation;
            bead.position={center.x-axis.x*beadHeight*.5f,center.y-axis.y*beadHeight*.5f,
                center.z-axis.z*beadHeight*.5f};
            bead.scale={beadWidth/.84f,std::max(.025f,beadHeight),beadWidth/.84f};
            Append(std::move(bead));
        }
    }
}

inline void SwimCrest(const Water::SwimBreaker& breaker)
{
    const auto& sheet=breaker.sheet;
    if(!crestReady || !VisibleLifetime(sheet) || !std::isfinite(breaker.crestHeight) ||
        breaker.crestHeight<=0)return;
    const float life=Unit(sheet.age/sheet.duration);
    // A heavy base and a separately hinged, thin sheet. Only the upper lip
    // folds forward; the root remains embedded in the sampled wave surface.
    for(unsigned lobe=0;lobe<3;++lobe) {
        const auto pose=Water::ReadCrestLobe(breaker,lobe);
        const auto variant=(static_cast<unsigned>(sheet.variant)+lobe)%crestRootMeshes.size();
        Object root=BaseObject(sheet,life,pose.rootOpacity,0);
        root.mesh=crestRootMeshes[variant];root.position=pose.root;
        root.scale={pose.width,pose.height,pose.height};
        Append(std::move(root));
        Object lip=BaseObject(sheet,life,pose.lipOpacity,0);
        lip.mesh=crestLipMeshes[variant];lip.position=pose.hinge;
        lip.rotation.x=pose.pitch;lip.scale={pose.width,pose.height,pose.height};
        Append(std::move(lip));
    }
}

template<class Particle>
inline void Fragment(const Particle& particle,float life,float opacity)
{
    if(!crestReady || !std::isfinite(particle.birthPitch))return;
    Object object=BaseObject(particle,life,opacity*.80f,0);
    object.mesh=crestFragmentMeshes[static_cast<unsigned>(particle.variant)%crestFragmentMeshes.size()];
    // Birth orientation continues into a modest forward tumble. Gravity owns
    // the centre and touchdown; the shape cannot flip when velocity changes sign.
    object.rotation.x=particle.birthPitch+particle.age*.65f;
    object.rotation.z=std::sin(particle.phase)*particle.age*.22f;
    const float tear=Ease((life-.20f)/.70f);
    object.scale={particle.width*(1-tear*.35f),particle.height*(1-tear*.22f),
        particle.depth*(1-tear*.30f)};
    Append(std::move(object));
}

template<class Particle>
inline void Mist(const Particle& particle,const XMFLOAT3& renderEye,float life,float opacity)
{
    Object object=BaseObject(particle,life,opacity*.38f,3);
    object.mesh=g_shipSprayMistMesh;
    const float dx=renderEye.x-particle.position.x,dy=renderEye.y-particle.position.y;
    const float dz=renderEye.z-particle.position.z;
    object.rotation={-std::atan2(dy,std::max(.001f,std::hypot(dx,dz))),std::atan2(dx,dz),0};
    const float spread=1.0f+Ease(life)*.75f;
    const float width=particle.width*spread,height=particle.height*(1.0f+life*.35f);
    object.scale={width,height,1};
    // Mist is an atlas card rooted at local Y=0. Keep its world-space centre
    // fixed while only its facing changes with the camera.
    XMFLOAT3 up;
    XMStoreFloat3(&up,XMVector3TransformNormal(XMVectorSet(0,height*.5f,0,0),
        XMMatrixRotationRollPitchYaw(object.rotation.x,object.rotation.y,0)));
    object.position.x-=up.x;object.position.y-=up.y;object.position.z-=up.z;
    Append(std::move(object));
}

template<class Particle>
inline void WakeSheet(const Particle& particle,float life,float opacity)
{
    if(!crestReady)return;
    const float presence=Unit(particle.intensity);
    if(presence<=0)return;
    const auto shape=PirateLeviathanPlaningSpray::Shape(particle);
    for(unsigned index=0;index<shape.lobes.size();++index) {
        const auto& lobe=shape.lobes[index];
        if(lobe.width<=0||lobe.heightScale<=0||lobe.depthScale<=0)continue;
        const auto variant=(static_cast<unsigned>(particle.variant)+index)%crestRootMeshes.size();
        const auto base=[&](float localOpacity) {
            auto object=BaseObject(particle,life,opacity*presence*localOpacity,0);
            // Reuse the mixed-air material already compiled for closed water
            // bodies. Broad clear pockets remain, without additive whiteness.
            object.softParticleKind=ExplosionWhitewater::kAppearanceTag+static_cast<float>(variant*4u);
            object.softParticleStrength=lobe.aeration;
            return object;
        };
        if(lobe.sheetOpacity>0) {
            auto root=base(lobe.sheetOpacity);
            root.mesh=crestRootMeshes[variant];root.position=lobe.root;
            root.rotation.y=lobe.yaw;
            root.scale={lobe.width,lobe.heightScale,lobe.depthScale};
            Append(std::move(root));
            auto lip=base(lobe.sheetOpacity);
            lip.mesh=crestLipMeshes[variant];lip.position=lobe.hinge;
            lip.rotation={lobe.fold,lobe.yaw,0};
            lip.scale={lobe.width,lobe.heightScale,lobe.depthScale};
            Append(std::move(lip));
        }
        if(lobe.fragmentOpacity>0) {
            // The pure pose supplies the same folded centre at handoff,
            // followed by a continuous thin-fragment tumble. Simulation
            // releases strings and droplets from this very lip's tip.
            auto fragment=base(lobe.fragmentOpacity);
            fragment.mesh=crestFragmentMeshes[variant];
            fragment.position=lobe.fragmentCenter;
            fragment.rotation=lobe.fragmentRotation;fragment.scale=lobe.fragmentScale;
            Append(std::move(fragment));
        }
    }
}

template<class Particle>
inline void Whitewater(const Particle& particle,float life,float opacity)
{
    Object object=BaseObject(particle,life,opacity*.58f,0);
    object.mesh=g_shipImpactWaterMeshes[static_cast<unsigned>(particle.variant)%
        g_shipImpactWaterMeshes.size()];
    const float spread=Ease(life);
    object.rotation.x=-.08f+spread*.10f;
    // Local side churn stays low and opens into the sea. It is not a tall
    // continuous curtain, nor an ever-growing hull-attached white strip.
    object.scale={particle.width/.96f*(.90f+spread*.22f),
        std::min(particle.height,particle.width*.24f)*(1.0f-spread*.65f),
        particle.depth*(.80f+spread*.45f)};
    Append(std::move(object));
}

inline void AddObjects(const XMFLOAT3& renderEye)
{
    if(!PirateColossusTest::RuntimeEnabled() || PirateColossusTest::inspectSeabed ||
        !g_game.debugShipSprayEnabled || !Finite(renderEye))return;
    if(ShipWake::state.initialized && g_game.debugShipWakeWaveFieldEnabled &&
        g_game.debugShipSprayEnabled && Water::breakerWakeReset==ShipWake::state.resets)
        for(const auto& breaker:Water::breakers)SwimCrest(breaker);
    for(const auto& particle:Water::particles)
    {
        if(!VisibleLifetime(particle))continue;
        const float life=Unit(particle.age/particle.duration);
        const float opacity=Ease(particle.age/.055f)*(1.0f-Ease((life-.62f)/.38f));
        // Every helper reaches Append with zero fade and emits nothing.
        if(opacity==0.0f)continue;
        switch(particle.kind)
        {
        case Water::Kind::Curtain:Curtain(particle,life,opacity);break;
        case Water::Kind::Crown:Crown(particle,life,opacity);break;
        case Water::Kind::Chunk:DetachedWater(particle,life,opacity,false);break;
        case Water::Kind::Droplet:DetachedWater(particle,life,opacity,true);break;
        case Water::Kind::Tongue:Tongue(particle,life,opacity);break;
        case Water::Kind::Drain:Drain(particle,life,opacity);break;
        case Water::Kind::Fragment:Fragment(particle,life,opacity);break;
        case Water::Kind::Mist:Mist(particle,renderEye,life,opacity);break;
        case Water::Kind::Whitewater:Whitewater(particle,life,opacity);break;
        case Water::Kind::WakeSheet:WakeSheet(particle,life,opacity);break;
        }
    }
}
} // namespace PirateColossusTest::WaterRender
