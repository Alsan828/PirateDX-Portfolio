#pragma once
#include "pirate_cabin_room_original84h_cpu.h"

namespace CabinRoom
{
inline RenderMesh scene;
inline ComPtr<ID3D11Device> sceneDevice;
inline ComPtr<ID3D11DepthStencilView> depth;
inline UINT depthWidth=0,depthHeight=0,depthSamples=0;
inline void Draw()
{
    DrawHudQuad(g_hudDarkMesh,0,0,1,1);
    if(g_marinerCabin){
        const auto frame=Layout();
        DrawMenuBackgroundLayerUv(g_marinerCabin.Get(),.5f,.5f,frame.w,frame.h,0,false,0,0,1,1);
        return;
    }
    if(sceneDevice.Get()!=g_renderer.device.Get())
    {scene={};depth.Reset();sceneDevice=g_renderer.device;}
    if(!scene.vertexBuffer)scene=CreateRenderMesh(Build());
    // Use our own depth surface. Clearing or writing the voyage's depth would
    // corrupt later passes; all OM targets and the depth state are restored.
    ComPtr<ID3D11RenderTargetView> targets[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT];
    ID3D11RenderTargetView* raw[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT]{};
    ComPtr<ID3D11DepthStencilView> previousDepth;
    g_renderer.context->OMGetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT,raw,&previousDepth);
    for(UINT i=0;i<D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT;++i)targets[i].Attach(raw[i]);
    if(!raw[0])return;
    ComPtr<ID3D11Resource> resource;raw[0]->GetResource(&resource);
    ComPtr<ID3D11Texture2D> target;ThrowIfFailed(resource.As(&target),"Cabin color target");
    D3D11_TEXTURE2D_DESC targetDesc{};target->GetDesc(&targetDesc);
    if(!depth||depthWidth!=targetDesc.Width||depthHeight!=targetDesc.Height||depthSamples!=targetDesc.SampleDesc.Count){
        D3D11_TEXTURE2D_DESC desc=targetDesc;desc.Format=DXGI_FORMAT_D24_UNORM_S8_UINT;
        desc.MipLevels=1;desc.ArraySize=1;desc.BindFlags=D3D11_BIND_DEPTH_STENCIL;
        desc.Usage=D3D11_USAGE_DEFAULT;desc.CPUAccessFlags=0;desc.MiscFlags=0;
        ComPtr<ID3D11Texture2D> texture;ComPtr<ID3D11DepthStencilView> next;
        ThrowIfFailed(g_renderer.device->CreateTexture2D(&desc,nullptr,&texture),"Cabin depth texture");
        ThrowIfFailed(g_renderer.device->CreateDepthStencilView(texture.Get(),nullptr,&next),"Cabin depth view");
        depth=next;depthWidth=desc.Width;depthHeight=desc.Height;depthSamples=desc.SampleDesc.Count;}
    ComPtr<ID3D11DepthStencilState> previousState;UINT stencil=0;
    g_renderer.context->OMGetDepthStencilState(&previousState,&stencil);
    // Cabin color is UI; do not write the voyage's auxiliary MRT surfaces.
    g_renderer.context->OMSetRenderTargets(1,raw,depth.Get());
    g_renderer.context->ClearDepthStencilView(depth.Get(),D3D11_CLEAR_DEPTH|D3D11_CLEAR_STENCIL,1,0);
    g_renderer.context->OMSetDepthStencilState(g_renderer.depthState.Get(),0);
    const auto f=Layout();Object object;object.mesh=scene;object.scale={f.w,f.h,1};
    DrawUnlitObject(object,XMMatrixIdentity(),XMMatrixIdentity());
    g_renderer.context->OMSetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT,raw,previousDepth.Get());
    g_renderer.context->OMSetDepthStencilState(previousState.Get(),stencil);
}
}
