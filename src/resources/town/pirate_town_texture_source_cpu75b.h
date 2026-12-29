#pragma once

#include "pirate_town_texture_data.h"
#include <atomic>
#include <memory>
#include <new>
#include <utility>

namespace pirate::town
{
// Optional CPU retention only. Exhaustion never changes PTEX decode or GPU success.
struct TexturePtexSourceBudgetCpu75b
{
    static constexpr uint64_t maximumBytes = 128ull * 1024 * 1024;
    std::atomic<uint64_t> usedBytes{0};
    bool TryAcquire(uint64_t bytes) noexcept
    {
        auto used = usedBytes.load(std::memory_order_relaxed);
        while (bytes <= maximumBytes - used)
            if (usedBytes.compare_exchange_weak(used, used + bytes, std::memory_order_relaxed))
                return true;
        return false;
    }
    void Release(uint64_t bytes) noexcept { usedBytes.fetch_sub(bytes, std::memory_order_relaxed); }
};

inline std::shared_ptr<TexturePtexSourceBudgetCpu75b> MakeTexturePtexSourceBudgetCpu75b() noexcept
{
    try { return std::make_shared<TexturePtexSourceBudgetCpu75b>(); }
    catch (const std::bad_alloc&) { return {}; }
}

// One immutable successful decode, never a backend SRV or a later file reread.
struct TexturePtexSourceCpu75b
{
    TextureImage image;
    std::filesystem::path selectedPath;
    TexturePtexIdentityCpu75b identity;
    std::shared_ptr<TexturePtexSourceBudgetCpu75b> budget;
    uint64_t retainedBytes = 0;
    TexturePtexSourceCpu75b() = default;
    TexturePtexSourceCpu75b(const TexturePtexSourceCpu75b&) = delete;
    TexturePtexSourceCpu75b& operator=(const TexturePtexSourceCpu75b&) = delete;
    ~TexturePtexSourceCpu75b() { if (budget) budget->Release(retainedBytes); }
};

inline std::shared_ptr<const TexturePtexSourceCpu75b> RetainTexturePtexSourceCpu75b(
    TextureImage& image, const std::filesystem::path& selectedPath,
    TexturePtexIdentityCpu75b identity, const std::shared_ptr<TexturePtexSourceBudgetCpu75b>& budget) noexcept
{
    if (!budget) return {};
    // Reserve the real image/vector capacities and an upper bound for copied path
    // storage before moving any pixels. Shared ownership does not clone the image.
    const uint64_t fixed = sizeof(TexturePtexSourceCpu75b) + 4 * sizeof(void*);
    const uint64_t imageBytes = uint64_t(image.mips.capacity()) * sizeof(TextureMip);
    const uint64_t pathBytes = uint64_t(selectedPath.native().size() + 1) *
        sizeof(std::filesystem::path::value_type);
    uint64_t bytes = fixed + imageBytes + pathBytes;
    for (const auto& mip : image.mips) bytes += mip.pixels.capacity();
    if (!budget->TryAcquire(bytes)) return {};
    std::shared_ptr<TexturePtexSourceCpu75b> source;
    try
    {
        source = std::make_shared<TexturePtexSourceCpu75b>();
        source->budget = budget;
        source->retainedBytes = bytes;
        source->selectedPath = selectedPath;
        // Include the actual copied native path capacity, not only its length.
        const uint64_t actualPathBytes = uint64_t(source->selectedPath.native().capacity() + 1) *
            sizeof(std::filesystem::path::value_type);
        if (actualPathBytes > pathBytes)
        {
            const auto extra = actualPathBytes - pathBytes;
            if (!budget->TryAcquire(extra)) return {};
            source->retainedBytes += extra;
        }
        source->identity = identity;
        source->image = std::move(image);
        return source;
    }
    catch (const std::bad_alloc&)
    {
        if (!source) budget->Release(bytes);
        return {};
    }
}
}
