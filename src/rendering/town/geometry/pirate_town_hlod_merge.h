#pragma once
#include <future>
#include <chrono>
#include "rendering/town/pirate_render_town_hlod_merged_source_cpu70.h"
#include "rendering/town/pirate_render_town_hlod_completed_source_cpu72.h"
namespace TownHlod
{
using CompletedCpuFamily72=PirateRender::OriginalTownHlodCompletedCpuFamily72<Object,Geometry,std::shared_ptr<const AuthoredMeshSurface>>;
struct MergeResult { std::shared_ptr<const CompletedCpuFamily72> cpuFamily72;uint64_t inputs=0,draws=0,triangles=0,compactDraws=0,provenVertices=0;double buildMs=0; };
struct MergeCache
{
    uint64_t revision=0,pendingRevision=0,readyRevision=0,failedRevision=0;
    std::future<MergeResult> pending;MergeResult ready;
};
inline uint64_t mergeActive=0,mergePending=0,mergeInputDraws=0,mergeDraws=0,mergeTriangles=0,mergeFailures=0;
inline uint64_t mergeCompactDraws=0,mergeProvenVertices=0;
inline double mergeBuildMs=0;
inline std::string MaterialKey(const AuthoredMeshSurface& surface)
{
    return PirateRender::OriginalTownHlodMaterialKeyCpu70(surface);
}
inline RenderMesh UploadMerged(ID3D11Device* device,const Geometry& geometry,const AuthoredMeshSurface& material,
    PirateRender::OriginalTownHlodMergedBoundsCpu74* boundsOutput74=nullptr)
{
    RenderMesh mesh;mesh.vertexCount=static_cast<UINT>(geometry.vertices.size());mesh.indexCount=static_cast<UINT>(geometry.indices.size());
    mesh.indexFormat=DXGI_FORMAT_R32_UINT;
    auto surface=std::make_shared<AuthoredMeshSurface>(material);surface->townCompact.reset();surface->shadowPositionIndexBuffer.Reset();surface->shadowPositionIndexCount=0;
    surface->sourceName="town_hlod_world_batch";
    const auto bounds74=PirateRender::ProduceAndApplyOriginalTownHlodMergedBoundsCpu74(mesh,*surface,geometry.vertices);
    const auto upload=[&](const void* data,size_t bytes,UINT flags,ComPtr<ID3D11Buffer>& target)
    {
        if(!bytes||bytes>UINT_MAX)throw std::runtime_error("HLOD merge buffer overflow");
        D3D11_BUFFER_DESC desc{};desc.Usage=D3D11_USAGE_IMMUTABLE;desc.ByteWidth=static_cast<UINT>(bytes);desc.BindFlags=flags;
        D3D11_SUBRESOURCE_DATA initial{};initial.pSysMem=data;
        ThrowIfFailed(device->CreateBuffer(&desc,&initial,&target),"HLOD world batch upload failed");
    };
    upload(geometry.vertices.data(),geometry.vertices.size()*sizeof(::Vertex),D3D11_BIND_VERTEX_BUFFER,mesh.vertexBuffer);
    upload(geometry.indices.data(),geometry.indices.size()*4,D3D11_BIND_INDEX_BUFFER,mesh.indexBuffer);
    upload(geometry.basis.data(),geometry.basis.size()*sizeof(AuthoredNormalTangent),D3D11_BIND_VERTEX_BUFFER,surface->normalTangentBuffer);
    // Same exact reconstruction contract as the ordinary compact loader, using
    // only worker-owned buffers and counters. No global renderer cache access.
    const auto color=geometry.vertices.front().color;
    std::vector<TownCompactVertex::PackedVertex> packed(geometry.vertices.size());
    for(size_t i=0;i<packed.size();++i)
    {
        packed[i]={geometry.vertices[i].position,geometry.vertices[i].uv};
        ::Vertex restored{};restored.position=packed[i].position;restored.uv=packed[i].uv;restored.color=color;
        if(std::memcmp(&restored,&geometry.vertices[i],sizeof(restored)))throw std::runtime_error("HLOD compact reconstruction mismatch");
    }
    for(auto index:geometry.indices)if(index>=packed.size())throw std::runtime_error("HLOD compact index mismatch");
    auto payload=std::make_shared<TownCompactVertex::Payload>();
    upload(packed.data(),packed.size()*sizeof(TownCompactVertex::PackedVertex),D3D11_BIND_VERTEX_BUFFER,payload->vertices);
    upload(&color,sizeof(color),D3D11_BIND_CONSTANT_BUFFER,payload->color);
    payload->originalVertices=mesh.vertexBuffer;payload->originalBasis=surface->normalTangentBuffer;payload->originalIndices=mesh.indexBuffer;
    payload->device=device;payload->vertexCount=mesh.vertexCount;payload->indexCount=mesh.indexCount;payload->indexFormat=mesh.indexFormat;
    payload->basisUploadSourceVerified=true;surface->townCompact=std::move(payload);
    mesh.authoredSurface=std::move(surface);
    if(boundsOutput74)*boundsOutput74=bounds74; // Genuine same producer values, never read back from DX11 buffers.
    return mesh;
}
inline MergeResult BuildMerged(std::vector<Object> objects,ComPtr<ID3D11Device> device,uint64_t revision)
{
    const auto start=std::chrono::steady_clock::now();MergeResult result;
    uint64_t inputIndices=0,outputIndices=0;
    // This builder owns the ONE original output vector. The same actual
    // unmergeable prefix and first-seen CPU batches survive successful upload;
    // no source scene or geometry is cloned into a second receipt.
    auto completed=std::make_shared<CompletedCpuFamily72>(revision);
    completed->batches=PirateRender::ProduceOriginalTownHlodMergedBatchesCpu70<
        Geometry,std::shared_ptr<const AuthoredMeshSurface>>(objects,*completed,inputIndices,
        [](const Object& object){return TownCompactVertex::ObjectEligible(object);},
        [](const AuthoredMeshSurface& material){return MaterialKey(material);},
        [](const Object& object){return ObjectWorld(object);});
    completed->unmergeableCount=completed->objects.size();result.inputs=completed->inputs;
    for(auto& batch:completed->batches)
    {
        PirateRender::OriginalTownHlodMergedBoundsCpu74 bounds74;
        Object object;object.mesh=UploadMerged(device.Get(),batch.geometry,*batch.material,&bounds74);
        batch.originalDraw74=PirateRender::OriginalTownHlodMergedDrawSourceCpu74{
            PirateRender::CaptureOriginalObjectMaterializationCpu41(object),bounds74,
            completed->objects.size(),object.mesh.vertexCount,object.mesh.indexCount};
        ++result.compactDraws;result.provenVertices+=batch.geometry.vertices.size();
        outputIndices+=object.mesh.indexCount;completed->objects.push_back(std::move(object));++result.draws;
    }
    if(outputIndices!=inputIndices)throw std::runtime_error("HLOD world merge lost geometry");
    result.triangles=outputIndices/3;result.buildMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    result.cpuFamily72=std::move(completed);return result;
}
inline const std::vector<Object>& MergeSelected(MergeCache& cache,const std::vector<Object>& selected,bool changed,
    std::shared_ptr<const CompletedCpuFamily72>* completedOutput77c=nullptr)
{
    if(completedOutput77c)completedOutput77c->reset();
    if(!mergeRequested||(g_renderer.device->GetCreationFlags()&D3D11_CREATE_DEVICE_SINGLETHREADED))return selected;
    if(changed)++cache.revision;
    if(cache.pending.valid()&&cache.pending.wait_for(std::chrono::seconds(0))==std::future_status::ready)
    {
        try {auto result=cache.pending.get();if(cache.pendingRevision==cache.revision){cache.ready=std::move(result);cache.readyRevision=cache.revision;}}
        catch(const std::exception&){++mergeFailures;cache.failedRevision=cache.pendingRevision;}
    }
    if(cache.readyRevision==cache.revision&&cache.revision)
    {
        ++mergeActive;mergeInputDraws+=cache.ready.inputs;mergeDraws+=cache.ready.draws;mergeTriangles+=cache.ready.triangles;mergeBuildMs=cache.ready.buildMs;
        mergeCompactDraws+=cache.ready.compactDraws;mergeProvenVertices+=cache.ready.provenVertices;
        if(completedOutput77c)*completedOutput77c=cache.ready.cpuFamily72;
        return cache.ready.cpuFamily72->objects;
    }
    if(!cache.pending.valid()&&cache.failedRevision!=cache.revision)
    {
        cache.pendingRevision=cache.revision;
        // The worker owns CPU inputs and uses only the thread-safe D3D device;
        // it never calls the immediate context, renderer caches or global counters.
        auto device=g_renderer.device;
        const auto revision=cache.pendingRevision;
        try {cache.pending=std::async(std::launch::async,[objects=selected,device,revision]() mutable {return BuildMerged(std::move(objects),device,revision);});}
        catch(const std::exception&){++mergeFailures;cache.failedRevision=cache.revision;}
    }
    if(cache.pending.valid())++mergePending;return selected;
}
}
