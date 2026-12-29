#pragma once

#include "pirate_town_asset_reader.h"
#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <vector>

namespace pirate::town
{
// PTEX0001 is tightly packed RGBA8 with a complete mip chain. Kind 0 is the
// sRGB base map; kinds 1 and 2 are linear normal and ORM maps. The selected
// file path comes from TextureLibrary, including its shared-alias validation.
struct TextureMip
{
    uint32_t width = 0, height = 0;
    std::vector<uint8_t> pixels;
};

struct TextureImage
{
    uint32_t width = 0, height = 0, kind = 0;
    std::vector<TextureMip> mips;
};

// Byte identity of the already-read selected PTEX; no path lookup or second read.
struct TexturePtexIdentityCpu75b
{
    uint64_t sourceBytes = 0, sourceFnv64 = 0;
};

// Owns all decoded bytes until the selected backend finishes its synchronous
// upload or retains them for a fence-protected copy. No GPU API types here.
inline TextureImage ReadTexturePtex(const std::filesystem::path& path, uint32_t expectedKind,
    TexturePtexIdentityCpu75b* identity75b = nullptr)
{
    Reader reader(path);
    TownLoadObservation::Scope observation("ptex_decode",path,expectedKind);observation.bytes=reader.sourceBytes().size();
    reader.header("PTEX0001");
    TextureImage image;
    image.width = reader.count(4096);
    image.height = reader.count(4096);
    const uint32_t levels = reader.count(13);
    image.kind = reader.count(2);
    if (!image.width || !image.height || !levels || image.kind != expectedKind)
        throw std::runtime_error("Invalid PTEX dimensions or color space");
    uint32_t expectedLevels = 1;
    for (uint32_t size = std::max(image.width, image.height); size > 1; size >>= 1) ++expectedLevels;
    if (levels != expectedLevels) throw std::runtime_error("PTEX requires a complete mip chain");
    image.mips.resize(levels);
    for (uint32_t i = 0; i < levels; ++i)
    {
        auto& mip = image.mips[i];
        mip.width = reader.scalar<uint32_t>();
        mip.height = reader.scalar<uint32_t>();
        const auto size = reader.scalar<uint32_t>();
        if (mip.width != std::max(1u, image.width >> i) || mip.height != std::max(1u, image.height >> i) ||
            size != static_cast<uint64_t>(mip.width) * mip.height * 4 || size > reader.remaining())
            throw std::runtime_error("Invalid PTEX mip layout");
        mip.pixels.resize(size);
        reader.bytes(mip.pixels.data(), size);
    }
    reader.finish();observation.Finish();
    if (identity75b) *identity75b = {static_cast<uint64_t>(reader.sourceBytes().size()),
        SourceBytesFnv64(reader.sourceBytes(),path)};
    return image;
}
}
