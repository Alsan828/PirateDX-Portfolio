#pragma once

// CPU-only foundation for the explicitly selected colossus test scene.
// This file neither enables the scene nor changes the ordinary ocean/islands.
// No colossus model, transformation, water displacement or buoyancy is implied.
#include "rendering/mesh/pirate_render_mesh_upload.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

namespace PirateColossusSeabed
{
inline constexpr float kTau = 6.28318530717958647692f;

struct Config
{
    float seaLevel = -0.08f;
    float shelfDepth = 8.0f;
    // +/-3 m relief keeps the fully offshore bed at least 100 m below sea
    // level. The existing shallow shelf and shore transition remain intact.
    float deepDepth = 103.0f;
    float shelfWidth = 80.0f;
    float slopeWidth = 300.0f;
    float reliefAmplitude = 3.0f;
    float normalStep = 0.75f;
    // Shared world seed, not the island seed: adjacent future island
    // extensions can converge to the same far-field floor.
    std::uint32_t worldSeed = 0;
};

struct SurfaceSample
{
    float height = 0.0f; // World Y, including island.position.y.
    float waterDepth = 0.0f; // Still-water depth; dynamic waves are separate.
    float gradientX = 0.0f;
    float gradientZ = 0.0f;
    DirectX::XMFLOAT3 normal{0.0f, 1.0f, 0.0f};
};

struct MeshSource
{
    // Local to island.position. Upload with unit scale and zero rotation.
    std::vector<PirateRender::MeshVertex> vertices;
    std::vector<std::uint16_t> indices;
};

inline float Smooth(float t) noexcept
{
    t = std::clamp(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

inline void Validate(const Config& config)
{
    if (!std::isfinite(config.seaLevel) ||
        !std::isfinite(config.shelfDepth) || config.shelfDepth <= 0.0f ||
        !std::isfinite(config.deepDepth) || config.deepDepth <= config.shelfDepth ||
        !std::isfinite(config.shelfWidth) || config.shelfWidth <= 0.0f ||
        !std::isfinite(config.slopeWidth) || config.slopeWidth <= 0.0f ||
        !std::isfinite(config.reliefAmplitude) || config.reliefAmplitude < 0.0f ||
        config.reliefAmplitude >= config.deepDepth - config.shelfDepth ||
        !std::isfinite(config.normalStep) || config.normalStep <= 0.0f)
        throw std::invalid_argument("Invalid colossus-test seabed configuration.");
}

inline float DeepHeightAt(const Config& config, float worldX, float worldZ) noexcept
{
    const float phase = static_cast<float>(config.worldSeed & 0xffffu) * (kTau / 65536.0f);
    const float relief =
        std::sin(worldX * 0.0050f + phase) * std::cos(worldZ * 0.0040f - phase) * 0.65f +
        std::sin(worldX * 0.0021f + worldZ * 0.0033f + phase * 0.7f) * 0.35f;
    return config.seaLevel - config.deepDepth + relief * config.reliefAmplitude;
}

// CoastFn(island, angle) returns the EXISTING IslandCoastSample, including
// seabedRadius. LocalHeightFn(island, localX, localZ) returns LOCAL island Y
// (for example IslandLocalHeightAt), never a world-space height.
// IslandT supplies position.x/y/z. Both callbacks must describe the same
// island and remain stable during mesh generation and height queries.
template<class IslandT, class CoastFn, class LocalHeightFn>
inline float HeightAt(const IslandT& island, const Config& config,
    float worldX, float worldZ, const CoastFn& coastFn, const LocalHeightFn& localHeightFn)
{
    Validate(config);
    if (!std::isfinite(worldX) || !std::isfinite(worldZ) ||
        !std::isfinite(island.position.x) || !std::isfinite(island.position.y) ||
        !std::isfinite(island.position.z))
        throw std::invalid_argument("Colossus-test seabed query position must be finite.");

    const float x = worldX - island.position.x;
    const float z = worldZ - island.position.z;
    const float angle = std::atan2(z, x);
    const float distance = std::hypot(x, z);
    const float joinRadius = coastFn(island, angle).seabedRadius;
    if (!std::isfinite(joinRadius) || joinRadius <= 0.0f)
        throw std::invalid_argument("Colossus-test island must have a positive seabed radius.");

    if (distance <= joinRadius)
    {
        // The existing island profile owns all land, beach and submerged
        // shore. The new floor never flattens or redesigns accepted islands.
        const float height = localHeightFn(island, x, z) + island.position.y;
        if (!std::isfinite(height))
            throw std::invalid_argument("Colossus-test island height must be finite.");
        return height;
    }

    const float edgeHeight = localHeightFn(island,
        std::cos(angle) * joinRadius, std::sin(angle) * joinRadius) + island.position.y;
    if (!std::isfinite(edgeHeight))
        throw std::invalid_argument("Colossus-test island edge height must be finite.");
    const float outside = distance - joinRadius;
    const float shelfHeight = std::min(edgeHeight, config.seaLevel - config.shelfDepth);
    const float shelfT = Smooth(outside / config.shelfWidth);
    const float innerHeight = edgeHeight + (shelfHeight - edgeHeight) * shelfT;
    const float slopeT = Smooth((outside - config.shelfWidth) / config.slopeWidth);
    const float deepHeight = std::min(shelfHeight, DeepHeightAt(config, worldX, worldZ));
    return innerHeight + (deepHeight - innerHeight) * slopeT;
}

template<class IslandT, class CoastFn, class LocalHeightFn>
inline SurfaceSample Sample(const IslandT& island, const Config& config,
    float worldX, float worldZ, const CoastFn& coastFn, const LocalHeightFn& localHeightFn)
{
    SurfaceSample sample;
    sample.height = HeightAt(island, config, worldX, worldZ, coastFn, localHeightFn);
    sample.waterDepth = std::max(0.0f, config.seaLevel - sample.height);
    const float step = config.normalStep;
    sample.gradientX = (HeightAt(island, config, worldX + step, worldZ, coastFn, localHeightFn) -
        HeightAt(island, config, worldX - step, worldZ, coastFn, localHeightFn)) / (2.0f * step);
    sample.gradientZ = (HeightAt(island, config, worldX, worldZ + step, coastFn, localHeightFn) -
        HeightAt(island, config, worldX, worldZ - step, coastFn, localHeightFn)) / (2.0f * step);
    const float length = std::sqrt(1.0f + sample.gradientX * sample.gradientX +
        sample.gradientZ * sample.gradientZ);
    sample.normal = {-sample.gradientX / length, 1.0f / length, -sample.gradientZ / length};
    return sample;
}

// Annular extension of ONE sample island. Segments=96 exactly matches the
// ordinary MakeIslandMeshResolution<96,28> outer ring's angular positions.
// No triangles cover the original island interior. The outer radius is a
// visible sample-scene boundary, not a global ocean/foot-support boundary.
template<int Segments = 96, int Rings = 72, class IslandT, class CoastFn, class LocalHeightFn>
inline MeshSource BuildMesh(const IslandT& island, const Config& config,
    float outerRadius, const CoastFn& coastFn, const LocalHeightFn& localHeightFn)
{
    static_assert(Segments >= 3 && Rings >= 2);
    constexpr std::size_t vertexCount = static_cast<std::size_t>(Segments) * (Rings + 1);
    constexpr std::size_t indexCount = static_cast<std::size_t>(Segments) * Rings * 6;
    // Strictly less than 65535 for every referenced vertex index.
    static_assert(vertexCount <= std::numeric_limits<std::uint16_t>::max());
    static_assert(PirateRender::MeshUploadSizeFits(vertexCount, indexCount,
        PirateRender::MeshIndexFormat::UInt16));
    Validate(config);
    if (!std::isfinite(outerRadius) || outerRadius <= 0.0f)
        throw std::invalid_argument("Colossus-test seabed outer radius must be positive.");

    std::array<float, Segments> joinRadii{};
    for (int segment = 0; segment < Segments; ++segment)
    {
        const float angle = (static_cast<float>(segment) / Segments) * kTau;
        const float radius = coastFn(island, angle).seabedRadius;
        if (!std::isfinite(radius) || radius <= 0.0f ||
            outerRadius <= radius + config.shelfWidth + config.slopeWidth)
            throw std::invalid_argument("Colossus-test seabed must extend beyond its coastal slope.");
        joinRadii[segment] = radius;
    }

    MeshSource mesh;
    mesh.vertices.reserve(vertexCount);
    mesh.indices.reserve(indexCount);
    for (int ring = 0; ring <= Rings; ++ring)
    {
        const float t = static_cast<float>(ring) / Rings;
        // Extra density near the existing shore, with no collapsed first ring.
        const float radialT = t * 0.25f + t * t * 0.75f;
        for (int segment = 0; segment < Segments; ++segment)
        {
            const float angle = (static_cast<float>(segment) / Segments) * kTau;
            const float radius = joinRadii[segment] +
                (outerRadius - joinRadii[segment]) * radialT;
            const float x = std::cos(angle) * radius;
            const float z = std::sin(angle) * radius;
            // Ring zero reuses the exact original island edge arithmetic;
            // world-to-local rounding must not open a seam there.
            const float localY = ring == 0 ? localHeightFn(island, x, z) :
                HeightAt(island, config, x + island.position.x, z + island.position.z,
                    coastFn, localHeightFn) - island.position.y;
            if (!std::isfinite(localY))
                throw std::invalid_argument("Colossus-test seabed vertex height must be finite.");
            const float depth = std::max(0.0f, config.seaLevel - (localY + island.position.y));
            const float colorT = Smooth(depth / config.deepDepth);
            mesh.vertices.push_back({{x, localY, z},
                {0.46f - colorT * 0.29f, 0.40f - colorT * 0.18f,
                    0.27f - colorT * 0.07f, 1.0f}, {x / 16.0f, z / 16.0f}});
        }
    }

    for (int ring = 0; ring < Rings; ++ring)
        for (int segment = 0; segment < Segments; ++segment)
        {
            const int next = (segment + 1) % Segments;
            const auto a = static_cast<std::uint16_t>(ring * Segments + segment);
            const auto b = static_cast<std::uint16_t>((ring + 1) * Segments + segment);
            const auto c = static_cast<std::uint16_t>((ring + 1) * Segments + next);
            const auto d = static_cast<std::uint16_t>(ring * Segments + next);
            // Same winding as the existing island's outward-growing rings.
            mesh.indices.insert(mesh.indices.end(), {a, b, c, a, c, d});
        }
    return mesh;
}
} // namespace PirateColossusSeabed
