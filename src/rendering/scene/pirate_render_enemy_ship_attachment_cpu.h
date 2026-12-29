#pragma once

// Original authored-pirate ornaments and ordered cannon pairs only. The
// WorldShips visit owns the world, clocks and actual Render receipt; this is
// not contact/water/deck units, a complete ship or a complete caster roster.
#include "pirate_render_scene_human_original_cpu.h"
#include "pirate_render_original_object_scalars_cpu.h"
#include "pirate_render_naval_cannon_mount_cpu.h"
#include <cstring>
#include <algorithm>
#include <optional>

namespace PirateRender
{
enum class EnemyShipAttachmentMeshCpu : std::uint8_t { Ornaments, Carriage, Barrel, Count };
inline constexpr std::size_t kEnemyShipAttachmentMeshKindsCpu=3;
inline constexpr std::size_t kEnemyShipAttachmentMeshBytesCpu=1024u*1024u;
inline auto& EnemyShipAttachmentGeometryStorageCpu()
{
    static std::array<std::shared_ptr<const SceneHumanPartGeometryCpu>,kEnemyShipAttachmentMeshKindsCpu> source{};
    return source;
}
template<class Mesh>
inline void StoreEnemyShipAttachmentGeometryCpu(EnemyShipAttachmentMeshCpu kind,
    const PreparedRenderMeshCpu<Mesh>& prepared)
{
    EnemyShipAttachmentGeometryStorageCpu().at(std::size_t(kind))=
        CaptureSceneHumanPartGeometryCpu<kEnemyShipAttachmentMeshBytesCpu>(prepared);
}
struct EnemyShipCannonMountInputCpu
{
    std::uint64_t gun=0;
    float side=0;
    DirectX::XMFLOAT3 base{};
    std::optional<NavalCannonMountDischargeCpu> discharge;
};
inline OriginalObjectMaterializationCpu41 BuildEnemyShipOverrideOriginalObjectCpu47(
    const DirectX::XMFLOAT3& scale,const DirectX::XMFLOAT4X4& world,bool authored,bool thinGlass)
{
    OriginalObjectScalarsCpu42 scalar;
    scalar.scale=scale;scalar.worldOverride=world;scalar.useWorldOverride=true;
    // AddEnemyAuthoredShip writes the override directly: position remains zero.
    return CaptureOriginalObjectMaterializationFromScalarsCpu42(scalar,authored,thinGlass);
}
struct EnemyShipAttachmentOriginalCpu
{
    EnemyShipAttachmentMeshCpu kind=EnemyShipAttachmentMeshCpu::Ornaments;
    std::shared_ptr<const SceneHumanPartGeometryCpu> geometry;
    DirectX::XMFLOAT3 scale{};
    DirectX::XMFLOAT4X4 world{};
    OriginalObjectMaterializationCpu41 materialization47;
};
struct EnemyShipAttachmentSourceCpu
{
    int owner=-2,cannonCount=0;
    bool authoredArmament=false;
    std::array<std::shared_ptr<const SceneHumanPartGeometryCpu>,kEnemyShipAttachmentMeshKindsCpu> geometry{};
    std::vector<EnemyShipCannonMountInputCpu> mounts;
    std::vector<EnemyShipAttachmentOriginalCpu> objects;
};
inline std::vector<EnemyShipAttachmentOriginalCpu> EmitEnemyShipAttachmentOriginalsCpu(
    const EnemyShipAttachmentSourceCpu& source,float assetScale,
    const DirectX::XMFLOAT4X4& ownerWorld,const DirectX::XMFLOAT4X4& hullWorld)
{
    using namespace DirectX;
    std::vector<EnemyShipAttachmentOriginalCpu> objects;
    // The large ship already contains its guns and decoration in the asset.
    if(source.authoredArmament)return objects;
    objects.reserve(1+source.mounts.size()*2);
    objects.push_back({EnemyShipAttachmentMeshCpu::Ornaments,source.geometry[0],
        {assetScale,assetScale,assetScale},hullWorld});
    for(const auto& input:source.mounts) {
        const auto pose=EmitNavalCannonMountPoseCpu(input.base,input.side*XM_PIDIV2,
            XMLoadFloat4x4(&ownerWorld),input.discharge ? &*input.discharge : nullptr);
        for(const auto& part:pose.parts) {
            const auto kind=part.part==NavalCannonMountPartCpu::Carriage ?
                EnemyShipAttachmentMeshCpu::Carriage : EnemyShipAttachmentMeshCpu::Barrel;
            objects.push_back({kind,source.geometry[std::size_t(kind)],part.scale,part.worldOverride});
        }
    }
    for(auto& object:objects)
        object.materialization47=BuildEnemyShipOverrideOriginalObjectCpu47(object.scale,object.world,false,false);
    return objects;
}
inline std::uint64_t EnemyShipAttachmentSignatureCpu(const EnemyShipAttachmentSourceCpu& source,
    int expectedOwner,int expectedCannons,float assetScale,
    const DirectX::XMFLOAT4X4& ownerWorld,const DirectX::XMFLOAT4X4& hullWorld,
    bool authoredArmament=false)
{
    if(source.authoredArmament!=authoredArmament)
        throw std::runtime_error("Enemy ship armament source does not match its hull.");
    if(authoredArmament) {
        if(source.owner!=expectedOwner || source.cannonCount!=0 || !source.mounts.empty() || !source.objects.empty() ||
            std::any_of(source.geometry.begin(),source.geometry.end(),[](const auto& p){return bool(p);}) ||
            !std::isfinite(assetScale) || assetScale<=0)
            throw std::runtime_error("Authored enemy ship has duplicate attachment geometry.");
        std::uint64_t hash=14695981039346656037ull;
        SceneHumanHashBytesCpu(hash,&source.owner,sizeof(source.owner));
        SceneHumanHashBytesCpu(hash,&source.authoredArmament,sizeof(source.authoredArmament));
        return hash ? hash : 1;
    }
    if(source.owner!=expectedOwner || source.cannonCount!=std::clamp(expectedCannons,0,4) ||
        source.mounts.size()!=std::size_t(source.cannonCount)*2 ||
        source.objects.size()!=1+source.mounts.size()*2 || !std::isfinite(assetScale) || assetScale<=0)
        throw std::runtime_error("Enemy ship attachment owner or original count changed.");
    std::uint64_t hash=14695981039346656037ull;
    const auto add=[&hash](const auto& value){SceneHumanHashBytesCpu(hash,&value,sizeof(value));};
    const auto number=[&add](float value){if(!std::isfinite(value))
        throw std::runtime_error("Enemy ship attachment has a nonfinite source.");add(value);};
    const auto vector=[&number](const DirectX::XMFLOAT3& v){number(v.x);number(v.y);number(v.z);};
    add(source.owner);add(source.cannonCount);
    for(std::size_t i=0;i<source.geometry.size();++i) {
        const auto& geometry=source.geometry[i];
        if(bool(geometry)!=(i==0 || source.cannonCount>0))
            throw std::runtime_error("Enemy ship attachment geometry is missing or unselected.");
        if(!geometry)continue;
        const auto vertexBytes=geometry->vertices.size()*sizeof(MeshVertex);
        const auto indexBytes=geometry->indices.size()*sizeof(std::uint16_t);
        if(!geometry->contentHash || !vertexBytes || !indexBytes ||
            vertexBytes>kEnemyShipAttachmentMeshBytesCpu || indexBytes>kEnemyShipAttachmentMeshBytesCpu-vertexBytes)
            throw std::runtime_error("Enemy ship attachment geometry exceeds its immutable source bound.");
        add(i);add(geometry->contentHash);
        vector(geometry->localBounds.center);number(geometry->localBounds.radius);
    }
    for(std::size_t i=0;i<source.mounts.size();++i) {
        const auto& input=source.mounts[i];
        if(input.gun!=i/2 || input.side!=(i%2 ? 1.0f : -1.0f))
            throw std::runtime_error("Enemy ship cannon gun/side order changed.");
        add(input.gun);number(input.side);vector(input.base);add(bool(input.discharge));
        if(input.discharge) {
            const auto& discharge=*input.discharge;
            if(discharge.age<0 || discharge.age>=1.7f)
                throw std::runtime_error("Enemy ship cannon escaped its original recoil age gate.");
            number(discharge.age);number(discharge.yaw);number(discharge.pitch);add(discharge.manualAim);
        }
    }
    const auto originals=EmitEnemyShipAttachmentOriginalsCpu(source,assetScale,ownerWorld,hullWorld);
    for(std::size_t i=0;i<originals.size();++i) {
        const auto& actual=source.objects[i];const auto& original=originals[i];
        if(actual.kind!=original.kind || actual.geometry!=original.geometry ||
            std::memcmp(&actual.scale,&original.scale,sizeof(actual.scale)) ||
            std::memcmp(&actual.world,&original.world,sizeof(actual.world)) ||
            !SameOriginalObjectMaterializationCpu41(actual.materialization47,original.materialization47))
            throw std::runtime_error("Enemy ship attachment differs from the original ordered poses.");
        add(actual.kind);vector(actual.scale);
        VisitOriginalObjectMaterializationCpu41(actual.materialization47,add);
        std::array<float,16> rows{};std::memcpy(rows.data(),&actual.world,sizeof(actual.world));
        for(float field:rows)number(field);
    }
    return hash ? hash : 1;
}
} // namespace PirateRender
