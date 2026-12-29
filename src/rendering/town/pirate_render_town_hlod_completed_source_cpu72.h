#pragma once
// Actual once-produced original CPU family, completed by the original
// BuildMerged job. The default MergeSelected consumes this SAME objects
// vector. Post-upload Objects still own DX11 RenderMesh products: neither
// those meshes nor CPU completion certify native upload/main-colour readiness.
#include "pirate_render_town_hlod_merged_source_cpu70.h"
#include <cstddef>
#include <cstdint>
#include <vector>

namespace PirateRender
{
template<class Object,class Geometry,class MaterialOwner>
struct OriginalTownHlodCompletedCpuFamily72
{
    using Batch=OriginalTownHlodCpuBatch70<Geometry,MaterialOwner>;
    explicit OriginalTownHlodCompletedCpuFamily72(std::uint64_t jobRevision)
        : revision(jobRevision) {}
    const std::uint64_t revision; // Captured actual pendingRevision, not a guessed frame/generation.
    std::uint64_t inputs=0; // Written by the unchanged real once CPU emitter.
    std::size_t unmergeableCount=0; // Prefix range in the ACTUAL single objects vector below.
    std::vector<Object> objects; // Full unmergeable originals first, then actual fresh uploaded batch Objects.
    std::vector<Batch> batches; // First-seen order; complete world-baked44B/28B/R32 and real material owners.
};
// The sole mutable builder remains local to BuildMerged. Only a const shared
// owner escapes successful completion, current ready result or real borrowers.
// Failure/stale results destroy their ordinary ownership; no history registry.
} // namespace PirateRender
