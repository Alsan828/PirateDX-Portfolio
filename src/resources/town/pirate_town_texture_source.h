#pragma once

#include "pirate_town_asset_reader.h"
#include <Windows.h>
#include <bcrypt.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#pragma comment(lib, "bcrypt.lib")

namespace pirate::town
{
// Selects the same PTEX bytes for either rendering backend and for lighting
// dependency signatures. This owns only CPU-side alias indices and file stamps.
class TextureSourceResolver
{
public:
    struct Stamp { bool exists = false; uint64_t size = 0, time = 0; };
    using ProjectIndexPath = std::function<std::filesystem::path()>;

    explicit TextureSourceResolver(ProjectIndexPath projectIndexPath,
        bool completeTownTransaction = false, bool allowEnvironmentOverride = true)
        : projectIndexPath_(std::move(projectIndexPath)),
          completeTownTransaction_(completeTownTransaction),
          allowEnvironmentOverride_(allowEnvironmentOverride) {}

    // Kind 3 checks a dependency's selected file without requiring a texture
    // color space or uploading it to either backend.
    std::filesystem::path resolve(const std::filesystem::path& source, uint32_t kind = 3)
    {
        const auto path = std::filesystem::absolute(source).lexically_normal();
        auto selected = path;
        const auto sourceStamp = stamp(path);
        initializeProjectIndex();
        if (!projectIndex_.empty())
        {
            const auto relative=path.lexically_relative(projectRoot_).generic_u8string();
            const auto found=projectIndex_.find(relative);
            if (found!=projectIndex_.end())
            {
                const auto& entry=found->second;
                if (kind<3 && entry.kind!=kind) throw std::runtime_error("Shared project texture color space mismatch");
                // ZIP extraction cannot preserve the source's 100 ns FILETIME.
                // A timestamp mismatch alone is not changed texture content.
                if (sourceStamp.exists && (sourceStamp.size!=entry.size ||
                    (sourceStamp.time!=entry.time && !sourceContentMatches(path, sourceStamp, entry.digest))))
                    throw std::runtime_error("Shared project texture index is stale");
                selected=projectLibrary_/(entry.digest+".ptex");
                const auto shared=stamp(selected);
                if (!shared.exists || shared.size!=entry.size)
                    throw std::runtime_error("Shared project texture content is missing");
                return selected;
            }
        }
        // A full candidate town has an explicitly complete alias index. Missing
        // entries must not silently allocate independent loose-file textures.
        if (completeTownTransaction_ && explicitProjectIndex_)
            throw std::runtime_error("Candidate town texture alias is missing: " + path.generic_u8string());
        auto root = path.parent_path();
        while (!root.empty() && root.filename() != L"town_kit")
        {
            const auto parent = root.parent_path();
            if (parent == root) { root.clear(); break; }
            root = parent;
        }
        if (!root.empty())
        {
            auto found = indices_.find(root);
            if (found == indices_.end()) found = indices_.emplace(root, readIndex(root)).first;
            const auto relative = path.lexically_relative(root).generic_u8string();
            const auto alias = found->second.find(relative);
            if (alias != found->second.end())
            {
                const auto& entry = alias->second;
                if (kind < 3 && entry.kind != kind) throw std::runtime_error("Shared town texture color space mismatch");
                // Changed authoring files take precedence. A release can omit
                // these loose copies and retain only the index/content files.
                if (!sourceStamp.exists || (sourceStamp.size == entry.size &&
                    (sourceStamp.time == entry.time || sourceContentMatches(path, sourceStamp, entry.digest))))
                {
                    selected = root / "shared_runtime" / (entry.digest + ".ptex");
                    const auto sharedStamp = stamp(selected);
                    if (!sharedStamp.exists || sharedStamp.size != entry.size)
                        throw std::runtime_error("Missing or incomplete shared town texture");
                }
            }
        }
        return selected;
    }

