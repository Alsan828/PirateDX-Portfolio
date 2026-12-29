#pragma once

#include "rendering/mesh/pirate_render_handles.h"
#include <DirectXMath.h>
#include <array>
#include <cstddef>
#include <type_traits>

namespace PirateRender
{
// Typed separately from mesh handles; local to one texture registry.
struct TextureHandle
{
    std::uint32_t slot = std::numeric_limits<std::uint32_t>::max();
    std::uint64_t generation = 0;
    constexpr bool IsValid() const noexcept
    { return slot != std::numeric_limits<std::uint32_t>::max() && generation != 0; }
};
static_assert(!TextureHandle{}.IsValid());
static_assert(!std::is_convertible_v<TextureHandle, MeshHandle>);

// One mip, tightly packed BGRA8 UNORM, unchanged straight-alpha pixels.
// Caller retains the bytes until synchronous upload returns.
struct UiImageUpload
{
    const void* pixels = nullptr;
    std::size_t bytes = 0;
    std::uint32_t width = 0, height = 0;
    constexpr bool HasValidSize() const noexcept
    {
        return width > 0 && height > 0 &&
            width <= std::numeric_limits<std::uint32_t>::max() / 4u &&
            height <= std::numeric_limits<std::size_t>::max() / (std::size_t(width) * 4u) &&
            bytes >= std::size_t(width) * 4u * height;
    }
};
static_assert(UiImageUpload{nullptr, 16, 2, 2}.HasValidSize());
static_assert(!UiImageUpload{nullptr, 15, 2, 2}.HasValidSize());
static_assert(!UiImageUpload{nullptr, 0, 0, 2}.HasValidSize());
static_assert(!UiImageUpload{nullptr, 16, std::numeric_limits<std::uint32_t>::max(), 2}.HasValidSize());

struct UiImageVertex { DirectX::XMFLOAT2 position, uv; };
static_assert(sizeof(UiImageVertex) == 16 && offsetof(UiImageVertex, uv) == 8);
enum class UiImageBlend { Opaque, StraightAlpha };
struct UiImagePacket
{
    std::array<UiImageVertex, 6> vertices{};
    TextureHandle texture;
    UiImageBlend blend = UiImageBlend::Opaque;
};
// No resource ownership or deferred execution; submit within the owner scope.
static_assert(std::is_trivially_copyable_v<UiImagePacket>);
}
