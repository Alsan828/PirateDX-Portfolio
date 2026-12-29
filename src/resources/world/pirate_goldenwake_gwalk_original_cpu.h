#pragma once

// Backend-independent owned GWALK chunk production and Object-prefix
// description. Consumers still prove their own GPU mesh and scene lifetime.
#include "rendering/mesh/pirate_render_mesh_upload.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

// Decode the ACTUAL sequential GWALK001 vertex/color records into a fresh
// owned mesh. No metadata row, alias token or borrowed upload view can mint
// this payload. Chunk names/ground eligibility and complete file validation
// remain with each real loader; this is not GPU success or a F5 census.
template<class Mesh, class Scalar>
inline Mesh DecodeGoldenwakeGwalkChunkMeshCpu(std::uint32_t count,
    bool visibilityGround, float groundVertexTag, Scalar&& scalar)
{
    if (!count || count % 3 || count > std::numeric_limits<std::uint16_t>::max() ||
        !std::isfinite(groundVertexTag))
        throw std::runtime_error("Invalid Goldenwake GWALK owned chunk shape/tag");
    Mesh mesh;
    mesh.vertices.reserve(count);
    mesh.indices.reserve(count);
    const auto finiteScalar = [&scalar]() {
        const float value = scalar();
        if (!std::isfinite(value))
            throw std::runtime_error("Non-finite Goldenwake GWALK owned chunk value");
        return value;
    };
    for (std::uint32_t ordinal = 0; ordinal < count; ++ordinal)
    {
        PirateRender::MeshVertex vertex{};
        // Braced scalar reads preserve the original xyz, then rgb order.
        vertex.position = {finiteScalar(), finiteScalar(), finiteScalar()};
        vertex.color = {finiteScalar(), finiteScalar(), finiteScalar(), 1.0f};
        if (visibilityGround) vertex.flags.y = groundVertexTag;
        mesh.vertices.push_back(vertex);
        mesh.indices.push_back(static_cast<std::uint16_t>(ordinal));
    }
    return mesh;
}

struct GoldenwakeGwalkOriginalCpuRow
{
    size_t sourceMeshOrdinal = 0;
    std::string sourceName;
    std::array<float, 3> localBoundsCenter{};
    float localBoundsMinY = 0.0f;
    float localBoundsMaxY = 0.0f;
    float localBoundsRadius = 0.0f;
    size_t vertexCount = 0;
    size_t indexCount = 0;
    bool identityIndicesVerified = false;
    bool staticZeroSailFlags = false;
};

struct GoldenwakeGwalkOriginalCpuPrefix
{
    uint64_t geometryGeneration = 0;
    std::vector<GoldenwakeGwalkOriginalCpuRow> rows;
};

struct GoldenwakeGwalkOriginalObjectCpu
{
    GoldenwakeGwalkOriginalCpuRow source;
    std::array<float, 3> position{};
    std::array<float, 3> rotation{};
    std::array<float, 3> scale{1.0f, 1.0f, 1.0f};
    bool collisionOnly = false;
    bool firstPersonViewmodel = false;
    bool directionalShadowDisabled = false;
};

template<class PositionAt, class IndexAt>
inline GoldenwakeGwalkOriginalCpuRow DescribeGoldenwakeGwalkOriginalCpuRow(
    size_t ordinal, std::string name, size_t vertexCount, size_t indexCount,
    PositionAt&& positionAt, IndexAt&& indexAt, bool staticZeroSailFlags)
{
    if (name.empty() || !vertexCount || vertexCount != indexCount ||
        indexCount % 3 ||
        vertexCount > static_cast<size_t>(std::numeric_limits<uint16_t>::max()) + 1)
        throw std::runtime_error("Goldenwake GWALK original CPU mesh shape changed");
    for (size_t index = 0; index < indexCount; ++index)
        if (indexAt(index) != index)
            throw std::runtime_error("Goldenwake GWALK original indices are not sequential");
    auto minimum = positionAt(0);
    auto maximum = minimum;
    for (size_t index = 0; index < vertexCount; ++index)
    {
        const auto point = positionAt(index);
        for (size_t axis = 0; axis < 3; ++axis)
        {
            if (!std::isfinite(point[axis]))
                throw std::runtime_error("Goldenwake GWALK original vertex is non-finite");
            minimum[axis] = std::min(minimum[axis], point[axis]);
            maximum[axis] = std::max(maximum[axis], point[axis]);
        }
    }
    const std::array<float, 3> center{
        (minimum[0] + maximum[0]) * 0.5f,
        (minimum[1] + maximum[1]) * 0.5f,
        (minimum[2] + maximum[2]) * 0.5f};
    float radiusSquared = 0.0f;
    for (size_t index = 0; index < vertexCount; ++index)
    {
        const auto point = positionAt(index);
        const float dx = point[0] - center[0];
        const float dy = point[1] - center[1];
        const float dz = point[2] - center[2];
        radiusSquared = std::max(radiusSquared, dx * dx + dy * dy + dz * dz);
    }
    const float radius = std::sqrt(radiusSquared);
    if (!std::isfinite(radius))
        throw std::runtime_error("Goldenwake GWALK original bounds overflow");
    return {ordinal, std::move(name), center, minimum[1], maximum[1],
        radius, vertexCount, indexCount, true, staticZeroSailFlags};
}

inline std::vector<GoldenwakeGwalkOriginalObjectCpu>
PlaceGoldenwakeGwalkOriginalCpuPrefix(
    const GoldenwakeGwalkOriginalCpuPrefix& source,
    const std::array<float, 3>& islandPosition)
{
    if (!source.geometryGeneration || source.rows.empty() ||
        !std::isfinite(islandPosition[0]) || !std::isfinite(islandPosition[2]))
        throw std::runtime_error("Goldenwake GWALK original placement is invalid");
    std::vector<GoldenwakeGwalkOriginalObjectCpu> placed;
    placed.reserve(source.rows.size());
    for (size_t ordinal = 0; ordinal < source.rows.size(); ++ordinal)
    {
        const auto& row = source.rows[ordinal];
        if (row.sourceMeshOrdinal != ordinal || row.sourceName.empty() ||
            !row.identityIndicesVerified)
            throw std::runtime_error("Goldenwake GWALK original source order changed");
        GoldenwakeGwalkOriginalObjectCpu original;
        original.source = row;
        original.position = {islandPosition[0], 0.0f, islandPosition[2]};
        placed.push_back(std::move(original));
    }
    return placed;
}
