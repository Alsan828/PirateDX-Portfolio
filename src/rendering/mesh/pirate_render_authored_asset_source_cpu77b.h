#pragma once

// SAME once-decoded/post-batch CPU Asset, not a DX11 buffer/SRV or a main
// selection certificate. Optional retention cannot change existing GPU success.
#include "resources/town/pirate_town_asset_data.h"
#include "rendering/town/geometry/pirate_town_post_batch_original_cpu77i.h"
#include <atomic>
#include <memory>
#include <new>
#include <utility>
#include <type_traits>

namespace PirateRender
{
static_assert(std::is_nothrow_move_assignable_v<pirate::town::Asset>,
    "Optional CPU retention must move the same Asset without changing original upload failure semantics");

enum class AuthoredAssetInputStageCpu77b : unsigned char
{
    DecodedSource,
    OriginalStaticUploadInput, // After the original conditional batching step.
    OriginalHlodUploadInput,
    VerifiedCatalogHlodUploadInput // NOT the original outer/Select source.
};

struct AuthoredAssetRetentionBudgetCpu77b
{
    static constexpr std::uint64_t maximumBytes = 512ull * 1024 * 1024;
    std::atomic<std::uint64_t> usedBytes{0};
    bool TryAcquire(std::uint64_t bytes) noexcept
    {
        auto used = usedBytes.load(std::memory_order_relaxed);
        while (bytes <= maximumBytes - used)
            if (usedBytes.compare_exchange_weak(used, used + bytes, std::memory_order_relaxed))
                return true;
        return false;
    }
    void Release(std::uint64_t bytes) noexcept { usedBytes.fetch_sub(bytes, std::memory_order_relaxed); }
};

inline std::shared_ptr<AuthoredAssetRetentionBudgetCpu77b> AuthoredAssetBudgetCpu77b() noexcept
{
    // Accounting only, no source cache, history registry or decode lookup.
    static const auto budget = []() noexcept -> std::shared_ptr<AuthoredAssetRetentionBudgetCpu77b> {
        try { return std::make_shared<AuthoredAssetRetentionBudgetCpu77b>(); }
        catch (const std::bad_alloc&) { return {}; }
    }();
    return budget;
}

struct AuthoredAssetSourceCpu77b
{
    pirate::town::Asset asset; // ALL actual materials/meshes/48B vertices/R32 indices.
    std::filesystem::path loaderPath; // Actual caller input, not a guessed candidate alias.
    AuthoredAssetInputStageCpu77b stage = AuthoredAssetInputStageCpu77b::DecodedSource;
    std::uint64_t originalSourceSignature = 0; // Actual caller's original-model signature.
    // Present only from the ACTUAL complete original CPU model producer.
    // Raw77e/catalog readers remain absent; this is not a native/Select gate.
    std::optional<pirate::town::AuthoredModelProductionCpu77i> originalModel77i;
    std::shared_ptr<AuthoredAssetRetentionBudgetCpu77b> budget;
    std::uint64_t retainedBytes = 0;
    AuthoredAssetSourceCpu77b() = default;
    AuthoredAssetSourceCpu77b(const AuthoredAssetSourceCpu77b&) = delete;
    AuthoredAssetSourceCpu77b& operator=(const AuthoredAssetSourceCpu77b&) = delete;
    ~AuthoredAssetSourceCpu77b() { if (budget) budget->Release(retainedBytes); }
};

inline std::shared_ptr<const AuthoredAssetSourceCpu77b> RetainAuthoredAssetSourceCpu77b(
    pirate::town::Asset& asset, const std::filesystem::path& loaderPath,
    AuthoredAssetInputStageCpu77b stage, std::uint64_t originalSourceSignature = 0,
    const pirate::town::AuthoredModelProductionCpu77i* originalModel77i = nullptr,
    std::uint64_t additionalOwnedCpuBytes77j = 0) noexcept
{
    const auto budget = AuthoredAssetBudgetCpu77b();
    if (!budget) return {};
    const std::uint64_t loaderPathBytes = std::uint64_t(loaderPath.native().size() + 1) *
        sizeof(std::filesystem::path::value_type);
    std::uint64_t bytes = sizeof(AuthoredAssetSourceCpu77b) + loaderPathBytes +
        std::uint64_t(asset.directory.native().capacity() + 1) * sizeof(std::filesystem::path::value_type) +
        std::uint64_t(asset.materials.capacity()) * sizeof(pirate::town::Material) +
        std::uint64_t(asset.meshes.capacity()) * sizeof(pirate::town::Mesh);
    for (const auto& material : asset.materials)
    {
        bytes += material.name.capacity() + 1;
        for (const auto& texture : material.textures) bytes += texture.capacity() + 1;
    }
    for (const auto& mesh : asset.meshes)
        bytes += mesh.name.capacity() + 1 +
            std::uint64_t(mesh.vertices.capacity()) * sizeof(pirate::town::Vertex) +
            std::uint64_t(mesh.indices.capacity()) * sizeof(std::uint32_t);
    bytes += additionalOwnedCpuBytes77j; // Same-owner map capacities, not a second Asset.
    if (!budget->TryAcquire(bytes)) return {};
    std::shared_ptr<AuthoredAssetSourceCpu77b> source;
    try
    {
        source = std::make_shared<AuthoredAssetSourceCpu77b>();
        source->budget = budget; source->retainedBytes = bytes;
        source->loaderPath = loaderPath;
        const auto actualPathBytes = std::uint64_t(source->loaderPath.native().capacity() + 1) *
            sizeof(std::filesystem::path::value_type);
        if (actualPathBytes > loaderPathBytes)
        {
            const auto extra = actualPathBytes - loaderPathBytes;
            if (!budget->TryAcquire(extra)) return {};
            source->retainedBytes += extra;
        }
        source->stage = stage; source->originalSourceSignature = originalSourceSignature;
        // Inline scalar/array metadata is included in sizeof(Source) above;
        // no second Asset/vector/material/mip allocation or clone occurs.
        if (originalModel77i) source->originalModel77i = *originalModel77i;
        // Only NOW move the actual Asset. On optional retention failure above,
        // the original local Asset remains intact for the original upload.
        source->asset = std::move(asset);
        return source;
    }
    catch (const std::bad_alloc&)
    {
        if (!source) budget->Release(bytes);
        return {};
    }
}
}
