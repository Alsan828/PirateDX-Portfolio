#pragma once
namespace PirateGraphicsDX11
{
// Diagnostic-only full-screen work. Restore every pipeline binding this helper
// changes so the surrounding atmosphere pass and game HUD retain their owners.
inline void DrawShowcaseQuad(ID3D11ShaderResourceView* source,ID3D11PixelShader* pixel,ID3D11Buffer* parameters,bool depthInputs)
{
    if(!source)return;
    EnsureInspectPipeline();auto* context=g_renderer.context.Get();
    ComPtr<ID3D11VertexShader> vs;ComPtr<ID3D11PixelShader> ps;ComPtr<ID3D11InputLayout> layout;
    ComPtr<ID3D11Buffer> vertex,constants;UINT stride=0,offset=0;
    ComPtr<ID3D11RasterizerState> raster;ComPtr<ID3D11BlendState> blend;
    ComPtr<ID3D11DepthStencilState> depth;UINT stencil=0,mask=0;float factor[4]{};
    std::array<ComPtr<ID3D11ShaderResourceView>,3> resources;
    std::array<ComPtr<ID3D11SamplerState>,2> samplers;
    context->VSGetShader(&vs,nullptr,nullptr);context->PSGetShader(&ps,nullptr,nullptr);
    context->IAGetInputLayout(&layout);context->IAGetVertexBuffers(0,1,&vertex,&stride,&offset);
    context->PSGetConstantBuffers(12,1,&constants);context->RSGetState(&raster);
    context->OMGetBlendState(&blend,factor,&mask);context->OMGetDepthStencilState(&depth,&stencil);
    for(UINT i=0;i<3;++i)context->PSGetShaderResources(3+i,1,&resources[i]);
    for(UINT i=0;i<2;++i)context->PSGetSamplers(1+i,1,&samplers[i]);
    D3D11_PRIMITIVE_TOPOLOGY topology{};context->IAGetPrimitiveTopology(&topology);
    const std::array<PirateRender::UiImageVertex,6> vertices{{{{-1,1},{0,0}},{{1,1},{1,0}},{{1,-1},{1,1}},{{-1,1},{0,0}},{{1,-1},{1,1}},{{-1,-1},{0,1}}}};
    D3D11_MAPPED_SUBRESOURCE mapped{};
    ThrowIfFailed(context->Map(g_renderer.menuBackgroundVertexBuffer.Get(),0,D3D11_MAP_WRITE_DISCARD,0,&mapped),"Showcase quad vertices");
    std::memcpy(mapped.pData,vertices.data(),sizeof(vertices));context->Unmap(g_renderer.menuBackgroundVertexBuffer.Get(),0);
    const UINT quadStride=sizeof(PirateRender::UiImageVertex),quadOffset=0;auto* buffer=g_renderer.menuBackgroundVertexBuffer.Get();
    context->IASetVertexBuffers(0,1,&buffer,&quadStride,&quadOffset);
    context->IASetInputLayout(g_renderer.menuBackgroundInputLayout.Get());context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->VSSetShader(inspectVs.Get(),nullptr,0);context->PSSetShader(pixel,nullptr,0);
    context->PSSetConstantBuffers(12,1,&parameters);
    ID3D11ShaderResourceView* inputs[]={source,depthInputs?g_renderer.depthSrv.Get():nullptr,depthInputs?g_renderer.stylizedNormalMaskSrv.Get():nullptr};
    context->PSSetShaderResources(3,3,inputs);
    ID3D11SamplerState* sample[]={g_renderer.linearSampler.Get(),g_renderer.pointSampler.Get()};context->PSSetSamplers(1,2,sample);
    context->RSSetState(g_renderer.rasterState.Get());context->OMSetBlendState(nullptr,nullptr,0xffffffff);
    context->OMSetDepthStencilState(g_renderer.hudDepthState.Get(),0);context->Draw(6,0);
    for(UINT i=0;i<3;++i){auto* resource=resources[i].Get();context->PSSetShaderResources(3+i,1,&resource);}
    for(UINT i=0;i<2;++i){auto* sampler=samplers[i].Get();context->PSSetSamplers(1+i,1,&sampler);}
    auto* oldConstants=constants.Get();context->PSSetConstantBuffers(12,1,&oldConstants);
    auto* oldVertex=vertex.Get();context->IASetVertexBuffers(0,1,&oldVertex,&stride,&offset);
    context->IASetInputLayout(layout.Get());context->IASetPrimitiveTopology(topology);
    context->VSSetShader(vs.Get(),nullptr,0);context->PSSetShader(ps.Get(),nullptr,0);
    context->RSSetState(raster.Get());context->OMSetBlendState(blend.Get(),factor,mask);context->OMSetDepthStencilState(depth.Get(),stencil);
}
}
void DrawShowcaseAtmosphereCopy()
{
    PirateGraphicsDX11::EnsureInspectPipeline();
    const XMFLOAT4 params{};g_renderer.context->UpdateSubresource(PirateGraphicsDX11::inspectConstants.Get(),0,nullptr,&params,0,0);
    PirateGraphicsDX11::DrawShowcaseQuad(g_renderer.lowResSrv.Get(),PirateGraphicsDX11::inspectPs.Get(),PirateGraphicsDX11::inspectConstants.Get(),false);
}
void RenderShowcasePresent()
{
    const auto& settings=PirateGraphics::showcase;
    if(settings.screenView==0&&settings.exposure==0&&settings.gamma==1&&settings.saturation==1)return;
    using namespace PirateGraphicsDX11;
    EnsureShowcaseShaders();
    auto* context=g_renderer.context.Get();
    ComPtr<ID3D11RenderTargetView> target;ComPtr<ID3D11DepthStencilView> depth;
    context->OMGetRenderTargets(1,&target,&depth);if(!target)return;
    ComPtr<ID3D11Resource> color;target->GetResource(&color);ComPtr<ID3D11Texture2D> texture;
    if(FAILED(color.As(&texture)))return;
    D3D11_TEXTURE2D_DESC desc{};texture->GetDesc(&desc);
    D3D11_TEXTURE2D_DESC previous{};if(screenCopy)screenCopy->GetDesc(&previous);
    if(!screenCopy||desc.Width!=previous.Width||desc.Height!=previous.Height||desc.Format!=previous.Format) {
        screenCopySrv.Reset();screenCopy.Reset();
        desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;desc.Usage=D3D11_USAGE_DEFAULT;desc.CPUAccessFlags=desc.MiscFlags=0;
        ThrowIfFailed(g_renderer.device->CreateTexture2D(&desc,nullptr,&screenCopy),"Showcase final-color copy");
        ThrowIfFailed(g_renderer.device->CreateShaderResourceView(screenCopy.Get(),nullptr,&screenCopySrv),"Showcase final-color view");
    }
    context->OMSetRenderTargets(0,nullptr,nullptr);context->CopyResource(screenCopy.Get(),color.Get());
    auto* output=target.Get();context->OMSetRenderTargets(1,&output,depth.Get());
    const XMFLOAT4 parameters[]={{float(settings.screenView),settings.exposure,settings.gamma,settings.saturation},showcaseProjection,showcaseSplits};
    context->UpdateSubresource(showcaseScreenConstants.Get(),0,nullptr,parameters,0,0);
    DrawShowcaseQuad(screenCopySrv.Get(),showcaseScreenPs.Get(),showcaseScreenConstants.Get(),true);
}
