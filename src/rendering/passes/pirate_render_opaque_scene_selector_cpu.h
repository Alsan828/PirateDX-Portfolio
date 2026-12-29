#pragma once
// Literal DrawOpaqueSceneObjects filters shared by the original DX11 caller
// and native original-source selectors. Frustum, geometry, material and draw
// ownership are separate; this selector grants no reflection/High admission.
#include <cstdint>

namespace PirateRender
{
struct OriginalOpaqueObjectFlags38
{
    bool collisionOnly=false,firstPerson=false,renderAfterWeather=false;
    bool softWaterParticle=false,waterSpray=false,alphaBlended=false,additiveBlended=false;
    bool authored=false,thinGlass=false,explosionTransparent=false;
    float stylizedEffectKind=0;
};
template<class Object>
inline OriginalOpaqueObjectFlags38 CaptureOriginalOpaqueObjectFlags38(const Object& object)
{
    return {object.collisionOnly,object.firstPersonViewmodel,object.renderAfterWeather,
        object.softWaterParticle,object.waterSpray,object.alphaBlended,object.additiveBlended,
        bool(object.mesh.authoredSurface),object.mesh.authoredSurface && object.mesh.authoredSurface->thinGlass,
        object.explosionTransparent,object.stylizedEffectKind};
}
template<class OwnShipMask>
inline bool OriginalDynamicWaterReflectionAccepted38(const OriginalOpaqueObjectFlags38& object,
    bool originalExcludedMesh,bool cameraOnOwnShip,float clipX,OwnShipMask&& ownShipMask)
{
    if(object.firstPerson)return false;
    if(object.waterSpray || object.softWaterParticle || object.alphaBlended || object.additiveBlended)return false;
    if(originalExcludedMesh || object.stylizedEffectKind>.5f)return false;
    if(object.authored)return true;
    if(!cameraOnOwnShip || clipX<-.5f)return true;
    return !ownShipMask(); // Original inclusive deck mask, evaluated only in its original branch.
}
enum class OriginalOpaqueDynamicOmission38 : std::uint8_t
{ CollisionOnly,FirstPerson,AfterWeather,WaterParticle,ReflectionFilter,ThinGlass,ExplosionTransparent,Eligible };
inline OriginalOpaqueDynamicOmission38 SelectOriginalOpaqueDynamic38(
    const OriginalOpaqueObjectFlags38& object,bool waterReflectionPass,bool reflectionAccepted)
{
    if(object.collisionOnly)return OriginalOpaqueDynamicOmission38::CollisionOnly;
    if(object.firstPerson)return OriginalOpaqueDynamicOmission38::FirstPerson;
    if(!waterReflectionPass && object.renderAfterWeather)return OriginalOpaqueDynamicOmission38::AfterWeather;
    if(!waterReflectionPass && (object.softWaterParticle || object.waterSpray))return OriginalOpaqueDynamicOmission38::WaterParticle;
    if(waterReflectionPass && !reflectionAccepted)return OriginalOpaqueDynamicOmission38::ReflectionFilter;
    if(object.thinGlass)return OriginalOpaqueDynamicOmission38::ThinGlass;
    if(object.explosionTransparent)return OriginalOpaqueDynamicOmission38::ExplosionTransparent;
    return OriginalOpaqueDynamicOmission38::Eligible;
}
struct OriginalOpaqueDynamicDecision79v
{
    OriginalOpaqueDynamicOmission38 filter=OriginalOpaqueDynamicOmission38::CollisionOnly;
    bool frustumEvaluated=false,visible=false;
};
template<class ReflectionAccepted,class Visible>
inline OriginalOpaqueDynamicDecision79v SelectOriginalOpaqueDynamicObject79v(
    const OriginalOpaqueObjectFlags38& flags,bool waterReflectionPass,
    ReflectionAccepted&& reflectionAccepted,Visible&& visible)
{
    // The actual DrawOpaqueSceneObjects order, including lazy collision/FP
    // reflection admission and no bounds/frustum evaluation for filtered rows.
    const bool accepted=!waterReflectionPass || flags.collisionOnly || flags.firstPerson || reflectionAccepted();
    OriginalOpaqueDynamicDecision79v result;
    result.filter=SelectOriginalOpaqueDynamic38(flags,waterReflectionPass,accepted);
    if(result.filter==OriginalOpaqueDynamicOmission38::Eligible) {
        result.frustumEvaluated=true;result.visible=visible();
    }
    return result;
}
inline bool SameOriginalOpaqueDynamicDecision79v(const OriginalOpaqueDynamicDecision79v& a,
    const OriginalOpaqueDynamicDecision79v& b) noexcept
{
    return a.filter==b.filter && a.frustumEvaluated==b.frustumEvaluated && a.visible==b.visible;
}
inline bool OriginalOpaqueEditorDynamicAccepted38(const OriginalOpaqueObjectFlags38& object) noexcept
{
    return !object.collisionOnly && !object.renderAfterWeather && !object.firstPerson;
}
inline bool OriginalOpaqueLocalStaticAccepted38(bool collisionOnly) noexcept {return !collisionOnly;}
inline bool OriginalOpaqueWorldStaticAccepted38(bool collisionOnly,bool thinGlass,bool excludeFromReflection,
    bool waterReflectionPass,float clipX) noexcept
{
    if(collisionOnly || thinGlass)return false;
    if(waterReflectionPass && excludeFromReflection && clipX>=-.5f)return false;
    return true;
}
template<class OwnShipMask>
inline bool OriginalOpaqueReflectionAccepted39(const OriginalOpaqueObjectFlags38& object,
    bool originalExcludedMesh,bool cameraOnOwnShip,float clipX,OwnShipMask&& ownShipMask)
{
    // Same two original DX11 kernels, including its lazy collision/FP and
    // authored-position bypass. Source emission/geometry admission is separate.
    const bool reflectionAccepted=object.collisionOnly || object.firstPerson ||
        OriginalDynamicWaterReflectionAccepted38(object,originalExcludedMesh,cameraOnOwnShip,clipX,ownShipMask);
    return SelectOriginalOpaqueDynamic38(object,true,reflectionAccepted)==OriginalOpaqueDynamicOmission38::Eligible;
}
enum class OriginalGlassBeforeFrustum40 : std::uint8_t
{ BattleSmoke,NotTransparent,CollisionOnly,FirstPerson,Eligible };
inline OriginalGlassBeforeFrustum40 SelectOriginalGlassBeforeFrustum40(
    const OriginalOpaqueObjectFlags38& object,bool omitNavalSmoke)
{
    if(omitNavalSmoke && !object.thinGlass && object.explosionTransparent && object.stylizedEffectKind>.5f)
        return OriginalGlassBeforeFrustum40::BattleSmoke;
    if(!object.thinGlass && !object.explosionTransparent)return OriginalGlassBeforeFrustum40::NotTransparent;
    if(object.collisionOnly)return OriginalGlassBeforeFrustum40::CollisionOnly;
    if(object.firstPerson)return OriginalGlassBeforeFrustum40::FirstPerson;
    return OriginalGlassBeforeFrustum40::Eligible;
}
inline bool OriginalStableGlassFarToNear40(float a,float b) noexcept {return a>b;}
} // namespace PirateRender
