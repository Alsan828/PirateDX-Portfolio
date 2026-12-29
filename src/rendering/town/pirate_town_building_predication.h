#pragma once

ComPtr<ID3DBlob> CompileShader(const char*, const char*, const char*);

// Current-pass GPU occlusion only. A conservative screen rectangle sits in
// front of the complete curved building bounds. No previous-frame visibility,
// readback wait, quality reduction, or proxy depth/color write is used.
namespace TownBuildingPredication
{
inline const bool requested = TownEnvironmentFlag(L"PIRATEDX_TOWN_BUILDING_PREDICATION", false);
inline ComPtr<ID3D11Device> owner;
inline ComPtr<ID3D11VertexShader> vs;
inline ComPtr<ID3D11Buffer> constants;
inline ComPtr<ID3D11DepthStencilState> depth;
inline ComPtr<ID3D11RasterizerState> raster;
inline std::array<std::vector<ComPtr<ID3D11Predicate>>,2> predicates;
inline std::array<uint64_t,2> queries{}, coveredDraws{};
inline bool failed = false;
struct Rect { XMFLOAT4 xy; XMFLOAT4 z; };
inline bool Ensure()
{
    if (owner.Get()!=g_renderer.device.Get())
    { owner=g_renderer.device;vs.Reset();constants.Reset();depth.Reset();raster.Reset();predicates={};failed=false; }
    if (failed) return false;
    if (vs) return true;
    try
    {
        const auto blob=CompileShader(
            "cbuffer Box : register(b0) { float4 rect; float4 depth; };"
            "float4 TownOcclusionVS(uint id:SV_VertexID):SV_Position {"
            "const float2 uv[6]={float2(0,0),float2(1,0),float2(0,1),float2(0,1),float2(1,0),float2(1,1)};"
            "return float4(lerp(rect.xy,rect.zw,uv[id]),depth.x,1);}", "TownOcclusionVS","vs_5_0");
        ThrowIfFailed(owner->CreateVertexShader(blob->GetBufferPointer(),blob->GetBufferSize(),nullptr,&vs),"Town occlusion VS");
        D3D11_BUFFER_DESC cb{};cb.ByteWidth=sizeof(Rect);cb.Usage=D3D11_USAGE_DEFAULT;cb.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        ThrowIfFailed(owner->CreateBuffer(&cb,nullptr,&constants),"Town occlusion constants");
        D3D11_DEPTH_STENCIL_DESC ds{};ds.DepthEnable=TRUE;ds.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ZERO;ds.DepthFunc=D3D11_COMPARISON_LESS_EQUAL;
        ThrowIfFailed(owner->CreateDepthStencilState(&ds,&depth),"Town occlusion depth");
        D3D11_RASTERIZER_DESC rs{};rs.FillMode=D3D11_FILL_SOLID;rs.CullMode=D3D11_CULL_NONE;rs.DepthClipEnable=TRUE;
        ThrowIfFailed(owner->CreateRasterizerState(&rs,&raster),"Town occlusion raster");
        return true;
    }
    catch (const std::exception&) { failed=true;return false; }
}
inline bool Bounds(const std::vector<Object>& objects,const std::vector<size_t>& order,
    size_t begin,size_t end,const XMMATRIX& view,const XMMATRIX& projection,Rect& out)
{
    XMFLOAT3 lo{FLT_MAX,FLT_MAX,FLT_MAX},hi{-FLT_MAX,-FLT_MAX,-FLT_MAX};
    const auto at=[&](size_t i)->const Object& {return objects[order.empty()?i:order[i]];};
    for(size_t i=begin;i<end;++i)
    {
        const auto& o=at(i);
        if(o.collisionOnly || (o.mesh.authoredSurface && o.mesh.authoredSurface->thinGlass)) continue;
        if(!TownGwalkStaticVertex::TightCullEligible(o)) return false;
        const auto& s=*o.mesh.authoredSurface;const XMMATRIX world=ObjectWorld(o);
        for(unsigned c=0;c<8;++c)
        {
            XMFLOAT3 p;XMStoreFloat3(&p,XMVector3TransformCoord(XMVectorSet(
                c&1?s.localBoundsMaximum.x:s.localBoundsMinimum.x,
                c&2?s.localBoundsMaximum.y:s.localBoundsMinimum.y,
                c&4?s.localBoundsMaximum.z:s.localBoundsMinimum.z,1),world));
            if(!TownGwalkStaticVertex::Finite(p)) return false;
            lo={std::min(lo.x,p.x),std::min(lo.y,p.y),std::min(lo.z,p.z)};
            hi={std::max(hi.x,p.x),std::max(hi.y,p.y),std::max(hi.z,p.z)};
        }
    }
    if(lo.x>hi.x) return false;
    const float dx=std::max(std::abs(lo.x-g_renderCameraPosition.x),std::abs(hi.x-g_renderCameraPosition.x));
    const float dz=std::max(std::abs(lo.z-g_renderCameraPosition.z),std::abs(hi.z-g_renderCameraPosition.z));
    const float d=std::max(std::sqrt(dx*dx+dz*dz)-70.f,0.f);lo.y-=d*d/32000.f;
    float maxX=0;
    const auto corner=[&](unsigned c){return XMVectorSet(c&1?hi.x:lo.x,c&2?hi.y:lo.y,c&4?hi.z:lo.z,1);};
    for(unsigned c=0;c<8;++c) maxX=std::max(maxX,std::abs(XMVectorGetX(XMVector4Transform(corner(c),view))));
    lo.y-=maxX*maxX/14000.f;
    out.xy={FLT_MAX,FLT_MAX,-FLT_MAX,-FLT_MAX};float nearZ=FLT_MAX,farZ=-FLT_MAX;
    for(unsigned c=0;c<8;++c)
    {
        const auto v=XMVector4Transform(corner(c),view);const float z=XMVectorGetZ(v);
        if(!std::isfinite(z)||z<=.3f) return false;
        XMFLOAT4 p;XMStoreFloat4(&p,XMVector4Transform(v,projection));
        if(!std::isfinite(p.w)||p.w<=0) return false;
        const float x=p.x/p.w,y=p.y/p.w;
        if(!std::isfinite(x)||!std::isfinite(y)) return false;
        out.xy.x=std::min(out.xy.x,x);out.xy.y=std::min(out.xy.y,y);
        out.xy.z=std::max(out.xy.z,x);out.xy.w=std::max(out.xy.w,y);nearZ=std::min(nearZ,z);farZ=std::max(farZ,z);
    }
    // The expanded box contains pre-arc positions too. Its maximum view Z
    // bounds the monotone screen-arc fade; nearby buildings need no distant
    // horizon padding. Keep an extra .01 NDC for raster rounding.
    const float fade=std::clamp((farZ-120.f)/180.f,0.f,1.f);
    const float arc=.072f*fade*fade*(3.f-2.f*fade);
    out.xy.x-=.01f;out.xy.z+=.01f;out.xy.y-=arc+.01f;out.xy.w+=.01f;
    XMFLOAT4 p;XMStoreFloat4(&p,XMVector4Transform(XMVectorSet(0,0,nearZ-.1f,1),projection));
    out.z={p.z/p.w-0.00001f,0,0,0};
    return std::isfinite(out.z.x)&&out.z.x>=0&&out.z.x<1;
}
class Run
{
    size_t pass,index=0;bool active=false;
public:
    explicit Run(bool reflection):pass(reflection?1:0){queries[pass]=coveredDraws[pass]=0;}
    ~Run(){End();}
    void End(){if(active){g_renderer.context->SetPredication(nullptr,FALSE);active=false;}}
    void Begin(const Rect& box)
    {
        End();if(!requested||g_renderWaterClip.x!=0||!Ensure())return;
        auto* c=g_renderer.context.Get();ComPtr<ID3D11Predicate> external;BOOL value;
        c->GetPredication(&external,&value);if(external)return;
        auto& pool=predicates[pass];
        if(index==pool.size())
        {
            ComPtr<ID3D11Predicate> query;D3D11_QUERY_DESC q{D3D11_QUERY_OCCLUSION_PREDICATE,0};
            if(FAILED(owner->CreatePredicate(&q,&query)))return;pool.push_back(std::move(query));
        }
        auto* query=pool[index++].Get();
        ComPtr<ID3D11VertexShader> oldVs;ComPtr<ID3D11PixelShader> oldPs;ComPtr<ID3D11Buffer> oldCb;
        ComPtr<ID3D11InputLayout> oldLayout;ComPtr<ID3D11RasterizerState> oldRaster;
        ComPtr<ID3D11DepthStencilState> oldDepth;ComPtr<ID3D11DepthStencilView> dsv;
        ID3D11RenderTargetView* rt[8]{};UINT ref=0;
        c->VSGetShader(&oldVs,nullptr,nullptr);c->PSGetShader(&oldPs,nullptr,nullptr);c->VSGetConstantBuffers(0,1,&oldCb);
        c->IAGetInputLayout(&oldLayout);c->RSGetState(&oldRaster);c->OMGetDepthStencilState(&oldDepth,&ref);
        c->OMGetRenderTargets(8,rt,&dsv);
        c->OMSetRenderTargets(0,nullptr,dsv.Get());c->OMSetDepthStencilState(depth.Get(),0);c->RSSetState(raster.Get());
        c->UpdateSubresource(constants.Get(),0,nullptr,&box,0,0);c->VSSetConstantBuffers(0,1,constants.GetAddressOf());
        c->IASetInputLayout(nullptr);c->VSSetShader(vs.Get(),nullptr,0);c->PSSetShader(nullptr,nullptr,0);
        c->Begin(query);c->Draw(6,0);c->End(query);
        c->VSSetShader(oldVs.Get(),nullptr,0);c->PSSetShader(oldPs.Get(),nullptr,0);c->VSSetConstantBuffers(0,1,oldCb.GetAddressOf());
        c->IASetInputLayout(oldLayout.Get());c->RSSetState(oldRaster.Get());c->OMSetDepthStencilState(oldDepth.Get(),ref);
        c->OMSetRenderTargets(8,rt,dsv.Get());for(auto* target:rt)if(target)target->Release();
        c->SetPredication(query,FALSE);active=true;++queries[pass];
    }
    void Record(){if(active)++coveredDraws[pass];}
};
}
