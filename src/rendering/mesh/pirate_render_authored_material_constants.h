#pragma once

#include <DirectXMath.h>
#include <cstddef>
#include <type_traits>

namespace PirateRender
{
// Shared CPU/HLSL b4 payload for authored town and ship surfaces. The scene
// adapter fills these values; neither this type nor its lifetime owns a GPU
// resource. Keep the order aligned with both AuthoredMaterial cbuffers.
inline constexpr std::size_t kAuthoredBreachCount = 4;
inline constexpr std::size_t kAuthoredWashSampleCount = 36;
inline constexpr std::size_t kAuthoredDeckWashCellCount = 153;

struct AuthoredMaterialConstants
{
    DirectX::XMMATRIX normalWorld;
    DirectX::XMFLOAT4 surface;
    DirectX::XMFLOAT4 maps; // base, normal, ORM present; transform handedness
    DirectX::XMFLOAT4 emission;
    DirectX::XMFLOAT4 authoredPass; // reflection clip, lighting, glass, town/ship weathering
    DirectX::XMFLOAT4 authoredBreaches[kAuthoredBreachCount]{};
    DirectX::XMFLOAT4 authoredWashGrid{};
    DirectX::XMFLOAT4 authoredWashSamples[kAuthoredWashSampleCount]{};
    DirectX::XMFLOAT4 authoredDeckWashGrid{};
    DirectX::XMFLOAT4 authoredDeckWashCells[kAuthoredDeckWashCellCount]{};
};

static_assert(std::is_standard_layout_v<AuthoredMaterialConstants>);
static_assert(std::is_trivially_copyable_v<AuthoredMaterialConstants>);
static_assert(alignof(AuthoredMaterialConstants) == 16u);
static_assert(sizeof(AuthoredMaterialConstants) == 3248u);
static_assert(offsetof(AuthoredMaterialConstants, normalWorld) == 0u);
static_assert(offsetof(AuthoredMaterialConstants, surface) == 64u);
static_assert(offsetof(AuthoredMaterialConstants, maps) == 80u);
static_assert(offsetof(AuthoredMaterialConstants, emission) == 96u);
static_assert(offsetof(AuthoredMaterialConstants, emission) + offsetof(DirectX::XMFLOAT4, w) == 108u);
static_assert(offsetof(AuthoredMaterialConstants, authoredPass) == 112u);
static_assert(offsetof(AuthoredMaterialConstants, authoredBreaches) == 128u);
static_assert(std::extent_v<decltype(AuthoredMaterialConstants::authoredBreaches)> == 4u);
static_assert(offsetof(AuthoredMaterialConstants, authoredWashGrid) == 192u);
static_assert(offsetof(AuthoredMaterialConstants, authoredWashSamples) == 208u);
static_assert(std::extent_v<decltype(AuthoredMaterialConstants::authoredWashSamples)> == 36u);
static_assert(offsetof(AuthoredMaterialConstants, authoredDeckWashGrid) == 784u);
static_assert(offsetof(AuthoredMaterialConstants, authoredDeckWashCells) == 800u);
static_assert(std::extent_v<decltype(AuthoredMaterialConstants::authoredDeckWashCells)> == 153u);
}
