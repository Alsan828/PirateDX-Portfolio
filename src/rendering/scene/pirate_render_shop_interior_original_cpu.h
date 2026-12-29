#pragma once

// Immutable geometry selected at the same producer as the DX11 upload, and
// the actual ordered transient interior Objects. No device, GPU resource,
// merchant/recruit dynamic roster, or CSM selection is represented here.
#include "pirate_render_shop_interior_layout_cpu.h"
#include "rendering/mesh/pirate_render_mesh_cpu_bounds.h"
#include "rendering/mesh/pirate_render_mesh_factory_original_cpu.h"
#include "pirate_render_original_object_materialization_cpu.h"

#include <cmath>
#include <cstdint>
#include <map>
#include <memory>
#include <stdexcept>
#include <vector>

namespace PirateRender
{
struct ShopInteriorColliderBoxCpu
{
    std::array<float, 3> center{};
    std::array<float, 3> half{};
    bool blocksActors = true;
    bool blocksShots = true;
    bool trigger = false;
};

struct ShopInteriorGeometryCpu
{
    std::vector<MeshVertex> vertices;
    std::vector<std::uint16_t> indices;
    std::vector<ShopInteriorColliderBoxCpu> collisionBoxes;
    RenderMeshLocalBoundsCpu localBounds{};
    bool fallbackTriangleAdded = false;
    std::uint64_t contentHash = 0;
    // Real retained selected-geometry product, not a census-created token.
    OriginalRenderMeshFactoryCpu originalBufferFactory;
};

using ShopInteriorGeometryKeyCpu = std::pair<ShopInteriorPropKindCpu, int>;
inline auto& ShopInteriorGeometryStorageCpu()
{
    static std::map<ShopInteriorGeometryKeyCpu,
        std::shared_ptr<const ShopInteriorGeometryCpu>> sources;
    return sources;
}

inline void ShopInteriorHashBytesCpu(std::uint64_t& hash,
    const void* data, std::size_t bytes) noexcept
{
    const auto* input = static_cast<const unsigned char*>(data);
    for (std::size_t i = 0; i < bytes; ++i)
    {
        hash ^= input[i];
        hash *= 1099511628211ull;
    }
}

// Only the game-thread scene producer replaces this cache. Existing frame
// originals keep their old immutable geometry alive across asset rebuilds.
// Retain the actual selected payload, then return its move-only fresh upload
// product; the DX11 producer must consume THAT product, not re-decode/re-mint.
template<class Mesh>
inline FreshPreparedRenderMeshUploadCpu<Mesh> RetainShopInteriorFreshUploadCpu(
    ShopInteriorPropKindCpu kind, int itemIndex, PreparedRenderMeshCpu<Mesh>&& prepared)
{
    const auto& mesh = prepared.mesh;
    constexpr std::size_t maximumMeshBytes = 4u * 1024u * 1024u;
    if (mesh.vertices.empty() || mesh.indices.empty() || mesh.indices.size() % 3 ||
        mesh.vertices.size() > maximumMeshBytes / sizeof(MeshVertex) ||
        mesh.indices.size() >
            (maximumMeshBytes - mesh.vertices.size() * sizeof(MeshVertex)) / sizeof(std::uint16_t) ||
        mesh.collisionBoxes.size() > 4096 ||
        !MeshUploadSizeFits(mesh.vertices.size(), mesh.indices.size(), MeshIndexFormat::UInt16) ||
        !std::all_of(mesh.indices.begin(), mesh.indices.end(),
            [&mesh](std::uint16_t index) { return index < mesh.vertices.size(); }))
        throw std::runtime_error("Shop interior selected CPU geometry is invalid or oversized.");
    const auto finite = [](float value) { return std::isfinite(value); };
    const auto& bounds = prepared.localBounds;
    if (!finite(bounds.center.x) || !finite(bounds.center.y) || !finite(bounds.center.z) ||
        !finite(bounds.minY) || !finite(bounds.maxY) || !finite(bounds.radius))
        throw std::runtime_error("Shop interior selected CPU bounds are invalid.");
    auto source = std::make_shared<ShopInteriorGeometryCpu>();
    source->vertices = mesh.vertices;
    source->indices = mesh.indices;
    source->localBounds = bounds;
    source->fallbackTriangleAdded = prepared.fallbackTriangleAdded;
    source->collisionBoxes.reserve(mesh.collisionBoxes.size());
    for (const auto& box : mesh.collisionBoxes)
    {
        ShopInteriorColliderBoxCpu captured{
            {box.center.x, box.center.y, box.center.z},
            {box.half.x, box.half.y, box.half.z},
            box.blocksActors, box.blocksShots, box.trigger};
        if (!std::all_of(captured.center.begin(), captured.center.end(), finite) ||
            !std::all_of(captured.half.begin(), captured.half.end(), finite))
            throw std::runtime_error("Shop interior selected CPU collider is invalid.");
        source->collisionBoxes.push_back(captured);
    }
    std::uint64_t hash = 14695981039346656037ull;
    ShopInteriorHashBytesCpu(hash, source->vertices.data(), source->vertices.size() * sizeof(MeshVertex));
    ShopInteriorHashBytesCpu(hash, source->indices.data(), source->indices.size() * sizeof(std::uint16_t));
    // Hash members, not structure padding. Collider metadata must not silently
    // change underneath a geometry key used by a later native scene source.
    for (const auto& box : source->collisionBoxes)
    {
        ShopInteriorHashBytesCpu(hash, box.center.data(), sizeof(float) * 3);
        ShopInteriorHashBytesCpu(hash, box.half.data(), sizeof(float) * 3);
        ShopInteriorHashBytesCpu(hash, &box.blocksActors, sizeof(bool));
        ShopInteriorHashBytesCpu(hash, &box.blocksShots, sizeof(bool));
        ShopInteriorHashBytesCpu(hash, &box.trigger, sizeof(bool));
    }
    ShopInteriorHashBytesCpu(hash, &source->fallbackTriangleAdded, sizeof(bool));
    source->contentHash = hash ? hash : 1;
    const ShopInteriorGeometryKeyCpu key{
        kind, kind == ShopInteriorPropKindCpu::ItemDisplay ? itemIndex : -1};
    auto& storage = ShopInteriorGeometryStorageCpu();
    if (storage.find(key) == storage.end() && storage.size() >= 64)
        throw std::runtime_error("Shop interior CPU geometry key bound exceeded.");
    std::size_t totalBytes = source->vertices.size() * sizeof(MeshVertex) +
        source->indices.size() * sizeof(std::uint16_t) +
        source->collisionBoxes.size() * sizeof(ShopInteriorColliderBoxCpu);
    for (const auto& entry : storage)
    {
        if (entry.first == key) continue;
        totalBytes += entry.second->vertices.size() * sizeof(MeshVertex) +
            entry.second->indices.size() * sizeof(std::uint16_t) +
            entry.second->collisionBoxes.size() * sizeof(ShopInteriorColliderBoxCpu);
    }
    if (totalBytes > 16u * 1024u * 1024u)
        throw std::runtime_error("Shop interior CPU geometry storage bound exceeded.");
    // The retained copy and the actual fresh upload share one CPU plan only
    // after the real selected payload passes all existing cache bounds. The
    // original mesh is already post-fallback and nonempty: preparing it again
    // leaves every vertex/index/collider unchanged, as the DX11 factory did.
    auto freshUpload = PrepareFreshRenderMeshUploadCpu(std::move(prepared.mesh));
    freshUpload.Prepared().fallbackTriangleAdded = prepared.fallbackTriangleAdded;
    source->originalBufferFactory = freshUpload.Factory();
    storage[key] = std::move(source);
    // Native callers retain the CPU copy, not a DX11 allocation or successful
    // pair. Repeated Objects keep that same immutable source; 16 MiB/64 keys
    // still bound payload, not token/control-block or physical GPU memory.
    return freshUpload;
}

inline std::shared_ptr<const ShopInteriorGeometryCpu> FindShopInteriorGeometryCpu(
    ShopInteriorPropKindCpu kind, int itemIndex)
{
    const auto& storage = ShopInteriorGeometryStorageCpu();
    const auto found = storage.find({kind,
        kind == ShopInteriorPropKindCpu::ItemDisplay ? itemIndex : -1});
    return found == storage.end() ? nullptr : found->second;
}

// A lightweight original mesh product, not another geometry decode or upload.
// Publication is const; value copies share the exact selected owned geometry
// and carry the actual producer's copy edge to its shared fresh pair root.
struct ShopInteriorOriginalProductViewCpu
{
    std::shared_ptr<const ShopInteriorGeometryCpu> geometry;
    OriginalRenderMeshFactoryCpu originalBufferFactory;

