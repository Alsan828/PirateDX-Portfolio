#pragma once

#include <cstdint>
#include <limits>

namespace PirateRender
{
// Local to the selected backend's mesh table. Not an address, saved asset ID,
// or ownership token. Keeping a packet does not keep this resource alive.
struct MeshHandle
{
    std::uint32_t slot = std::numeric_limits<std::uint32_t>::max();
    std::uint64_t generation = 0;

    constexpr bool IsValid() const noexcept
    {
        return slot != std::numeric_limits<std::uint32_t>::max() && generation != 0;
    }
};

// CPU-only lifecycle metadata shared by resource slots. Zero permanently
// retires an exhausted generation rather than wrapping around to a stale ID.
struct ResourceGeneration
{
    std::uint64_t value = 1;
    bool occupied = false;

    constexpr bool Matches(std::uint64_t expected) const noexcept
    {
        return occupied && value != 0 && value == expected;
    }
    constexpr bool Acquire() noexcept
    {
        if (occupied || value == 0) return false;
        occupied = true;
        return true;
    }
    constexpr bool Release(std::uint64_t expected) noexcept
    {
        if (!Matches(expected)) return false;
        occupied = false;
        value = value == std::numeric_limits<std::uint64_t>::max() ? 0 : value + 1;
        return true;
    }
};

static_assert(!MeshHandle{}.IsValid());
static_assert(!MeshHandle{0, 0}.IsValid());
static_assert(MeshHandle{0, 1}.IsValid());
// These compile-time checks exercise the actual slot lifecycle, with no
// device, game process or external test runner.
static_assert([] {
    ResourceGeneration slot;
    if (slot.Matches(1) || !slot.Acquire() || slot.Acquire()) return false;
    if (!slot.Matches(1) || slot.Release(2) || !slot.Release(1)) return false;
    if (slot.Matches(1) || slot.Release(1) || !slot.Acquire()) return false;
    return !slot.Matches(1) && slot.Matches(2);
}(), "Reusing a slot must reject stale and duplicate releases.");
static_assert([] {
    ResourceGeneration slot{std::numeric_limits<std::uint64_t>::max(), false};
    return slot.Acquire() && slot.Release(slot.value) && slot.value == 0 && !slot.Acquire();
}(), "Generation exhaustion must retire a slot.");
}
