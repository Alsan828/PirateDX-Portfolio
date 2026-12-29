#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>
#include "diagnostics/performance/pirate_town_load_observation.h"

namespace pirate::town
{
// Identity of the actual bytes a CPU reader already owns, not a second read
// of a possibly replaced file. Callers retain it with their frozen source.
inline uint64_t SourceBytesFnv64(const std::vector<uint8_t>& bytes,
    const std::filesystem::path& path = {}) noexcept
{
    TownLoadObservation::Scope observation("memory_fnv64",path);observation.bytes=bytes.size();
    uint64_t hash=14695981039346656037ull;
    for(const auto byte:bytes)hash=(hash^byte)*1099511628211ull;
    observation.Finish(true,hash);return hash;
}
// CPU-only decoder shared by town bundles and PTEX images. It owns the bytes
// until parsing completes and has no graphics-device dependency.
class Reader
{
public:
    explicit Reader(const std::filesystem::path& path,
                    uint64_t maxFileBytes = 256ull * 1024 * 1024)
    {
        TownLoadObservation::Scope observation("reader_read_allocate",path);
        std::ifstream stream(path, std::ios::binary | std::ios::ate);
        if (!stream) throw std::runtime_error("Cannot open town asset: " + path.u8string());
        const auto size = stream.tellg();
        if (size <= 0 || static_cast<uint64_t>(size) > maxFileBytes)
            throw std::runtime_error("Invalid town asset file size: " + path.u8string());
        data_.resize(static_cast<size_t>(size));
        stream.seekg(0);
        if (!stream.read(reinterpret_cast<char*>(data_.data()), static_cast<std::streamsize>(data_.size())))
            throw std::runtime_error("Incomplete town asset read");
        observation.bytes=data_.size();observation.Finish();
    }

    void bytes(void* destination, size_t count)
    {
        if (count > remaining()) throw std::runtime_error("Truncated town asset");
        if (count) std::memcpy(destination, data_.data() + cursor_, count);
        cursor_ += count;
    }

    template<typename T> T scalar()
    {
        T result{};
        bytes(&result, sizeof(result));
        return result;
    }

    uint32_t count(uint32_t max)
    {
        const auto value = scalar<uint32_t>();
        if (value > max) throw std::runtime_error("Town asset count exceeds format limit");
        return value;
    }

    std::string string()
    {
        const uint32_t size = count(1024);
        std::string result(size, '\0');
        bytes(result.data(), size);
        if (result.find('\0') != std::string::npos) throw std::runtime_error("Embedded NUL in town asset string");
        return result;
    }

    void header(const char* expected)
    {
        char magic[8]{};
        bytes(magic, sizeof(magic));
        if (std::memcmp(magic, expected, 8) != 0 || scalar<uint32_t>() != 1)
            throw std::runtime_error("Unsupported town asset format/version");
    }

    size_t remaining() const { return data_.size() - cursor_; }
    const std::vector<uint8_t>& sourceBytes() const { return data_; }
    void finish() const
    {
        if (remaining()) throw std::runtime_error("Unexpected trailing town asset data");
    }

private:
    std::vector<uint8_t> data_;
    size_t cursor_ = 0;
};
}
