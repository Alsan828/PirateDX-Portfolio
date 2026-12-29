#pragma once

#include "pirate_render_ui_texture_dx11.h"
#include <cstring>

struct UiImageBindingsDX11
{
    ID3D11Device* device;
    ID3D11DeviceContext* context;
    PirateRenderDX11::UiTextureRegistry* textures;
    ID3D11Buffer* vertices;
    ID3D11InputLayout* layout;
    ID3D11VertexShader* vs;
    ID3D11PixelShader* ps;
    ID3D11SamplerState* sampler;
    ID3D11BlendState* alphaBlend;
    ID3D11InputLayout* restoreLayout;
    ID3D11VertexShader* restoreVs;
    ID3D11PixelShader* restorePs;
    ID3D11Buffer* restoreConstants;
};

// Inherits the enclosing UI target, viewport, depth and raster states, exactly
// as the original image helper. Not a standalone render pass or async command.
// Book-turn snapshots use resize-owned leases; borrowed raw SRVs remain synchronous only.
inline void SubmitUiImageDX11(const PirateRender::UiImagePacket& packet,
    const UiImageBindingsDX11& b, ID3D11ShaderResourceView* borrowedTexture = nullptr, bool allowUntextured = false)
{
    auto* texture = borrowedTexture;
    if (packet.texture.IsValid())
    {
        const auto* resource = b.textures->Resolve(packet.texture);
        if (!resource || resource->device.Get() != b.device)
            throw std::runtime_error("Invalid UI texture handle or device.");
        texture = resource->view.Get();
    }
    if (!texture && !allowUntextured) return;
    auto* c = b.context;
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(c->Map(b.vertices, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return;
    std::memcpy(mapped.pData, packet.vertices.data(), sizeof(packet.vertices));
    c->Unmap(b.vertices, 0);
    const UINT stride = sizeof(PirateRender::UiImageVertex), offset = 0;
    c->IASetInputLayout(b.layout);
    c->IASetVertexBuffers(0, 1, &b.vertices, &stride, &offset);
    c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    c->VSSetShader(b.vs, nullptr, 0);
    c->PSSetShader(b.ps, nullptr, 0);
    c->PSSetShaderResources(3, 1, &texture);
    c->PSSetSamplers(1, 1, &b.sampler);
    c->OMSetBlendState(packet.blend == PirateRender::UiImageBlend::StraightAlpha ? b.alphaBlend : nullptr, nullptr, 0xffffffff);
    c->Draw(static_cast<UINT>(packet.vertices.size()), 0);
    ID3D11ShaderResourceView* empty = nullptr;
    c->PSSetShaderResources(3, 1, &empty);
    c->IASetInputLayout(b.restoreLayout);
    c->VSSetShader(b.restoreVs, nullptr, 0);
    c->PSSetShader(b.restorePs, nullptr, 0);
    c->VSSetConstantBuffers(0, 1, &b.restoreConstants);
    c->PSSetConstantBuffers(0, 1, &b.restoreConstants);
    c->OMSetBlendState(nullptr, nullptr, 0xffffffff);
}
