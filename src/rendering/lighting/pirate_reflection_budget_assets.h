#pragma once
#include "resources/town/pirate_town_frozen_source_evidence.h"
#include <optional>

namespace ReflectionBudget
{
inline const bool requested = TownEnvironmentFlag(L"PIRATEDX_REFLECTION_BUDGET", false);
inline uint64_t assetsLoaded = 0, assetsFailed = 0;
struct ProxyVertex { XMFLOAT3 position, normal, color; };
static_assert(sizeof(ProxyVertex)==36);
struct Proxy
{
    ComPtr<ID3D11Buffer> vertices, indices;
    UINT indexCount = 0;
    XMFLOAT3 center{};
    float radius = 0;
};
inline std::shared_ptr<const Proxy> LoadProxy(const std::filesystem::path& source,
    const pirate::town::FrozenNearSourceEvidence* frozenSource=nullptr,uint64_t expectedSourceSignature=0)
{
    if (!requested) return {};
    try
    {
        wchar_t directory[4096]{};
        const DWORD n=GetEnvironmentVariableW(L"PIRATEDX_REFLECTION_PROXY_DIR",directory,4096);
        if (n>=4096) throw std::runtime_error("Reflection proxy directory too long");
        const auto proxyPath=n?std::filesystem::path(directory)/(source.stem().wstring()+L".rproxy"):
            std::filesystem::u8path(ResolveCubeRigAssetPath(("assets/models/town_kit/render_optimized/reflection/"+source.stem().string()+".rproxy").c_str()));
        pirate::town::Reader r(proxyPath);
        r.header("RPROXY01");
        const auto checksum=r.scalar<uint32_t>(), sourceSize=r.scalar<uint32_t>();
        std::optional<pirate::town::Reader> original;
        bool sourceMatches=false;
        if(frozenSource)sourceMatches=frozenSource->Matches(source,expectedSourceSignature,sourceSize,checksum);
        else {
            original.emplace(source);
            uint32_t actual=2166136261u;
            for(uint8_t byte:original->sourceBytes())actual=(actual^byte)*16777619u;
            sourceMatches=original->sourceBytes().size()==sourceSize&&actual==checksum;
        }
        if(!sourceMatches)
            throw std::runtime_error("Stale reflection proxy source");
        const auto nv=r.count(1000000), ni=r.count(3000000);
        const float error=r.scalar<float>();
        if (!nv || !ni || ni%3 || !std::isfinite(error) || error<0) throw std::runtime_error("Invalid proxy");
        std::vector<ProxyVertex> vertices(nv);std::vector<uint32_t> indices(ni);
        r.bytes(vertices.data(),vertices.size()*sizeof(ProxyVertex));r.bytes(indices.data(),indices.size()*4);r.finish();
        auto proxy=std::make_shared<Proxy>();
        XMFLOAT3 lo=vertices[0].position,hi=lo;
        for (const auto& v:vertices)
        {
            for (float x:{v.position.x,v.position.y,v.position.z,v.normal.x,v.normal.y,v.normal.z,v.color.x,v.color.y,v.color.z})
                if (!std::isfinite(x)) throw std::runtime_error("Nonfinite proxy vertex");
            lo={std::min(lo.x,v.position.x),std::min(lo.y,v.position.y),std::min(lo.z,v.position.z)};
            hi={std::max(hi.x,v.position.x),std::max(hi.y,v.position.y),std::max(hi.z,v.position.z)};
        }
        for (auto i:indices) if (i>=nv) throw std::runtime_error("Proxy index out of range");
        proxy->center={(lo.x+hi.x)*.5f,(lo.y+hi.y)*.5f,(lo.z+hi.z)*.5f};
        proxy->radius=std::sqrt((hi.x-lo.x)*(hi.x-lo.x)+(hi.y-lo.y)*(hi.y-lo.y)+(hi.z-lo.z)*(hi.z-lo.z))*.5f;
        D3D11_BUFFER_DESC d{};d.Usage=D3D11_USAGE_IMMUTABLE;d.BindFlags=D3D11_BIND_VERTEX_BUFFER;
        d.ByteWidth=nv*sizeof(ProxyVertex);D3D11_SUBRESOURCE_DATA initial{};initial.pSysMem=vertices.data();
        ThrowIfFailed(g_renderer.device->CreateBuffer(&d,&initial,&proxy->vertices),"Reflection proxy VB");
        d.BindFlags=D3D11_BIND_INDEX_BUFFER;d.ByteWidth=ni*4;initial.pSysMem=indices.data();
        ThrowIfFailed(g_renderer.device->CreateBuffer(&d,&initial,&proxy->indices),"Reflection proxy IB");
        proxy->indexCount=ni;++assetsLoaded;return proxy;
    }
    catch(const std::exception& e)
    {
        ++assetsFailed;OutputDebugStringA(e.what());return {};
    }
}
}
