#pragma once

// CPU packet identity shared by the DX11 HLOD uploader and DX12 medium adapter.
// This covers the unpacked MeshVertex stream and original UInt32 index order;
// an optional DX11 UInt16/aliased GPU index buffer needs separate draw proof.
#include "pirate_render_authored_static_packet.h"
#include <cstddef>
#include <cstdint>
#include <stdexcept>

namespace PirateRender
{
inline std::uint64_t AuthoredPacketFnv64(const void* bytes, std::size_t count,
    std::uint64_t value = 14695981039346656037ull) noexcept
{
    const auto* input = static_cast<const std::uint8_t*>(bytes);
    for (std::size_t i = 0; i < count; ++i)
        value = (value ^ input[i]) * 1099511628211ull;
    return value;
}

inline std::uint64_t AuthoredPacketNameFnv64(
    const AuthoredStaticPartPacket& packet) noexcept
{
    return AuthoredPacketFnv64(packet.sourcePartName.data(),
        packet.sourcePartName.size());
}

inline std::uint64_t AuthoredPacketGeometryFnv64(
    const AuthoredStaticPartPacket& packet)
{
    if (!packet.IndexData() || packet.vertices.empty() ||
        packet.IndexCount() < 3 || packet.IndexCount() % 3 ||
        !MeshUploadSizeFits(packet.vertices.size(), packet.IndexCount(),
            MeshIndexFormat::UInt32))
        throw std::runtime_error("Authored packet lacks complete source geometry");
    return AuthoredPacketFnv64(packet.IndexData(),
        packet.IndexCount() * sizeof(std::uint32_t),
        AuthoredPacketFnv64(packet.vertices.data(),
            packet.vertices.size() * sizeof(MeshVertex)));
}

inline std::uint64_t AuthoredPacketMaterialFnv64(
    const AuthoredStaticPartPacket& packet) noexcept
{
    auto hash = AuthoredPacketFnv64(&packet.materialIndex,
        sizeof(packet.materialIndex));
    hash = AuthoredPacketFnv64(packet.sourceMaterialName.data(),
        packet.sourceMaterialName.size(), hash);
    hash = AuthoredPacketFnv64(packet.baseFactor.data(),
        sizeof(float) * packet.baseFactor.size(), hash);
    hash = AuthoredPacketFnv64(packet.surface.data(),
        sizeof(float) * packet.surface.size(), hash);
    return AuthoredPacketFnv64(&packet.thinGlass,
        sizeof(packet.thinGlass), hash);
}
} // namespace PirateRender
