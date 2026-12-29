#pragma once

// Real non-world-override animal, grapple, legacy base, Troll limb/rock Objects.
// Not alpha effects or complete legacy actors; no gameplay update or device
// is owned here.
#include "pirate_render_scene_human_original_cpu.h"
#include "pirate_render_original_object_scalars_cpu.h"
#include <optional>
#include <limits>
#include <type_traits>

namespace PirateRender
{
enum class WorldFootActorPrimitiveKindCpu : std::uint8_t
{ Crab, Seabird, GrappleLine, TrollBody, TrollArm, TrollLeg, LegacyHumanBody, TrollHeldRock };
inline std::size_t WorldFootActorPrimitivePayloadLimitCpu(WorldFootActorPrimitiveKindCpu kind)
{
    return kind == WorldFootActorPrimitiveKindCpu::LegacyHumanBody ? 1024u * 1024u : 256u * 1024u;
}
constexpr float kWorldFootActorPrimitivePiCpu = 3.1415926535f;
// Transform only: item-display weapons share original non-override Object
// bounds without pretending their geometry was a primitive producer.
struct WorldFootActorNonOverrideCpu
{
    DirectX::XMFLOAT3 position{}, rotation{}, scale{1,1,1};
    // Only the original non-runtime naval legacy BASE body uses this override.
    // Its explicit Object.scale still controls bounds radius; limbs remain
    // on their original non-override route. Other producers leave it absent.
    std::optional<DirectX::XMFLOAT4X4> worldOverride;
};
struct WorldFootActorPrimitivePlacementCpu : WorldFootActorNonOverrideCpu
{
    WorldFootActorPrimitiveKindCpu kind = WorldFootActorPrimitiveKindCpu::Crab;
    WorldFootActorPrimitivePlacementCpu() = default;
    WorldFootActorPrimitivePlacementCpu(WorldFootActorPrimitiveKindCpu producer,
        const DirectX::XMFLOAT3& p, const DirectX::XMFLOAT3& r, const DirectX::XMFLOAT3& s)
        : WorldFootActorNonOverrideCpu{p,r,s}, kind(producer) {}
};
struct WorldFootActorPrimitiveGeometryCpu
{
    WorldFootActorPrimitiveKindCpu kind = WorldFootActorPrimitiveKindCpu::Crab;
    std::shared_ptr<const SceneHumanPartGeometryCpu> mesh;
};
struct WorldFootActorPrimitiveOriginalCpu
{
    WorldFootActorPrimitivePlacementCpu placement;
    std::shared_ptr<const WorldFootActorPrimitiveGeometryCpu> geometry;
    OriginalObjectMaterializationCpu41 originalObject79j;
};

inline OriginalObjectMaterializationCpu41 CaptureWorldFootActorPlainObjectCpu79j(
    const WorldFootActorNonOverrideCpu& placement,bool allowOriginalBaseOverride=false)
{
    // Actual fresh limb/animal/base/grapple/legacy-weapon/held-rock producer:
    // the shared real Object declarations followed by the literal three pose assignments.
    if(!placement.worldOverride)
        return MakeOriginalFreshOrdinaryObjectCpu43(placement.position,placement.rotation,placement.scale);
    if(!allowOriginalBaseOverride)
        throw std::runtime_error("Non-base FootActor plain producer acquired a world override.");
    OriginalObjectScalarsCpu42 scalar;
    scalar.position=placement.position;scalar.rotation=placement.rotation;scalar.scale=placement.scale;
    scalar.worldOverride=*placement.worldOverride;scalar.useWorldOverride=true;
    DirectX::XMFLOAT3 origin{};
    DirectX::XMStoreFloat3(&origin,DirectX::XMVector3TransformCoord(DirectX::XMVectorZero(),
        DirectX::XMLoadFloat4x4(&scalar.worldOverride)));
    if(origin.x!=scalar.position.x || origin.y!=scalar.position.y || origin.z!=scalar.position.z)
        throw std::runtime_error("Naval legacy base lost SetObjectWorldOverride's actual origin.");
    return CaptureOriginalObjectMaterializationFromScalarsCpu42(scalar,false,false);
}
inline OriginalObjectMaterializationCpu41 CaptureWorldFootActorFreshOverrideCpu79j(const DirectX::XMMATRIX& world)
{
    // Actual rigid body part/equipment: fresh Object + SetObjectWorldOverride.
    // In particular explicit Object.scale remains one, NOT matrix row lengths.
    return MakeOriginalFreshWorldOverrideObjectCpu79o(world);
}
template<class Geometry,class Emit>
inline void EmitWorldFootActorFullMainCpu79j(const Geometry& geometry,std::size_t limit,
    const WorldFootActorNonOverrideCpu* placement,const OriginalObjectMaterializationCpu41& full,Emit&& emit)
{
    if(!full.captured || full.fields.alphaBlended || full.fields.additiveBlended || full.renderAfterWeather)
        throw std::runtime_error("FootActor plain main producer lost its complete ordinary Object.");
    const auto world=OriginalObjectWorldCpu41(full);
    if constexpr(std::is_invocable_v<Emit&,const Geometry&,decltype(world),std::size_t,
        const WorldFootActorNonOverrideCpu*,bool,const OriginalObjectMaterializationCpu41*>)
        emit(geometry,world,limit,placement,false,&full);
    else emit(geometry,world,limit,placement,false);
}
template<class Mesh>
inline std::shared_ptr<const WorldFootActorPrimitiveGeometryCpu>
CaptureWorldFootActorPrimitiveGeometryCpu(WorldFootActorPrimitiveKindCpu kind,
    const PreparedRenderMeshCpu<Mesh>& prepared)
{
    if (kind > WorldFootActorPrimitiveKindCpu::TrollHeldRock)
        throw std::runtime_error("FootActor primitive producer kind is invalid.");
    auto result = std::make_shared<WorldFootActorPrimitiveGeometryCpu>();
    result->kind = kind;
    result->mesh = kind == WorldFootActorPrimitiveKindCpu::LegacyHumanBody
        ? CaptureSceneHumanPartGeometryCpu<1024u * 1024u>(prepared) : CaptureSceneHumanPartGeometryCpu(prepared);
    return result;
}

inline std::vector<WorldFootActorPrimitivePlacementCpu> BuildWorldFootActorGrapplePlacementsCpu(
    const DirectX::XMFLOAT3& start, const DirectX::XMFLOAT3& end, float arcHeight)
{
    for (float value : {start.x,start.y,start.z,end.x,end.y,end.z,arcHeight})
        if (!std::isfinite(value)) throw std::runtime_error("Grapple placement inputs are nonfinite.");
    const float dx = end.x - start.x, dy = end.y - start.y, dz = end.z - start.z;
    const float flatDistance = std::sqrt(dx * dx + dz * dz);
    const float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
    std::vector<WorldFootActorPrimitivePlacementCpu> result;
    if (distance < 0.10f) return result;
    const float segmentEstimate = distance / 0.70f;
    if (!std::isfinite(segmentEstimate) || segmentEstimate >= static_cast<float>((std::numeric_limits<int>::max)()))
        throw std::runtime_error("Grapple placement segment conversion is invalid.");
    const int segments = std::clamp(static_cast<int>(segmentEstimate), 3, 18);
    const float yaw = std::atan2(dx, dz);
    const float pitch = flatDistance > 0.001f ? -std::atan2(dy, flatDistance) : 0.0f;
    result.reserve(static_cast<std::size_t>(segments));
    for (int s = 0; s < segments; ++s)
    {
        const float t = (static_cast<float>(s) + 0.5f) / static_cast<float>(segments);
        WorldFootActorPrimitivePlacementCpu line;
        line.kind = WorldFootActorPrimitiveKindCpu::GrappleLine;
        line.position = {start.x + dx * t,
            start.y + dy * t + std::sin(t * kWorldFootActorPrimitivePiCpu) * arcHeight, start.z + dz * t};
        line.rotation = {pitch, yaw, 0.0f};
        line.scale = {1.0f, 1.0f, distance / static_cast<float>(segments)};
        result.push_back(line);
    }
    return result;
}

inline DirectX::XMMATRIX WorldFootActorPrimitiveWorldCpu(const WorldFootActorNonOverrideCpu& object,
    bool allowOriginalBaseOverride = false)
{
    using namespace DirectX;
    if (object.worldOverride) {
        if (!allowOriginalBaseOverride)
            throw std::runtime_error("Non-base original cannot introduce a world override.");
        return XMLoadFloat4x4(&*object.worldOverride);
    }
    return XMMatrixScaling(object.scale.x, object.scale.y, object.scale.z) *
        XMMatrixRotationRollPitchYaw(object.rotation.x, object.rotation.y, object.rotation.z) *
        XMMatrixTranslation(object.position.x, object.position.y, object.position.z);
}
inline DirectX::XMFLOAT3 WorldFootActorPrimitiveBoundsCenterCpu(
    const WorldFootActorNonOverrideCpu& object, const DirectX::XMFLOAT3& center,
    bool allowOriginalBaseOverride = false)
{
    using namespace DirectX;
    XMFLOAT3 offset{};
    if (object.worldOverride) {
        if (!allowOriginalBaseOverride)
            throw std::runtime_error("Non-base original bounds cannot introduce a world override.");
        XMStoreFloat3(&offset,XMVector3TransformCoord(XMLoadFloat3(&center),XMLoadFloat4x4(&*object.worldOverride)));
        return offset;
    }
    // Preserve both near-zero skips from ObjectScaledLocalBoundsCenter.
    if (std::abs(center.x) + std::abs(center.y) + std::abs(center.z) > 0.00001f)
    {
        offset = {center.x * object.scale.x, center.y * object.scale.y, center.z * object.scale.z};
        if (std::abs(object.rotation.x) + std::abs(object.rotation.y) + std::abs(object.rotation.z) > 0.00001f)
            XMStoreFloat3(&offset, XMVector3TransformNormal(XMLoadFloat3(&offset),
                XMMatrixRotationRollPitchYaw(object.rotation.x, object.rotation.y, object.rotation.z)));
    }
    return {object.position.x + offset.x, object.position.y + offset.y, object.position.z + offset.z};
}
inline float WorldFootActorPrimitiveBoundsScaleCpu(const WorldFootActorNonOverrideCpu& object)
{
    return std::max(std::max(std::abs(object.scale.x),std::abs(object.scale.y)),std::abs(object.scale.z));
}
} // namespace PirateRender
