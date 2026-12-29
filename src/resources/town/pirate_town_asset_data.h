#pragma once

// CPU-only PTOWN asset layout and decoder shared by graphics backends.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <stdexcept>
#include <string>
#include <vector>
#include "pirate_town_asset_reader.h"

namespace pirate::town
{
struct Vertex
{
    float position[3];
    float normal[3];
    float tangent[4]; // xyz + handedness; bitangent = w * cross(normal, tangent)
    float uv[2];
};
static_assert(sizeof(Vertex) == 48, "PTOWN001 vertex layout mismatch");

struct Material
{
    std::string name;
    std::array<float, 4> baseFactor{};
    // roughness multiplier, metallic multiplier, normal strength, alpha cutoff.
    std::array<float, 4> surface{};
    std::array<std::string, 3> textures; // base sRGB, normal linear, ORM linear
};

inline bool IsTownThinGlass(const Material& material)
{
    const std::string base = "town_window_glass";
    if (material.name == base) return true;
    // Blender appends a numeric suffix when an existing lamp is reused in
    // another building. Its glass must retain the same rendering path.
    if (material.name.size() < base.size() + 4 ||
        material.name.compare(0, base.size() + 1, base + ".") != 0) return false;
    return std::all_of(material.name.begin() + base.size() + 1, material.name.end(),
        [](char c) { return c >= '0' && c <= '9'; });
}

struct Mesh
{
    std::string name;
    uint32_t material = 0;
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    std::array<float, 3> boundsMin{};
    std::array<float, 3> boundsMax{};
};

struct Asset
{
    std::filesystem::path directory;
    std::vector<Material> materials;
    std::vector<Mesh> meshes;
};

inline void RequireFinite(float value)
{
    if (!std::isfinite(value)) throw std::runtime_error("Non-finite town asset value");
}

inline void RequireTextureName(const std::string& name)
{
    // Bundle references are sibling filenames, never absolute or parent paths.
    if (name.empty()) return;
    if (name == "." || name == ".." || name.find_first_of("/\\:") != std::string::npos)
        throw std::runtime_error("Invalid town texture filename");
    if (std::filesystem::u8path(name).extension() != ".ptex")
        throw std::runtime_error("Town texture must use PTEX format");
}

inline Asset DecodeAsset(Reader& reader,const std::filesystem::path& path)
{
    TownLoadObservation::Scope observation("ptown_decode",path);observation.bytes=reader.sourceBytes().size();
    reader.header("PTOWN001");
    const auto materialCount = reader.count(256);
    const auto meshCount = reader.count(16384);
    if (!materialCount || !meshCount) throw std::runtime_error("Empty town asset");
    Asset asset;
    asset.directory = path.parent_path();
    asset.materials.resize(materialCount);
    for (auto& material : asset.materials)
    {
        material.name = reader.string();
        for (auto& value : material.baseFactor) { value = reader.scalar<float>(); RequireFinite(value); }
        for (auto& value : material.surface) { value = reader.scalar<float>(); RequireFinite(value); }
        for (auto& texture : material.textures) { texture = reader.string(); RequireTextureName(texture); }
    }
    asset.meshes.resize(meshCount);
    for (auto& mesh : asset.meshes)
    {
        mesh.name = reader.string();
        mesh.material = reader.scalar<uint32_t>();
        const auto vertexCount = reader.count(4 * 1024 * 1024);
        const auto indexCount = reader.count(12 * 1024 * 1024);
        const size_t bytes = static_cast<size_t>(vertexCount) * sizeof(Vertex) + static_cast<size_t>(indexCount) * sizeof(uint32_t);
        if (mesh.material >= materialCount || !vertexCount || !indexCount || indexCount % 3 || bytes > reader.remaining())
            throw std::runtime_error("Invalid town mesh layout");
        mesh.vertices.resize(vertexCount);
        mesh.indices.resize(indexCount);
        reader.bytes(mesh.vertices.data(), mesh.vertices.size() * sizeof(Vertex));
        reader.bytes(mesh.indices.data(), mesh.indices.size() * sizeof(uint32_t));
        mesh.boundsMin = mesh.boundsMax = {mesh.vertices[0].position[0], mesh.vertices[0].position[1], mesh.vertices[0].position[2]};
        for (const auto& vertex : mesh.vertices)
        {
            for (float value : vertex.position) RequireFinite(value);
            for (float value : vertex.normal) RequireFinite(value);
            for (float value : vertex.tangent) RequireFinite(value);
            for (float value : vertex.uv) RequireFinite(value);
            for (size_t axis = 0; axis < 3; ++axis)
            {
                mesh.boundsMin[axis] = std::min(mesh.boundsMin[axis], vertex.position[axis]);
                mesh.boundsMax[axis] = std::max(mesh.boundsMax[axis], vertex.position[axis]);
            }
        }
        for (auto index : mesh.indices)
            if (index >= vertexCount) throw std::runtime_error("Town mesh index outside vertex array");
    }
    reader.finish();
    observation.Finish();return asset;
}
inline Asset LoadAsset(const std::filesystem::path& path)
{
    Reader reader(path);
    return DecodeAsset(reader,path);
}
} // namespace pirate::town
