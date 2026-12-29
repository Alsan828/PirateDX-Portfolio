#pragma once

// CPU-only static authored part shared by the graphics backends. Build this
// after any asset batching so names, bounds and index storage match the part
// that will be uploaded. No texture or GPU resource is resolved here.
#include "pirate_render_authored_mesh_data.h"
#include "pirate_render_authored_asset_source_cpu77b.h"
#include "resources/world/pirate_goldenwake_building_instance_source_cpu76b.h"
#include "pirate_render_mesh_factory_original_cpu.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace PirateRender
{
struct GoldenwakePostBatchModelSourceCpu77j;
struct OriginalTownHlodSourceFamilyCpu77l;
struct AuthoredStaticPartPacket
{
    std::vector<MeshVertex> vertices;
    std::vector<AuthoredBasis> basis;
    // SAME complete CPU Asset, never the old stack object or GPU evidence.
    std::shared_ptr<const AuthoredAssetSourceCpu77b> originalAsset77b;
    std::size_t originalPartOrdinal77b = static_cast<std::size_t>(-1);
    std::shared_ptr<const OriginalTownHlodSourceFamilyCpu77l> originalHlodSource77m;
    bool originalHlodDistant77m = false; // Valid only with the actual HLOD parent above.
    // Whole parent, NOT a single raw part identity for merged near geometry.
    std::shared_ptr<const AuthoredAssetSourceCpu77b> wholeAsset77e;
    std::shared_ptr<const GoldenwakePostBatchModelSourceCpu77j> postBatchModel77j;
    std::shared_ptr<const GoldenwakePostBatchModelSourceCpu77j> postNearModel77n; // Full final post domain, never raw singleton.
    std::size_t rawPartOrdinal77j = static_cast<std::size_t>(-1);
    std::shared_ptr<const PirateWorldData::GoldenwakeBuildingInstanceSourceCpu76b> instances77e;
    std::size_t instanceOrdinal77e = static_cast<std::size_t>(-1);

    // BORROWED: points into the source Mesh::indices vector, not this packet.
    // Keep that mesh alive and do not resize/move its indices until the backend
    // has copied them. The count is independent of the vertex stream lengths.
    const std::uint32_t* sourceIndices = nullptr;
    std::size_t sourceIndexCount = 0;
    // Opt-in retained storage for a packet that outlives its source Asset.
    // Access through IndexData/IndexCount: a pointer into this vector would
    // become stale when the packet is copied or moved.
    std::vector<std::uint32_t> ownedIndices;

    const std::uint32_t* IndexData() const noexcept
    {
        return ownedIndices.empty() ? sourceIndices : ownedIndices.data();
    }
    std::size_t IndexCount() const noexcept
    {
        return ownedIndices.empty() ? sourceIndexCount : ownedIndices.size();
    }
    void OwnIndices()
    {
        if (!ownedIndices.empty()) return;
        if (!sourceIndices || !sourceIndexCount)
            throw std::runtime_error("Cannot retain missing authored indices");
        ownedIndices.assign(sourceIndices, sourceIndices + sourceIndexCount);
        sourceIndices = nullptr;
        sourceIndexCount = 0;
    }

    std::string sourcePartName;
    std::string sourceMaterialName;
    std::uint32_t materialIndex = 0;
    std::array<float, 4> baseFactor{};
    std::array<float, 4> surface{};
    std::array<float, 3> boundsMin{};
    std::array<float, 3> boundsMax{};
    // Each nonempty entry is an unresolved sibling PTEX path for its map kind.
    // Empty entries are valid when the material has no map of that kind.
    std::array<std::filesystem::path, 3> texturePaths{};
    bool thinGlass = false;
};

inline AuthoredStaticPartPacket BuildAuthoredStaticPartPacket(const pirate::town::Asset& asset,
    const pirate::town::Mesh& part)
{
    const auto& material = asset.materials.at(part.material);
    auto meshData = BuildAuthoredMeshData(part, material);
    AuthoredStaticPartPacket packet;
    packet.vertices = std::move(meshData.vertices);
    packet.basis = std::move(meshData.basis);
    packet.sourceIndices = part.indices.data();
    packet.sourceIndexCount = part.indices.size();
    packet.sourcePartName = part.name;
    packet.sourceMaterialName = material.name;
    packet.materialIndex = part.material;
    packet.baseFactor = material.baseFactor;
    packet.surface = material.surface;
    packet.boundsMin = part.boundsMin;
    packet.boundsMax = part.boundsMax;
    for (std::size_t kind = 0; kind < packet.texturePaths.size(); ++kind)
        if (!material.textures[kind].empty())
            packet.texturePaths[kind] = asset.directory / std::filesystem::u8path(material.textures[kind]);
    packet.thinGlass = pirate::town::IsTownThinGlass(material);
    return packet;
}

// A fresh upload plan comes only from converting an actual post-batch Asset
// part. This owns the converted vertex/basis streams but BORROWS its indices
// until OwnIndices or the backend copy. It is not a successful GPU allocation,
// an alias to another decode, or a complete original-object census. Publish
// its witness only with the actual validated product and live backend pair.
class FreshAuthoredStaticPartUploadCpu
{
public:
    FreshAuthoredStaticPartUploadCpu(FreshAuthoredStaticPartUploadCpu&&) noexcept = default;
    FreshAuthoredStaticPartUploadCpu& operator=(FreshAuthoredStaticPartUploadCpu&&) noexcept = default;
    FreshAuthoredStaticPartUploadCpu(const FreshAuthoredStaticPartUploadCpu&) = delete;
    FreshAuthoredStaticPartUploadCpu& operator=(const FreshAuthoredStaticPartUploadCpu&) = delete;
    AuthoredStaticPartPacket& Packet() noexcept { return packet_; }
    const OriginalRenderMeshFactoryCpu& Factory() const noexcept { return factory_; }

private:
    friend class AuthoredStaticModelPacketView;
    explicit FreshAuthoredStaticPartUploadCpu(AuthoredStaticPartPacket packet)
        : packet_(std::move(packet)), factory_(OriginalRenderMeshFactoryCpu::Independent(
            OriginalRenderMeshPairAllocationRecipeCpu::FreshAuthoredPartPair)) {}
    AuthoredStaticPartPacket packet_;
    OriginalRenderMeshFactoryCpu factory_;
};

struct AuthoredStaticLocalBounds
{
    std::array<float, 3> min{};
    std::array<float, 3> max{};
    bool valid = false;
};

// Borrow a post-batch Asset for a local upload scope. Part() converts only the
// requested mesh; its index pointer remains borrowed from that same Asset.
class AuthoredStaticModelPacketView
{
public:
    explicit AuthoredStaticModelPacketView(const pirate::town::Asset& asset,
        std::shared_ptr<const AuthoredAssetSourceCpu77b> source77b = {})
        : asset_(asset), source77b_(std::move(source77b))
    {
        if (source77b_ && &source77b_->asset != &asset_)
            throw std::runtime_error("Authored packet view lost its final immutable Asset authority");
        for (const auto& part : asset_.meshes)
        {
            bool finite = true;
            for (std::size_t axis = 0; axis < 3; ++axis)
                finite = finite && std::isfinite(part.boundsMin[axis]) && std::isfinite(part.boundsMax[axis]);
            if (!finite) continue;
            if (!bounds_.valid)
            {
                bounds_.min = part.boundsMin;
                bounds_.max = part.boundsMax;
                bounds_.valid = true;
            }
            else for (std::size_t axis = 0; axis < 3; ++axis)
            {
                bounds_.min[axis] = std::min(bounds_.min[axis], part.boundsMin[axis]);
                bounds_.max[axis] = std::max(bounds_.max[axis], part.boundsMax[axis]);
            }
        }
    }
    AuthoredStaticModelPacketView(const pirate::town::Asset&&) = delete;

    std::size_t PartCount() const noexcept { return asset_.meshes.size(); }
    AuthoredStaticPartPacket Part(std::size_t index) const
    {
        auto packet = BuildAuthoredStaticPartPacket(asset_, asset_.meshes.at(index));
        packet.originalAsset77b = source77b_;
        if (source77b_) packet.originalPartOrdinal77b = index;
        return packet;
    }
    // Unlike ordinary Part(), this declares one actual fresh upload plan.
    // Moving it carries the same witness; RenderMesh/product copies retain it.
    FreshAuthoredStaticPartUploadCpu FreshPart(std::size_t index) const
    {
        return FreshAuthoredStaticPartUploadCpu(Part(index));
    }
    const AuthoredStaticLocalBounds& LocalBounds() const noexcept { return bounds_; }

private:
    const pirate::town::Asset& asset_;
    std::shared_ptr<const AuthoredAssetSourceCpu77b> source77b_;
    AuthoredStaticLocalBounds bounds_;
};
} // namespace PirateRender
