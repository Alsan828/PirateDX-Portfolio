#pragma once
// Exact ordinary WorldMap static color steps, not HLOD/occlusion or a whole
// scene census. Immutable Object and real geometry/GPU parents stay separate.
#include "pirate_render_original_object_materialization_cpu.h"
#include "rendering/town/geometry/pirate_town_hlod_selection_cpu.h"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>
namespace PirateRender
{
enum class WorldStaticColorReasonCpu68 : std::uint8_t
{ Unevaluated,CollisionOnly,ThinGlass,ReflectionExcluded,NoGeometry,OutsideFrustum,Eligible };
inline WorldStaticColorReasonCpu68 OriginalWorldStaticBeforeBoundsCpu68(
    bool collisionOnly,bool thinGlass,bool exclude,bool reflection,float clipX) noexcept
{
    if(collisionOnly)return WorldStaticColorReasonCpu68::CollisionOnly;
    if(thinGlass)return WorldStaticColorReasonCpu68::ThinGlass;
    if(reflection && exclude && clipX>=-.5f)return WorldStaticColorReasonCpu68::ReflectionExcluded;
    return WorldStaticColorReasonCpu68::Eligible;
}
struct WorldStaticColorDecisionCpu68
{
    WorldStaticColorReasonCpu68 reason=WorldStaticColorReasonCpu68::Unevaluated;
    DirectX::XMFLOAT3 worldCenter{};
    float worldRadius=0,distantAtmosphereDistance=0,distantAtmosphereClass=0;
};
inline float OriginalWorldStaticAtmosphereClassCpu68(std::size_t ordinal,bool foliage,bool interaction=false) noexcept
{ return !interaction && ordinal==0 ? .48f : (foliage ? .96f : .90f); }
inline WorldStaticColorDecisionCpu68 SelectOriginalWorldStaticColorCpu68(
    const OriginalObjectMaterializationCpu41& object,const DirectX::XMFLOAT3& localCenter,
    float localRadius,bool originalGeometryPresent,const std::array<DirectX::XMFLOAT4,6>& planes,
    std::size_t originalOrdinal,float islandDistance,bool reflection,float clipX,bool interaction=false)
{
    if(!object.captured)throw std::runtime_error("Static color selector has no complete original Object.");
    WorldStaticColorDecisionCpu68 result;
    result.reason=OriginalWorldStaticBeforeBoundsCpu68(object.collisionOnly,object.thinGlass,
        object.excludeFromWaterReflection,reflection,clipX);
    if(result.reason!=WorldStaticColorReasonCpu68::Eligible)return result;
    result.distantAtmosphereDistance=islandDistance;
    result.distantAtmosphereClass=OriginalWorldStaticAtmosphereClassCpu68(originalOrdinal,object.fields.foliageSurface,interaction);
    if(!OriginalObjectWorldBoundsSphereCpu41(object,localCenter,localRadius,originalGeometryPresent,
        result.worldCenter,result.worldRadius)){result.reason=WorldStaticColorReasonCpu68::NoGeometry;return result;}
    if(!TownHlodSelectionCpu::SphereVisible(planes,result.worldCenter,result.worldRadius))
        result.reason=WorldStaticColorReasonCpu68::OutsideFrustum;
    return result;
}
inline bool SameWorldStaticColorDecisionCpu79w(const WorldStaticColorDecisionCpu68& a,
    const WorldStaticColorDecisionCpu68& b) noexcept
{
    return a.reason==b.reason && a.worldCenter.x==b.worldCenter.x && a.worldCenter.y==b.worldCenter.y &&
        a.worldCenter.z==b.worldCenter.z && a.worldRadius==b.worldRadius &&
        a.distantAtmosphereDistance==b.distantAtmosphereDistance && a.distantAtmosphereClass==b.distantAtmosphereClass;
}
struct WorldStaticColorSelectionCpu68
{
    std::shared_ptr<const std::vector<OriginalObjectMaterializationCpu41>> originals;
    std::array<DirectX::XMFLOAT4,6> planes{};
    std::vector<WorldStaticColorDecisionCpu68> decisions;
    std::uint64_t sceneGeneration=0,frameSerial=0;
    float islandDistance=0;
    // Unevaluated is retained as Missing, never default-visible certification.
};
} // namespace PirateRender
