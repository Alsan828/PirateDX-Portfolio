#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <d3d11.h>
#include <DirectXMath.h>
#include <wrl/client.h>
#include "pirate_lens_flare_settings.h"
#include "pirate_lens_flare_shader.h"

namespace LensFlare
{
using Microsoft::WRL::ComPtr;
using namespace DirectX;
struct Constants
{
    XMFLOAT4 sun{}, controls{}, optical{};
};
static_assert(sizeof(Constants)==48,"Lens flare owns a separate three-register b0");
inline ComPtr<ID3D11Device> device;
inline ComPtr<ID3D11VertexShader> visibilityVs, flareVs;
inline ComPtr<ID3D11PixelShader> visibilityPs, flarePs;
inline ComPtr<ID3D11Buffer> constants;
inline ComPtr<ID3D11Texture2D> visibilityTexture;
inline ComPtr<ID3D11RenderTargetView> visibilityRtv;
inline ComPtr<ID3D11ShaderResourceView> visibilitySrv;
inline ComPtr<ID3D11BlendState> additive;
inline ComPtr<ID3D11DepthStencilState> noDepth;
inline ComPtr<ID3D11RasterizerState> rasterizer;
inline ComPtr<ID3D11SamplerState> linearClamp;

inline void Reset()
{
    visibilityVs.Reset();flareVs.Reset();visibilityPs.Reset();flarePs.Reset();
    constants.Reset();visibilitySrv.Reset();visibilityRtv.Reset();visibilityTexture.Reset();
    additive.Reset();noDepth.Reset();rasterizer.Reset();linearClamp.Reset();device.Reset();
}

// Called with the engine's cached/precompiled shader blobs at graphics startup.
// Reinitialization on device recreation releases every old-device resource.
inline void Initialize(ID3D11Device* next,ID3DBlob* visVs,ID3DBlob* visPs,ID3DBlob* drawVs,ID3DBlob* drawPs)
{
    Reset();
    ThrowIfFailed(next->CreateVertexShader(visVs->GetBufferPointer(),visVs->GetBufferSize(),nullptr,&visibilityVs),"Lens visibility VS");
    ThrowIfFailed(next->CreatePixelShader(visPs->GetBufferPointer(),visPs->GetBufferSize(),nullptr,&visibilityPs),"Lens visibility PS");
    ThrowIfFailed(next->CreateVertexShader(drawVs->GetBufferPointer(),drawVs->GetBufferSize(),nullptr,&flareVs),"Lens flare VS");
    ThrowIfFailed(next->CreatePixelShader(drawPs->GetBufferPointer(),drawPs->GetBufferSize(),nullptr,&flarePs),"Lens flare PS");
    D3D11_BUFFER_DESC buffer{};buffer.ByteWidth=sizeof(Constants);buffer.Usage=D3D11_USAGE_DEFAULT;
    buffer.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
    ThrowIfFailed(next->CreateBuffer(&buffer,nullptr,&constants),"Lens flare constants");
    D3D11_TEXTURE2D_DESC texture{};texture.Width=texture.Height=texture.MipLevels=texture.ArraySize=1;
    texture.Format=DXGI_FORMAT_R16_FLOAT;texture.SampleDesc.Count=1;
    texture.BindFlags=D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE;
    ThrowIfFailed(next->CreateTexture2D(&texture,nullptr,&visibilityTexture),"Lens visibility target");
    ThrowIfFailed(next->CreateRenderTargetView(visibilityTexture.Get(),nullptr,&visibilityRtv),"Lens visibility RTV");
    ThrowIfFailed(next->CreateShaderResourceView(visibilityTexture.Get(),nullptr,&visibilitySrv),"Lens visibility SRV");
    D3D11_BLEND_DESC blend{};auto& target=blend.RenderTarget[0];
    target.BlendEnable=TRUE;target.SrcBlend=D3D11_BLEND_ONE;target.DestBlend=D3D11_BLEND_ONE;
    target.BlendOp=D3D11_BLEND_OP_ADD;target.SrcBlendAlpha=D3D11_BLEND_ZERO;
    target.DestBlendAlpha=D3D11_BLEND_ONE;target.BlendOpAlpha=D3D11_BLEND_OP_ADD;
    target.RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_RED|D3D11_COLOR_WRITE_ENABLE_GREEN|D3D11_COLOR_WRITE_ENABLE_BLUE;
    ThrowIfFailed(next->CreateBlendState(&blend,&additive),"Lens additive blend");
    D3D11_DEPTH_STENCIL_DESC depth{};depth.DepthEnable=FALSE;depth.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ZERO;
    depth.DepthFunc=D3D11_COMPARISON_ALWAYS;
    ThrowIfFailed(next->CreateDepthStencilState(&depth,&noDepth),"Lens depth state");
    D3D11_RASTERIZER_DESC raster{};raster.FillMode=D3D11_FILL_SOLID;raster.CullMode=D3D11_CULL_NONE;raster.DepthClipEnable=TRUE;
    ThrowIfFailed(next->CreateRasterizerState(&raster,&rasterizer),"Lens rasterizer");
    D3D11_SAMPLER_DESC sampler{};sampler.Filter=D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
    sampler.AddressU=sampler.AddressV=sampler.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;
    sampler.ComparisonFunc=D3D11_COMPARISON_NEVER;sampler.MaxLOD=D3D11_FLOAT32_MAX;
    ThrowIfFailed(next->CreateSamplerState(&sampler,&linearClamp),"Lens sampler");
    device=next;
}

// No vertex/index buffers or nonzero CB/SRV slots are changed by this pass.
struct PipelineScope
{
    ID3D11DeviceContext* context;
    std::array<ComPtr<ID3D11RenderTargetView>,8> rtvs;
    ComPtr<ID3D11DepthStencilView> dsv;
    ComPtr<ID3D11BlendState> blend;FLOAT blendFactor[4]{};UINT sampleMask=0;
    ComPtr<ID3D11DepthStencilState> depth;UINT stencilRef=0;
    ComPtr<ID3D11RasterizerState> raster;
    std::array<D3D11_VIEWPORT,D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE> viewports{};
    UINT viewportCount=static_cast<UINT>(viewports.size());
    ComPtr<ID3D11InputLayout> layout;D3D11_PRIMITIVE_TOPOLOGY topology{};
    ComPtr<ID3D11VertexShader> vs;ComPtr<ID3D11PixelShader> ps;
    ComPtr<ID3D11GeometryShader> gs;ComPtr<ID3D11HullShader> hs;ComPtr<ID3D11DomainShader> ds;
    ComPtr<ID3D11Buffer> vsCb,psCb;
    std::array<ComPtr<ID3D11ShaderResourceView>,3> srvs;
    ComPtr<ID3D11SamplerState> sampler;
    explicit PipelineScope(ID3D11DeviceContext* c):context(c)
    {
        ID3D11RenderTargetView* targets[8]{};context->OMGetRenderTargets(8,targets,&dsv);
        for(size_t i=0;i<rtvs.size();++i)rtvs[i].Attach(targets[i]);
        context->OMGetBlendState(&blend,blendFactor,&sampleMask);context->OMGetDepthStencilState(&depth,&stencilRef);
        context->RSGetState(&raster);context->RSGetViewports(&viewportCount,viewports.data());
        context->IAGetInputLayout(&layout);context->IAGetPrimitiveTopology(&topology);
        context->VSGetShader(&vs,nullptr,nullptr);context->PSGetShader(&ps,nullptr,nullptr);
        context->GSGetShader(&gs,nullptr,nullptr);context->HSGetShader(&hs,nullptr,nullptr);context->DSGetShader(&ds,nullptr,nullptr);
        context->VSGetConstantBuffers(0,1,&vsCb);context->PSGetConstantBuffers(0,1,&psCb);
        ID3D11ShaderResourceView* resources[3]{};context->PSGetShaderResources(0,3,resources);
        for(size_t i=0;i<srvs.size();++i)srvs[i].Attach(resources[i]);
        context->PSGetSamplers(0,1,&sampler);
    }
    ~PipelineScope()
    {
        ID3D11ShaderResourceView* empty[3]{};context->PSSetShaderResources(0,3,empty);
        context->OMSetRenderTargets(0,nullptr,nullptr);
        ID3D11RenderTargetView* targets[8]{};for(size_t i=0;i<rtvs.size();++i)targets[i]=rtvs[i].Get();
        context->OMSetRenderTargets(8,targets,dsv.Get());
        context->OMSetBlendState(blend.Get(),blendFactor,sampleMask);context->OMSetDepthStencilState(depth.Get(),stencilRef);
        context->RSSetState(raster.Get());context->RSSetViewports(viewportCount,viewports.data());
        context->IASetInputLayout(layout.Get());context->IASetPrimitiveTopology(topology);
        context->VSSetShader(vs.Get(),nullptr,0);context->PSSetShader(ps.Get(),nullptr,0);
        context->GSSetShader(gs.Get(),nullptr,0);context->HSSetShader(hs.Get(),nullptr,0);context->DSSetShader(ds.Get(),nullptr,0);
        ID3D11Buffer* buffer=vsCb.Get();context->VSSetConstantBuffers(0,1,&buffer);
        buffer=psCb.Get();context->PSSetConstantBuffers(0,1,&buffer);
        ID3D11ShaderResourceView* resources[3]{};for(size_t i=0;i<srvs.size();++i)resources[i]=srvs[i].Get();
        context->PSSetShaderResources(0,3,resources);
        ID3D11SamplerState* previousSampler=sampler.Get();context->PSSetSamplers(0,1,&previousSampler);
    }
    PipelineScope(const PipelineScope&)=delete;
};

inline float Safe(float value,float maximum,float fallback)
{return std::isfinite(value)?std::clamp(value,0.0f,maximum):fallback;}

inline void Draw(const XMMATRIX& view,const XMMATRIX& projection,const XMFLOAT3& sunDirection,
    float sunVisibility,float cloudDim,bool enabled,bool atmosphereAlphaValid,bool offshore=false)
{
    if(!enabled||!settings.enabled||!constants||device.Get()!=g_renderer.device.Get()||
        !g_renderer.depthSrv||!g_renderer.postProcessRtv||
        (atmosphereAlphaValid&&!g_renderer.atmosphereSrv)||
        !SceneRenderWidth()||!SceneRenderHeight())return;
    const float intensity=Safe(settings.intensity,5,1);
    if(intensity<=0||!std::isfinite(sunVisibility)||sunVisibility<=0.015f||sunDirection.y<=0)return;
    const auto direction=XMVector3TransformNormal(XMLoadFloat3(&sunDirection),view);
    XMFLOAT3 viewSun{};XMStoreFloat3(&viewSun,direction);
    if(!std::isfinite(viewSun.z)||viewSun.z<=0.001f)return;
    XMFLOAT4 clip{};XMStoreFloat4(&clip,XMVector4Transform(XMVectorSetW(direction,1),projection));
    if(!std::isfinite(clip.x)||!std::isfinite(clip.y)||!std::isfinite(clip.w)||clip.w<=0.001f)return;
    const float u=clip.x/clip.w*0.5f+0.5f,v=0.5f-clip.y/clip.w*0.5f;
    const float edge=std::min({u,1-u,v,1-v});
    if(edge<=0)return;
    const float edgeFade=std::clamp(edge/.08f,0.0f,1.0f);
    const float horizonFade=std::clamp(sunDirection.y/.06f,0.0f,1.0f);
    XMFLOAT4X4 project{};XMStoreFloat4x4(&project,projection);
    const float discRadius=.58f*5.4f*sunVisibility*(.88f+cloudDim*.12f)*1.5f;
    Constants cb;
    cb.sun={u,v,std::abs(project._11)*discRadius/(488.0f*viewSun.z),
        std::abs(project._22)*discRadius/(488.0f*viewSun.z)};
    cb.controls={float(SceneRenderWidth())/float(SceneRenderHeight()),intensity*sunVisibility*
        edgeFade*edgeFade*(3-2*edgeFade)*horizonFade,
        Safe(settings.colorStrength,2,1),std::max(.25f,Safe(settings.ghostSize,3,1))};
    cb.optical={Safe(settings.glareStrength,3,.6f),Safe(settings.ringStrength,3,.5f),atmosphereAlphaValid?1.0f:0.0f,0};
    if(offshore){
        // The bright part of the disc seeds the local veil. A coated
        // lens produces much weaker internal reflections, particularly
        // when the sun is grazing the horizon through wet air.
        const float solar=std::clamp((sunDirection.y-.02f)/.26f,0.f,1.f);
        const float passage=(.055f+.127f*solar)*(.61f+.39f*std::clamp(cloudDim,0.f,1.f));
        cb.controls.y*=passage;
        cb.controls.z*=.42f;
        cb.controls.w*=.87f;
        cb.optical.x*=.46f/passage;
        cb.optical.y*=.39f;
    }
    auto* context=g_renderer.context.Get();
    PipelineScope restore(context);
    context->UpdateSubresource(constants.Get(),0,nullptr,&cb,0,0);
    ID3D11Buffer* buffer=constants.Get();context->VSSetConstantBuffers(0,1,&buffer);context->PSSetConstantBuffers(0,1,&buffer);
    context->IASetInputLayout(nullptr);context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->GSSetShader(nullptr,nullptr,0);context->HSSetShader(nullptr,nullptr,0);context->DSSetShader(nullptr,nullptr,0);
    context->RSSetState(rasterizer.Get());context->OMSetDepthStencilState(noDepth.Get(),0);
    context->OMSetRenderTargets(1,visibilityRtv.GetAddressOf(),nullptr);
    context->OMSetBlendState(nullptr,nullptr,0xffffffff);
    D3D11_VIEWPORT viewport{0,0,1,1,0,1};context->RSSetViewports(1,&viewport);
    ID3D11ShaderResourceView* sources[3]={g_renderer.depthSrv.Get(),
        atmosphereAlphaValid?g_renderer.atmosphereSrv.Get():nullptr,nullptr};
    context->PSSetShaderResources(0,3,sources);
    ID3D11SamplerState* sampler=linearClamp.Get();context->PSSetSamplers(0,1,&sampler);
    context->VSSetShader(visibilityVs.Get(),nullptr,0);context->PSSetShader(visibilityPs.Get(),nullptr,0);
    context->Draw(3,0);
    context->OMSetRenderTargets(1,g_renderer.postProcessRtv.GetAddressOf(),nullptr);
    sources[0]=sources[1]=nullptr;sources[2]=visibilitySrv.Get();context->PSSetShaderResources(0,3,sources);
    viewport.Width=float(SceneRenderWidth());viewport.Height=float(SceneRenderHeight());context->RSSetViewports(1,&viewport);
    context->OMSetBlendState(additive.Get(),nullptr,0xffffffff);
    context->VSSetShader(flareVs.Get(),nullptr,0);context->PSSetShader(flarePs.Get(),nullptr,0);
    context->DrawInstanced(6,9,0,0);
}
}
