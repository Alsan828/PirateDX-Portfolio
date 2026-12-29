#pragma once

#include <DirectXMath.h>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <type_traits>

namespace PirateRender
{
// Shared CPU vertex layout; no device, context or backend resource types.
struct MeshVertex
{
    DirectX::XMFLOAT3 position;
    DirectX::XMFLOAT4 color;
    DirectX::XMFLOAT2 uv{0.0f, 0.0f};
    DirectX::XMFLOAT2 flags{0.0f, 0.0f};
};
static_assert(std::is_standard_layout_v<MeshVertex> && std::is_trivially_copyable_v<MeshVertex>);
static_assert(sizeof(MeshVertex) == 44 && offsetof(MeshVertex, color) == 12 &&
    offsetof(MeshVertex, uv) == 28 && offsetof(MeshVertex, flags) == 36);

enum class MeshIndexFormat { UInt16, UInt32 };
constexpr std::size_t MeshIndexStride(MeshIndexFormat format) noexcept
{
    return format == MeshIndexFormat::UInt16 ? 2u : format == MeshIndexFormat::UInt32 ? 4u : 0u;
}

// Synchronous upload input. The caller keeps both arrays alive until upload
// returns; the backend must not retain these pointers. Geometry is not edited.
struct MeshUploadView
{
    const MeshVertex* vertices = nullptr;
    std::size_t vertexCount = 0;
    const void* indices = nullptr;
    std::size_t indexCount = 0;
    MeshIndexFormat indexFormat = MeshIndexFormat::UInt16;
};

constexpr bool MeshUploadSizeFits(std::size_t vertices, std::size_t indices, MeshIndexFormat format) noexcept
{
    const auto stride = MeshIndexStride(format);
    constexpr auto limit = std::numeric_limits<std::uint32_t>::max();
    return vertices > 0 && indices > 0 && stride != 0 &&
        vertices <= limit / sizeof(MeshVertex) && indices <= limit / stride;
}
static_assert(MeshUploadSizeFits(3, 3, MeshIndexFormat::UInt16));
static_assert(MeshUploadSizeFits(3, 3, MeshIndexFormat::UInt32));
static_assert(!MeshUploadSizeFits(0, 3, MeshIndexFormat::UInt16));
static_assert(!MeshUploadSizeFits(3, 0, MeshIndexFormat::UInt16));
static_assert(!MeshUploadSizeFits(3, 3, static_cast<MeshIndexFormat>(-1)));
static_assert(!MeshUploadSizeFits(std::numeric_limits<std::uint32_t>::max() / 44u + 1u, 3, MeshIndexFormat::UInt16));
static_assert(!MeshUploadSizeFits(3, std::numeric_limits<std::uint32_t>::max() / 2u + 1u, MeshIndexFormat::UInt16));
static_assert(!MeshUploadSizeFits(3, std::numeric_limits<std::uint32_t>::max() / 4u + 1u, MeshIndexFormat::UInt32));
}