    bool MatchesFreshRoot() const noexcept
    {
        if (!geometry) return false;
        const auto& root = geometry->originalBufferFactory;
        return root.HasFreshPairAllocationRecipe() && !root.pairCopyRecipe &&
            root.kind == OriginalRenderMeshFactoryKindCpu::IndependentPair &&
            root.allocation->operation == OriginalRenderMeshPairAllocationRecipeCpu::FreshPreparedR16Pair &&
            originalBufferFactory.HasCopiedPairRecipe() && originalBufferFactory.SameWitness(root);
    }
};

// Only AddSceneShopProp's actual Object producer calls this. The fresh plan
// already belongs to RetainShopInteriorFreshUploadCpu's selected product;
// this value-copy adds no fresh root and copies no vertex/index/collider data.
inline std::shared_ptr<const ShopInteriorOriginalProductViewCpu> CopyShopInteriorOriginalProductCpu(
    const std::shared_ptr<const ShopInteriorGeometryCpu>& geometry)
{
    if (!geometry) throw std::runtime_error("Shop Object copy has no selected product.");
    const ShopInteriorOriginalProductViewCpu source{geometry, geometry->originalBufferFactory};
    auto copied = CopyOriginalRenderMeshProductCpu(source);
    if (!copied.MatchesFreshRoot())
        throw std::runtime_error("Shop Object copy has no actual shared fresh root/edge.");
    return std::make_shared<const ShopInteriorOriginalProductViewCpu>(std::move(copied));
}

// Materialize THAT producer copy in the original backend. The caller must
// additionally authenticate its actual successful source VB/IB pair. This
// copy preserves all original material/collision/buffer ownership and carries
// the same immutable edge as the CPU Object product, not a census-minted edge.
template<class Product>
inline Product CopyShopInteriorOriginalBackendProductCpu(const Product& source,
    const ShopInteriorOriginalProductViewCpu& copiedView)
{
    if (!copiedView.MatchesFreshRoot() ||
        !source.originalBufferFactory.SameWitness(copiedView.geometry->originalBufferFactory))
        throw std::runtime_error("Shop Object backend copy differs from its selected fresh product.");
    Product copied(source);
    copied.originalBufferFactory = copiedView.originalBufferFactory;
    return copied;
}

struct ShopInteriorOriginalObjectCpu
{
    int shopIndex = -1;
    ShopInteriorPropKindCpu kind = ShopInteriorPropKindCpu::WeaponRack;
    int itemIndex = -1;
    ShopInteriorPropTransformCpu transform{};
    std::shared_ptr<const ShopInteriorGeometryCpu> geometry;
    bool islandWorldOffsetApplied = false;
    std::shared_ptr<const ShopInteriorOriginalProductViewCpu> product;
    OriginalObjectMaterializationCpu41 materialization61; // Actual AddSceneShopProp Object, not reconstructed defaults.
};

inline const OriginalObjectMaterializationCpu41& RequireShopInteriorOriginalObjectCpu61(
    const ShopInteriorOriginalObjectCpu& object)
{
    const auto& full=object.materialization61;const auto& t=object.transform;
    if(!full.captured || !object.product || object.product->geometry!=object.geometry || !object.product->MatchesFreshRoot() ||
        full.position.x!=t.position[0] || full.position.y!=t.position[1] || full.position.z!=t.position[2] ||
        full.rotation.x!=t.rotation[0] || full.rotation.y!=t.rotation[1] || full.rotation.z!=t.rotation[2] ||
        full.scale.x!=t.scale[0] || full.scale.y!=t.scale[1] || full.scale.z!=t.scale[2] ||
        full.fields.authoredSurface || full.thinGlass)
        throw std::runtime_error("Shop interior lost its actual complete ordinary Object/material parent.");
    return full;
}

struct ShopInteriorOriginalFrameCpu
{
    bool captured = false;
    std::uint32_t worldSeed = 0;
    std::uint32_t islandSeed = 0;
    int islandIndex = -1;
    std::uint64_t sourceEpoch = 0;
    float simulationTimeSeconds = 0.0f;
    float gameClockSeconds = 0.0f;
    std::vector<ShopInteriorOriginalObjectCpu> objects;
};

template<class HeightAt>
inline std::array<float, 3> OffsetShopInteriorOriginalToIslandCpu(
    const std::array<float, 3>& position, const std::array<float, 3>& islandPosition,
    float groundY, HeightAt&& heightAt)
{
    const float localY = position[1];
    const float x = position[0] + islandPosition[0];
    const float z = position[2] + islandPosition[2];
    return {x, heightAt(x, z) + std::max(0.0f, localY - groundY), z};
}

// A source signature is available only after the producer's actual ordered
// traversal and island-world offsets. Empty captured sources still require an
// explicit interaction lifecycle epoch; an absent source is never an empty list.
inline std::uint64_t ShopInteriorOriginalFrameSignatureCpu(
    const ShopInteriorOriginalFrameCpu& frame)
{
    if (!frame.captured || !frame.worldSeed || frame.islandIndex < 0 ||
        !frame.sourceEpoch || frame.objects.size() > 42 ||
        !std::isfinite(frame.simulationTimeSeconds) || !std::isfinite(frame.gameClockSeconds))
        return 0;
    const auto finite = [](float value) { return std::isfinite(value); };
    std::uint64_t hash = 14695981039346656037ull;
    ShopInteriorHashBytesCpu(hash, &frame.worldSeed, sizeof(frame.worldSeed));
    ShopInteriorHashBytesCpu(hash, &frame.islandSeed, sizeof(frame.islandSeed));
    ShopInteriorHashBytesCpu(hash, &frame.islandIndex, sizeof(frame.islandIndex));
    ShopInteriorHashBytesCpu(hash, &frame.sourceEpoch, sizeof(frame.sourceEpoch));
    int previousShopIndex = -1;
    for (const auto& original : frame.objects)
    {
        if (!original.materialization61.captured || !original.geometry || !original.geometry->contentHash ||
            !original.product || original.product->geometry != original.geometry || !original.product->MatchesFreshRoot() ||
            !original.geometry->originalBufferFactory.HasAllocationIdentity() ||
            original.geometry->originalBufferFactory.kind != OriginalRenderMeshFactoryKindCpu::IndependentPair ||
            !original.islandWorldOffsetApplied || original.shopIndex < previousShopIndex ||
            original.shopIndex < 0 || original.shopIndex >= 6 ||
            !std::all_of(original.transform.position.begin(), original.transform.position.end(), finite) ||
            !std::all_of(original.transform.rotation.begin(), original.transform.rotation.end(), finite) ||
            !std::all_of(original.transform.scale.begin(), original.transform.scale.end(), finite))
            return 0;
        previousShopIndex = original.shopIndex;
        ShopInteriorHashBytesCpu(hash, &original.shopIndex, sizeof(original.shopIndex));
        ShopInteriorHashBytesCpu(hash, &original.kind, sizeof(original.kind));
        ShopInteriorHashBytesCpu(hash, &original.itemIndex, sizeof(original.itemIndex));
        ShopInteriorHashBytesCpu(hash, original.transform.position.data(), sizeof(float) * 3);
        ShopInteriorHashBytesCpu(hash, original.transform.rotation.data(), sizeof(float) * 3);
        ShopInteriorHashBytesCpu(hash, original.transform.scale.data(), sizeof(float) * 3);
        ShopInteriorHashBytesCpu(hash, &original.geometry->contentHash, sizeof(std::uint64_t));
        const auto& full=original.materialization61;const auto& t=original.transform;
        if(full.fields.authoredSurface || full.thinGlass ||
            full.position.x!=t.position[0] || full.position.y!=t.position[1] || full.position.z!=t.position[2] ||
            full.rotation.x!=t.rotation[0] || full.rotation.y!=t.rotation[1] || full.rotation.z!=t.rotation[2] ||
            full.scale.x!=t.scale[0] || full.scale.y!=t.scale[1] || full.scale.z!=t.scale[2])return 0;
        VisitOriginalObjectMaterializationCpu41(full,[&](const auto& value){ShopInteriorHashBytesCpu(hash,&value,sizeof(value));});
    }
    return hash ? hash : 1;
}
}
