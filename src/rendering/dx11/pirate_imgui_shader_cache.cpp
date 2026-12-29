#include "pirate_imgui_shader_cache.h"
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <cstdint>

HRESULT PirateCompileImGuiShader(LPCVOID source, SIZE_T size, LPCSTR name,
    const D3D_SHADER_MACRO* defines, ID3DInclude* include, LPCSTR entry, LPCSTR target,
    UINT flags, UINT flags2, ID3DBlob** code, ID3DBlob** errors)
{
    if (!source || !entry || !target || !code) return E_INVALIDARG;
    *code=nullptr;if(errors)*errors=nullptr;
    std::uint64_t hash=1469598103934665603ull;
    const auto add=[&](const char* data,SIZE_T length) {
        for(SIZE_T i=0;i<length;++i){hash^=static_cast<unsigned char>(data[i]);hash*=1099511628211ull;}
    };
    add(static_cast<const char*>(source),size);add(entry,std::char_traits<char>::length(entry));add(target,std::char_traits<char>::length(target));
    hash^=flags;hash*=1099511628211ull;
    std::ostringstream file;file<<std::hex<<std::setw(16)<<std::setfill('0')<<hash<<'_'<<entry<<'_'<<target<<".cso";
    wchar_t exe[32768]{};const DWORD length=GetModuleFileNameW(nullptr,exe,32768);
    if(length&&length<32768&&!defines&&!include&&!flags2) {
        std::ifstream input(std::filesystem::path(exe).parent_path()/L"shader_cache"/file.str(),std::ios::binary|std::ios::ate);
        if(input) {
            const auto bytes=input.tellg();
            if(bytes>4&&bytes<16*1024*1024) {
                ID3DBlob* blob=nullptr;
                if(SUCCEEDED(D3DCreateBlob(static_cast<SIZE_T>(bytes),&blob))) {
                    input.seekg(0);input.read(static_cast<char*>(blob->GetBufferPointer()),static_cast<std::streamsize>(bytes));
                    if(input&&std::string(static_cast<char*>(blob->GetBufferPointer()),4)=="DXBC"){*code=blob;return S_OK;}
                    blob->Release();
                }
            }
        }
    }
    // Development fallback; normal builds precompile the exact vendored sources.
    return D3DCompile(source,size,name,defines,include,entry,target,flags,flags2,code,errors);
}
