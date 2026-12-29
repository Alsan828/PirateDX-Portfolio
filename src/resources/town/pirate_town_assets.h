#pragma once

// DX11 town texture upload. CPU PTOWN layout and loading are in pirate_town_asset_data.h.
#include <d3d11.h>
#include <wrl/client.h>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <vector>
#include "pirate_town_asset_data.h"
#include "pirate_town_texture_source_cpu75b.h"

namespace pirate::town
{
using Microsoft::WRL::ComPtr;

// Upload an already validated, privately owned PTEX image on the device owner thread.
// The original synchronous reader uses the same sink and retention policy.
inline ComPtr<ID3D11ShaderResourceView> UploadTextureImage(ID3D11Device* device,
    const std::filesystem::path& path, TextureImage& image, TexturePtexIdentityCpu75b identity75b,
    std::shared_ptr<const TexturePtexSourceCpu75b>* source75b = nullptr,
    const std::shared_ptr<TexturePtexSourceBudgetCpu75b>& sourceBudget75b = {})
{
    if (!device) throw std::runtime_error("Town texture upload requires a D3D device");
    std::vector<D3D11_SUBRESOURCE_DATA> initial(image.mips.size());
    for (size_t i = 0; i < image.mips.size(); ++i)
    {
        const auto& mip = image.mips[i];
        initial[i].pSysMem = mip.pixels.data();
        initial[i].SysMemPitch = mip.width * 4;
    }
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = image.width; desc.Height = image.height;
    desc.MipLevels = static_cast<UINT>(image.mips.size()); desc.ArraySize = 1;
    desc.Format = image.kind == 0 ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_IMMUTABLE;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    TownLoadObservation::Scope createTexture("create_texture2d",path,image.kind,reinterpret_cast<uintptr_t>(device));
    for(const auto& mip:image.mips)createTexture.bytes+=mip.pixels.size();
    const uint64_t uploadBytes=createTexture.bytes;
    ComPtr<ID3D11Texture2D> texture;
    if (FAILED(device->CreateTexture2D(&desc, initial.data(), &texture))) throw std::runtime_error("Town texture GPU upload failed");
    createTexture.Finish(true,identity75b.sourceFnv64);
    TownLoadObservation::Scope createView("create_srv",path,image.kind,reinterpret_cast<uintptr_t>(device));
    ComPtr<ID3D11ShaderResourceView> srv;
    if (FAILED(device->CreateShaderResourceView(texture.Get(), nullptr, &srv))) throw std::runtime_error("Town texture view creation failed");
    createView.Finish(true,identity75b.sourceFnv64);
    if(TownLoadObservation::enabled.load(std::memory_order_relaxed)){
        D3D11_SHADER_RESOURCE_VIEW_DESC viewDesc{};srv->GetDesc(&viewDesc);
        const TownLoadObservation::Descriptor observed{desc.Width,desc.Height,desc.MipLevels,desc.ArraySize,
            uint64_t(desc.Format),desc.SampleDesc.Count,desc.SampleDesc.Quality,uint64_t(desc.Usage),desc.BindFlags,desc.CPUAccessFlags,
            desc.MiscFlags,uint64_t(viewDesc.Format),uint64_t(viewDesc.ViewDimension),viewDesc.Texture2D.MostDetailedMip,viewDesc.Texture2D.MipLevels,0};
        TownLoadObservation::Upload(reinterpret_cast<uintptr_t>(srv.Get()),reinterpret_cast<uintptr_t>(device),
            path,image.kind,identity75b.sourceFnv64,uploadBytes,observed);
    }
    if (source75b) *source75b = RetainTexturePtexSourceCpu75b(image, path, identity75b, sourceBudget75b);
    return srv;
}

inline ComPtr<ID3D11ShaderResourceView> LoadTexture(ID3D11Device* device, const std::filesystem::path& path, uint32_t expectedKind,
    std::shared_ptr<const TexturePtexSourceCpu75b>* source75b = nullptr,
    const std::shared_ptr<TexturePtexSourceBudgetCpu75b>& sourceBudget75b = {})
{
    if (!device) throw std::runtime_error("Town texture upload requires a D3D device");
    TexturePtexIdentityCpu75b identity75b;
    TextureImage image = ReadTexturePtex(path, expectedKind, source75b ? &identity75b : nullptr);
    return UploadTextureImage(device,path,image,identity75b,source75b,sourceBudget75b);
}

} // namespace pirate::town
