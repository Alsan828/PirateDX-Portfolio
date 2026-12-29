#pragma once

// Captain CPU original current CubeRig route or posed POLYGON streams. No
// native GPU failure fallback, weighted skin, viewmodel or CSM completion.
#include "pirate_render_scene_human_original_cpu.h"
#include "rendering/mesh/pirate_render_authored_mesh_data.h"
#include "pirate_render_worldmap_pickup_loot_original_cpu.h"
#include "pirate_render_original_object_scalars_cpu.h"
#include "pirate_render_worldmap_foot_actor_primitive_cpu.h"
#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>

struct PolygonSkinAsset;

namespace PirateRender
{
inline constexpr const char* kWorldCaptainPolygonAlbedoPathCpu =
    "assets/models/characters/polygon_fantasy/arena_r1/albedo.ptex";
inline DirectX::XMFLOAT4 WorldCaptainPolygonOriginalSurfaceCpu() noexcept
{
    return {.85f,0.0f,1.0f,0.0f};
}
inline OriginalObjectMaterializationCpu41 CaptureWorldCaptainPolygonObjectCpu79l(
    const DirectX::XMMATRIX& world)
{
    // AddPolygonBodyInstance's literal assignments, NOT SetObjectWorldOverride:
    // its fresh Object.position stays zero even for a translated body matrix.
    OriginalObjectScalarsCpu42 body;
    body.useWorldOverride=true;DirectX::XMStoreFloat4x4(&body.worldOverride,world);
    return CaptureOriginalObjectMaterializationFromScalarsCpu42(body,true,false);
}
struct WorldCaptainPolygonPoseCpu
{
    // The CPU frame owns the exact immutable skin used for these complete
    // posed streams; retained across actual GPU Frame/Signal/fence consumers.
    std::shared_ptr<const PolygonSkinAsset> originalSkin;
    int requestedBody = 0;
    std::string sourcePath;
    std::string albedoPath = kWorldCaptainPolygonAlbedoPathCpu;
    DirectX::XMFLOAT4 surface = WorldCaptainPolygonOriginalSurfaceCpu();
    std::vector<MeshVertex> vertices;
    std::vector<AuthoredBasis> basis;
    std::vector<std::uint16_t> indices;
    RenderMeshLocalBoundsCpu localBounds{};
    DirectX::XMFLOAT4X4 world{}, calibratedGrip{};
    std::uint64_t contentHash = 0;
    OriginalObjectMaterializationCpu41 originalObject79l;
};
enum class WorldCaptainEquipmentKindCpu : std::uint8_t
{ None, UsingIcon, HeldIcon, Melee, Ranged, GrappleIcon, Throwable };
struct WorldCaptainEquipmentSelectionCpu
{
    WorldCaptainEquipmentKindCpu kind = WorldCaptainEquipmentKindCpu::None;
    int itemIndex = -1;
};
struct WorldCaptainWeaponOriginalCpu
{
    DirectX::XMFLOAT4X4 world{};
    bool catalogRoleValid = false, polygonCalibrated = false;
    std::shared_ptr<const WorldPickupLootGeometryCpu> geometry;
    OriginalObjectMaterializationCpu41 originalObject79m;
};
struct BladeWeaponAttachmentPointsCpu
{
    DirectX::XMFLOAT3 localRoot{}, localTip{}, localFireTip{};
    DirectX::XMFLOAT3 worldRoot{}, worldTip{}, worldFireTip{};
};
inline DirectX::XMFLOAT3 TransformBladeWeaponPointCpu(
    const DirectX::XMMATRIX& world, const DirectX::XMFLOAT3& localPoint)
{
    DirectX::XMFLOAT3 result{};
    DirectX::XMStoreFloat3(&result,DirectX::XMVector3TransformCoord(DirectX::XMLoadFloat3(&localPoint),world));
    return result;
}
// Pending original third-person CaptureBladeTrailFromWeapon inputs, not a
// committed trail, gameplay rendered-blade flag, local-light or GPU receipt.
struct WorldCaptainBladeCaptureInputCpu
{
    int itemIndex = -1, family = 0, emissionSerial = -1;
    bool active = false, critical = false;
    std::uint64_t weaponGeometryHash = 0;
    BladeWeaponAttachmentPointsCpu attachments{};
};
// The same five generated originals used by ThrowableMeshForItem. Grenado
// also remains that producer's default for other throwable items.
enum class WorldThrowableGeometryKindCpu : std::uint8_t
{ FireBottle, LightningBottle, Grenado, FirePot, PowderFlask, Count };
struct WorldCaptainThrowableOriginalCpu
{
    DirectX::XMFLOAT4X4 world{};
    WorldThrowableGeometryKindCpu kind = WorldThrowableGeometryKindCpu::Grenado;
    bool polygonCalibrated = false;
    std::shared_ptr<const SceneHumanPartGeometryCpu> geometry;
    OriginalObjectMaterializationCpu41 originalObject79m;
};
struct WorldCaptainIconOriginalCpu
{
    DirectX::XMFLOAT4X4 world{};
    DirectX::XMFLOAT3 position{};
    bool polygonCalibrated = false, itemIsGrapple = false;
    // Actual PMESH holes encode icon transparency. ItemUseDisplayMesh falls
    // back to ItemDisplayMesh; GrappleIcon admission never uses that fallback.
    std::shared_ptr<const SceneHumanPartGeometryCpu> iconGeometry;
    std::shared_ptr<const WorldPickupLootGeometryCpu> itemDisplayFallback;
    std::optional<OriginalObjectMaterializationCpu41> originalObject79m;
};
struct WorldCaptainRigidBodyCpu
{
    std::shared_ptr<const SceneHumanVisualGeometryCpu> geometry;
    std::array<WorldSceneHumanPartOriginalCpu,16> parts{};
    std::array<OriginalObjectMaterializationCpu41,16> originalObjects79m{};
};
struct WorldCaptainPoseFrameCpu
{
    bool captured = false, poseAvailable = false;
    std::uint32_t worldSeed = 0;
    std::uint64_t characterSceneEpoch = 0;
    float simulationTimeSeconds = 0, gameClockSeconds = 0;
    bool shadowOnly = false, moving = false, nativeFrames = false;
    DirectX::XMFLOAT3 visualRoot{}, visualScale{};
    float yaw = 0;
    std::array<int,4> appearance{};
    std::array<DirectX::XMFLOAT4X4,29> modelNodes{};
    DirectX::XMFLOAT4X4 actorWorld{}, initialGrip{};
    bool polygonGroundBody = false, polygonFistPose = false;
    float polygonSoleAllowance = 0;
    int requestedPolygonBody = 0;
    // Positive requests require the actual POLYGON source. The original
    // request==0 CubeRig route is separate, not a native GPU failure fallback.
    std::shared_ptr<const WorldCaptainPolygonPoseCpu> polygon;
    std::optional<WorldCaptainRigidBodyCpu> rigid;
    // Actual ordered equipment admission and body-selected melee/ranged grip.
    // Other routes are not substituted with weapons. Held throwable geometry
    // is separate from flying projectiles, trails and gameplay throw events.
    WorldCaptainEquipmentSelectionCpu equipmentSelection;
    std::optional<WorldCaptainWeaponOriginalCpu> weapon;
    // Only actual visible third-person melee admission captures these inputs.
    // FP shadowOnly must not impersonate its still-unported viewmodel source.
    std::optional<WorldCaptainBladeCaptureInputCpu> bladeCaptureInput;
    std::optional<WorldCaptainThrowableOriginalCpu> throwable;
    // Present even for an observed missing grapple icon (no original draw).
    std::optional<WorldCaptainIconOriginalCpu> icon;
    int bakedClip = 0, lowerBodyClip = 0, humanoidIkMode = 0;
    float bakedSampleTime = 0, lowerBodySampleTime = 0;
    bool nativeSampleNormalized = false;
    std::string nativeClipOverride, lowerBodyClipOverride;
};
template<class Pose,class Indices>
inline std::shared_ptr<const WorldCaptainPolygonPoseCpu> CaptureWorldCaptainPolygonPoseCpu(
    const Pose& pose, const Indices& indices, int requestedBody, std::string sourcePath,
    const DirectX::XMMATRIX& world, const DirectX::XMMATRIX& calibratedGrip,
    std::shared_ptr<const PolygonSkinAsset> originalSkin = {})
{
    static_assert(sizeof(MeshVertex)==44 && sizeof(AuthoredBasis)==28);
    constexpr std::size_t maximumBytes=8u*1024u*1024u;
    const auto vertexCount=pose.vertices.size(), indexCount=indices.size();
    if (requestedBody<1 || requestedBody>4 || sourcePath.empty() || !vertexCount || vertexCount>65535 ||
        pose.basis.size()!=vertexCount || !indexCount || indexCount%3 ||
        vertexCount>maximumBytes/(sizeof(MeshVertex)+sizeof(AuthoredBasis)) ||
        indexCount>(maximumBytes-vertexCount*(sizeof(MeshVertex)+sizeof(AuthoredBasis)))/sizeof(std::uint16_t) ||
        !std::all_of(indices.begin(),indices.end(),[vertexCount](auto index){return index<vertexCount;}))
        throw std::runtime_error("Captain POLYGON original streams are invalid or oversized.");
    auto source=std::make_shared<WorldCaptainPolygonPoseCpu>();
    source->originalSkin=std::move(originalSkin);
    source->requestedBody=requestedBody;source->sourcePath=std::move(sourcePath);
    source->vertices=pose.vertices;source->basis=pose.basis;source->indices=indices;
    const auto finite=[](std::initializer_list<float> values) {
        return std::all_of(values.begin(),values.end(),[](float value){return std::isfinite(value);});
    };
    for (std::size_t i=0;i<vertexCount;++i)
    {
        const auto& v=source->vertices[i];const auto& b=source->basis[i];
        if (!finite({v.position.x,v.position.y,v.position.z,v.color.x,v.color.y,v.color.z,v.color.w,
            v.uv.x,v.uv.y,v.flags.x,v.flags.y,b.normal.x,b.normal.y,b.normal.z,
            b.tangent.x,b.tangent.y,b.tangent.z,b.tangent.w}))
            throw std::runtime_error("Captain POLYGON original streams are nonfinite.");
    }
    const auto& low=pose.boundsLow;const auto& high=pose.boundsHigh;
    for (float value : {low.x,low.y,low.z,high.x,high.y,high.z})
        if (!std::isfinite(value)) throw std::runtime_error("Captain POLYGON original bounds are nonfinite.");
    if (low.x>high.x || low.y>high.y || low.z>high.z)
        throw std::runtime_error("Captain POLYGON original bounds are inverted.");
    // Exact AddPolygonBodyInstance local bounds, not bind-pose bounds.
    source->localBounds.center={(low.x+high.x)*.5f,(low.y+high.y)*.5f,(low.z+high.z)*.5f};
    source->localBounds.minY=low.y;source->localBounds.maxY=high.y;
    source->localBounds.radius=std::sqrt((high.x-low.x)*(high.x-low.x)+
        (high.y-low.y)*(high.y-low.y)+(high.z-low.z)*(high.z-low.z))*.5f;
    if (!finite({source->localBounds.center.x,source->localBounds.center.y,source->localBounds.center.z,
        source->localBounds.radius})) throw std::runtime_error("Captain POLYGON local bounds overflow.");
    DirectX::XMStoreFloat4x4(&source->world,world);
    source->originalObject79l=CaptureWorldCaptainPolygonObjectCpu79l(world);
    DirectX::XMStoreFloat4x4(&source->calibratedGrip,calibratedGrip);
    std::uint64_t hash=14695981039346656037ull;
    SceneHumanHashBytesCpu(hash,source->vertices.data(),vertexCount*sizeof(MeshVertex));
    SceneHumanHashBytesCpu(hash,source->basis.data(),vertexCount*sizeof(AuthoredBasis));
    SceneHumanHashBytesCpu(hash,source->indices.data(),indexCount*sizeof(std::uint16_t));
    SceneHumanHashBytesCpu(hash,source->sourcePath.data(),source->sourcePath.size());
    SceneHumanHashBytesCpu(hash,source->albedoPath.data(),source->albedoPath.size());
    SceneHumanHashBytesCpu(hash,&source->surface,sizeof(source->surface));
    SceneHumanHashBytesCpu(hash,&source->requestedBody,sizeof(source->requestedBody));
    source->contentHash=hash ? hash : 1;
    return source;
}
inline std::uint64_t WorldCaptainPoseSignatureCpu(const WorldCaptainPoseFrameCpu& frame)
{
    if (!frame.captured) return 0;
    if (!frame.worldSeed || !std::isfinite(frame.simulationTimeSeconds) || !std::isfinite(frame.gameClockSeconds))
        throw std::runtime_error("Captain pose frame identity is invalid.");
    std::uint64_t hash=14695981039346656037ull;
    const auto add=[&hash](const auto& value){SceneHumanHashBytesCpu(hash,&value,sizeof(value));};
    const auto matrix=[&add](const DirectX::XMFLOAT4X4& m){
        for (const auto& row:m.m) for (float value:row) {
            if (!std::isfinite(value)) throw std::runtime_error("Captain pose matrix is nonfinite.");
            add(value);
        }
    };
    const auto fullOverride=[&add](const OriginalObjectMaterializationCpu41& full,
        const DirectX::XMFLOAT4X4& world) {
        if(!SameOriginalObjectMaterializationCpu41(full,CaptureWorldFootActorFreshOverrideCpu79j(DirectX::XMLoadFloat4x4(&world))))
            throw std::runtime_error("Captain original fresh override Object fields are Missing or changed.");
        VisitOriginalObjectMaterializationCpu41(full,add);
    };
    add(frame.worldSeed);add(frame.characterSceneEpoch);add(frame.simulationTimeSeconds);add(frame.gameClockSeconds);
    add(frame.shadowOnly);add(frame.moving);add(frame.poseAvailable);
    if (!frame.poseAvailable) {
        if (frame.polygon || frame.rigid || frame.weapon || frame.bladeCaptureInput || frame.throwable || frame.icon ||
            frame.equipmentSelection.kind!=WorldCaptainEquipmentKindCpu::None ||
            frame.equipmentSelection.itemIndex!=-1)
            throw std::runtime_error("Captain failed pose contains substitute body/equipment.");
        return hash ? hash : 1;
    }
    for (const auto& v:{frame.visualRoot,frame.visualScale}) for (float value:{v.x,v.y,v.z}) {
        if (!std::isfinite(value)) throw std::runtime_error("Captain pose input is nonfinite.");add(value);
    }
    if (frame.visualScale.x<=0 || frame.visualScale.y<=0 || frame.visualScale.z<=0 ||
        !std::isfinite(frame.yaw) || !std::isfinite(frame.bakedSampleTime) || !std::isfinite(frame.lowerBodySampleTime) ||
        !std::isfinite(frame.polygonSoleAllowance) || frame.polygonSoleAllowance<=0)
        throw std::runtime_error("Captain pose sample parameters are invalid.");
    add(frame.yaw);add(frame.nativeFrames);
    for (const auto& node:frame.modelNodes) matrix(node);
    matrix(frame.actorWorld);matrix(frame.initialGrip);
    for (int part:frame.appearance) add(part);
    add(frame.bakedClip);add(frame.lowerBodyClip);add(frame.humanoidIkMode);
    add(frame.bakedSampleTime);add(frame.lowerBodySampleTime);add(frame.nativeSampleNormalized);
    add(frame.nativeClipOverride.size());
    SceneHumanHashBytesCpu(hash,frame.nativeClipOverride.data(),frame.nativeClipOverride.size());
    add(frame.lowerBodyClipOverride.size());
    SceneHumanHashBytesCpu(hash,frame.lowerBodyClipOverride.data(),frame.lowerBodyClipOverride.size());
    add(frame.polygonGroundBody);add(frame.polygonFistPose);add(frame.polygonSoleAllowance);add(frame.requestedPolygonBody);
    if (frame.requestedPolygonBody<0 || frame.requestedPolygonBody>4 ||
        (bool(frame.polygon) != (frame.requestedPolygonBody>0)) ||
        (bool(frame.rigid) != (frame.requestedPolygonBody==0)))
        throw std::runtime_error("Captain original body selection lost its actual source.");
    if (frame.polygon) {
        if (!frame.polygon->contentHash || frame.polygon->requestedBody!=frame.requestedPolygonBody)
            throw std::runtime_error("Captain POLYGON posed source changed its request.");
        add(frame.polygon->contentHash);matrix(frame.polygon->world);matrix(frame.polygon->calibratedGrip);
        if(!SameOriginalObjectMaterializationCpu41(frame.polygon->originalObject79l,
            CaptureWorldCaptainPolygonObjectCpu79l(DirectX::XMLoadFloat4x4(&frame.polygon->world))))
            throw std::runtime_error("Captain POLYGON lost its literal fresh Object fields.");
        VisitOriginalObjectMaterializationCpu41(frame.polygon->originalObject79l,add);
    }
    if (frame.rigid) {
        const auto& body=*frame.rigid;
        if (!body.geometry || body.geometry->appearance!=frame.appearance)
            throw std::runtime_error("Captain rigid original differs from its actual appearance.");
        constexpr std::array<std::uint8_t,16> shapes{0,1,2,3,4,4,5,5,6,6,7,7,8,8,9,9};
        constexpr std::array<std::uint8_t,16> nodes{1,2,3,5,7,12,8,13,9,14,16,20,17,21,18,22};
        for (const auto& geometry:body.geometry->parts) {
            if (!geometry || !geometry->contentHash)
                throw std::runtime_error("Captain rigid original shape is absent.");
            add(geometry->contentHash);
        }
        for (std::size_t i=0;i<body.parts.size();++i) {
            const auto& part=body.parts[i];
            if (part.shapeIndex!=shapes[i] || part.nodeIndex!=nodes[i])
                throw std::runtime_error("Captain rigid original node/shape order changed.");
            add(part.shapeIndex);add(part.nodeIndex);matrix(part.world);
            fullOverride(body.originalObjects79m[i],part.world);
        }
    }
    const auto& equipment=frame.equipmentSelection;
    if (equipment.kind>WorldCaptainEquipmentKindCpu::Throwable ||
        (equipment.kind==WorldCaptainEquipmentKindCpu::None ? equipment.itemIndex!=-1 :
            equipment.itemIndex<0 || equipment.itemIndex>=80))
        throw std::runtime_error("Captain equipment selection is invalid.");
    add(equipment.kind);add(equipment.itemIndex);
    const bool weaponRoute=equipment.kind==WorldCaptainEquipmentKindCpu::Melee ||
        equipment.kind==WorldCaptainEquipmentKindCpu::Ranged;
    if (bool(frame.weapon)!=weaponRoute)
        throw std::runtime_error("Captain weapon source escaped its actual body/route.");
    if (frame.weapon) {
        const auto& weapon=*frame.weapon;
        const int fallback=equipment.kind==WorldCaptainEquipmentKindCpu::Melee ? -2 : -3;
        if (weapon.polygonCalibrated!=bool(frame.polygon) || !weapon.geometry || !weapon.geometry->contentHash ||
            weapon.geometry->key.first!=WorldPickupLootMeshCpu::ItemDisplay ||
            (weapon.catalogRoleValid ? weapon.geometry->key.second!=equipment.itemIndex &&
                weapon.geometry->key.second!=fallback : weapon.geometry->key.second!=fallback))
            throw std::runtime_error("Captain weapon lost its original catalog/generic display producer.");
        matrix(weapon.world);add(weapon.catalogRoleValid);add(weapon.polygonCalibrated);
        fullOverride(weapon.originalObject79m,weapon.world);
        add(weapon.geometry->key.first);add(weapon.geometry->key.second);add(weapon.geometry->contentHash);
    }
    const bool bladeInputRoute=equipment.kind==WorldCaptainEquipmentKindCpu::Melee && !frame.shadowOnly;
    if (bool(frame.bladeCaptureInput)!=bladeInputRoute)
        throw std::runtime_error("Captain blade capture input escaped visible third-person melee admission.");
    add(bool(frame.bladeCaptureInput));
    if (frame.bladeCaptureInput) {
        const auto& input=*frame.bladeCaptureInput;
        if (input.itemIndex!=equipment.itemIndex || input.family<0 || input.family>4 ||
            !input.weaponGeometryHash || input.weaponGeometryHash!=frame.weapon->geometry->contentHash ||
            input.attachments.localFireTip.y!=frame.weapon->geometry->localBounds.maxY)
            throw std::runtime_error("Captain blade capture input lost its actual weapon source.");
        add(input.itemIndex);add(input.family);add(input.emissionSerial);add(input.active);add(input.critical);
        add(input.weaponGeometryHash);
        const auto point=[&add](const DirectX::XMFLOAT3& value) {
            for (float component:{value.x,value.y,value.z}) {
                if (!std::isfinite(component)) throw std::runtime_error("Captain blade capture point is nonfinite.");
                add(component);
            }
        };
        const auto bind=[&point,&frame](const DirectX::XMFLOAT3& local,const DirectX::XMFLOAT3& world) {
            point(local);point(world);
            const auto expected=TransformBladeWeaponPointCpu(DirectX::XMLoadFloat4x4(&frame.weapon->world),local);
            if (expected.x!=world.x || expected.y!=world.y || expected.z!=world.z)
                throw std::runtime_error("Captain blade capture points differ from its same-pose weapon world.");
        };
        bind(input.attachments.localRoot,input.attachments.worldRoot);
        bind(input.attachments.localTip,input.attachments.worldTip);
        bind(input.attachments.localFireTip,input.attachments.worldFireTip);
    }
    if (bool(frame.throwable)!=(equipment.kind==WorldCaptainEquipmentKindCpu::Throwable))
        throw std::runtime_error("Captain held throwable escaped its actual route.");
    if (frame.throwable) {
        const auto& throwable=*frame.throwable;
        if (throwable.polygonCalibrated!=bool(frame.polygon) ||
            throwable.kind>=WorldThrowableGeometryKindCpu::Count ||
            !throwable.geometry || !throwable.geometry->contentHash)
            throw std::runtime_error("Captain held throwable lost its original geometry/grip.");
        matrix(throwable.world);add(throwable.kind);add(throwable.polygonCalibrated);
        fullOverride(throwable.originalObject79m,throwable.world);
        add(throwable.geometry->contentHash);
    }
    const bool iconRoute=equipment.kind==WorldCaptainEquipmentKindCpu::UsingIcon ||
        equipment.kind==WorldCaptainEquipmentKindCpu::HeldIcon || equipment.kind==WorldCaptainEquipmentKindCpu::GrappleIcon;
    if (bool(frame.icon)!=iconRoute)
        throw std::runtime_error("Captain icon observation escaped its actual route.");
    if (frame.icon) {
        const auto& icon=*frame.icon;
        if (icon.polygonCalibrated!=bool(frame.polygon) ||
            (icon.iconGeometry && icon.itemDisplayFallback) ||
            (equipment.kind==WorldCaptainEquipmentKindCpu::GrappleIcon && icon.itemDisplayFallback) ||
            (!icon.iconGeometry && !icon.itemDisplayFallback && !icon.itemIsGrapple &&
                equipment.kind!=WorldCaptainEquipmentKindCpu::GrappleIcon))
            throw std::runtime_error("Captain icon lost its original icon/display/empty-grapple selection.");
        add(icon.polygonCalibrated);add(icon.itemIsGrapple);
        add(bool(icon.iconGeometry));add(bool(icon.itemDisplayFallback));
        if (icon.iconGeometry) {
            if (!icon.iconGeometry->contentHash) throw std::runtime_error("Captain original icon is invalid.");
            add(icon.iconGeometry->contentHash);
        }
        if (icon.itemDisplayFallback) {
            const auto& geometry=*icon.itemDisplayFallback;
            if (!geometry.contentHash || (geometry.key.first!=WorldPickupLootMeshCpu::ItemDisplay &&
                geometry.key.first!=WorldPickupLootMeshCpu::Lantern && geometry.key.first!=WorldPickupLootMeshCpu::ItemPickup) ||
                (geometry.key.first==WorldPickupLootMeshCpu::ItemDisplay ?
                    geometry.key.second!=equipment.itemIndex && geometry.key.second!=-2 && geometry.key.second!=-3 :
                    geometry.key.second!=-1))
                throw std::runtime_error("Captain icon fallback lost its actual ItemDisplayMesh producer.");
            add(geometry.key.first);add(geometry.key.second);add(geometry.contentHash);
        }
        if (icon.iconGeometry || icon.itemDisplayFallback ||
            equipment.kind!=WorldCaptainEquipmentKindCpu::GrappleIcon) {
            matrix(icon.world);
            if(!icon.originalObject79m)throw std::runtime_error("Captain emitted icon has no full Object.");
            fullOverride(*icon.originalObject79m,icon.world);
            for (float value:{icon.position.x,icon.position.y,icon.position.z}) {
                if (!std::isfinite(value)) throw std::runtime_error("Captain icon position is nonfinite.");add(value);
            }
        } else if(icon.originalObject79m)throw std::runtime_error("Missing Captain grapple icon acquired a substitute Object.");
    }
    return hash ? hash : 1;
}
} // namespace PirateRender
