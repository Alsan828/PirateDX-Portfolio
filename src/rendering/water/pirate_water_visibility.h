#pragma once
// Resubmit the identical near-ocean patch stream with a small hull-clip PS.
// The first pass writes the nearest water sample only. Bit 1 distinguishes
// it from D24 ties with opaque hulls. The colour draw consumes that bit on
// its first EQUAL, preserving original triangle order on coplanar crests.
namespace SeaVisibility {
inline constexpr const char* kVisibleSurface=R"DEPTHSEA(
float4 PSSeaDepth(VSOut input):SV_TARGET0
{
    clip(WaterInteriorClipDistance(input.worldPosition));
    return 0;
}
)DEPTHSEA";
constexpr UINT Bit=2;
inline ComPtr<ID3D11PixelShader> hullMask;
inline ComPtr<ID3D11DepthStencilState> writeNear,shadeNear;
inline ComPtr<ID3D11BlendState> depthOnly;
inline bool colorPhase=false;
#include "pirate_surface_samples.h"
inline void Release(){
    surfaceSamples={};
    hullMask.Reset();writeNear.Reset();shadeNear.Reset();depthOnly.Reset();
    colorPhase=false;
}
inline void Init(ID3D11Device* device,const std::string& shader){
    surfaceSamples.Init(device);
    const auto blob=CompileShader(shader,"PSSeaDepth","ps_5_0");
    ThrowIfFailed(device->CreatePixelShader(blob->GetBufferPointer(),blob->GetBufferSize(),
        nullptr,&hullMask),"Near wave mask");
    D3D11_BLEND_DESC blend{};
    blend.RenderTarget[0].RenderTargetWriteMask=0;
    ThrowIfFailed(device->CreateBlendState(&blend,&depthOnly),"Near wave depth only");
    D3D11_DEPTH_STENCIL_DESC desc{};
    desc.DepthEnable=TRUE;
    desc.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ALL;
    desc.DepthFunc=D3D11_COMPARISON_LESS;
    desc.StencilEnable=TRUE;
    desc.StencilReadMask=desc.StencilWriteMask=Bit;
    desc.FrontFace.StencilFailOp=desc.FrontFace.StencilDepthFailOp=D3D11_STENCIL_OP_KEEP;
    desc.FrontFace.StencilPassOp=D3D11_STENCIL_OP_REPLACE;
    desc.FrontFace.StencilFunc=D3D11_COMPARISON_ALWAYS;
    desc.BackFace=desc.FrontFace;
    ThrowIfFailed(device->CreateDepthStencilState(&desc,&writeNear),"Near wave depth");
    desc.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ZERO;
    desc.DepthFunc=D3D11_COMPARISON_EQUAL;
    desc.FrontFace.StencilPassOp=D3D11_STENCIL_OP_ZERO;
    desc.FrontFace.StencilFunc=D3D11_COMPARISON_EQUAL;
    desc.BackFace=desc.FrontFace;
    ThrowIfFailed(device->CreateDepthStencilState(&desc,&shadeNear),"Near wave visibility");
}
inline bool Enabled(){
    static const bool compare=GetEnvironmentVariableW(L"PIRATEDX_SEALIGHT_NO_PREPASS",nullptr,0)>0 ||
        GetEnvironmentVariableW(L"PIRATEDX_R25_NO_PREPASS",nullptr,0)>0;
    return !compare && hullMask && colorPhase;
}
inline bool Count(ID3D11DeviceContext* c, bool masked,ComPtr<ID3D11Query>& query) {
    static unsigned sample=0;
    if(query){
        D3D11_QUERY_DATA_PIPELINE_STATISTICS counters{};
        if(c->GetData(query.Get(),&counters,sizeof(counters),D3D11_ASYNC_GETDATA_DONOTFLUSH)!=S_OK)return false;
        char line[300];
        std::snprintf(line,sizeof(line),"pass=%d draw=%u patches=%llu ds=%llu raster=%llu fragments=%llu",
            int(masked),sample,counters.IAPrimitives,counters.DSInvocations,counters.CPrimitives,counters.PSInvocations);
        WriteRuntimeDiagnostic("sea_visibility",line);
        query.Reset();
    }
    if(++sample%13!=2)return false;
    D3D11_QUERY_DESC desc{D3D11_QUERY_PIPELINE_STATISTICS,0};
    if(FAILED(g_renderer.device->CreateQuery(&desc,&query)))return false;
    c->Begin(query.Get());
    return true;
}
inline void Draw(ID3D11DeviceContext* c, UINT count,UINT first,bool visible){
    ComPtr<ID3D11DepthStencilState> priorDepth;
    UINT ref=0;
    if(visible && Enabled()){
        c->OMGetDepthStencilState(&priorDepth,&ref);
        if(priorDepth.Get()!=g_renderer.depthState.Get())priorDepth.Reset();
    }
    if(priorDepth && Frame45::plan.on && surfaceSamples.Draw(c,count,first))return;
    if(priorDepth) {
        ComPtr<ID3D11PixelShader> mainPS;
        ComPtr<ID3D11BlendState> blend;
        FLOAT factors[4]{};
        UINT mask;
        c->PSGetShader(&mainPS,nullptr,nullptr);
        c->OMGetBlendState(&blend,factors,&mask);
        c->OMSetDepthStencilState(writeNear.Get(),Bit);
        c->OMSetBlendState(depthOnly.Get(),nullptr,mask);
        c->PSSetShader(hullMask.Get(),nullptr,0);
        c->DrawIndexed(count,first,0);
        c->PSSetShader(mainPS.Get(),nullptr,0);
        c->OMSetBlendState(blend.Get(),factors,mask);
        c->OMSetDepthStencilState(shadeNear.Get(),Bit);
    }
    static const bool stats=GetEnvironmentVariableW(L"PIRATEDX_SEALIGHT_COUNTERS",nullptr,0)>0 ||
        GetEnvironmentVariableW(L"PIRATEDX_R25_COUNTERS",nullptr,0)>0;
    static ComPtr<ID3D11Query> query;
    const bool record=stats && visible && colorPhase && Count(c,priorDepth!=nullptr,query);
    c->DrawIndexed(count,first,0);
    if(record)c->End(query.Get());
    if(priorDepth)c->OMSetDepthStencilState(priorDepth.Get(),ref);
}
}

