#pragma once

// The two original CVN1/v2 source images, read once into immutable CPU storage.
// A valid source is only the original top level; it is NOT a complete mip asset
// or a GPU upload/readiness receipt.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>
#pragma comment(lib, "bcrypt.lib")

namespace PirateRender
{
using OriginalCloudNoiseSha256Cpu = std::array<std::uint8_t,32>;
namespace OriginalCloudNoiseDetail
{
inline void Require(bool value,const char* message)
{ if(!value)throw std::runtime_error(message); }
inline OriginalCloudNoiseSha256Cpu Sha256(const std::uint8_t* bytes,std::size_t size)
{
    Require(bytes && size && size<=std::numeric_limits<ULONG>::max(),"Invalid cloud noise SHA input.");
    std::vector<std::uint8_t> object; // Outlives the CNG handles on every path.
    struct Handles {
        BCRYPT_ALG_HANDLE algorithm=nullptr;BCRYPT_HASH_HANDLE hash=nullptr;
        ~Handles(){if(hash)BCryptDestroyHash(hash);if(algorithm)BCryptCloseAlgorithmProvider(algorithm,0);}
    } handles;
    DWORD objectSize=0,hashSize=0,written=0;
    Require(BCryptOpenAlgorithmProvider(&handles.algorithm,BCRYPT_SHA256_ALGORITHM,nullptr,0)>=0 &&
        BCryptGetProperty(handles.algorithm,BCRYPT_OBJECT_LENGTH,reinterpret_cast<PUCHAR>(&objectSize),
            sizeof(objectSize),&written,0)>=0 && objectSize &&
        BCryptGetProperty(handles.algorithm,BCRYPT_HASH_LENGTH,reinterpret_cast<PUCHAR>(&hashSize),
            sizeof(hashSize),&written,0)>=0 && hashSize==32,"Cloud noise SHA provider failed.");
    object.resize(objectSize);
    Require(BCryptCreateHash(handles.algorithm,&handles.hash,object.data(),objectSize,nullptr,0,0)>=0 &&
        BCryptHashData(handles.hash,const_cast<PUCHAR>(bytes),static_cast<ULONG>(size),0)>=0,
        "Cloud noise SHA hashing failed.");
    OriginalCloudNoiseSha256Cpu result{};
    Require(BCryptFinishHash(handles.hash,result.data(),static_cast<ULONG>(result.size()),0)>=0,
        "Cloud noise SHA completion failed.");return result;
}
inline std::string Hex(const OriginalCloudNoiseSha256Cpu& digest)
{
    constexpr char digits[]="0123456789abcdef";std::string result;result.reserve(64);
    for(auto byte:digest){result.push_back(digits[byte>>4]);result.push_back(digits[byte&15]);}return result;
}
inline OriginalCloudNoiseSha256Cpu ParseSha(const char* value)
{
    Require(value && std::strlen(value)==64,"Invalid original cloud SHA pin.");
    const auto nibble=[](char c)->unsigned {
        if(c>='0' && c<='9')return unsigned(c-'0');
        if(c>='a' && c<='f')return unsigned(c-'a'+10);
        throw std::runtime_error("Invalid original cloud SHA digit.");
    };
    OriginalCloudNoiseSha256Cpu result{};
    for(std::size_t i=0;i<result.size();++i)result[i]=std::uint8_t((nibble(value[i*2])<<4)|nibble(value[i*2+1]));
    return result;
}
inline std::uint32_t U32(const std::uint8_t* p) noexcept
{return std::uint32_t(p[0])|(std::uint32_t(p[1])<<8)|(std::uint32_t(p[2])<<16)|(std::uint32_t(p[3])<<24);}

// Resource paths are explicit local absolute paths. No traversal, ADS, UNC,
// reparse point, device path, or directory junction can redirect a package read
// or the cooker's output. The output leaf may be absent, never its parent.
inline void CheckPath(const std::filesystem::path& path,bool allowMissingLeaf=false)
{
    const auto root=path.root_name().wstring();
    Require(path.is_absolute() && root.size()==2 && root[1]==L':' &&
        ((root[0]>=L'A' && root[0]<=L'Z') || (root[0]>=L'a' && root[0]<=L'z')) &&
        path==path.lexically_normal() && !path.filename().empty(),"Unsafe cloud resource path.");
    auto current=path.root_path();
    for(const auto& component:path.relative_path()) {
        const auto name=component.wstring();
        Require(!name.empty() && name!=L"." && name!=L".." && name.back()!=L'.' && name.back()!=L' ' &&
            name.find_first_of(L"<>:\"|?*")==std::wstring::npos,"Unsafe cloud resource component.");
        current/=component;
        const DWORD attributes=GetFileAttributesW(current.c_str());
        if(attributes==INVALID_FILE_ATTRIBUTES) {
            Require(allowMissingLeaf && current==path && GetLastError()==ERROR_FILE_NOT_FOUND,
                "Cloud resource path is unavailable.");return;
        }
        Require(!(attributes&FILE_ATTRIBUTE_REPARSE_POINT),"Cloud resource paths cannot use reparse points.");
        Require(current==path || (attributes&FILE_ATTRIBUTE_DIRECTORY),"Cloud resource parent is not a directory.");
    }
}
struct FileHandle {
    HANDLE value=INVALID_HANDLE_VALUE;
    explicit FileHandle(HANDLE input):value(input){}
    ~FileHandle(){if(value!=INVALID_HANDLE_VALUE)CloseHandle(value);}
    FileHandle(const FileHandle&)=delete;FileHandle& operator=(const FileHandle&)=delete;
};
inline std::vector<std::uint8_t> ReadFile(const std::filesystem::path& path,std::size_t maximumBytes)
{
    CheckPath(path);
    FileHandle file(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL|FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr));
    Require(file.value!=INVALID_HANDLE_VALUE,"Cannot open cloud resource.");
    BY_HANDLE_FILE_INFORMATION info{};LARGE_INTEGER length{};
    Require(GetFileInformationByHandle(file.value,&info) &&
        !(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)) &&
        GetFileSizeEx(file.value,&length) && length.QuadPart>0 &&
        std::uint64_t(length.QuadPart)<=maximumBytes,"Cloud resource size/type is invalid.");
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(length.QuadPart));
    DWORD read=0;
    Require(bytes.size()<=std::numeric_limits<DWORD>::max() &&
        ::ReadFile(file.value,bytes.data(),static_cast<DWORD>(bytes.size()),&read,nullptr) && read==bytes.size(),
        "Cloud resource was truncated.");
    std::uint8_t tail=0;
    Require(::ReadFile(file.value,&tail,1,&read,nullptr) && !read,"Cloud resource has trailing bytes.");
    return bytes;
}
inline std::uint32_t MipCount(std::uint32_t n)
{Require(n==64 || n==32,"Original cloud dimension is unsupported.");return n==64?7u:6u;}
inline OriginalCloudNoiseSha256Cpu ExpectedSourceSha(std::uint32_t n)
{
    MipCount(n);
    return ParseSha(n==64?"4212c5c31a012887c9483fc5494526b9d975c189aeaf54dc622360f228a9cda3":
        "55418d37e115e5c1a707c48e508b9429aa38ec1960cdfdf4ce6f7531079de13c");
}
} // namespace OriginalCloudNoiseDetail

