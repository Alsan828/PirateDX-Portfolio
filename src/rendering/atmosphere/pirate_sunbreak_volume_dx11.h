#pragma once
#include "gameplay/environment/pirate_feather_weather_test.h"

// Runtime assets are local to this selectable weather. The ordinary voyage
// never opens the volume file or creates the four specialized R8 programs.
namespace SunbreakVolumeDx11
{
struct Resources
{
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11ShaderResourceView> density, detail, sunlight;
    ComPtr<ID3D11Buffer> constants;
    std::array<ComPtr<ID3D11PixelShader>,4> programs;
    bool anchored=false;
};
struct Constants { XMFLOAT4 minimumAndDensity, inverseSpanAndReach, originAndForward; };
static_assert(sizeof(Constants)==48);
inline Resources resources;
inline bool rendering=false;

inline bool ReadRaw(const std::filesystem::path& path,std::size_t size,std::vector<std::uint8_t>& bytes)
{
    std::ifstream file(path,std::ios::binary|std::ios::ate);
    if(!file || file.tellg()!=static_cast<std::streamoff>(size))return false;
    bytes.resize(size);
    file.seekg(0);
    return bool(file.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(size)));
}

inline bool Prepare()
{
    auto* device=g_renderer.device.Get();
    if(!device)return false;
    if(resources.device.Get()==device)return true;
    wchar_t exe[32768]{};
    const DWORD length=GetModuleFileNameW(nullptr,exe,DWORD(std::size(exe)));
    if(!length || length>=std::size(exe))return false;
    const auto dir=std::filesystem::path(exe).parent_path()/L"scene";
    constexpr UINT width=192,height=96,depth=224;
    std::vector<std::uint8_t> bytes;
    D3D11_TEXTURE3D_DESC desc{};
    desc.Width=width;desc.Height=height;desc.Depth=depth;desc.MipLevels=1;
    desc.Format=DXGI_FORMAT_R8_UNORM;desc.Usage=D3D11_USAGE_IMMUTABLE;
    desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    Resources next;
    const auto readVolume=[&](const wchar_t* filename,ComPtr<ID3D11ShaderResourceView>& srv) {
        if(!ReadRaw(dir/filename,width*height*depth,bytes))return false;
        D3D11_SUBRESOURCE_DATA data{bytes.data(),width,width*height};
        ComPtr<ID3D11Texture3D> volume;
        return SUCCEEDED(device->CreateTexture3D(&desc,&data,&volume)) &&
               SUCCEEDED(device->CreateShaderResourceView(volume.Get(),nullptr,&srv));
    };
    if(!readVolume(L"sunbreak_density.r8",next.density) ||
       !readVolume(L"sunbreak_sun.r8",next.sunlight))return false;
    constexpr UINT detailWidth=2048,detailHeight=680;
    if(!ReadRaw(dir/L"sunbreak_detail.rg8",detailWidth*detailHeight*2,bytes))return false;
    D3D11_TEXTURE2D_DESC detailDesc{};
    detailDesc.Width=detailWidth;detailDesc.Height=detailHeight;
    detailDesc.MipLevels=1;detailDesc.ArraySize=1;detailDesc.Format=DXGI_FORMAT_R8G8_UNORM;
    detailDesc.SampleDesc.Count=1;detailDesc.Usage=D3D11_USAGE_IMMUTABLE;
    detailDesc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA detailData{bytes.data(),detailWidth*2,0};
    ComPtr<ID3D11Texture2D> detailTexture;
    if(FAILED(device->CreateTexture2D(&detailDesc,&detailData,&detailTexture)) ||
       FAILED(device->CreateShaderResourceView(detailTexture.Get(),nullptr,&next.detail)))return false;
    D3D11_BUFFER_DESC buffer{};
    buffer.ByteWidth=sizeof(Constants);buffer.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
    if(FAILED(device->CreateBuffer(&buffer,nullptr,&next.constants)))return false;
    const wchar_t* files[]={L"Sunbreak_PSAtmosphere.cso",L"Sunbreak_PSCloudVolumeTrace.cso",
        L"Sunbreak_PSAtmosphereCloudVolume.cso",L"Sunbreak_PSAtmosphereCloudVolumeSharedNative.cso"};
    for(std::size_t i=0;i<std::size(files);++i) {
        ComPtr<ID3DBlob> code;
        if(FAILED(D3DReadFileToBlob((dir/files[i]).c_str(),&code)) ||
           FAILED(device->CreatePixelShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,&next.programs[i])))
            return false;
    }
    next.device=device;
    resources=std::move(next);
    return true;
}

inline void SetAnchor(const XMFLOAT2& origin,const XMFLOAT2& forward)
{
    const Constants cb{{-2000.f,60.f,-1500.f,1.f},{1.f/4000.f,1.f/1260.f,1.f/4800.f,5200.f},
        {origin.x,origin.y,forward.x,forward.y}};
    g_renderer.context->UpdateSubresource(resources.constants.Get(),0,nullptr,&cb,0,0);
    resources.anchored=true;
}

// b12 is also used by debug inspection and water. Scope this binding to the
// actual optics passes, including the sea/sun maps submitted by PrepareLayer.
class Binding
{
    ID3D11DeviceContext* context=nullptr;
    ComPtr<ID3D11Buffer> previousConstants;
    std::array<ComPtr<ID3D11ShaderResourceView>,3> previousFields;
public:
    Binding()
    {
        if(!rendering)return;
        context=g_renderer.context.Get();
        context->PSGetConstantBuffers(12,1,previousConstants.GetAddressOf());
        ID3D11ShaderResourceView* previous[3]{};
        context->PSGetShaderResources(34,3,previous);
        for(std::size_t i=0;i<previousFields.size();++i)previousFields[i].Attach(previous[i]);
        context->PSSetConstantBuffers(12,1,resources.constants.GetAddressOf());
        ID3D11ShaderResourceView* fields[]{resources.density.Get(),resources.detail.Get(),resources.sunlight.Get()};
        context->PSSetShaderResources(34,3,fields);
    }
    void Restore()
    {
        if(!context)return;
        ID3D11ShaderResourceView* previous[]{previousFields[0].Get(),previousFields[1].Get(),previousFields[2].Get()};
        context->PSSetShaderResources(34,3,previous);
        context->PSSetConstantBuffers(12,1,previousConstants.GetAddressOf());
        context=nullptr;
    }
    ~Binding() { Restore(); }
};
}
