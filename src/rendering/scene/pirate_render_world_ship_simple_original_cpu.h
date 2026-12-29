#pragma once

// Exact non-authored WorldShips hull/flag/contact upload sources. The complete
// visit/selection owner lives separately; these are not water, deck units or
// a full dynamic/caster list. LegacyCaptain retains editor fallback triangles.
#include "pirate_render_worldmap_foot_actor_primitive_cpu.h"
#include "pirate_render_original_object_scalars_cpu.h"
#include <array>
#include <cstring>
#include <memory>
#include <stdexcept>

namespace PirateRender
{
enum class WorldShipSimpleMeshCpu : std::uint8_t
{ MerchantHull, MerchantFlag, LegacyCaptain, LegacyDistant, PirateFlag, Contact, Count };
inline constexpr std::size_t kWorldShipSimpleMeshKindsCpu=std::size_t(WorldShipSimpleMeshCpu::Count);
inline constexpr std::size_t kWorldShipSimpleMeshBytesCpu=4u*1024u*1024u;
struct WorldShipSimpleGeometryCpu
{
    WorldShipSimpleMeshCpu kind=WorldShipSimpleMeshCpu::MerchantHull;
    std::vector<MeshVertex> vertices;
    std::vector<std::uint16_t> indices;
    RenderMeshLocalBoundsCpu localBounds{};
    bool fallbackTriangleAdded=false;
    std::uint64_t contentHash=0;
};
inline auto& WorldShipSimpleGeometryStorageCpu()
{
    static std::array<std::shared_ptr<const WorldShipSimpleGeometryCpu>,kWorldShipSimpleMeshKindsCpu> sources{};
    return sources;
}
template<class Mesh>
inline void StoreWorldShipSimpleGeometryCpu(WorldShipSimpleMeshCpu kind,const PreparedRenderMeshCpu<Mesh>& prepared)
{
    const auto& mesh=prepared.mesh;
    constexpr auto maximumBytes=kWorldShipSimpleMeshBytesCpu;
    if(kind>=WorldShipSimpleMeshCpu::Count ||
        (prepared.fallbackTriangleAdded && kind!=WorldShipSimpleMeshCpu::LegacyCaptain) ||
        mesh.vertices.empty() || mesh.indices.empty() || mesh.indices.size()%3 ||
        mesh.vertices.size()>maximumBytes/sizeof(MeshVertex) ||
        mesh.indices.size()>(maximumBytes-mesh.vertices.size()*sizeof(MeshVertex))/sizeof(std::uint16_t) ||
        !MeshUploadSizeFits(mesh.vertices.size(),mesh.indices.size(),MeshIndexFormat::UInt16) ||
        !std::all_of(mesh.indices.begin(),mesh.indices.end(),[&mesh](std::uint16_t index){return index<mesh.vertices.size();}))
        throw std::runtime_error("WorldShip simple original geometry is invalid or oversized.");
    const auto& bounds=prepared.localBounds;
    for(float field:{bounds.center.x,bounds.center.y,bounds.center.z,bounds.radius,bounds.minY,bounds.maxY})
        if(!std::isfinite(field))throw std::runtime_error("WorldShip simple original bounds are nonfinite.");
    if(bounds.radius<0 || bounds.minY>bounds.maxY)
        throw std::runtime_error("WorldShip simple original bounds are invalid.");
    for(const auto& vertex:mesh.vertices)
        for(float field:{vertex.position.x,vertex.position.y,vertex.position.z,
            vertex.color.x,vertex.color.y,vertex.color.z,vertex.color.w,
            vertex.uv.x,vertex.uv.y,vertex.flags.x,vertex.flags.y})
            if(!std::isfinite(field))throw std::runtime_error("WorldShip simple original vertex is nonfinite.");
    auto source=std::make_shared<WorldShipSimpleGeometryCpu>();
    source->kind=kind;source->vertices=mesh.vertices;source->indices=mesh.indices;
    source->localBounds=bounds;source->fallbackTriangleAdded=prepared.fallbackTriangleAdded;
    std::uint64_t hash=14695981039346656037ull;
    SceneHumanHashBytesCpu(hash,&kind,sizeof(kind));
    SceneHumanHashBytesCpu(hash,source->vertices.data(),source->vertices.size()*sizeof(MeshVertex));
    SceneHumanHashBytesCpu(hash,source->indices.data(),source->indices.size()*sizeof(std::uint16_t));
    for(float field:{bounds.center.x,bounds.center.y,bounds.center.z,bounds.radius,bounds.minY,bounds.maxY})
        SceneHumanHashBytesCpu(hash,&field,sizeof(field));
    SceneHumanHashBytesCpu(hash,&source->fallbackTriangleAdded,sizeof(bool));
    source->contentHash=hash ? hash : 1;
    WorldShipSimpleGeometryStorageCpu()[std::size_t(kind)]=std::move(source);
}
struct WorldShipSimpleOriginalCpu
{
    WorldShipSimpleMeshCpu kind=WorldShipSimpleMeshCpu::MerchantHull;
    WorldFootActorNonOverrideCpu placement;
    std::shared_ptr<const WorldShipSimpleGeometryCpu> geometry;
    OriginalObjectMaterializationCpu41 materialization48;
};
inline OriginalObjectMaterializationCpu41 BuildWorldShipSimpleOriginalObjectCpu48(
    WorldShipSimpleMeshCpu kind,const WorldFootActorNonOverrideCpu& placement)
{
    auto full=MakeOriginalFreshOrdinaryObjectCpu43(placement.position,placement.rotation,placement.scale);
    // The real simple emitter copies position/rotation/scale, with no override.
    // Contact alone sets alpha; hulls/flags keep all original ordinary defaults.
    full.fields.alphaBlended=kind==WorldShipSimpleMeshCpu::Contact;
    return full;
}
inline WorldShipSimpleOriginalCpu EmitWorldShipSimpleOriginalCpu48(WorldShipSimpleMeshCpu kind,
    const WorldFootActorNonOverrideCpu& placement,std::shared_ptr<const WorldShipSimpleGeometryCpu> geometry)
{
    return {kind,placement,std::move(geometry),BuildWorldShipSimpleOriginalObjectCpu48(kind,placement)};
}
inline std::uint64_t WorldShipSimpleOriginalSignatureCpu(const WorldShipSimpleOriginalCpu& object,
    WorldShipSimpleMeshCpu expectedKind,const WorldFootActorNonOverrideCpu& expectedPlacement)
{
    if(object.kind!=expectedKind || !object.geometry || object.geometry->kind!=expectedKind ||
        std::memcmp(&object.placement.position,&expectedPlacement.position,sizeof(DirectX::XMFLOAT3)) ||
        std::memcmp(&object.placement.rotation,&expectedPlacement.rotation,sizeof(DirectX::XMFLOAT3)) ||
        std::memcmp(&object.placement.scale,&expectedPlacement.scale,sizeof(DirectX::XMFLOAT3)) ||
        !SameOriginalObjectMaterializationCpu41(object.materialization48,
            BuildWorldShipSimpleOriginalObjectCpu48(expectedKind,expectedPlacement)))
        throw std::runtime_error("WorldShip simple original kind or placement changed.");
    const auto& geometry=*object.geometry;
    const auto vertexBytes=geometry.vertices.size()*sizeof(MeshVertex);
    const auto indexBytes=geometry.indices.size()*sizeof(std::uint16_t);
    if(!geometry.contentHash || !vertexBytes || !indexBytes ||
        vertexBytes>kWorldShipSimpleMeshBytesCpu || indexBytes>kWorldShipSimpleMeshBytesCpu-vertexBytes ||
        (geometry.fallbackTriangleAdded && expectedKind!=WorldShipSimpleMeshCpu::LegacyCaptain))
        throw std::runtime_error("WorldShip simple original source identity is invalid.");
    std::uint64_t hash=geometry.contentHash;
    VisitOriginalObjectMaterializationCpu41(object.materialization48,[&](const auto& value) {
        SceneHumanHashBytesCpu(hash,&value,sizeof(value));
    });
    return hash ? hash : 1;
}
} // namespace PirateRender
