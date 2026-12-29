#pragma once

// Backend-independent description of the 94 unbatched street Objects. It is
// made from the same owned PTOWN Asset that DX11 passes to LoadAuthoredMeshes;
// it records source order and Object placement, not a GPU upload or CSM draw.
#include "rendering/mesh/pirate_render_authored_scene_source.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <limits>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace PirateRender
{
inline constexpr const char* kGoldenwakeStreetOriginalRelativePath =
    "assets/models/town_kit/street_paving_20260924/harbor_main_church_paving.ptown";
inline constexpr std::size_t kGoldenwakeStreetOriginalCount = 94;

struct GoldenwakeStreetOriginalFileIdentity
{
    std::filesystem::path path;
    std::uint64_t bytes = 0;
    std::uint64_t fnv64 = 0;

    bool Verified() const noexcept
    {
        return !path.empty() && bytes && fnv64;
    }
};

inline GoldenwakeStreetOriginalFileIdentity VerifyGoldenwakeStreetOriginalFile(
    const std::filesystem::path& path)
{
    if (path.empty())
        throw std::runtime_error("Goldenwake street original path is empty");
    GoldenwakeStreetOriginalFileIdentity result;
    result.path = std::filesystem::absolute(path).lexically_normal();
    std::error_code error;
    result.bytes = std::filesystem::file_size(result.path, error);
    if (error || !result.bytes)
        throw std::runtime_error("Goldenwake street original PTOWN size changed");
    result.fnv64 = AuthoredSceneSourceSignature(result.path);
    if (!result.Verified())
        throw std::runtime_error("Goldenwake street original PTOWN bytes changed");
    return result;
}

struct GoldenwakeStreetOriginalCpuRow
{
    std::size_t sourceMeshOrdinal = 0;
    std::string sourceName;
    std::string sourceMaterialName;
    std::uint32_t materialIndex = 0;
    std::array<float, 3> localBoundsCenter{};
    float localBoundsMinY = 0.0f;
    float localBoundsMaxY = 0.0f;
    float localBoundsRadius = 0.0f;
    std::size_t vertexCount = 0;
    std::size_t indexCount = 0;
    float baseAlpha = 0.0f;
    float alphaCutoff = 0.0f;
    bool thinGlass = false;
};

struct GoldenwakeStreetOriginalCpuSource
{
    GoldenwakeStreetOriginalFileIdentity file;
    std::vector<GoldenwakeStreetOriginalCpuRow> rows;

    bool SourceVerified() const noexcept
    {
        return file.Verified() && !rows.empty();
    }
};

inline GoldenwakeStreetOriginalCpuSource DescribeGoldenwakeStreetOriginalCpu(
    const pirate::town::Asset& asset,
    GoldenwakeStreetOriginalFileIdentity file)
{
    if (!file.Verified() || asset.meshes.empty())
        throw std::runtime_error("Goldenwake street original source count changed");
    GoldenwakeStreetOriginalCpuSource result;
    result.file = std::move(file);
    result.rows.reserve(asset.meshes.size());
    for (std::size_t ordinal = 0; ordinal < asset.meshes.size(); ++ordinal)
    {
        const auto& part = asset.meshes[ordinal];
        if (part.material >= asset.materials.size() || part.name.empty() ||
            part.vertices.empty() || part.indices.size() < 3 ||
            part.indices.size() % 3 != 0 ||
            !MeshUploadSizeFits(part.vertices.size(), part.indices.size(),
                MeshIndexFormat::UInt32))
            throw std::runtime_error("Goldenwake street original part changed");
        const auto& material = asset.materials[part.material];
        if (material.name.empty() || !std::isfinite(material.baseFactor[3]) ||
            !std::isfinite(material.surface[3]))
            throw std::runtime_error("Goldenwake street original material changed");
        for (std::size_t axis = 0; axis < 3; ++axis)
            if (!std::isfinite(part.boundsMin[axis]) ||
                !std::isfinite(part.boundsMax[axis]) ||
                part.boundsMin[axis] > part.boundsMax[axis])
                throw std::runtime_error("Goldenwake street original bounds changed");

        GoldenwakeStreetOriginalCpuRow row;
        row.sourceMeshOrdinal = ordinal;
        row.sourceName = part.name;
        row.sourceMaterialName = material.name;
        row.materialIndex = part.material;
        row.localBoundsCenter = {
            (part.boundsMin[0] + part.boundsMax[0]) * 0.5f,
            (part.boundsMin[1] + part.boundsMax[1]) * 0.5f,
            (part.boundsMin[2] + part.boundsMax[2]) * 0.5f};
        row.localBoundsMinY = part.boundsMin[1];
        row.localBoundsMaxY = part.boundsMax[1];
        row.vertexCount = part.vertices.size();
        row.indexCount = part.indices.size();
        row.baseAlpha = material.baseFactor[3];
        row.alphaCutoff = material.surface[3];
        row.thinGlass = pirate::town::IsTownThinGlass(material);
        float radiusSquared = 0.0f;
        for (const auto& vertex : part.vertices)
        {
            const auto& position = vertex.position;
            if (!std::isfinite(position[0]) || !std::isfinite(position[1]) ||
                !std::isfinite(position[2]))
                throw std::runtime_error("Goldenwake street original vertex changed");
            const float x = position[0] - row.localBoundsCenter[0];
            const float y = position[1] - row.localBoundsCenter[1];
            const float z = position[2] - row.localBoundsCenter[2];
            radiusSquared = std::max(radiusSquared, x*x + y*y + z*z);
        }
        row.localBoundsRadius = std::sqrt(radiusSquared);
        if (!std::isfinite(row.localBoundsRadius) ||
            std::any_of(part.indices.begin(), part.indices.end(),
                [&row](std::uint32_t index) { return index >= row.vertexCount; }))
            throw std::runtime_error("Goldenwake street original index/bounds changed");
        result.rows.push_back(std::move(row));
    }
    return result;
}

struct GoldenwakeStreetOriginalObjectCpu
{
    std::size_t islandObjectOrdinal = 0;
    std::size_t sourceMeshOrdinal = 0;
    std::array<float, 3> position{};
    std::array<float, 3> rotation{};
    std::array<float, 3> scale{1.0f, 1.0f, 1.0f};
    bool collisionOnly = false;
    bool firstPersonViewmodel = false;
    bool directionalShadowDisabled = false;
};

inline std::vector<GoldenwakeStreetOriginalObjectCpu>
PlaceGoldenwakeStreetOriginalCpu(const GoldenwakeStreetOriginalCpuSource& source,
    std::size_t firstIslandObjectOrdinal,
    const std::array<float, 3>& islandPosition)
{
    if (!source.SourceVerified() ||
        !std::isfinite(islandPosition[0]) || !std::isfinite(islandPosition[2]) ||
        firstIslandObjectOrdinal >
            std::numeric_limits<std::size_t>::max() - source.rows.size())
        throw std::runtime_error("Goldenwake street original placement changed");
    std::vector<GoldenwakeStreetOriginalObjectCpu> result;
    result.reserve(source.rows.size());
    for (std::size_t ordinal = 0; ordinal < source.rows.size(); ++ordinal)
    {
        if (source.rows[ordinal].sourceMeshOrdinal != ordinal ||
            source.rows[ordinal].sourceName.empty())
            throw std::runtime_error("Goldenwake street original order changed");
        GoldenwakeStreetOriginalObjectCpu object;
        object.islandObjectOrdinal = firstIslandObjectOrdinal + ordinal;
        object.sourceMeshOrdinal = ordinal;
        object.position = {islandPosition[0], 0.0f, islandPosition[2]};
        result.push_back(object);
    }
    return result;
}
} // namespace PirateRender