    static Stamp stamp(const std::filesystem::path& path)
    {
        WIN32_FILE_ATTRIBUTE_DATA data{};
        if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data))
        {
            const auto error = GetLastError();
            if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) return {};
            throw std::runtime_error("Cannot inspect town texture file");
        }
        if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            throw std::runtime_error("Town texture path is a directory");
        return {true, (uint64_t(data.nFileSizeHigh) << 32) | data.nFileSizeLow,
            (uint64_t(data.ftLastWriteTime.dwHighDateTime) << 32) | data.ftLastWriteTime.dwLowDateTime};
    }

private:
    struct Entry { std::string digest; uint64_t size = 0, time = 0; uint32_t kind = 0; };
    using Index = std::map<std::string, Entry>;
    ProjectIndexPath projectIndexPath_;
    std::map<std::filesystem::path, Index> indices_;
    bool projectIndexInitialized_=false;
    bool completeTownTransaction_=false, explicitProjectIndex_=false;
    bool allowEnvironmentOverride_=true;
    std::filesystem::path projectRoot_,projectLibrary_;
    Index projectIndex_;
    struct ContentIdentity { Stamp source; std::string digest; };
    std::map<std::filesystem::path, ContentIdentity> contentIdentities_;

    static bool sameStamp(const Stamp& a, const Stamp& b) noexcept
    {
        return a.exists == b.exists && a.size == b.size && a.time == b.time;
    }

    bool sourceContentMatches(const std::filesystem::path& path,
        const Stamp& source, const std::string& expected)
    {
        const auto cached = contentIdentities_.find(path);
        if (cached != contentIdentities_.end() && sameStamp(cached->second.source, source))
            return cached->second.digest == expected;
        if (!source.exists || !source.size || source.size > 256ull * 1024 * 1024)
            return false;
        std::ifstream stream(path, std::ios::binary);
        if (!stream) throw std::runtime_error("Cannot read shared texture source identity");
        // CNG borrows object storage until hash destruction, including throws.
        std::vector<unsigned char> object;
        struct Handles
        {
            BCRYPT_ALG_HANDLE algorithm = nullptr;
            BCRYPT_HASH_HANDLE hash = nullptr;
            ~Handles()
            {
                if (hash) BCryptDestroyHash(hash);
                if (algorithm) BCryptCloseAlgorithmProvider(algorithm, 0);
            }
        } handles;
        DWORD objectBytes = 0, digestBytes = 0, written = 0;
        if (BCryptOpenAlgorithmProvider(&handles.algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0 ||
            BCryptGetProperty(handles.algorithm, BCRYPT_OBJECT_LENGTH,
                reinterpret_cast<PUCHAR>(&objectBytes), sizeof(objectBytes), &written, 0) < 0 ||
            BCryptGetProperty(handles.algorithm, BCRYPT_HASH_LENGTH,
                reinterpret_cast<PUCHAR>(&digestBytes), sizeof(digestBytes), &written, 0) < 0 ||
            !objectBytes || objectBytes > 1024u * 1024u || digestBytes != 32)
            throw std::runtime_error("Shared texture SHA-256 provider unavailable");
        object.resize(objectBytes);
        if (BCryptCreateHash(handles.algorithm, &handles.hash, object.data(), objectBytes,
            nullptr, 0, 0) < 0)
            throw std::runtime_error("Cannot create shared texture identity hash");
        std::array<unsigned char, 64u * 1024u> buffer{};
        for (std::uint64_t offset = 0; offset < source.size;)
        {
            const auto count = static_cast<ULONG>(std::min<std::uint64_t>(buffer.size(), source.size - offset));
            stream.read(reinterpret_cast<char*>(buffer.data()), count);
            if (stream.gcount() != count || stream.bad() ||
                BCryptHashData(handles.hash, buffer.data(), count, 0) < 0)
                throw std::runtime_error("Cannot hash shared texture source bytes");
            offset += count;
        }
        if (stream.peek() != std::char_traits<char>::eof() || stream.bad() ||
            !sameStamp(stamp(path), source)) return false;
        std::array<unsigned char, 32> bytes{};
        if (BCryptFinishHash(handles.hash, bytes.data(), static_cast<ULONG>(bytes.size()), 0) < 0)
            throw std::runtime_error("Cannot finish shared texture source identity hash");
        constexpr char hex[] = "0123456789abcdef";
        std::string digest;
        digest.reserve(64);
        for (const auto byte : bytes) { digest += hex[byte >> 4]; digest += hex[byte & 15]; }
        if (cached == contentIdentities_.end() && contentIdentities_.size() >= 16384)
            throw std::runtime_error("Shared texture identity cache bound exceeded");
        contentIdentities_[path] = {source, digest};
        return digest == expected;
    }

    void initializeProjectIndex()
    {
        if (projectIndexInitialized_) return;
        const auto installed=std::filesystem::absolute(projectIndexPath_()).lexically_normal();
        projectLibrary_=installed.parent_path();
        projectRoot_=projectLibrary_.parent_path().parent_path().parent_path().parent_path();
        auto index=projectLibrary_/"project_textures.ptshare";
        if (allowEnvironmentOverride_)
        {
            wchar_t flag[2]{};
            const bool lab=GetEnvironmentVariableW(L"PIRATEDX_TOWN_WORLD_LIGHT_LAB",flag,2)==1 && flag[0]==L'1';
            const bool candidate=GetEnvironmentVariableW(L"PIRATEDX_TOWN_TEST_CANDIDATE",flag,2)==1 && flag[0]==L'1';
            if (lab || candidate)
            {
                std::vector<wchar_t> value(32768);
                const DWORD count=GetEnvironmentVariableW(L"PIRATEDX_TOWN_TEXTURE_INDEX",value.data(),static_cast<DWORD>(value.size()));
                if (count>=value.size()) throw std::runtime_error("Candidate texture index path is too long");
                if (count)
                {
                    index=std::filesystem::absolute(std::filesystem::path(value.data()));
                    if (!stamp(index).exists) throw std::runtime_error("Candidate texture index is missing");
                    explicitProjectIndex_=true;
                }
            }
        }
        if (stamp(index).exists) projectIndex_=readIndexFile(index);
        projectIndexInitialized_=true;
    }

    static Index readIndex(const std::filesystem::path& root)
    {
        const auto path = root / "shared_runtime" / "textures.ptshare";
        if (!stamp(path).exists) return {};
        return readIndexFile(path);
    }

    static Index readIndexFile(const std::filesystem::path& path)
    {
        Reader reader(path);
        reader.header("PTSHARE1");
        const auto count = reader.count(16384);
        Index result;
        for (uint32_t i = 0; i < count; ++i)
        {
            const auto alias = reader.string();
            Entry entry;
            entry.digest = reader.string();
            entry.size = reader.scalar<uint64_t>();
            entry.time = reader.scalar<uint64_t>();
            entry.kind = reader.count(2);
            const auto relative = std::filesystem::u8path(alias);
            if (alias.empty() || relative.is_absolute() || relative.has_root_path() ||
                alias.find_first_of("\\:") != std::string::npos || relative.extension() != L".ptex")
                throw std::runtime_error("Invalid shared town texture alias");
            for (const auto& component : relative)
                if (component == L".." || component == L".")
                    throw std::runtime_error("Shared town texture alias escapes library");
            if (entry.digest.size() != 64 || !std::all_of(entry.digest.begin(), entry.digest.end(),
                [](char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); }) ||
                !entry.size || entry.size > 256ull * 1024 * 1024 || !result.emplace(alias, entry).second)
                throw std::runtime_error("Invalid shared town texture entry");
        }
        reader.finish();
        return result;
    }
};
} // namespace pirate::town
