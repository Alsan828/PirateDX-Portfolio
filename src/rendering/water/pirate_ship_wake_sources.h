#pragma once
#include <cstdint>

namespace ShipWake::ForwardWave
{
inline constexpr std::uint32_t Source=0x4c455649u;
// Separate travelling landing swell; short local breakers retain Source.
inline constexpr std::uint32_t SwellSource=0x4c53574cu;
// Ordinary explosion fans survive leviathan form/model resets.
inline constexpr std::uint32_t ExplosionSource=0x45585046u;
inline bool IsSource(std::uint32_t source) noexcept
{return source==Source || source==SwellSource || source==ExplosionSource;}
}
