#pragma once

#include "diagnostics/pirate_runtime_log.h"
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <vector>

namespace CloudVolume::OctaAtlas
{
constexpr UINT FirstSlot=94, Side=128, Layers=3*64, Mips=8;
constexpr unsigned EnabledBit=1u<<22, FamilyColorBit=1u<<23;
inline std::array<ComPtr<ID3D11ShaderResourceView>,2> views;
inline bool active=false,attempted=false;
inline bool showFamilies=false,showingFamilies=false;
inline const char* error=nullptr;

inline bool& Requested()
{
    static bool requested=[] {
        wchar_t value[2]{};
        const DWORD length=GetEnvironmentVariableW(L"PIRATEDX_OCTA_CLOUDS",value,2);
        return length==0 || (length==1 && value[0]==L'1');
    }();
    return requested;
}

inline void Reset()
{
    views={};active=false;attempted=false;showingFamilies=false;error=nullptr;
}

// The baker writes DDS_HEADER + DDS_HEADER_DXT10, then a complete row-packed
// mip chain per direction. Validate the fixed contract before creating an SRV.
struct AtlasPixels {
    DXGI_FORMAT format=DXGI_FORMAT_UNKNOWN;
    bool packed=false;
    std::vector<std::uint8_t> bytes;
};

inline bool ReadAtlas(const std::filesystem::path& path,bool lighting,AtlasPixels& image)
{
    std::array<std::uint32_t,37> header{};
    std::ifstream file(path,std::ios::binary|std::ios::ate);
    if(!file)return false;
    const auto length=file.tellg();
    file.seekg(0);
    if(!file.read(reinterpret_cast<char*>(header.data()),sizeof(header)))return false;
    constexpr std::uint32_t ddsMagic=0x20534444u,dx10FourCC=0x30315844u;
    if(header[0]!=ddsMagic || header[1]!=124 || header[3]!=Side || header[4]!=Side ||
       header[7]!=Mips || header[19]!=32 || (header[20]&4u)==0 || header[21]!=dx10FourCC ||
       header[33]!=D3D11_RESOURCE_DIMENSION_TEXTURE2D ||
       header[34]!=0 || header[35]!=Layers)return false;
    constexpr std::uint32_t packedTag=0x4c36434fu; // OC6L
    if(header[8]!=0 && header[8]!=packedTag)return false;
    image.packed=header[8]==packedTag;
    image.format=lighting && image.packed ? DXGI_FORMAT_B5G6R5_UNORM : DXGI_FORMAT_R8G8B8A8_UNORM;
    const UINT stride=image.format==DXGI_FORMAT_B5G6R5_UNORM ? 2u : 4u;
    const size_t bytes=Layers*((4u*Side*Side-1u)/3u)*stride;
    if(header[32]!=image.format || header[5]!=Side*stride || length!=static_cast<std::streamoff>(sizeof(header)+bytes))return false;
    image.bytes.resize(bytes);
    return !!file.read(reinterpret_cast<char*>(image.bytes.data()),static_cast<std::streamsize>(bytes));
}

inline bool UploadAtlas(const AtlasPixels& image,ComPtr<ID3D11ShaderResourceView>& view)
{
    const UINT stride=image.format==DXGI_FORMAT_B5G6R5_UNORM ? 2u : 4u;
    std::array<D3D11_SUBRESOURCE_DATA,Layers*Mips> subresources{};
    std::size_t offset=0;
    for(UINT layer=0;layer<Layers;++layer) {
        for(UINT mip=0;mip<Mips;++mip) {
            const UINT size=Side>>mip;
            subresources[D3D11CalcSubresource(mip,layer,Mips)]={image.bytes.data()+offset,size*stride,size*size*stride};
            offset+=size*size*stride;
        }
    }
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width=Side;desc.Height=Side;desc.MipLevels=Mips;desc.ArraySize=Layers;
    desc.Format=image.format;desc.SampleDesc.Count=1;
    desc.Usage=D3D11_USAGE_IMMUTABLE;desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    ComPtr<ID3D11Texture2D> texture;
    return SUCCEEDED(g_renderer.device->CreateTexture2D(&desc,subresources.data(),&texture)) &&
           SUCCEEDED(g_renderer.device->CreateShaderResourceView(texture.Get(),nullptr,&view));
}

inline void PrepareLighting(AtlasPixels& optics,AtlasPixels& lighting)
{
    if(!lighting.packed) {
        // Legacy files keep the illumination mean beside the three coefficients.
        // Move it once at load time so every shader uses the same layout.
        for(size_t i=0;i<lighting.bytes.size();i+=4) {
            optics.bytes[i+1]=lighting.bytes[i];
            lighting.bytes[i]=lighting.bytes[i+1];
            lighting.bytes[i+1]=lighting.bytes[i+2];
            lighting.bytes[i+2]=lighting.bytes[i+3];
            lighting.bytes[i+3]=255;
        }
        return;
    }
    UINT support=0;
    constexpr UINT required=D3D11_FORMAT_SUPPORT_TEXTURE2D|D3D11_FORMAT_SUPPORT_SHADER_SAMPLE;
    if(SUCCEEDED(g_renderer.device->CheckFormatSupport(lighting.format,&support)) && (support&required)==required)return;
    // Preserve the voyage on DX11 devices without a filterable B5G6R5 texture.
    std::vector<std::uint8_t> rgba(lighting.bytes.size()*2);
    for(size_t i=0;i<lighting.bytes.size();i+=2) {
        const UINT rgb=lighting.bytes[i]|(UINT(lighting.bytes[i+1])<<8);
        rgba[i*2]=static_cast<std::uint8_t>(((rgb>>11)*255+15)/31);
        rgba[i*2+1]=static_cast<std::uint8_t>((((rgb>>5)&63)*255+31)/63);
        rgba[i*2+2]=static_cast<std::uint8_t>(((rgb&31)*255+15)/31);
        rgba[i*2+3]=255;
    }
    lighting.bytes.swap(rgba);
    lighting.format=DXGI_FORMAT_R8G8B8A8_UNORM;
}

inline void Load()
{
    attempted=true;
    wchar_t module[32768]{};
    const DWORD length=GetModuleFileNameW(nullptr,module,static_cast<DWORD>(std::size(module)));
    if(!length || length>=std::size(module))error="Executable directory unavailable";
    else {
        const auto assets=std::filesystem::path(module).parent_path()/L"assets"/L"cloud_octa";
        std::array<ComPtr<ID3D11ShaderResourceView>,2> loaded;
        AtlasPixels optics,lighting;
        if(!ReadAtlas(assets/L"r8_group_optics.dds",false,optics))error="Could not load r8_group_optics.dds";
        else if(!ReadAtlas(assets/L"r8_group_light.dds",true,lighting))error="Could not load r8_group_light.dds";
        else if(optics.packed!=lighting.packed)error="Mismatched octahedral atlas layout";
        else {
            PrepareLighting(optics,lighting);
            if(UploadAtlas(optics,loaded[0]) && UploadAtlas(lighting,loaded[1])) {
                views=std::move(loaded);
                WriteRuntimeDiagnostic("cloud-octa-light",lighting.format==DXGI_FORMAT_B5G6R5_UNORM?"B5G6R5":"RGBA8");
            } else error="Could not upload octahedral cloud arrays";
        }
    }
    WriteRuntimeDiagnostic("cloud-octa-atlas",error?error:"Loaded 3 R8 families (64 directions, 8 mips each)");
}

inline bool Bind(PostProcessConstantBuffer& cb,bool eligible)
{
    const bool previous=active,previousColors=showingFamilies;
    if(!Requested()) {attempted=false;error=nullptr;}
    const bool enabled=Requested() && eligible;
    if(enabled && !views[0] && !attempted)Load();
    active=enabled && views[0] && views[1];
    if(active) {
        ID3D11ShaderResourceView* both[]={views[0].Get(),views[1].Get()};
        g_renderer.context->PSSetShaderResources(FirstSlot,2,both);
    }
    showingFamilies=active && showFamilies;
    const unsigned flags=static_cast<unsigned>(cb.cloudVolumeReconstructionParams.w)&~(EnabledBit|FamilyColorBit);
    cb.cloudVolumeReconstructionParams.w=static_cast<float>(active ? flags|EnabledBit : flags);
    if(showingFamilies)cb.cloudVolumeReconstructionParams.w=static_cast<float>(flags|EnabledBit|FamilyColorBit);
    if(previous!=active)
        WriteRuntimeDiagnostic("cloud-octa-mode",active?"Hybrid distant R8 groups":"Original distant R8 groups");
    return previous!=active || previousColors!=showingFamilies;
}

inline void Unbind()
{
    if(active) {
        ID3D11ShaderResourceView* empty[2]{};
        g_renderer.context->PSSetShaderResources(FirstSlot,2,empty);
    }
}
}
