#pragma once

#include "rendering/mesh/pirate_render_handles.h"
#include <atomic>
#include <cstdint>
#include <limits>
#include <memory>
#include <stdexcept>

namespace pirate::town { struct TexturePtexSourceCpu75b; }

namespace PirateRender
{
// A world PTEX handle belongs to exactly one backend registry. The registry
// identity prevents a stale packet from resolving an equal slot/generation in
// a replacement table or in the other backend.
struct WorldTextureHandle
{
    std::uint64_t registry = 0;
    std::uint32_t slot = std::numeric_limits<std::uint32_t>::max();
    std::uint64_t generation = 0;

    constexpr bool IsValid() const noexcept
    {
        return registry != 0 && slot != std::numeric_limits<std::uint32_t>::max() && generation != 0;
    }
};

// Backend tables share one process-wide identity domain. A replacement DX11
// table and a future DX12 table can never validate each other's handles.
inline std::uint64_t NextWorldTextureRegistryId()
{
    static std::atomic<std::uint64_t> next{1};
    auto value = next.load(std::memory_order_relaxed);
    while (value && value < std::numeric_limits<std::uint64_t>::max())
    {
        if (next.compare_exchange_weak(value, value + 1, std::memory_order_relaxed)) return value;
    }
    throw std::runtime_error("World texture registry identity exhausted.");
}

// Backend implementations own their GPU resource in a registry slot and
// release the slot when the last copied reference (surface or replay packet)
// drops this lease. The handle alone never extends resource lifetime.
struct WorldTextureLease
{
    WorldTextureHandle handle;
    // Optional same-decode CPU source; raw/generated or budget-missing sources remain absent.
    std::shared_ptr<const pirate::town::TexturePtexSourceCpu75b> ptexSource75b;
    virtual ~WorldTextureLease() = default;
};
struct WorldTextureRef
{
    std::shared_ptr<const WorldTextureLease> lease;

    WorldTextureHandle Handle() const noexcept { return lease ? lease->handle : WorldTextureHandle{}; }
    explicit operator bool() const noexcept { return Handle().IsValid(); }
    std::shared_ptr<const pirate::town::TexturePtexSourceCpu75b> PtexSource75b() const noexcept
    { return lease ? lease->ptexSource75b : nullptr; }
};

static_assert(!WorldTextureHandle{}.IsValid());
}
