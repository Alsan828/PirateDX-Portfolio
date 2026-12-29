#pragma once
#include "pirate_render_cloud_noise_original_cpu.h"
#include <algorithm>
#include <cmath>

namespace PirateCloudField
{
using float4 = XMFLOAT4;
using uint = std::uint32_t;
using std::abs;
using std::cos;
using std::floor;
using std::max;
using std::min;
using std::sin;
inline float saturate(float x) { return std::clamp(x, 0.0f, 1.0f); }
inline float lerp(float a, float b, float t) { return a + (b-a)*t; }
inline float smoothstep(float a, float b, float x)
{ const float t=saturate((x-a)/(b-a)); return t*t*(3.0f-2.0f*t); }
// The exact same function is embedded by generate_unified_cloud_shape.py.
inline
#include "pirate_unified_cloud_shape.inl"
#include "pirate_voyage_cloud_bank_shape.inl"

struct Map
{
    static constexpr unsigned Size=256;
    std::vector<std::uint8_t> bytes;
    void Load(const std::filesystem::path& path)
    {
        using namespace PirateRender::OriginalCloudNoiseDetail;
        auto data=ReadFile(path,16+Size*Size*4);
        Require(data.size()==16+Size*Size*4 && std::memcmp(data.data(),"C2N1",4)==0 &&
            U32(data.data()+4)==Size && U32(data.data()+8)==4 && U32(data.data()+12)==1,
            "Unified cloud map format mismatch");
        bytes.assign(data.begin()+16,data.end());
    }
    float4 Sample(float u,float v) const
    {
        const float x=(u-std::floor(u))*Size-.5f,z=(v-std::floor(v))*Size-.5f;
        const int ix=int(std::floor(x)),iz=int(std::floor(z));
        const float tx=x-ix,tz=z-iz;
        float value[4]{};
        for(int c=0;c<4;++c) {
            const auto at=[&](int a,int b) { return bytes[((b+Size)%Size*Size+(a+Size)%Size)*4+c]/255.0f; };
            value[c]=lerp(lerp(at(ix,iz),at(ix+1,iz),tx),lerp(at(ix,iz+1),at(ix+1,iz+1),tx),tz);
        }
        return {value[0],value[1],value[2],value[3]};
    }
};
inline std::shared_ptr<const Map> LoadMap(const wchar_t* name)
{
    wchar_t module[32768]{};
    const DWORD n=GetModuleFileNameW(nullptr,module,static_cast<DWORD>(std::size(module)));
    if(!n || n>=std::size(module))throw std::runtime_error("Cloud map executable path unavailable");
    auto result=std::make_shared<Map>();
    result->Load(std::filesystem::path(module).parent_path()/L"cloud_noise"/name);
    return result;
}
inline ComPtr<ID3D11ShaderResourceView> UploadMap(ID3D11Device* device,ID3D11DeviceContext* context,const Map& map)
{
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width=desc.Height=Map::Size;desc.ArraySize=1;desc.MipLevels=0;
    desc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;desc.SampleDesc.Count=1;
    desc.Usage=D3D11_USAGE_DEFAULT;desc.BindFlags=D3D11_BIND_SHADER_RESOURCE|D3D11_BIND_RENDER_TARGET;
    desc.MiscFlags=D3D11_RESOURCE_MISC_GENERATE_MIPS;
    ComPtr<ID3D11Texture2D> texture;ComPtr<ID3D11ShaderResourceView> srv;
    if(FAILED(device->CreateTexture2D(&desc,nullptr,&texture)) ||
        FAILED(device->CreateShaderResourceView(texture.Get(),nullptr,&srv)))
        throw std::runtime_error("Unified cloud texture creation failed");
    context->UpdateSubresource(texture.Get(),0,nullptr,map.bytes.data(),Map::Size*4,0);
    context->GenerateMips(srv.Get());return srv;
}
}
