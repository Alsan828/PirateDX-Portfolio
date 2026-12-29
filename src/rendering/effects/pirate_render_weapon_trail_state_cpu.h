#pragma once

// Original runtime ring and enum identities, shared without a render device.
// Sampling/aging, detach, combat and attachment updates retain their owners.
#include <DirectXMath.h>
#include <array>
#include <cstddef>
#include <cstdint>

namespace PirateRender
{
enum class WeaponTrailKind { Blade, Bullet, Arrow, CannonSmoke };
enum class WeaponTrailElement : std::uint8_t { None, Fire, Lightning };
struct WeaponTrailSample
{
    DirectX::XMFLOAT3 rootPosition{0.0f,0.0f,0.0f};
    DirectX::XMFLOAT3 tipPosition{0.0f,0.0f,0.0f};
    float age = 0.0f;
    float life = 0.18f;
};
inline constexpr int kMaxWeaponTrailPoints = 128;
inline constexpr std::size_t kWeaponTrailRenderMeshCount = 96;
struct WeaponTrail
{
    WeaponTrailKind kind = WeaponTrailKind::Blade;
    WeaponTrailElement element = WeaponTrailElement::None;
    std::array<WeaponTrailSample,kMaxWeaponTrailPoints> samples{};
    int sampleHead = 0;
    int sampleCount = 0;
    float lifetime = 0.18f;
    float maxSegmentLength = 0.065f;
    float width = 0.045f;
    float intensity = 1.0f;
    DirectX::XMFLOAT3 rootColor{0.34f,0.64f,1.0f};
    DirectX::XMFLOAT3 tipColor{1.0f,0.96f,0.68f};
    bool emitting = false;
    bool initialized = false;
    int emissionSerial = -1;
    DirectX::XMFLOAT4X4 previousWeaponTransform{};
    bool previousWeaponTransformValid = false;
};
inline int WeaponTrailPhysicalIndex(const WeaponTrail& trail,int logicalIndex)
{
    return (trail.sampleHead+logicalIndex)%static_cast<int>(trail.samples.size());
}
inline WeaponTrailSample& WeaponTrailSampleAt(WeaponTrail& trail,int logicalIndex)
{
    return trail.samples[static_cast<std::size_t>(WeaponTrailPhysicalIndex(trail,logicalIndex))];
}
inline const WeaponTrailSample& WeaponTrailSampleAt(const WeaponTrail& trail,int logicalIndex)
{
    return trail.samples[static_cast<std::size_t>(WeaponTrailPhysicalIndex(trail,logicalIndex))];
}
} // namespace PirateRender
