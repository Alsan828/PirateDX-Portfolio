#pragma once
// Independent CPU source. No WorldMap/shop/minimap visibility or input lease.
#include "rendering/mesh/pirate_render_mesh_cpu_bounds.h"
#include "pirate_render_menu_music_disc_original85v_cpu.h"
#include <cstring>
#include <memory>

namespace PirateRender
{
struct OriginalMenuMusicDiscSource85wCpu
{
    std::vector<MeshVertex> vertices;
    std::vector<std::uint16_t> indices;
    RenderMeshLocalBoundsCpu bounds{};
    OriginalRenderMeshFactoryCpu factory;
    std::uint64_t contentSignature=0;
};

inline std::uint64_t OriginalMenuMusicDiscSignature85wCpu(const OriginalMenuMusicDiscSource85wCpu& source)
{
    if(!MeshUploadSizeFits(source.vertices.size(),source.indices.size(),MeshIndexFormat::UInt16) ||
        source.vertices.size()>=65535 || source.indices.size()%3 ||
        source.factory.kind!=OriginalRenderMeshFactoryKindCpu::IndependentPair ||
        !source.factory.HasFreshPairAllocationRecipe() || source.factory.pairCopyRecipe ||
        source.factory.allocation->operation!=OriginalRenderMeshPairAllocationRecipeCpu::FreshPreparedR16Pair)
        throw std::runtime_error("Menu music requires its complete original freshly prepared disc.");
    for(const auto& vertex:source.vertices) {
        const float values[]{vertex.position.x,vertex.position.y,vertex.position.z,
            vertex.color.x,vertex.color.y,vertex.color.z,vertex.color.w,
            vertex.uv.x,vertex.uv.y,vertex.flags.x,vertex.flags.y};
        for(float value:values)if(!std::isfinite(value))
            throw std::runtime_error("Menu music original disc has nonfinite geometry.");
    }
    for(auto index:source.indices)if(index>=source.vertices.size())
        throw std::runtime_error("Menu music original disc has an invalid R16 index.");
    const auto bounds=ComputeRenderMeshLocalBoundsCpu(source.vertices);
    if(std::memcmp(&bounds,&source.bounds,sizeof(bounds)))
        throw std::runtime_error("Menu music bounds are not from the retained original disc.");
    std::uint64_t signature=14695981039346656037ull;
    const auto bytes=[&](const void* pointer,std::size_t count) {
        const auto* p=static_cast<const unsigned char*>(pointer);
        for(std::size_t i=0;i<count;++i){signature^=p[i];signature*=1099511628211ull;}
    };
    const auto vertexCount=source.vertices.size(),indexCount=source.indices.size();
    bytes(&vertexCount,sizeof(vertexCount));bytes(&indexCount,sizeof(indexCount));
    bytes(source.vertices.data(),vertexCount*sizeof(MeshVertex));
    bytes(source.indices.data(),indexCount*sizeof(std::uint16_t));bytes(&source.bounds,sizeof(source.bounds));
    return signature;
}

template<class Mesh,class Geometry>
inline std::shared_ptr<const OriginalMenuMusicDiscSource85wCpu> PrepareOriginalMenuMusicDiscSource85wCpu(Geometry& geometry)
{
    // The actual full original three-ring producer runs once in startup, not
    // in a verifier or Close. The fresh plan is not proof of GPU allocation.
    auto upload=PrepareFreshRenderMeshUploadCpu(BuildOriginalMenuMusicDisc85vCpu<Mesh>(geometry));
    auto& prepared=upload.Prepared();
    if(prepared.fallbackTriangleAdded)
        throw std::runtime_error("Menu music cannot replace its authored disc with a fallback triangle.");
    auto source=std::make_shared<OriginalMenuMusicDiscSource85wCpu>();
    source->factory=upload.Factory();source->bounds=prepared.localBounds;
    source->vertices=std::move(prepared.mesh.vertices);source->indices=std::move(prepared.mesh.indices);
    source->contentSignature=OriginalMenuMusicDiscSignature85wCpu(*source);
    return source;
}
}
