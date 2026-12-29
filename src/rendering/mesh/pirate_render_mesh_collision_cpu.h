#pragma once

// CPU collision metadata retained by CreateRenderMesh, without RenderMesh or
// a graphics device. Explicit captured emptiness differs from absent metadata.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace PirateRender
{
struct RenderMeshColliderBoxCpu
{
    std::array<float, 3> center{};
    std::array<float, 3> half{};
    bool blocksActors = true;
    bool blocksShots = true;
    bool trigger = false;
};

struct RenderMeshColliderTriangleCpu
{
    std::array<float, 3> a{}, b{}, c{};
};

struct RenderMeshCollisionSourceCpu
{
    bool captured = false;
    std::vector<RenderMeshColliderBoxCpu> boxes;
    std::vector<RenderMeshColliderTriangleCpu> terrainTriangles;
    std::uint64_t contentHash = 0;
};

inline std::uint64_t RenderMeshCollisionContentHashCpu(
    const RenderMeshCollisionSourceCpu& source) noexcept
{
    if (!source.captured) return 0;
    std::uint64_t hash = 14695981039346656037ull;
    const auto add = [&hash](const void* data, std::size_t count)
    {
        const auto* bytes = static_cast<const unsigned char*>(data);
        for (std::size_t i = 0; i < count; ++i) { hash ^= bytes[i]; hash *= 1099511628211ull; }
    };
    const auto boxes = static_cast<std::uint64_t>(source.boxes.size());
    const auto triangles = static_cast<std::uint64_t>(source.terrainTriangles.size());
    add(&boxes, sizeof(boxes)); add(&triangles, sizeof(triangles));
    for (const auto& box : source.boxes)
    {
        add(box.center.data(), sizeof(float) * 3); add(box.half.data(), sizeof(float) * 3);
        add(&box.blocksActors, sizeof(bool)); add(&box.blocksShots, sizeof(bool));
        add(&box.trigger, sizeof(bool));
    }
    for (const auto& triangle : source.terrainTriangles)
    {
        add(triangle.a.data(), sizeof(float) * 3);
        add(triangle.b.data(), sizeof(float) * 3);
        add(triangle.c.data(), sizeof(float) * 3);
    }
    return hash ? hash : 1;
}

inline bool ValidRenderMeshCollisionSourceCpu(
    const RenderMeshCollisionSourceCpu& source) noexcept
{
    if (!source.captured || !source.contentHash || source.boxes.size() > 4096 ||
        source.terrainTriangles.size() > 131072) return false;
    const auto finite = [](float value) { return std::isfinite(value); };
    for (const auto& box : source.boxes)
        if (!std::all_of(box.center.begin(), box.center.end(), finite) ||
            !std::all_of(box.half.begin(), box.half.end(), finite)) return false;
    for (const auto& triangle : source.terrainTriangles)
        if (!std::all_of(triangle.a.begin(), triangle.a.end(), finite) ||
            !std::all_of(triangle.b.begin(), triangle.b.end(), finite) ||
            !std::all_of(triangle.c.begin(), triangle.c.end(), finite)) return false;
    return source.contentHash == RenderMeshCollisionContentHashCpu(source);
}

inline bool RenderMeshCollisionSourceAbsentCpu(
    const RenderMeshCollisionSourceCpu& source) noexcept
{
    return !source.captured && !source.contentHash && source.boxes.empty() &&
        !source.boxes.capacity() && source.terrainTriangles.empty() &&
        !source.terrainTriangles.capacity();
}

template<class Mesh>
inline RenderMeshCollisionSourceCpu CaptureRenderMeshCollisionSourceCpu(const Mesh& mesh)
{
    if (mesh.collisionBoxes.size() > 4096 || mesh.terrainTriangles.size() > 131072)
        throw std::runtime_error("CPU mesh collision metadata exceeds its source bound.");
    RenderMeshCollisionSourceCpu source{};
    source.boxes.reserve(mesh.collisionBoxes.size());
    for (const auto& box : mesh.collisionBoxes)
        source.boxes.push_back({{box.center.x, box.center.y, box.center.z},
            {box.half.x, box.half.y, box.half.z}, box.blocksActors, box.blocksShots, box.trigger});
    source.terrainTriangles.reserve(mesh.terrainTriangles.size());
    for (const auto& triangle : mesh.terrainTriangles)
        source.terrainTriangles.push_back({{triangle.a.x, triangle.a.y, triangle.a.z},
            {triangle.b.x, triangle.b.y, triangle.b.z}, {triangle.c.x, triangle.c.y, triangle.c.z}});
    source.captured = true;
    source.contentHash = RenderMeshCollisionContentHashCpu(source);
    if (!ValidRenderMeshCollisionSourceCpu(source))
        throw std::runtime_error("CPU mesh collision metadata is invalid.");
    return source;
}
}
