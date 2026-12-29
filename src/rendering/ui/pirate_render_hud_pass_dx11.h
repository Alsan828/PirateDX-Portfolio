#pragma once

#include "pirate_render_hud_pass.h"
#include <d3d11.h>

struct HudBindingsDX11
{
    ID3D11DeviceContext* context = nullptr;
    ID3D11RenderTargetView* target = nullptr;
    ID3D11RasterizerState* raster = nullptr;
    ID3D11InputLayout* layout = nullptr;
    ID3D11VertexShader* vs = nullptr;
    ID3D11PixelShader* ps = nullptr;
    ID3D11Buffer* constants = nullptr;
    ID3D11DepthStencilState* depth = nullptr;
};

inline void BeginHudPassDX11(const PirateRender::HudPassDescription& pass, const HudBindingsDX11& bindings)
{
    // Pure backend binding; the caller supplies this invocation's resources.
    auto* context = bindings.context;
    context->OMSetRenderTargets(1, &bindings.target, nullptr);
    if (pass.colorLoad == PirateRender::ColorLoad::Clear)
        context->ClearRenderTargetView(bindings.target, pass.clearColor.data());
    D3D11_VIEWPORT viewport{};
    viewport.Width = pass.width;
    viewport.Height = pass.height;
    viewport.MaxDepth = 1.0f;
    context->RSSetViewports(1, &viewport);
    context->RSSetState(bindings.raster);
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    context->IASetInputLayout(bindings.layout);
    context->VSSetShader(bindings.vs, nullptr, 0);
    context->HSSetShader(nullptr, nullptr, 0);
    context->DSSetShader(nullptr, nullptr, 0);
    context->GSSetShader(nullptr, nullptr, 0);
    context->PSSetShader(bindings.ps, nullptr, 0);
    ID3D11Buffer* constants = bindings.constants;
    context->VSSetConstantBuffers(0, 1, &constants);
    context->PSSetConstantBuffers(0, 1, &constants);
    context->OMSetBlendState(nullptr, nullptr, 0xffffffff);
    context->OMSetDepthStencilState(bindings.depth, 0);
}
