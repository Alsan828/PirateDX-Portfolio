#pragma once

// Immutable final pixels of the ORIGINAL DX11 atlas producer. This is not a
// replacement image, a generated proof of residency or a graphics API object.
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

namespace PirateRender
{
inline constexpr std::uint32_t kShipSprayAtlasWidthCpu = 2048;
inline constexpr std::uint32_t kShipSprayAtlasHeightCpu = 1024;
inline constexpr std::size_t kShipSprayAtlasPixelsCpu =
    std::size_t(kShipSprayAtlasWidthCpu) * kShipSprayAtlasHeightCpu;
inline constexpr std::size_t kShipSprayAtlasBytesCpu = kShipSprayAtlasPixelsCpu * sizeof(std::uint32_t);
static_assert(sizeof(std::uint32_t) == 4 && kShipSprayAtlasBytesCpu == 8u * 1024u * 1024u);

struct ShipSprayAtlasSourceCpu
{
    // Original R=density, G/B/A=coverage uint32 packing, sampled as RGBA UNORM.
    std::vector<std::uint32_t> pixels;
    bool authoredAtlasLoaded = false;
    bool proceduralCacheLoaded = false;
    bool aiSheetsApplied = false;
    std::uint64_t contentSignature = 0;
};
inline std::shared_ptr<const ShipSprayAtlasSourceCpu> g_shipSprayAtlasSourceCpu;

inline void RequireShipSprayAtlasShapeCpu(const ShipSprayAtlasSourceCpu& source)
{
    if (source.pixels.size() != kShipSprayAtlasPixelsCpu ||
        (source.authoredAtlasLoaded && (source.proceduralCacheLoaded || source.aiSheetsApplied)))
        throw std::runtime_error("Original ship spray atlas source shape/route is invalid.");
}
inline std::uint64_t ShipSprayAtlasSignatureCpu(const ShipSprayAtlasSourceCpu& source)
{
    RequireShipSprayAtlasShapeCpu(source);
    std::uint64_t hash = 1469598103934665603ull;
    const auto addByte = [&](std::uint8_t value) { hash ^= value; hash *= 1099511628211ull; };
    addByte(source.authoredAtlasLoaded); addByte(source.proceduralCacheLoaded); addByte(source.aiSheetsApplied);
    for (auto pixel : source.pixels)
        for (unsigned shift = 0; shift < 32; shift += 8) addByte(static_cast<std::uint8_t>(pixel >> shift));
    return hash ? hash : 1;
}
inline std::shared_ptr<const ShipSprayAtlasSourceCpu> SealShipSprayAtlasSourceCpu(
    std::vector<std::uint32_t> pixels, bool authoredAtlasLoaded,
    bool proceduralCacheLoaded, bool aiSheetsApplied)
{
    auto source = std::make_shared<ShipSprayAtlasSourceCpu>();
    source->pixels = std::move(pixels); source->authoredAtlasLoaded = authoredAtlasLoaded;
    source->proceduralCacheLoaded = proceduralCacheLoaded; source->aiSheetsApplied = aiSheetsApplied;
    source->contentSignature = ShipSprayAtlasSignatureCpu(*source);
    return source; // No mutable alias escapes the producer.
}

// Defined beside the original frontend asset resolver/producer. Owner-thread
// only. Reuses the actually uploaded DX11 source when present; only a frontend
// with NO DX11 device may build a missing source from the same original recipe.
std::shared_ptr<const ShipSprayAtlasSourceCpu> ResolveOriginalShipSprayAtlasCpu();
} // namespace PirateRender
