#pragma once

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <utility>

namespace PirateRender
{
// The exact original IsRenderMesh predicate: compare the ACTUAL two buffer
// pointers, not a factory witness, handle, GPU address, ordinal or hash. Null
// equality intentionally retains DX11 semantics; callers must independently
// authenticate admission and both live pairs before treating it as an alias.
template<class Buffer>
inline bool SameOriginalRenderMeshBufferPairCpu(const Buffer* verticesA,const Buffer* indicesA,
    const Buffer* verticesB,const Buffer* indicesB) noexcept
{
    return verticesA==verticesB && indicesA==indicesB;
}

// Identity is allocation ownership, never a geometry hash or integer ordinal.
// Each real independent producer mints one token; copies retain that token.
// A backend must still bind it to its ACTUAL allocated VB/IB and Frame pins.
// A source-equivalent DX11 operation, recorded only by the actual shared
// owned upload producer. This describes two FRESH original VB/IB allocations;
// it is not a claim that either backend has created or uploaded a buffer.
enum class OriginalRenderMeshPairAllocationRecipeCpu : std::uint8_t
{ Uncaptured, FreshPreparedR16Pair, FreshAuthoredPartPair };
struct OriginalRenderMeshAllocationIdentityCpu final
{
    explicit OriginalRenderMeshAllocationIdentityCpu(
        OriginalRenderMeshPairAllocationRecipeCpu sourceOperation =
            OriginalRenderMeshPairAllocationRecipeCpu::Uncaptured) noexcept : operation(sourceOperation) {}
    const OriginalRenderMeshPairAllocationRecipeCpu operation;
};
struct OriginalRenderMeshCatalogGenerationCpu final {};

enum class OriginalRenderMeshFactoryKindCpu : std::uint8_t
{
    Uncaptured, IndependentPair, IslandCatalogPair
};

// One actual value-copy edge to its original fresh allocation root. Ordinary
// later value copies retain this edge. No new pair/allocation identity is
// minted by copying, and no name, ordinal, geometry hash or GPU address is an
// edge. The catalog fields identify the source publication, not pair identity.
struct OriginalRenderMeshPairCopyRecipeCpu final
{
    OriginalRenderMeshFactoryKindCpu sourceKind = OriginalRenderMeshFactoryKindCpu::Uncaptured;
    std::uint32_t sourceCatalogOrdinal = UINT32_MAX;
    std::shared_ptr<const OriginalRenderMeshAllocationIdentityCpu> sourceAllocation;
    std::shared_ptr<const OriginalRenderMeshCatalogGenerationCpu> sourceCatalogGeneration;
};

struct OriginalRenderMeshFactoryCpu
{
    static constexpr std::uint32_t kUncapturedCatalogOrdinal = UINT32_MAX;
    OriginalRenderMeshFactoryKindCpu kind =
        OriginalRenderMeshFactoryKindCpu::Uncaptured;
    std::uint32_t catalogOrdinal = kUncapturedCatalogOrdinal;
    std::shared_ptr<const OriginalRenderMeshAllocationIdentityCpu> allocation;
    std::shared_ptr<const OriginalRenderMeshCatalogGenerationCpu> catalogGeneration;
    std::shared_ptr<const OriginalRenderMeshPairCopyRecipeCpu> pairCopyRecipe;

    static OriginalRenderMeshFactoryCpu Independent(
        OriginalRenderMeshPairAllocationRecipeCpu operation =
            OriginalRenderMeshPairAllocationRecipeCpu::Uncaptured)
    {
        OriginalRenderMeshFactoryCpu source;
        source.kind = OriginalRenderMeshFactoryKindCpu::IndependentPair;
        source.allocation = std::make_shared<const OriginalRenderMeshAllocationIdentityCpu>(operation);
        return source;
    }

    // Provenance-only callers have NOT observed a canonical allocation or
    // generation. This overload must not mint a token during a roster census.
    static OriginalRenderMeshFactoryCpu IslandCatalog(std::uint32_t ordinal) noexcept
    {
        OriginalRenderMeshFactoryCpu source;
        source.kind = OriginalRenderMeshFactoryKindCpu::IslandCatalogPair;
        source.catalogOrdinal = ordinal;
        return source;
    }

