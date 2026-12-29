#pragma once
#include "pirate_render_cloud_noise_original_cpu.h"
#include <d3d11.h>
#include <wrl/client.h>

namespace PirateRender
{
struct OriginalCloudNoiseTextureDx11
{
    Microsoft::WRL::ComPtr<ID3D11Texture3D> texture;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> srv;
};
// This is the original production operation, used by BOTH runtime LoadNoise
// and the build-time full-mip exporter. The context remains the actual immediate
// owner. No CPU filter, shader replacement, reduced level set or fallback device.
inline OriginalCloudNoiseTextureDx11 CreateOriginalCloudNoiseTextureDx11(
    ID3D11Device* device,ID3D11DeviceContext* context,const OriginalCloudNoiseCpu& source)
{
    using OriginalCloudNoiseDetail::Require;
    Require(device && context && context->GetType()==D3D11_DEVICE_CONTEXT_IMMEDIATE,
        "Original cloud texture needs its actual immediate D3D11 device/context.");
    Microsoft::WRL::ComPtr<ID3D11Device> contextDevice;context->GetDevice(&contextDevice);
    Require(contextDevice.Get()==device,"Original cloud context belongs to another device.");
    const UINT n=source.Size();
    Require((n==64 || n==32) && source.TopLevel().size()==std::size_t(n)*n*n*4 &&
        source.SourceSha256()==OriginalCloudNoiseDetail::ExpectedSourceSha(n),
        "Original cloud texture lost the immutable CVN source.");
    D3D11_TEXTURE3D_DESC desc{};
    desc.Width=desc.Height=desc.Depth=n;desc.MipLevels=0;
    desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;desc.Usage=D3D11_USAGE_DEFAULT;
    desc.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_RENDER_TARGET;
    desc.MiscFlags=D3D11_RESOURCE_MISC_GENERATE_MIPS;
    OriginalCloudNoiseTextureDx11 result;
    Require(SUCCEEDED(device->CreateTexture3D(&desc,nullptr,&result.texture)) &&
        SUCCEEDED(device->CreateShaderResourceView(result.texture.Get(),nullptr,&result.srv)),
        "Original cloud 3D noise texture creation failed.");
    context->UpdateSubresource(result.texture.Get(),0,nullptr,source.TopLevel().data(),n*4,n*n*4);
    context->GenerateMips(result.srv.Get());
    return result; // Recording the operation is not a completion/readback receipt.
}
} // namespace PirateRender