class OriginalCloudNoiseCpu final
{
    std::uint32_t size_=0;
    OriginalCloudNoiseSha256Cpu sourceSha_{};
    std::vector<std::uint8_t> topLevel_;
    OriginalCloudNoiseCpu()=default;
public:
    OriginalCloudNoiseCpu(const OriginalCloudNoiseCpu&)=delete;
    OriginalCloudNoiseCpu& operator=(const OriginalCloudNoiseCpu&)=delete;
    static std::shared_ptr<const OriginalCloudNoiseCpu> Load(
        const std::filesystem::path& absoluteCvnPath,std::uint32_t expectedDimension)
    {
        using namespace OriginalCloudNoiseDetail;
        OriginalCloudNoiseDetail::MipCount(expectedDimension);
        Require(absoluteCvnPath.filename()==(expectedDimension==64?L"base.cvn":L"detail.cvn"),
            "Original cloud source basename/dimension mismatch.");
        const auto size=std::size_t(expectedDimension)*expectedDimension*expectedDimension*4;
        const auto bytes=ReadFile(absoluteCvnPath,size+16);
        Require(bytes.size()==size+16 && U32(bytes.data())==0x314e5643u &&
            U32(bytes.data()+4)==expectedDimension && U32(bytes.data()+8)==4 && U32(bytes.data()+12)==2,
            "Original CVN1/v2 header/EOF mismatch.");
        const auto sha=Sha256(bytes.data(),bytes.size());
        Require(sha==ExpectedSourceSha(expectedDimension),"Original cloud CVN source identity changed.");
        auto result=std::shared_ptr<OriginalCloudNoiseCpu>(new OriginalCloudNoiseCpu);
        result->size_=expectedDimension;result->sourceSha_=sha;
        result->topLevel_.assign(bytes.begin()+16,bytes.end());return result;
    }
    std::uint32_t Size() const noexcept{return size_;}
    std::uint32_t MipCount() const noexcept{return size_==64?7u:6u;}
    const std::vector<std::uint8_t>& TopLevel() const & noexcept{return topLevel_;}
    const OriginalCloudNoiseSha256Cpu& SourceSha256() const noexcept{return sourceSha_;}
    std::uint64_t SourceFileBytes() const noexcept{return topLevel_.size()+16u;}
};
} // namespace PirateRender
