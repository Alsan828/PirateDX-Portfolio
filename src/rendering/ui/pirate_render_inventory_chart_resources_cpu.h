#pragma once
#include "pirate_render_inventory_chart_mesh_original_cpu.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace PirateRender
{
// Complete authored Chart originals. These CPU values do not certify any
// native upload; the actual DEFAULT pair and completed Fence are separate.
struct OriginalInventoryChartResourcesCpu
{
    std::array<std::shared_ptr<const SceneHumanPartGeometryCpu>,kInventoryChartMeshCountCpu> meshes{};
    std::uint64_t contentSignature=0;
};
inline std::uint64_t OriginalInventoryChartResourcesSignatureCpu(const OriginalInventoryChartResourcesCpu& source)
{
    static_assert(sizeof(MeshVertex)==44);
    std::uint64_t hash=14695981039346656037ull;
    for(std::size_t ordinal=0;ordinal<source.meshes.size();++ordinal)
    {
        const auto& owner=source.meshes[ordinal];
        if(!owner||!owner->contentHash||owner->vertices.empty()||owner->indices.empty()||
            owner->indices.size()%3||owner->vertices.size()>65536||
            owner->vertices.size()>512u*1024u/sizeof(MeshVertex)||
            owner->indices.size()>(512u*1024u-owner->vertices.size()*sizeof(MeshVertex))/sizeof(std::uint16_t))
            throw std::runtime_error("Inventory Chart lacks an entire original authored mesh.");
        for(const auto index:owner->indices)if(index>=owner->vertices.size())
            throw std::runtime_error("Inventory Chart has an invalid original R16 index.");
        for(const auto& vertex:owner->vertices)
            for(float value:{vertex.position.x,vertex.position.y,vertex.position.z,
                vertex.color.x,vertex.color.y,vertex.color.z,vertex.color.w,
                vertex.uv.x,vertex.uv.y,vertex.flags.x,vertex.flags.y})
                if(!std::isfinite(value))throw std::runtime_error("Inventory Chart original vertex is nonfinite.");
        const auto& bounds=owner->localBounds;
        if(bounds.radius<0||bounds.minY>bounds.maxY)
            throw std::runtime_error("Inventory Chart original bounds are invalid.");
        std::uint64_t actual=14695981039346656037ull;
        SceneHumanHashBytesCpu(actual,owner->vertices.data(),owner->vertices.size()*sizeof(MeshVertex));
        SceneHumanHashBytesCpu(actual,owner->indices.data(),owner->indices.size()*sizeof(std::uint16_t));
        for(float value:{bounds.center.x,bounds.center.y,bounds.center.z,bounds.minY,bounds.maxY,bounds.radius})
        {
            if(!std::isfinite(value))throw std::runtime_error("Inventory Chart original bounds are nonfinite.");
            SceneHumanHashBytesCpu(actual,&value,sizeof(value));
        }
        if((actual?actual:1)!=owner->contentHash)
            throw std::runtime_error("Inventory Chart actual geometry differs from its canonical retained original.");
        SceneHumanHashBytesCpu(hash,&ordinal,sizeof(ordinal));
        SceneHumanHashBytesCpu(hash,&owner->contentHash,sizeof(owner->contentHash));
        const auto vertexCount=owner->vertices.size(),indexCount=owner->indices.size();
        SceneHumanHashBytesCpu(hash,&vertexCount,sizeof(vertexCount));
        SceneHumanHashBytesCpu(hash,&indexCount,sizeof(indexCount));
    }
    return hash?hash:1;
}
}
