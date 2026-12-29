#pragma once

#include <algorithm>
#include <cmath>
#include <utility>
#include "pirate_sky_ravager_breach_mesh.h"

// Include after the Sky Water simulation and shared scene mesh declarations.
// Births, world-space motion, water contact and expiry belong to Water; this
// layer only projects its current particles through the existing spray path.
namespace PirateSkyRavager::WaterRender
{
inline std::array<RenderMesh,BreachMesh::VariantCount> breachCore{},entryMass{};
inline bool breachReady=false;
inline void Clear()
{breachCore={};entryMass={};breachReady=false;}
inline bool MeshReady(const RenderMesh& mesh)
{return mesh.vertexBuffer&&mesh.indexBuffer&&mesh.indexCount>0;}
inline void Initialize()
{
    if(breachReady)return;
    std::array<RenderMesh,BreachMesh::VariantCount> nextCore{},nextEntry{};
    for(unsigned variant=0;variant<BreachMesh::VariantCount;++variant) {
        nextCore[variant]=CreateRenderMesh(BreachMesh::Core(variant));
        nextEntry[variant]=CreateRenderMesh(BreachMesh::Entry(variant));
        if(!MeshReady(nextCore[variant])||!MeshReady(nextEntry[variant]))
            throw std::runtime_error("Sky ravager volume splash meshes could not be prepared");
    }
    breachCore=std::move(nextCore);entryMass=std::move(nextEntry);breachReady=true;
}
inline float Unit(float value) { return std::clamp(value,0.0f,1.0f); }
inline float Ease(float value) { value=Unit(value);return value*value*(3.0f-2.0f*value); }
inline bool Finite(const XMFLOAT3& value)
{ return std::isfinite(value.x)&&std::isfinite(value.y)&&std::isfinite(value.z); }

inline bool Visible(const Water::Particle& particle)
{
    return Finite(particle.position) && Finite(particle.velocity) &&
        std::isfinite(particle.age) && std::isfinite(particle.duration) &&
        std::isfinite(particle.width) && std::isfinite(particle.height) &&
        std::isfinite(particle.depth) && std::isfinite(particle.yaw) &&
        std::isfinite(particle.phase) && std::isfinite(particle.intensity) &&
        std::isfinite(particle.waterGap) &&
        particle.age>=0 && particle.duration>0 && particle.age<particle.duration &&
        particle.width>0 && particle.height>0 && particle.depth>0 && particle.intensity>0;
}

inline Object Base(const Water::Particle& particle,float life,float opacity,unsigned appearance)
{
    Object object;
    object.position=particle.position;
    object.rotation.y=particle.yaw;
    object.graphicsGroup=PirateGraphics::RenderGroup::Actors;
    object.directionalShadowDisabled=true;
    object.excludeFromWaterReflection=true;
    object.softWaterParticle=true;
    object.effectAge=particle.age;
    object.effectSeed=particle.phase+64.f;
    object.softParticleAge=life;
    // Closed sheet/stream flags select the existing ImpactWater material,
    // including metre-based scene-depth intersection. Breach fragments add
    // the accepted aerated-whitewater mixture; this is water, never glow.
    // Generic blend/late flags remain false: the sorted water pass owns them.
    const bool aeratedFragment=particle.breach &&
        (particle.kind==Water::Kind::Sheet || particle.kind==Water::Kind::Jet ||
         particle.kind==Water::Kind::Drop);
    const unsigned family=aeratedFragment?192u:64u;
    object.softParticleKind=static_cast<float>(family+appearance+(particle.variant%8u)*4u);
    object.softParticleStrength=particle.breach?
        std::clamp(1.18f+particle.intensity*.35f,1.10f,1.65f):
        std::clamp(.90f+particle.intensity*.55f,.80f,1.50f);
    object.softParticleLayer=1.0f;
    object.softParticleLodFade=Unit(opacity);
    return object;
}

inline void Append(Object object)
{
    if(object.mesh.vertexBuffer && object.mesh.indexBuffer && object.mesh.indexCount>0 &&
        Finite(object.position) && Finite(object.rotation) && Finite(object.scale) &&
        object.scale.x>0 && object.scale.y>0 && object.scale.z>0 &&
        std::isfinite(object.softParticleStrength) &&
        std::isfinite(object.softParticleLodFade) && object.softParticleLodFade>.002f)
        g_dynamicObjects.push_back(std::move(object));
}

inline void BulkWater(Object& object)
{
    // Dedicated closed-volume appearance. Fine jets, drops and mist keep
    // their accepted material and motion; no global spray gain changes.
    object.softParticleLayer=8.0f;
}

inline void DetachedMass(const Water::Particle& particle,float life,float opacity)
{
    if(!breachReady)return;
    const float opening=Ease(particle.age/.12f),breakup=Ease((particle.age-.20f)/.90f);
    const float variation=std::sin(particle.phase);
    Object mass=Base(particle,life,opacity*.94f*(1-Ease((life-.48f)/.52f)),1);
    mass.mesh=(particle.entry?entryMass:breachCore)[particle.variant%BreachMesh::VariantCount];
    if(particle.entry){
        mass.position=particle.birthPosition;
        mass.rotation.y=particle.yaw;
        mass.scale={particle.width*1.18f,std::max(particle.height,particle.birthVelocity.y*particle.birthVelocity.y/19.62f),
            particle.depth*1.35f};
        mass.softParticleKind=577;
        mass.softParticleLodFade=opacity;
        Append(std::move(mass));
        return;
    }
    BulkWater(mass);
    const float horizontal=std::hypot(particle.birthVelocity.x,particle.birthVelocity.z);
    const float tilt=std::atan2(horizontal,std::max(1.2f,particle.birthVelocity.y));
    const float falling=Ease(-particle.velocity.y/7.0f);
    // Each mass leans along its own throw and slowly turns on descent. There
    // is no complete rim to open, no shared fan rotation, and no apex flip.
    mass.rotation={tilt*.65f+falling*.28f,
        particle.yaw+variation*.13f*breakup,variation*(.08f+.12f*breakup)};
    mass.scale={particle.width*(.68f+.32f*opening)*(1-.38f*breakup),
        particle.height*(.42f+.58f*opening)*(1-.24f*breakup+.12f*falling),
        particle.depth*(.65f+.35f*opening)*(1-.32f*breakup)};
    // Geometry and collision share the simulated mass centre, including
    // tilt/stretch. Neither the birth surface nor the body follows it.
    XMFLOAT3 offset;
    XMStoreFloat3(&offset,XMVector3TransformNormal(XMVectorSet(0,mass.scale.y*.45f,0,0),
        XMMatrixRotationRollPitchYaw(mass.rotation.x,mass.rotation.y,mass.rotation.z)));
    mass.position=Model::Sub(particle.position,offset);
    Append(std::move(mass));
}
inline void Sheet(const Water::Particle& particle,float life,float opacity)
{
    if(particle.breach) {DetachedMass(particle,life,opacity);return;}
    Object object=Base(particle,life,opacity*.92f,0);
    object.mesh=g_shipImpactWaterMeshes[particle.variant%g_shipImpactWaterMeshes.size()];
    const float opening=Ease(particle.age/.10f);
    const float collapse=Ease((life-.28f)/.72f);
    // The shared sheet is rooted at Y=0: preserve the simulated root instead
    // of following the body or lifting it a second time above the sampled sea.
    object.rotation.x=-.08f+collapse*.20f;
    object.rotation.z=std::sin(particle.phase)*(.035f+collapse*.045f);
    object.scale={particle.width/.96f*(.84f+opening*.16f+collapse*.12f),
        particle.height*(.55f+opening*.45f)*(1.0f-collapse*.50f),
        particle.depth*(.80f+opening*.20f+collapse*.18f)};
    Append(std::move(object));
}

inline void Jet(const Water::Particle& particle,float life,float opacity)
{
    Object object=Base(particle,life,opacity*.96f,1);
    object.mesh=g_shipImpactStreamMesh;
    // The birth direction is the wet skin's release direction. Gravity owns
    // the mass centre, but must not flip a whole long ligament at its apex.
    const auto birth=Finite(particle.birthVelocity)?particle.birthVelocity:particle.velocity;
    const float speed=std::sqrt(Model::Dot(birth,birth));
    const XMFLOAT3 axis=std::isfinite(speed)&&speed>.001f?
        Model::Mul(birth,1/speed):XMFLOAT3{0,1,0};
    const float horizontal=std::hypot(axis.x,axis.z);
    object.rotation={std::atan2(horizontal,axis.y),
        horizontal>.001f?std::atan2(axis.x,axis.z):particle.yaw,0};
    const float breakup=Ease(particle.age/(particle.breach?.26f:.72f));
    const float width=particle.width*(.90f+.18f*breakup);
    // Breach ligaments break rapidly into small beads instead of preserving
    // several intact upright strands throughout the visible splash.
    const float height=particle.height*(1-breakup)+width*(particle.breach?1.65f:2.2f)*breakup;
    object.position=Model::Sub(particle.position,Model::Mul(axis,height*.5f));
    object.scale={width/.84f,height,std::min(particle.depth,width*1.8f)/.84f};
    Append(std::move(object));
}

inline void Drop(const Water::Particle& particle,float life,float opacity)
{
    Object object=Base(particle,life,opacity*.95f,2);
    object.mesh=g_shipImpactStreamMesh;
    const float horizontal=std::hypot(particle.velocity.x,particle.velocity.z);
    const float speed=std::hypot(horizontal,particle.velocity.y);
    if(!std::isfinite(speed))return;
    const XMFLOAT3 axis=speed>.001f
        ? XMFLOAT3{particle.velocity.x/speed,particle.velocity.y/speed,particle.velocity.z/speed}
        : XMFLOAT3{0,1,0};
    object.rotation={speed>.001f ? std::atan2(horizontal,particle.velocity.y) : 0.0f,
        horizontal>.001f ? std::atan2(particle.velocity.x,particle.velocity.z) : particle.yaw,0};
    const float width=particle.width*(1.0f-life*.10f);
    const float height=std::min(particle.height,width*(particle.breach?2.3f:4.0f));
    // The immutable stream spans Y=[0,1]. Offset its rotated root so the
    // visible centre remains exactly at the ballistic/touchdown position.
    object.position={particle.position.x-axis.x*height*.5f,
        particle.position.y-axis.y*height*.5f,particle.position.z-axis.z*height*.5f};
    object.scale={width/.84f,height,std::min(particle.depth,width*1.5f)/.84f};
    Append(std::move(object));
}

inline void Mist(const Water::Particle& particle,const XMFLOAT3& eye,float life,float opacity)
{
    Object object=Base(particle,life,opacity*(particle.breach?.28f:.65f),3);
    // Existing waterline-mist mode uses metre-based soft intersections. The
    // generic device-depth fade almost erases a small cloud at this form's
    // 90 m camera distance even when it is visibly above the water.
    object.softParticleLayer=4.0f;
    object.mesh=g_shipSprayMistMesh;
    const XMFLOAT3 view{eye.x-particle.position.x,eye.y-particle.position.y,eye.z-particle.position.z};
    if(!Finite(view))return;
    object.rotation={-std::atan2(view.y,std::max(.001f,std::hypot(view.x,view.z))),
        std::atan2(view.x,view.z),0};
    const float height=particle.height*(1.0f+life*(particle.breach?.45f:.30f));
    object.scale={particle.width*(1.0f+Ease(life)*(particle.breach?.95f:.60f)),height,1};
    // Only billboard facing changes with the camera. The card also starts at
    // local Y=0, so compensate along its rotated up axis to keep its centre.
    XMFLOAT3 up;
    XMStoreFloat3(&up,XMVector3TransformNormal(XMVectorSet(0,height*.5f,0,0),
        XMMatrixRotationRollPitchYaw(object.rotation.x,object.rotation.y,0)));
    object.position.x-=up.x;object.position.y-=up.y;object.position.z-=up.z;
    Append(std::move(object));
}

inline void BubbleTrailObjects(const XMFLOAT3& eye)
{
    if(!MeshReady(g_explosionSmokeOuterMesh))return;
    for(const auto& bubble:BubbleTrail::bubbles) {
        if(!bubble.active || !Finite(bubble.position) || !Finite(bubble.velocity) ||
            !std::isfinite(bubble.age) || !std::isfinite(bubble.lifetime) ||
            !std::isfinite(bubble.size) || !std::isfinite(bubble.waterDepth) ||
            !std::isfinite(bubble.rotation) || !std::isfinite(bubble.seed) ||
            !std::isfinite(bubble.density) || bubble.age<0 || bubble.lifetime<=0 ||
            bubble.age>=bubble.lifetime || bubble.size<=0 || bubble.waterDepth<=0 || bubble.density<=0)continue;
        const float life=Unit(bubble.age/bubble.lifetime);
        const float opacity=Ease(bubble.age/.08f)*(1-Ease((life-.65f)/.35f))*Unit(bubble.density);
        const float radius=BubbleTrail::Radius(bubble,bubble.waterDepth)*
            (.88f+.12f*Ease(bubble.age/.75f));
        if(!std::isfinite(radius)||radius<=0||opacity<=.002f)continue;
        Object object;
        object.mesh=g_explosionSmokeOuterMesh;
        object.position=bubble.position;
        object.scale={radius,radius,radius};
        object.graphicsGroup=PirateGraphics::RenderGroup::Actors;
        object.directionalShadowDisabled=true;
        object.excludeFromWaterReflection=true;
        object.softWaterParticle=true;
        object.softParticleAge=life;
        object.softParticleKind=256.0f+float(bubble.variant%8u);
        object.softParticleStrength=bubble.waterDepth;
        object.softParticleLayer=2.0f;
        object.softParticleLodFade=opacity;
        object.effectAge=bubble.age;object.effectSeed=bubble.seed;
        // One small analytic cloud per simulated world-space slot. The
        // mesh is centred at the origin, so no waterline/root offset is used.
        // The water pass retains its Bubble-only sea/solid visibility path.
        FaceExplosionObjectToCameraCpu(object,eye,bubble.rotation);
        Append(std::move(object));
    }
}

inline void AppendObjects(const XMFLOAT3& eye)
{
    if(g_game.flow!=GameFlow::Playing || g_game.scene!=SceneKind::WorldMap ||
        !PirateColossusTest::RuntimeEnabled() || !g_game.debugShipSprayEnabled || !Finite(eye))return;
    for(const auto& particle:Water::particles)
    {
        if(!Visible(particle))continue;
        const float life=Unit(particle.age/particle.duration);
        float opacity=Ease(particle.age/.045f);
        if(particle.breach&&particle.kind==Water::Kind::Sheet) {
            if(particle.velocity.y<-.10f)opacity*=Ease(particle.waterGap/.55f);
        } else if(particle.breach && (particle.kind==Water::Kind::Drop || particle.kind==Water::Kind::Jet)) {
            // These small fragments must remain visible through their fall.
            // A fresh upward birth near Y=sea is not a landing: only fade a
            // descending fragment within the last half metre of actual sea.
            if(particle.velocity.y<-.10f)opacity*=Ease(particle.waterGap/.55f);
            opacity*=1.0f-Ease((life-.965f)/.035f); // bounded emergency expiry only
        } else opacity*=1.0f-Ease((life-.58f)/.42f);
        if(opacity<=.002f)continue;
        switch(particle.kind)
        {
        case Water::Kind::Sheet:Sheet(particle,life,opacity);break;
        case Water::Kind::Jet:Jet(particle,life,opacity);break;
        case Water::Kind::Drop:Drop(particle,life,opacity);break;
        case Water::Kind::Mist:Mist(particle,eye,life,opacity);break;
        }
    }
    BubbleTrailObjects(eye);
}
} // namespace PirateSkyRavager::WaterRender


