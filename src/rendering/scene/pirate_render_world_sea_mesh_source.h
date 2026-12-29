#pragma once

#include "rendering/mesh/pirate_render_mesh_upload.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

namespace PirateRender
{
// The formal WorldMap sea topology is shared by both render backends.
inline constexpr int kFormalWorldSeaMeshCells = 254;
inline constexpr float kFormalWorldSeaMeshHalfSize = 2800.0f;

// CPU-only source for the formal camera-centred WorldMap sea. The DX11 wrapper
// consumes these values now; native upload can use them without DX11 ownership.
struct WorldSeaMeshSource
{
    std::vector<MeshVertex> vertices;
    std::vector<std::uint16_t> indices;
};

inline float WorldSeaAxisCoordinate(int index, int cells)
{
    return static_cast<float>(index) / static_cast<float>(cells) * 2.0f - 1.0f;
}

inline float WorldSeaRingRadius(float halfSize, float absoluteCoordinate, int cells)
{
    const int index = static_cast<int>(std::round((absoluteCoordinate * 0.5f + 0.5f) * static_cast<float>(cells)));
    const float normalized = WorldSeaAxisCoordinate(index, cells);
    const float magnitude = std::abs(normalized);
    // Camera-centred ocean LOD: a small linear/quadratic floor prevents
    // collapsed triangles at the camera, while the sixth-power tail delays
    // most of the 2.8 km expansion until the fogged far field. This spends
    // roughly twice as many radial rings on the 30-150 m crest-silhouette
    // band as the previous cubic mapping.
    const float magnitude2 = magnitude * magnitude;
    const float magnitude3 = magnitude2 * magnitude;
    const float magnitude6 = magnitude3 * magnitude3;
    const float shaped = magnitude * 0.020f + magnitude2 * 0.120f + magnitude6 * 0.860f;
    return std::abs(halfSize * shaped);
}

inline MeshVertex WorldSeaRadialVertex(float gridX, float gridZ, float radialPosition)
{
    const float circleLength = std::sqrt(gridX * gridX + gridZ * gridZ);
    const float unitX = circleLength > 0.0001f ? gridX / circleLength : 0.0f;
    const float unitZ = circleLength > 0.0001f ? gridZ / circleLength : 0.0f;
    const float px = unitX * radialPosition;
    const float pz = unitZ * radialPosition;
    return {
        {px, -0.08f, pz},
        DirectX::XMFLOAT4{0.025f, 0.19f, 0.32f, 1.0f}};
}

template<int Cells>
MeshVertex WorldSeaGridVertex(float halfSize, int x, int z, int runtimeCells = Cells)
{
    const int cells = Cells ? Cells : runtimeCells;
    const float gridX = WorldSeaAxisCoordinate(x, cells);
    const float gridZ = WorldSeaAxisCoordinate(z, cells);
    return WorldSeaRadialVertex(gridX, gridZ, WorldSeaRingRadius(halfSize, std::max(std::abs(gridX), std::abs(gridZ)), cells));
}

template<int Cells>
WorldSeaMeshSource BuildWorldSeaMeshSource(float halfSize, int runtimeCells = Cells)
{
    static_assert(Cells >= 0);
    const int cells=Cells ? Cells : runtimeCells;
    if constexpr(Cells==0) {
        if(cells<2 || cells>254 || (cells&1))throw std::invalid_argument("Invalid transition water grid");
    }
    static_assert((static_cast<std::uint64_t>(Cells) + 1u) *
        (static_cast<std::uint64_t>(Cells) + 1u) <=
        static_cast<std::uint64_t>(std::numeric_limits<std::uint16_t>::max()) + 1u);
    const std::size_t vertexCount = static_cast<std::size_t>(cells + 1) * (cells + 1);
    const std::size_t indexCount = static_cast<std::size_t>(cells) * cells * 6u;
    static_assert(Cells==0 || MeshUploadSizeFits((Cells+1u)*(Cells+1u),Cells*Cells*6u,MeshIndexFormat::UInt16));
    if (!std::isfinite(halfSize) || halfSize <= 0.0f)
        throw std::invalid_argument("World sea mesh half-size must be finite and positive.");

    WorldSeaMeshSource mesh;
    const int verticesPerSide = cells + 1;

    mesh.vertices.reserve(vertexCount);
    mesh.indices.reserve(indexCount);
    // A radial ring takes its radius from the more distant axis.
    // Store both signed halves to preserve the original floating-point rounding.
    struct AxisSample { float coordinate; float radius; };
    AxisSample axis[Cells ? Cells + 1 : 255];
    for (int i = 0; i < verticesPerSide; ++i) {
        const float coordinate = WorldSeaAxisCoordinate(i, cells);
        axis[i] = {coordinate, WorldSeaRingRadius(halfSize, std::abs(coordinate), cells)};
    }
    for (int z = 0; z < verticesPerSide; ++z) {
        const auto row = axis[z];
        for (int x = 0; x < verticesPerSide; ++x) {
            const auto column = axis[x];
            const float radius = std::abs(column.coordinate) < std::abs(row.coordinate) ? row.radius : column.radius;
            mesh.vertices.push_back(WorldSeaRadialVertex(column.coordinate, row.coordinate, radius));
        }
    }

    for (int z = 0; z < cells; ++z)
    {
        for (int x = 0; x < cells; ++x)
        {
            const std::uint16_t a = static_cast<std::uint16_t>(z * verticesPerSide + x);
            const std::uint16_t b = static_cast<std::uint16_t>(a + 1);
            const std::uint16_t c = static_cast<std::uint16_t>(a + verticesPerSide + 1);
            const std::uint16_t d = static_cast<std::uint16_t>(a + verticesPerSide);
            // Alternate the diagonal so a coherent wave ridge cannot expose
            // one screen-wide family of identically oriented interpolation
            // creases as it crosses the camera-centred grid.
            if (((x + z) & 1) == 0)
            {
                mesh.indices.push_back(a);
                mesh.indices.push_back(b);
                mesh.indices.push_back(c);
                mesh.indices.push_back(a);
                mesh.indices.push_back(c);
                mesh.indices.push_back(d);
            }
            else
            {
                mesh.indices.push_back(a);
                mesh.indices.push_back(b);
                mesh.indices.push_back(d);
                mesh.indices.push_back(b);
                mesh.indices.push_back(c);
                mesh.indices.push_back(d);
            }
        }
    }
    if (mesh.vertices.size() != vertexCount || mesh.indices.size() != indexCount)
        throw std::logic_error("World sea mesh topology does not match its checked index range.");
    return mesh;
}
}
