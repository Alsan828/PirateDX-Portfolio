#pragma once

// Original PrepareMeshObjectDraw's per-object b0 semantics. These fields do
// not prove a mesh, material, frame owner or draw. Adapters must supply the
// actual world and resolve gameplay-dependent values at the real pass boundary.
#include "rendering/mesh/pirate_render_mesh_inputs.h"
#include <algorithm>
#include <cmath>

namespace PirateRender
{
struct OriginalMeshObjectShaderFieldsCpu
{
    bool authoredSurface=false,foliageSurface=false,windResponsive=false;
    bool softWaterParticle=false,waterSpray=false,explosionTransparent=false;
    bool alphaBlended=false,additiveBlended=false;
    float effectAge=0,effectSeed=0,effectOpacity=1,stylizedEffectKind=0;
    float sailOpen=1,foliageWindPhase=0,windStrokeStart=0,windStrokeEnd=1;
    float distantAtmosphereDistance=0,distantAtmosphereClass=0;
    float softParticleAge=0,softParticleKind=0,softParticleStrength=1,softParticleLodFade=1;
};

template<class Scalars>
inline OriginalMeshObjectShaderFieldsCpu CaptureOriginalMeshObjectShaderFieldsFromScalarsCpu42(const Scalars& object,bool authoredSurface)
{
    OriginalMeshObjectShaderFieldsCpu fields;
    fields.authoredSurface=authoredSurface;
    fields.foliageSurface=object.foliageSurface;fields.windResponsive=object.windResponsive;
    fields.softWaterParticle=object.softWaterParticle;fields.waterSpray=object.waterSpray;
    fields.explosionTransparent=object.explosionTransparent;
    fields.alphaBlended=object.alphaBlended;fields.additiveBlended=object.additiveBlended;
    fields.effectAge=object.effectAge;fields.effectSeed=object.effectSeed;fields.effectOpacity=object.effectOpacity;
    fields.stylizedEffectKind=object.stylizedEffectKind;fields.sailOpen=object.sailOpen;
    fields.foliageWindPhase=object.foliageWindPhase;fields.windStrokeStart=object.windStrokeStart;
    fields.windStrokeEnd=object.windStrokeEnd;fields.distantAtmosphereDistance=object.distantAtmosphereDistance;
    fields.distantAtmosphereClass=object.distantAtmosphereClass;fields.softParticleAge=object.softParticleAge;
    fields.softParticleKind=object.softParticleKind;fields.softParticleStrength=object.softParticleStrength;
    fields.softParticleLodFade=object.softParticleLodFade;
    return fields;
}

template<class Object>
inline OriginalMeshObjectShaderFieldsCpu CaptureOriginalMeshObjectShaderFieldsCpu(const Object& object)
{
    return CaptureOriginalMeshObjectShaderFieldsFromScalarsCpu42(object,bool(object.mesh.authoredSurface));
}

inline bool OriginalMeshUsesGenericGroundVisibilityCpu(const OriginalMeshObjectShaderFieldsCpu& fields) noexcept
{
    return !fields.authoredSurface && !fields.foliageSurface && !fields.windResponsive &&
        !fields.softWaterParticle && !fields.waterSpray && !fields.explosionTransparent &&
        !fields.alphaBlended && !fields.additiveBlended && fields.stylizedEffectKind==0.0f;
}

// Read timing only after the original age/reach checks. DX11 passes the live
// ExplosionTimingFor callback; native passes its already-sealed shock delay.
// Preserve source iteration order, full 3D reach and planar normalization.
template<class ShockDelay>
inline DirectX::XMFLOAT3 AccumulateOriginalFoliageDisplacementCpu(DirectX::XMFLOAT3 displacement,
    const DirectX::XMFLOAT3& position,const DirectX::XMFLOAT3& explosionPosition,
    float age,float radius,float pressure,ShockDelay&& shockDelay)
{
    if(age>0.85f)return displacement;
    const DirectX::XMFLOAT3 delta{position.x-explosionPosition.x,
        position.y-explosionPosition.y,position.z-explosionPosition.z};
    const float distance=std::sqrt(delta.x*delta.x+delta.y*delta.y+delta.z*delta.z);
    const float reach=std::max(radius*3.5f,0.1f);
    if(distance>=reach)return displacement;
    const float local=age-shockDelay()-distance/75.0f;
    if(local<=0.0f)return displacement;
    const float envelope=std::sin(local*18.0f)*std::exp(-local*7.5f);
    const float kick=envelope*(1.0f-distance/reach)*pressure*0.48f;
    const float planar=std::sqrt(delta.x*delta.x+0.0f*0.0f+delta.z*delta.z);
    const DirectX::XMFLOAT3 direction=planar<0.001f ? DirectX::XMFLOAT3{1,0,0} :
        DirectX::XMFLOAT3{delta.x/planar,0.0f/planar,delta.z/planar};
    return {displacement.x+direction.x*kick,displacement.y+direction.y*kick,
        displacement.z+direction.z*kick};
}

inline MeshObjectInputs BuildOriginalMeshObjectInputsCpu(const DirectX::XMMATRIX& world,
    const OriginalMeshObjectShaderFieldsCpu& fields,const DirectX::XMFLOAT3& foliageDisplacement,
    float genericGroundVisibility,float resolvedSailFill,float materialSelector=0)
{
    const auto clamp=[](float value){return std::clamp(value,0.0f,1.0f);};
    MeshObjectInputs input{};input.world=world;input.materialSelector=materialSelector;
    input.volumeFogParams={fields.effectAge,fields.effectSeed,0.0f,1.0f-clamp(fields.effectOpacity)};
    if(OriginalMeshUsesGenericGroundVisibilityCpu(fields))input.volumeFogParams.z=genericGroundVisibility;
    if(fields.foliageSurface) {
        input.volumeFogParams.x=std::clamp(foliageDisplacement.x,-0.65f,0.65f);
        input.volumeFogParams.y=0.0f;
        input.volumeFogParams.z=std::clamp(foliageDisplacement.z,-0.65f,0.65f);
    }
    input.sailFill=resolvedSailFill;
    input.sailAnimParams={clamp(fields.sailOpen),fields.foliageSurface ? 1.0f : 0.0f,
        fields.foliageWindPhase,fields.stylizedEffectKind};
    if(!fields.softWaterParticle && !fields.waterSpray)input.grassInteractionParams={
        clamp(fields.windStrokeStart),clamp(fields.windStrokeEnd),
        std::max(fields.distantAtmosphereDistance,0.018f),clamp(fields.distantAtmosphereClass)};
    // Water adapters overwrite just sailAnim/grass with the shared water
    // branch; world, opacity/displacement, selector and sail fill stay intact.
    return input;
}
} // namespace PirateRender
