#pragma once

// The CPU geometry and local sphere used by CreateRenderMesh before DX11 upload.
// Native backends can use these same operations without a graphics device.
#include "pirate_render_mesh_upload.h"
#include "pirate_render_mesh_factory_original_cpu.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <utility>
#include <vector>

namespace PirateRender
{

struct RenderMeshLocalBoundsCpu
{
    DirectX::XMFLOAT3 center{0.0f, 0.0f, 0.0f};
    float minY = 0.0f;
    float maxY = 0.0f;
    float radius = 0.0f;
};

// CreateDynamicRenderMesh's original ribbon envelope. Updating vertices
// never tightened this sphere; native ribbons must retain the same culling.
inline RenderMeshLocalBoundsCpu DynamicRibbonOriginalLocalBoundsCpu() noexcept
{
    return {{0.0f,0.0f,0.0f},-4.0f,4.0f,10000.0f};
}

// Matches CreateRenderMesh's former AddTriangle fallback. In particular, an
// empty index list appends this triangle after any existing source vertices.
// The caller clears its collision/editor data only when this returns true.
inline bool EnsureRenderMeshFallbackTriangleCpu(
    std::vector<MeshVertex>& vertices,
    std::vector<std::uint16_t>& indices)
{
    if (!vertices.empty() && !indices.empty()) return false;

    const std::uint16_t base = static_cast<std::uint16_t>(vertices.size());
    const DirectX::XMFLOAT4 color{0.0f, 0.0f, 0.0f, 0.0f};
    vertices.push_back({{0.0f, 0.0f, 0.0f}, color});
    vertices.push_back({{0.001f, 0.0f, 0.0f}, color});
    vertices.push_back({{0.0f, 0.001f, 0.0f}, color});
    indices.push_back(base + 0);
    indices.push_back(base + 1);
    indices.push_back(base + 2);
    return true;
}

// Preserve the original vertex walk and float arithmetic: the center is the
// AABB midpoint, while the radius is the farthest *actual* source vertex.
inline RenderMeshLocalBoundsCpu ComputeRenderMeshLocalBoundsCpu(
    const std::vector<MeshVertex>& vertices)
{
    RenderMeshLocalBoundsCpu bounds;
    if (!vertices.empty())
    {
        DirectX::XMFLOAT3 minBounds = vertices.front().position;
        DirectX::XMFLOAT3 maxBounds = vertices.front().position;
        for (const MeshVertex& vertex : vertices)
        {
            minBounds.x = std::min(minBounds.x, vertex.position.x);
            minBounds.y = std::min(minBounds.y, vertex.position.y);
            minBounds.z = std::min(minBounds.z, vertex.position.z);
            maxBounds.x = std::max(maxBounds.x, vertex.position.x);
            maxBounds.y = std::max(maxBounds.y, vertex.position.y);
            maxBounds.z = std::max(maxBounds.z, vertex.position.z);
        }

        bounds.center = {
            (minBounds.x + maxBounds.x) * 0.5f,
            (minBounds.y + maxBounds.y) * 0.5f,
            (minBounds.z + maxBounds.z) * 0.5f};
        bounds.minY = minBounds.y;
        bounds.maxY = maxBounds.y;

        float radiusSq = 0.0f;
        for (const MeshVertex& vertex : vertices)
        {
            const float dx = vertex.position.x - bounds.center.x;
            const float dy = vertex.position.y - bounds.center.y;
            const float dz = vertex.position.z - bounds.center.z;
            radiusSq = std::max(radiusSq, dx * dx + dy * dy + dz * dz);
        }
        bounds.radius = std::sqrt(radiusSq);
    }
    return bounds;
}

// Own the exact post-fallback mesh passed to a backend upload, together with
// the sphere computed from those same vertices. Kept as a template so this
// device-free header does not have to include the game's CpuMesh definition.
template<class Mesh>
struct PreparedRenderMeshCpu
{
    Mesh mesh;
    RenderMeshLocalBoundsCpu localBounds{};
    bool fallbackTriangleAdded = false;
};

template<class Mesh>
inline PreparedRenderMeshCpu<std::decay_t<Mesh>> PrepareRenderMeshCpu(
    Mesh&& input)
{
    using OwnedMesh = std::decay_t<Mesh>;
    OwnedMesh mesh(std::forward<Mesh>(input));
    const bool fallback = EnsureRenderMeshFallbackTriangleCpu(
        mesh.vertices, mesh.indices);
    if (fallback)
    {
        mesh.collisionBoxes.clear();
        mesh.terrainTriangles.clear();
        mesh.editablePrimitives.clear();
    }
    const auto bounds = ComputeRenderMeshLocalBoundsCpu(mesh.vertices);
    return {std::move(mesh), bounds, fallback};
}

// Opt-in fresh backend upload production; ordinary PrepareRenderMeshCpu keeps
// serving metadata/collision callers without minting allocation witnesses.
template<class Mesh> class FreshPreparedRenderMeshUploadCpu;
template<class Mesh>
FreshPreparedRenderMeshUploadCpu<std::decay_t<Mesh>> PrepareFreshRenderMeshUploadCpu(Mesh&& input);
template<class Mesh>
FreshPreparedRenderMeshUploadCpu<std::decay_t<Mesh>> PrepareFreshNonemptyRenderMeshUploadCpu(Mesh&& input);

template<class Mesh>
class FreshPreparedRenderMeshUploadCpu
{
public:
    FreshPreparedRenderMeshUploadCpu(FreshPreparedRenderMeshUploadCpu&&) = default;
    FreshPreparedRenderMeshUploadCpu& operator=(FreshPreparedRenderMeshUploadCpu&&) = default;
    FreshPreparedRenderMeshUploadCpu(const FreshPreparedRenderMeshUploadCpu&) = delete;
    FreshPreparedRenderMeshUploadCpu& operator=(const FreshPreparedRenderMeshUploadCpu&) = delete;
    PreparedRenderMeshCpu<Mesh>& Prepared() & noexcept { return prepared_; }
    const OriginalRenderMeshFactoryCpu& Factory() const & noexcept { return factory_; }

private:
    template<class Source>
    friend FreshPreparedRenderMeshUploadCpu<std::decay_t<Source>> PrepareFreshRenderMeshUploadCpu(Source&&);
    template<class Source>
    friend FreshPreparedRenderMeshUploadCpu<std::decay_t<Source>> PrepareFreshNonemptyRenderMeshUploadCpu(Source&&);
    explicit FreshPreparedRenderMeshUploadCpu(PreparedRenderMeshCpu<Mesh> prepared)
        : prepared_(std::move(prepared)), factory_(OriginalRenderMeshFactoryCpu::Independent(
            OriginalRenderMeshPairAllocationRecipeCpu::FreshPreparedR16Pair)) {}
    PreparedRenderMeshCpu<Mesh> prepared_;
    OriginalRenderMeshFactoryCpu factory_;
};

template<class Mesh>
inline FreshPreparedRenderMeshUploadCpu<std::decay_t<Mesh>> PrepareFreshRenderMeshUploadCpu(Mesh&& input)
{
    // Own the same actual post-fallback mesh and original bounds, then make a
    // fresh CPU upload plan. This is NOT GPU success, catalog alias/admission,
    // a token for another decode, or an original-object completeness receipt.
    return FreshPreparedRenderMeshUploadCpu<std::decay_t<Mesh>>(
        PrepareRenderMeshCpu(std::forward<Mesh>(input)));
}

// Actual validated nonempty producers (including GWALK chunks) need the same
// owned fresh upload product without inventing CpuMesh collision/editor data
// or applying a fallback to a malformed source. Geometry/indices are unchanged.
template<class Mesh>
inline FreshPreparedRenderMeshUploadCpu<std::decay_t<Mesh>> PrepareFreshNonemptyRenderMeshUploadCpu(Mesh&& input)
{
    using OwnedMesh = std::decay_t<Mesh>;
    OwnedMesh mesh(std::forward<Mesh>(input));
    static_assert(std::is_same_v<typename std::decay_t<decltype(mesh.indices)>::value_type, std::uint16_t>);
    if (!MeshUploadSizeFits(mesh.vertices.size(), mesh.indices.size(), MeshIndexFormat::UInt16))
        throw std::runtime_error("Fresh nonempty render upload has no original R16 mesh.");
    const auto bounds = ComputeRenderMeshLocalBoundsCpu(mesh.vertices);
    return FreshPreparedRenderMeshUploadCpu<OwnedMesh>(
        {std::move(mesh), bounds, false});
}

} // namespace PirateRender
