#pragma once
#include "rendering/town/geometry/pirate_town_vertex_index_reuse.h"
#include <cwchar>

// Optional offline-generated index LOD. It shares the original vertex/material
// resources; every source-batch byte hash must match before it can be used.
namespace TownModelLod
{
inline const bool requested=TownEnvironmentFlag(L"PIRATEDX_TOWN_MODEL_LOD",false);
// Explicit candidate controls. Distances are engine world units, not the
// source model's metres. Reflection keeps original geometry unless requested.
inline const bool reflectionRequested=TownEnvironmentFlag(L"PIRATEDX_TOWN_MODEL_LOD_REFLECTION",false);
inline const float nearDistance=[] {
    wchar_t text[32]{};
    const DWORD n=GetEnvironmentVariableW(L"PIRATEDX_TOWN_MODEL_LOD_NEAR",text,32);
    if(!n||n>=32)return 60.f;
    wchar_t* end=nullptr;const float value=std::wcstof(text,&end);
    return end!=text && *end==0 && std::isfinite(value) && value>=3.f && value<=1000.f ? value : 60.f;
}();
inline uint64_t assetsRequested=0,assetsVerified=0,partsUploaded=0,uploadFailures=0;
inline const float pixelErrorBudget=[] {
    wchar_t text[32]{};const DWORD n=GetEnvironmentVariableW(L"PIRATEDX_TOWN_MODEL_LOD_PIXEL_ERROR",text,32);
    if(!n||n>=32)return .75f;
    wchar_t* end=nullptr;const float value=std::wcstof(text,&end);
    return end!=text && *end==0 && std::isfinite(value) && value>=.125f && value<=4.f ? value : .75f;
}();
inline std::array<uint64_t,2> prepared{},originalIndices{},lodIndices{};
inline std::array<uint64_t,2> submitted{},submittedIndices{};
struct Part { std::vector<uint32_t> indices;float error=0; };
inline std::vector<Part> Load(const pirate::town::Asset& asset,const std::filesystem::path& source)
{
    if(!requested)return {};
    ++assetsRequested;
    wchar_t directory[4096]{};
    const DWORD length=GetEnvironmentVariableW(L"PIRATEDX_TOWN_MODEL_LOD_DIR",directory,4096);
    if(!length||length>=4096)return {};
    try
    {
        pirate::town::Reader r(std::filesystem::path(directory)/(source.stem().wstring()+L".tlod"));
        char magic[8];r.bytes(magic,8);
        if(std::memcmp(magic,"TLODIX01",8)||r.scalar<uint32_t>()!=static_cast<uint32_t>(pirate::town::GetTownBatchParameters().profile)||
            r.scalar<uint32_t>()!=asset.meshes.size())return {};
        std::vector<Part> parts(asset.meshes.size());
        for(size_t i=0;i<parts.size();++i)
        {
            const auto& m=asset.meshes[i];auto& p=parts[i];
            if(r.scalar<uint32_t>()!=m.material||r.scalar<uint32_t>()!=m.vertices.size()||r.scalar<uint32_t>()!=m.indices.size())return {};
            if(r.scalar<uint64_t>()!=TownVertexIndexReuse::Fingerprint(m.vertices.data(),m.vertices.size()*sizeof(pirate::town::Vertex))||
                r.scalar<uint64_t>()!=TownVertexIndexReuse::Fingerprint(m.indices.data(),m.indices.size()*sizeof(uint32_t)))return {};
            const auto n=r.count(static_cast<uint32_t>(m.indices.size()));p.error=r.scalar<float>();
            if(!n||n%3||!std::isfinite(p.error)||p.error<0)return {};
            p.indices.resize(n);r.bytes(p.indices.data(),n*sizeof(uint32_t));
            for(auto index:p.indices)if(index>=m.vertices.size())return {};
        }
        r.finish();++assetsVerified;return parts;
    }
    catch(const std::exception&){return {};}
}
}
