#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <optional>
#include <DirectXMath.h>

namespace PirateRender
{
// A synchronous, device-free identity for the formal WorldMap main-colour
// GWALK source. The storage pointers are identity tokens only: this plan does
// not own or defer the source objects, and must not cross a render frame.
struct WorldMapGwalkMainFrameIdentity
{
    std::uint64_t frameSerial = 0;
    std::uint64_t sourceGeneration = 0;
    std::uint32_t worldSeed = 0;
    std::uint64_t islandStableId = 0;
    std::uint32_t islandSeed = 0;
    int islandGridX = 0;
    int islandGridZ = 0;
    std::array<float, 3> islandOrigin{};
    std::array<float, 16> view{};
    std::array<float, 16> projection{};
    const void* selectedStorage = nullptr;
    std::size_t selectedCount = 0;
    const void* sourceStorage = nullptr;
    std::size_t sourceCount = 0;
};

inline std::array<float, 16> WorldMapGwalkMatrixRows(
    const DirectX::XMMATRIX& matrix) noexcept
{
    DirectX::XMFLOAT4X4 stored{};
    DirectX::XMStoreFloat4x4(&stored, matrix);
    std::array<float, 16> rows{};
    std::memcpy(rows.data(), &stored, sizeof(stored));
    return rows;
}

// Source ordinal is the original GWALK chunk number, not a culled or sorted
// draw number. The formal DX11 owner proves the selected prefix against every
// source mesh before constructing this read-only plan. Reflection, CSM and
// other WorldMap objects continue through their original paths.
struct WorldMapGwalkMainFramePlan
{
    WorldMapGwalkMainFrameIdentity identity{};
    std::uint32_t sourceChunkCount = 0;

    bool Matches(const WorldMapGwalkMainFrameIdentity& current) const noexcept
    {
        return sourceChunkCount && identity.frameSerial &&
            identity.frameSerial == current.frameSerial &&
            identity.sourceGeneration == current.sourceGeneration &&
            identity.worldSeed == current.worldSeed &&
            identity.islandStableId == current.islandStableId &&
            identity.islandSeed == current.islandSeed &&
            identity.islandGridX == current.islandGridX &&
            identity.islandGridZ == current.islandGridZ &&
            identity.selectedStorage == current.selectedStorage &&
            identity.selectedCount == current.selectedCount &&
            identity.sourceStorage == current.sourceStorage &&
            identity.sourceCount == current.sourceCount &&
            identity.sourceCount == sourceChunkCount &&
            std::memcmp(identity.islandOrigin.data(), current.islandOrigin.data(),
                sizeof(identity.islandOrigin)) == 0 &&
            std::memcmp(identity.view.data(), current.view.data(),
                sizeof(identity.view)) == 0 &&
            std::memcmp(identity.projection.data(), current.projection.data(),
                sizeof(identity.projection)) == 0;
    }

    std::optional<std::uint32_t> SourceChunkOrdinal(
        const WorldMapGwalkMainFrameIdentity& current,
        std::size_t selectedObjectOrdinal) const noexcept
    {
        if (!Matches(current) || selectedObjectOrdinal >= sourceChunkCount)
            return std::nullopt;
        return static_cast<std::uint32_t>(selectedObjectOrdinal);
    }

    static std::optional<WorldMapGwalkMainFramePlan> BindVerifiedPrefix(
        const WorldMapGwalkMainFrameIdentity& source) noexcept
    {
        if (!source.frameSerial || !source.worldSeed || !source.islandStableId ||
            !source.selectedStorage || !source.sourceStorage ||
            !source.sourceCount || source.sourceCount > source.selectedCount ||
            source.sourceCount > std::numeric_limits<std::uint32_t>::max())
            return std::nullopt;
        return WorldMapGwalkMainFramePlan{
            source, static_cast<std::uint32_t>(source.sourceCount)};
    }
};
}
