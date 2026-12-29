#pragma once
// Exact once CPU production used by the ORIGINAL asynchronous BuildMerged.
// These owned batches are consumed directly by its actual UploadMerged;
// CPU completion is NOT native GPU residency or a main-colour census.
#include "rendering/scene/pirate_render_world_texture.h"
#include "pirate_render_town_hlod_merged_draw_source_cpu74.h"
#include <DirectXMath.h>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace PirateRender
{
template<class Surface,class RawMap,class MapHandle>
inline std::string OriginalTownHlodMaterialKeyFromBindingsCpu78f(const Surface& surface,RawMap rawMap,MapHandle mapHandle)
{
    std::string key;
    const auto append=[&](const auto& value){key.append(reinterpret_cast<const char*>(&value),sizeof(value));};
    for(std::uint32_t kind=0;kind<3;++kind)
    {
        // Match DX11 binding precedence without resolving a registry on this
        // worker: generated raw maps override any inherited PTEX lease.
        auto* raw=rawMap(kind);append(raw);
        const auto handle=raw?PirateRender::WorldTextureHandle{}:mapHandle(kind);
        append(handle.registry);append(handle.slot);append(handle.generation);
    }
    append(surface.surface);append(surface.emission);append(surface.baseAlpha);append(surface.physicalLighting);
    append(surface.shipTimberWeathering);append(surface.shipRopeWeathering);append(surface.shipBreachCutout);append(surface.thinGlass);
    return key;
}
template<class Surface>
inline std::string OriginalTownHlodMaterialKeyCpu70(const Surface& surface)
{
    return OriginalTownHlodMaterialKeyFromBindingsCpu78f(surface,
        [&](std::uint32_t kind){return surface.textures[kind].Get();},
        [&](std::uint32_t kind){return surface.worldTextures[kind].Handle();});
}

// Real immutable material owner accompanies each world-baked geometry batch.
// The caller retains its original input Objects until upload completes; this
// return moves the existing vectors, never clones a scene or pins a PTOWN.
template<class Geometry,class MaterialOwner>
struct OriginalTownHlodCpuBatch70
{
    Geometry geometry;
    MaterialOwner material;
    std::optional<OriginalTownHlodMergedDrawSourceCpu74> originalDraw74; // Only the actual successful original upload fills this; NOT native Ready.
};
template<class Geometry,class MaterialOwner,class Objects,class Result,
    class Eligible,class MaterialKey,class ObjectWorld>
inline std::vector<OriginalTownHlodCpuBatch70<Geometry,MaterialOwner>>
ProduceOriginalTownHlodMergedBatchesCpu70(const Objects& objects,Result& result,
    std::uint64_t& inputIndices,Eligible eligible,MaterialKey materialKey,ObjectWorld objectWorld)
{
    using namespace DirectX;
    using size_t=std::size_t;
    using uint32_t=std::uint32_t;
    std::map<std::string,size_t> current;std::vector<OriginalTownHlodCpuBatch70<Geometry,MaterialOwner>> batches;
    for(const auto& object:objects)
    {
        const auto& source=object.mesh.townHlodGeometry;const auto& material=object.mesh.authoredSurface;
        // Only immutable HLOD vertices with a positive uniform rigid transform.
        if(!source||!material||!eligible(object)||object.scale.x<=0||object.scale.x!=object.scale.y||object.scale.x!=object.scale.z)
        {result.objects.push_back(object);continue;}
        ++result.inputs;inputIndices+=source->indices.size();auto key=materialKey(*material);
        key.append(reinterpret_cast<const char*>(&source->vertices.front().color),sizeof(XMFLOAT4));
        auto found=current.find(key);
        if(found==current.end()||batches[found->second].geometry.vertices.size()+source->vertices.size()>262144)
        {current[key]=batches.size();batches.push_back({{},material});found=current.find(key);}
        auto& target=batches[found->second].geometry;const auto offset=static_cast<uint32_t>(target.vertices.size());
        const auto world=objectWorld(object),normalWorld=XMMatrixTranspose(XMMatrixInverse(nullptr,world));
        for(size_t i=0;i<source->vertices.size();++i)
        {
            auto vertex=source->vertices[i];auto basis=source->basis[i];
            XMStoreFloat3(&vertex.position,XMVector3TransformCoord(XMLoadFloat3(&vertex.position),world));
            XMStoreFloat3(&basis.normal,XMVector3Normalize(XMVector3TransformNormal(XMLoadFloat3(&basis.normal),normalWorld)));
            XMFLOAT3 tangent{basis.tangent.x,basis.tangent.y,basis.tangent.z};
            XMStoreFloat3(&tangent,XMVector3Normalize(XMVector3TransformNormal(XMLoadFloat3(&tangent),world)));
            basis.tangent={tangent.x,tangent.y,tangent.z,basis.tangent.w};target.vertices.push_back(vertex);target.basis.push_back(basis);
        }
        for(auto index:source->indices)target.indices.push_back(index+offset);
    }
    return batches;
}
} // namespace PirateRender