    bool HasAllocationIdentity() const noexcept
    {
        return allocation && ((kind == OriginalRenderMeshFactoryKindCpu::IndependentPair &&
            catalogOrdinal == kUncapturedCatalogOrdinal && !catalogGeneration) ||
            (kind == OriginalRenderMeshFactoryKindCpu::IslandCatalogPair &&
                catalogOrdinal != kUncapturedCatalogOrdinal && catalogGeneration));
    }

    bool HasFreshPairAllocationRecipe() const noexcept
    {
        return HasAllocationIdentity() &&
            (allocation->operation == OriginalRenderMeshPairAllocationRecipeCpu::FreshPreparedR16Pair ||
             allocation->operation == OriginalRenderMeshPairAllocationRecipeCpu::FreshAuthoredPartPair);
    }

    bool HasCopiedPairRecipe() const noexcept
    {
        return HasFreshPairAllocationRecipe() && pairCopyRecipe &&
            pairCopyRecipe->sourceKind == kind &&
            pairCopyRecipe->sourceCatalogOrdinal == catalogOrdinal &&
            pairCopyRecipe->sourceAllocation == allocation &&
            pairCopyRecipe->sourceCatalogGeneration == catalogGeneration;
    }

    // Called at an ACTUAL product value copy, before publication. Unknown
    // products stay unknown; a roster/census must never call this to invent
    // the missing original copy edge. Copies do not certify GPU success.
    static OriginalRenderMeshFactoryCpu CopiedFrom(const OriginalRenderMeshFactoryCpu& source)
    {
        auto copied = source;
        copied.pairCopyRecipe.reset();
        if (source.HasFreshPairAllocationRecipe())
            copied.pairCopyRecipe = std::make_shared<const OriginalRenderMeshPairCopyRecipeCpu>(
                OriginalRenderMeshPairCopyRecipeCpu{source.kind, source.catalogOrdinal,
                    source.allocation, source.catalogGeneration});
        return copied;
    }

    // Only the actual catalog builder may associate its successful factory
    // product with the generation of THAT rebuild. Keep its existing pair id.
    static OriginalRenderMeshFactoryCpu WithIslandCatalog(
        const OriginalRenderMeshFactoryCpu& allocated, std::uint32_t ordinal,
        std::shared_ptr<const OriginalRenderMeshCatalogGenerationCpu> generation)
    {
        if (!allocated.HasAllocationIdentity() ||
            allocated.kind != OriginalRenderMeshFactoryKindCpu::IndependentPair ||
            allocated.pairCopyRecipe || ordinal == kUncapturedCatalogOrdinal || !generation)
            throw std::runtime_error("Catalog factory has no actual fresh allocated product/generation.");
        auto source = allocated;
        source.kind = OriginalRenderMeshFactoryKindCpu::IslandCatalogPair;
        source.catalogOrdinal = ordinal;
        source.catalogGeneration = std::move(generation);
        return source;
    }

    // Exact carried allocation/publication witness, NOT alias/admission or
    // copy-edge equality: two unknown or
    // provenance-only values may compare equal without HasAllocationIdentity.
    bool SameWitness(const OriginalRenderMeshFactoryCpu& other) const noexcept
    {
        return kind == other.kind && catalogOrdinal == other.catalogOrdinal &&
            allocation == other.allocation && catalogGeneration == other.catalogGeneration;
    }

    bool SamePairRecipe(const OriginalRenderMeshFactoryCpu& other) const noexcept
    {
        return SameWitness(other) && pairCopyRecipe == other.pairCopyRecipe;
    }
};

// Both backends use this at the actual source product copy. Full geometry,
// ownership, material and bounds follow the existing value-copy operation;
// only its explicit original pair-copy edge is added. No mesh is regenerated.
template<class Product>
inline Product CopyOriginalRenderMeshProductCpu(const Product& source)
{
    Product copied(source);
    copied.originalBufferFactory = OriginalRenderMeshFactoryCpu::CopiedFrom(source.originalBufferFactory);
    return copied;
}
}
