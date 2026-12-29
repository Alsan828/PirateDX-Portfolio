#pragma once
// Original Object scalar product at the shared emitter boundary. Geometry and
// authored material remain their real immutable source parents, never invented.
#include "pirate_render_original_mesh_object_inputs_cpu.h"
#include "rendering/passes/pirate_render_opaque_scene_selector_cpu.h"
#include <cstring>
#include <array>
#include <cstdint>
#include <stdexcept>
#include <type_traits>
#include <vector>

namespace PirateRender
{
struct OriginalObjectMaterializationCpu41
{
    bool captured=false;
    DirectX::XMFLOAT3 position{},rotation{},scale{1,1,1};
    DirectX::XMFLOAT4X4 worldOverride{};
    OriginalMeshObjectShaderFieldsCpu fields;
    bool useWorldOverride=false,collisionOnly=false,excludeFromWaterReflection=false;
    bool firstPersonViewmodel=false,directionalShadowDisabled=false,renderAfterWeather=false,thinGlass=false;
    bool cannonSmokeTrail=false;
    float softParticleLayer=1,sailFill=0;
    float shorelineCoastProfile=0,shorelineCoastSeedA=0,shorelineCoastSeedB=0;
};
template<class Scalars>
inline OriginalObjectMaterializationCpu41 CaptureOriginalObjectMaterializationFromScalarsCpu42(const Scalars& object,bool authoredSurface,bool thinGlass)
{
    OriginalObjectMaterializationCpu41 result;
    result.position=object.position;result.rotation=object.rotation;result.scale=object.scale;
    result.worldOverride=object.worldOverride;result.fields=CaptureOriginalMeshObjectShaderFieldsFromScalarsCpu42(object,authoredSurface);
    result.useWorldOverride=object.useWorldOverride;result.collisionOnly=object.collisionOnly;
    result.excludeFromWaterReflection=object.excludeFromWaterReflection;
    result.firstPersonViewmodel=object.firstPersonViewmodel;result.directionalShadowDisabled=object.directionalShadowDisabled;
    result.renderAfterWeather=object.renderAfterWeather;
    result.cannonSmokeTrail=object.cannonSmokeTrail;
    result.thinGlass=thinGlass;
    result.softParticleLayer=object.softParticleLayer;result.sailFill=object.sailFill;
    result.shorelineCoastProfile=object.shorelineCoastProfile;
    result.shorelineCoastSeedA=object.shorelineCoastSeedA;result.shorelineCoastSeedB=object.shorelineCoastSeedB;
    result.captured=true;return result;
}
template<class Object>
inline OriginalObjectMaterializationCpu41 CaptureOriginalObjectMaterializationCpu41(const Object& object)
{
    return CaptureOriginalObjectMaterializationFromScalarsCpu42(object,bool(object.mesh.authoredSurface),
        object.mesh.authoredSurface && object.mesh.authoredSurface->thinGlass);
}
template<class Visit>
inline void VisitOriginalObjectMaterializationCpu41(const OriginalObjectMaterializationCpu41& p,Visit&& visit)
{
    visit(p.captured);
    const auto point=[&](const auto& v){visit(v.x);visit(v.y);visit(v.z);};
    point(p.position);point(p.rotation);point(p.scale);
    for(const auto& row:p.worldOverride.m)for(float value:row)visit(value);
    visit(p.useWorldOverride);visit(p.collisionOnly);visit(p.excludeFromWaterReflection);
    visit(p.firstPersonViewmodel);visit(p.directionalShadowDisabled);visit(p.renderAfterWeather);visit(p.thinGlass);
    visit(p.cannonSmokeTrail);visit(p.softParticleLayer);visit(p.sailFill);
    visit(p.shorelineCoastProfile);visit(p.shorelineCoastSeedA);visit(p.shorelineCoastSeedB);
    const auto& f=p.fields;
    visit(f.authoredSurface);visit(f.foliageSurface);visit(f.windResponsive);visit(f.softWaterParticle);visit(f.waterSpray);
    visit(f.explosionTransparent);visit(f.alphaBlended);visit(f.additiveBlended);
    visit(f.effectAge);visit(f.effectSeed);visit(f.effectOpacity);visit(f.stylizedEffectKind);visit(f.sailOpen);
    visit(f.foliageWindPhase);visit(f.windStrokeStart);visit(f.windStrokeEnd);
    visit(f.distantAtmosphereDistance);visit(f.distantAtmosphereClass);
    visit(f.softParticleAge);visit(f.softParticleKind);visit(f.softParticleStrength);visit(f.softParticleLodFade);
}
inline bool SameOriginalObjectMaterializationCpu41(const OriginalObjectMaterializationCpu41& a,
    const OriginalObjectMaterializationCpu41& b) noexcept
{
    // Same field bytes/order as before, never struct padding or hash equality.
    // Each physical member is visited once; fixed storage also makes this
    // usable in actual noexcept source admission without allocating vectors.
    std::array<std::uint8_t,sizeof(OriginalObjectMaterializationCpu41)> left{},right{};
    std::size_t leftUsed=0,rightUsed=0;bool fits=true;
    const auto bytes=[&](auto& output,std::size_t& used,const auto& value) noexcept {
        if(sizeof(value)>output.size()-used){fits=false;return;}
        std::memcpy(output.data()+used,&value,sizeof(value));used+=sizeof(value);
    };
    VisitOriginalObjectMaterializationCpu41(a,[&](const auto& value){bytes(left,leftUsed,value);});
    VisitOriginalObjectMaterializationCpu41(b,[&](const auto& value){bytes(right,rightUsed,value);});
    return fits && leftUsed==rightUsed && std::memcmp(left.data(),right.data(),leftUsed)==0;
}
inline OriginalOpaqueObjectFlags38 OriginalOpaqueObjectFlagsCpu41(const OriginalObjectMaterializationCpu41& p)
{
    if(!p.captured)throw std::runtime_error("Original Object emitter materialization is genuinely Missing.");
    OriginalOpaqueObjectFlags38 result;
    result.collisionOnly=p.collisionOnly;result.firstPerson=p.firstPersonViewmodel;result.renderAfterWeather=p.renderAfterWeather;
    result.softWaterParticle=p.fields.softWaterParticle;result.waterSpray=p.fields.waterSpray;
    result.alphaBlended=p.fields.alphaBlended;result.additiveBlended=p.fields.additiveBlended;
    result.authored=p.fields.authoredSurface;result.thinGlass=p.thinGlass;
    result.explosionTransparent=p.fields.explosionTransparent;result.stylizedEffectKind=p.fields.stylizedEffectKind;
    return result;
}
inline DirectX::XMMATRIX OriginalObjectWorldCpu41(const DirectX::XMFLOAT3& position,
    const DirectX::XMFLOAT3& rotation,const DirectX::XMFLOAT3& scale,bool useOverride,
    const DirectX::XMFLOAT4X4& overrideWorld)
{
    using namespace DirectX;
    if(useOverride)return XMLoadFloat4x4(&overrideWorld);
    const XMMATRIX scaling=XMMatrixScaling(scale.x,scale.y,scale.z);
    const XMMATRIX rotating=XMMatrixRotationRollPitchYaw(rotation.x,rotation.y,rotation.z);
    const XMMATRIX translation=XMMatrixTranslation(position.x,position.y,position.z);
    return scaling*rotating*translation;
}
inline DirectX::XMMATRIX OriginalObjectWorldCpu41(const OriginalObjectMaterializationCpu41& object)
{
    return OriginalObjectWorldCpu41(object.position,object.rotation,object.scale,object.useWorldOverride,object.worldOverride);
}
inline float OriginalObjectBoundsScaleCpu41(const DirectX::XMFLOAT3& scale)
{
    return std::max(std::max(std::abs(scale.x),std::abs(scale.y)),std::abs(scale.z));
}
inline DirectX::XMFLOAT3 OriginalObjectScaledLocalBoundsCenterCpu41(const DirectX::XMFLOAT3& scale,
    const DirectX::XMFLOAT3& angles,const DirectX::XMFLOAT3& localCenter)
{
    using namespace DirectX;
    if(std::abs(localCenter.x)+std::abs(localCenter.y)+std::abs(localCenter.z)<=0.00001f)return {0,0,0};
    const XMFLOAT3 scaledCenter{localCenter.x*scale.x,localCenter.y*scale.y,localCenter.z*scale.z};
    if(std::abs(angles.x)+std::abs(angles.y)+std::abs(angles.z)<=0.00001f)return scaledCenter;
    const XMMATRIX rotation=XMMatrixRotationRollPitchYaw(angles.x,angles.y,angles.z);
    XMFLOAT3 rotatedCenter{};
    XMStoreFloat3(&rotatedCenter,XMVector3TransformNormal(XMLoadFloat3(&scaledCenter),rotation));
    return rotatedCenter;
}
inline bool OriginalObjectWorldBoundsSphereCpu41(const OriginalObjectMaterializationCpu41& object,
    const DirectX::XMFLOAT3& localCenter,float localRadius,bool originalGeometryPresent,
    DirectX::XMFLOAT3& center,float& radius)
{
    using namespace DirectX;
    if(!object.captured || !originalGeometryPresent)return false;
    if(object.useWorldOverride)
        XMStoreFloat3(&center,XMVector3TransformCoord(XMLoadFloat3(&localCenter),OriginalObjectWorldCpu41(object)));
    else {
        const auto rotated=OriginalObjectScaledLocalBoundsCenterCpu41(object.scale,object.rotation,localCenter);
        center={object.position.x+rotated.x,object.position.y+rotated.y,object.position.z+rotated.z};
    }
    radius=localRadius*OriginalObjectBoundsScaleCpu41(object.scale)+0.05f;return true;
}
template<class Object>
inline Object MaterializeOriginalObjectCpu41(Object meshParent,const OriginalObjectMaterializationCpu41& source)
{
    if(!source.captured || bool(meshParent.mesh.authoredSurface)!=source.fields.authoredSurface ||
        bool(meshParent.mesh.authoredSurface && meshParent.mesh.authoredSurface->thinGlass)!=source.thinGlass)
        throw std::runtime_error("Original full Object materialization lost its actual mesh/material parent.");
    auto& p=meshParent;const auto& f=source.fields;
    p.position=source.position;p.rotation=source.rotation;p.scale=source.scale;p.worldOverride=source.worldOverride;
    p.useWorldOverride=source.useWorldOverride;p.collisionOnly=source.collisionOnly;p.excludeFromWaterReflection=source.excludeFromWaterReflection;
    p.firstPersonViewmodel=source.firstPersonViewmodel;p.directionalShadowDisabled=source.directionalShadowDisabled;p.renderAfterWeather=source.renderAfterWeather;
    p.cannonSmokeTrail=source.cannonSmokeTrail;
    p.softParticleLayer=source.softParticleLayer;p.sailFill=source.sailFill;
    p.shorelineCoastProfile=source.shorelineCoastProfile;p.shorelineCoastSeedA=source.shorelineCoastSeedA;p.shorelineCoastSeedB=source.shorelineCoastSeedB;
    p.foliageSurface=f.foliageSurface;p.windResponsive=f.windResponsive;p.softWaterParticle=f.softWaterParticle;p.waterSpray=f.waterSpray;
    p.explosionTransparent=f.explosionTransparent;p.alphaBlended=f.alphaBlended;p.additiveBlended=f.additiveBlended;
    p.effectAge=f.effectAge;p.effectSeed=f.effectSeed;p.effectOpacity=f.effectOpacity;p.stylizedEffectKind=f.stylizedEffectKind;p.sailOpen=f.sailOpen;
    p.foliageWindPhase=f.foliageWindPhase;p.windStrokeStart=f.windStrokeStart;p.windStrokeEnd=f.windStrokeEnd;
    p.distantAtmosphereDistance=f.distantAtmosphereDistance;p.distantAtmosphereClass=f.distantAtmosphereClass;
    p.softParticleAge=f.softParticleAge;p.softParticleKind=f.softParticleKind;p.softParticleStrength=f.softParticleStrength;p.softParticleLodFade=f.softParticleLodFade;
    return meshParent;
}
} // namespace PirateRender
