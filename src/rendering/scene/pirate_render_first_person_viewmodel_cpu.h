#pragma once

// Original first-person ordered Objects and pending blade inputs. This is a
// CPU source, not a separate-depth GPU draw or full-scene proof. Actual blade
// submission requires the exclusive render-owner receipt, not capture alone.
#include "pirate_render_worldmap_captain_pose_cpu.h"
#include "pirate_render_original_object_scalars_cpu.h"
#include <algorithm>
#include <array>
#include <optional>
#include <vector>


namespace PirateRender
{
enum class FirstPersonViewmodelMeshKindCpu : std::uint8_t
{
    CaptainArm, Bow, BowString, Arrow, ThrustTrail, GuardFlash, ParryFlash,
    HitSpark, MeleeWeapon, RangedWeapon, Throwable, Icon, ItemUseFallback,
    Sleeve, LeftFist, RightFist, LeftGrip, RightGrip, LeftPalm, RightPalm, Count
};
struct FirstPersonViewmodelMeshCpu
{
    FirstPersonViewmodelMeshKindCpu kind = FirstPersonViewmodelMeshKindCpu::Count;
    int itemIndex = -1;
    bool observed = false;
    std::uint32_t indexCount = 0;
    float localBoundsMaxY = 0;
    // Preserve the existing immutable originals, without copying geometry or
    // creating GPU RenderMesh handles to satisfy an availability check.
    std::shared_ptr<const SceneHumanPartGeometryCpu> part;
    std::shared_ptr<const WorldPickupLootGeometryCpu> itemDisplay;
    std::uint64_t ContentHash() const noexcept
    { return part ? part->contentHash : itemDisplay ? itemDisplay->contentHash : 0; }
};
struct FirstPersonViewmodelObjectCpu
{
    FirstPersonViewmodelMeshCpu mesh;
    // The same full scalar storage as actual Object, assigned by the same
    // templated producer; retain it at the original successful Push boundary.
#include "pirate_render_original_object_scalar_fields.h"
    OriginalObjectMaterializationCpu41 originalObject79t;
};
inline DirectX::XMMATRIX FirstPersonViewmodelObjectWorldCpu(
    const FirstPersonViewmodelObjectCpu& object)
{
    using namespace DirectX;
    if (object.useWorldOverride) return XMLoadFloat4x4(&object.worldOverride);
    const XMMATRIX scale = XMMatrixScaling(object.scale.x,object.scale.y,object.scale.z);
    const XMMATRIX rotation = XMMatrixRotationRollPitchYaw(object.rotation.x,object.rotation.y,object.rotation.z);
    const XMMATRIX translation = XMMatrixTranslation(object.position.x,object.position.y,object.position.z);
    return scale * rotation * translation;
}
inline void SetFirstPersonViewmodelObjectWorldCpu(
    FirstPersonViewmodelObjectCpu& object, const DirectX::XMMATRIX& world)
{
    using namespace DirectX;
    XMStoreFloat4x4(&object.worldOverride,world); object.useWorldOverride=true;
    XMFLOAT3 worldOrigin{};
    XMStoreFloat3(&worldOrigin,XMVector3TransformCoord(XMVectorZero(),world));
    object.position=worldOrigin;
}
struct FirstPersonViewmodelBladeInputCpu
{
    std::size_t objectOrdinal = 0;
    int family = 0, itemIndex = -1, emissionSerial = -1;
    bool active = false, critical = false, guardOverride = false;
    std::uint64_t weaponGeometryHash = 0;
    BladeWeaponAttachmentPointsCpu attachments{};
};
struct WorldFirstPersonViewmodelFrameCpu
{
    bool captured = false, firstPerson = false, enabled = false;
    std::uint32_t worldSeed = 0;
    std::uint64_t characterSceneEpoch = 0;
    float simulationTimeSeconds = 0, gameClockSeconds = 0;
    DirectX::XMFLOAT3 rawCameraPosition{};
    float rawCameraYaw = 0, rawCameraPitch = 0;
    std::array<int,4> appearance{};
    // Field-wise original gameplay/selection inputs, excluding blade/trail
    // outputs. The original producer seals the ordered stream after sampling.
    std::uint64_t liveInputSignature = 0, originalStreamSignature = 0;
    std::vector<FirstPersonViewmodelObjectCpu> objects;
    std::optional<FirstPersonViewmodelBladeInputCpu> bladeInput;
};
inline std::uint64_t WorldFirstPersonViewmodelFrameSignatureCpu(
    const WorldFirstPersonViewmodelFrameCpu& frame)
{
    if (!frame.captured) return 0;
    if (!frame.liveInputSignature || frame.objects.size()>16 || (frame.enabled && !frame.firstPerson) ||
        (!frame.enabled && (!frame.objects.empty() || frame.bladeInput)))
        throw std::runtime_error("Original first-person source admission/count is invalid.");
    std::uint64_t hash=14695981039346656037ull;
    const auto add=[&hash](const auto& value) { SceneHumanHashBytesCpu(hash,&value,sizeof(value)); };
    const auto scalar=[&](float value) {
        if (!std::isfinite(value)) throw std::runtime_error("Original first-person source is nonfinite.");
        add(value);
    };
    const auto point=[&](const DirectX::XMFLOAT3& value) { scalar(value.x);scalar(value.y);scalar(value.z); };
    const auto matrix=[&](const DirectX::XMFLOAT4X4& value) {
        for (std::size_t row=0;row<4;++row) for(std::size_t column=0;column<4;++column) scalar(value.m[row][column]);
    };
    add(frame.firstPerson);add(frame.enabled);add(frame.worldSeed);add(frame.characterSceneEpoch);
    scalar(frame.simulationTimeSeconds);scalar(frame.gameClockSeconds);
    point(frame.rawCameraPosition);scalar(frame.rawCameraYaw);scalar(frame.rawCameraPitch);
    for (int value:frame.appearance) add(value);
    add(frame.liveInputSignature); // The stream seal itself is not recursively hashed.
    add(frame.objects.size());
    std::vector<const void*> selected;
    std::size_t selectedBytes=0;
    std::size_t meleeObjects=0;
    for (const auto& object:frame.objects)
    {
        const auto& mesh=object.mesh;
        if (mesh.kind==FirstPersonViewmodelMeshKindCpu::MeleeWeapon) ++meleeObjects;
        if (!object.firstPersonViewmodel || !mesh.observed || mesh.kind>=FirstPersonViewmodelMeshKindCpu::Count ||
            (mesh.part && mesh.itemDisplay) || (!mesh.part && !mesh.itemDisplay &&
                mesh.kind!=FirstPersonViewmodelMeshKindCpu::Icon && mesh.kind!=FirstPersonViewmodelMeshKindCpu::ItemUseFallback))
            throw std::runtime_error("Original first-person geometry source is invalid.");
        const bool itemRole=mesh.kind==FirstPersonViewmodelMeshKindCpu::MeleeWeapon ||
            mesh.kind==FirstPersonViewmodelMeshKindCpu::RangedWeapon || mesh.kind==FirstPersonViewmodelMeshKindCpu::ItemUseFallback;
        if ((mesh.part && itemRole) || (mesh.itemDisplay && !itemRole))
            throw std::runtime_error("Original first-person geometry role is invalid.");
        const auto count=mesh.part ? mesh.part->indices.size() : mesh.itemDisplay ? mesh.itemDisplay->indices.size() : 0;
        const auto maxY=mesh.part ? mesh.part->localBounds.maxY : mesh.itemDisplay ? mesh.itemDisplay->localBounds.maxY : 0;
        if (mesh.indexCount!=count || mesh.localBoundsMaxY!=maxY || (count && !mesh.ContentHash()))
            throw std::runtime_error("Original first-person geometry availability/bounds changed.");
        const bool staticRole=mesh.kind<=FirstPersonViewmodelMeshKindCpu::HitSpark ||
            mesh.kind>=FirstPersonViewmodelMeshKindCpu::Sleeve;
        const bool weaponRole=mesh.kind==FirstPersonViewmodelMeshKindCpu::MeleeWeapon ||
            mesh.kind==FirstPersonViewmodelMeshKindCpu::RangedWeapon;
        if ((staticRole && mesh.itemIndex!=-1) || (!staticRole && !weaponRole && (mesh.itemIndex<0 || mesh.itemIndex>=80)))
            throw std::runtime_error("Original first-person geometry item identity is invalid.");
        const void* identity=mesh.part ? static_cast<const void*>(mesh.part.get()) : static_cast<const void*>(mesh.itemDisplay.get());
        if (identity && std::find(selected.begin(),selected.end(),identity)==selected.end()) {
            const auto vertices=mesh.part ? mesh.part->vertices.size() : mesh.itemDisplay->vertices.size();
            const auto bytes=vertices*sizeof(MeshVertex)+count*sizeof(std::uint16_t);
            if (bytes>4u*1024u*1024u || selectedBytes>8u*1024u*1024u-bytes)
                throw std::runtime_error("Original first-person selected CPU payload exceeds its bound.");
            selected.push_back(identity);selectedBytes+=bytes;
        }
        add(mesh.kind);add(mesh.itemIndex);add(mesh.indexCount);scalar(mesh.localBoundsMaxY);add(mesh.ContentHash());
        point(object.position);point(object.rotation);point(object.scale);matrix(object.worldOverride);add(object.useWorldOverride);
        add(object.alphaBlended);add(object.additiveBlended);add(object.renderAfterWeather);add(object.firstPersonViewmodel);
        if(!SameOriginalObjectMaterializationCpu41(object.originalObject79t,
            CaptureOriginalObjectMaterializationFromScalarsCpu42(object,false,false)))
            throw std::runtime_error("Original first-person complete Object changed after emission.");
        VisitOriginalObjectMaterializationCpu41(object.originalObject79t,[&](const auto& value) {
            if constexpr(std::is_floating_point_v<std::decay_t<decltype(value)>>)scalar(value);
            else add(value);
        });
    }
    if (meleeObjects!=std::size_t(bool(frame.bladeInput)))
        throw std::runtime_error("Original first-person melee Object/blade call coverage changed.");
    add(bool(frame.bladeInput));
    if (frame.bladeInput)
    {
        const auto& blade=*frame.bladeInput;
        if (blade.objectOrdinal>=frame.objects.size()) throw std::runtime_error("First-person blade has no original weapon Object.");
        const auto& object=frame.objects[blade.objectOrdinal];
        if (object.mesh.kind!=FirstPersonViewmodelMeshKindCpu::MeleeWeapon || blade.itemIndex!=object.mesh.itemIndex ||
            !blade.weaponGeometryHash || blade.weaponGeometryHash!=object.mesh.ContentHash() || blade.family<0 || blade.family>4 ||
            (blade.guardOverride && blade.active))
            throw std::runtime_error("First-person pending blade source is invalid.");
        add(blade.objectOrdinal);add(blade.family);add(blade.itemIndex);add(blade.emissionSerial);
        add(blade.active);add(blade.critical);add(blade.guardOverride);add(blade.weaponGeometryHash);
        point(blade.attachments.localRoot);point(blade.attachments.localTip);point(blade.attachments.localFireTip);
        point(blade.attachments.worldRoot);point(blade.attachments.worldTip);point(blade.attachments.worldFireTip);
    }
    return hash ? hash : 1;
}
} // namespace PirateRender
