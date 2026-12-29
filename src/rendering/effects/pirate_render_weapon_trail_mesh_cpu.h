#pragma once

// Original padded 127-segment, three-layer ribbon CPU geometry. The caller
// validates the captured ring; no trail commit, renderer, device or GPU work.
#include "pirate_render_weapon_trail_state_cpu.h"
#include "rendering/mesh/pirate_render_mesh_cpu_bounds.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace PirateRender
{
inline constexpr std::size_t kWeaponTrailOriginalVertexCountCpu=(kMaxWeaponTrailPoints-1)*3u*4u;
inline constexpr std::size_t kWeaponTrailOriginalIndexCountCpu=(kMaxWeaponTrailPoints-1)*3u*6u;
inline constexpr std::size_t kWeaponTrailOriginalMeshBytesCpu=
    kWeaponTrailOriginalVertexCountCpu*sizeof(MeshVertex)+kWeaponTrailOriginalIndexCountCpu*sizeof(std::uint16_t);
static_assert(kWeaponTrailOriginalVertexCountCpu<=65535 && kWeaponTrailOriginalMeshBytesCpu==71628);
struct WeaponTrailGeometryCpu
{
    std::vector<MeshVertex> vertices;
    std::vector<std::uint16_t> indices;
};
inline float WeaponTrailClamp01Cpu(float value)
{
    return std::clamp(value,0.0f,1.0f);
}
inline float WeaponTrailSmoothStep01Cpu(float value)
{
    value=WeaponTrailClamp01Cpu(value);
    return value*value*(3.0f-2.0f*value);
}
template<class Mesh>
inline Mesh MakeEmptyWeaponTrailMeshCpu()
{
    Mesh mesh;
    mesh.vertices.reserve(kWeaponTrailOriginalVertexCountCpu);
    mesh.indices.reserve(kWeaponTrailOriginalIndexCountCpu);
    // Exact MakeEmptyWeaponTrailMesh -> AddUvQuad stream, including the
    // original zero-alpha/zero-flag padded sections and R16 winding.
    for (int segment=0;segment<kMaxWeaponTrailPoints-1;++segment) {
        for (int layer=0;layer<3;++layer) {
            const auto base=static_cast<std::uint16_t>(mesh.vertices.size());
            const DirectX::XMFLOAT3 position{0.0f,0.0f,0.0f};
            const DirectX::XMFLOAT4 color{0.0f,0.0f,0.0f,0.0f};
            mesh.vertices.push_back({position,color,{0.0f,1.0f}});
            mesh.vertices.push_back({position,color,{1.0f,1.0f}});
            mesh.vertices.push_back({position,color,{1.0f,0.0f}});
            mesh.vertices.push_back({position,color,{0.0f,0.0f}});
            mesh.indices.push_back(base+0);mesh.indices.push_back(base+1);mesh.indices.push_back(base+2);
            mesh.indices.push_back(base+0);mesh.indices.push_back(base+2);mesh.indices.push_back(base+3);
        }
    }
    return mesh;
}
template<class Mesh>
inline Mesh BuildWeaponTrailMeshCpu(const WeaponTrail& trail)
{
    using DirectX::XMFLOAT3;
    Mesh mesh = MakeEmptyWeaponTrailMeshCpu<Mesh>();
    if (trail.sampleCount < 2)
    {
        return mesh;
    }

    constexpr int kSegments = kMaxWeaponTrailPoints - 1;
    constexpr int kLayers = 3;
    const int liveSegments = std::min(trail.sampleCount - 1, kSegments);
    const int firstSample = trail.sampleCount - liveSegments - 1;
    const XMFLOAT3 white = XMFLOAT3(1.0f, 1.0f, 0.94f);
    for (int segment = 0; segment < liveSegments; ++segment)
    {
        WeaponTrailSample a = WeaponTrailSampleAt(trail, firstSample + segment);
        WeaponTrailSample b = WeaponTrailSampleAt(trail, firstSample + segment + 1);
        const auto applyElementMotion = [&trail](WeaponTrailSample& sample, int logicalIndex)
        {
            if (trail.element == WeaponTrailElement::None)
            {
                return;
            }
            const float serial = static_cast<float>(std::max(0, trail.emissionSerial));
            const float phase = static_cast<float>(logicalIndex) * 2.173f + serial * 0.731f;
            if (trail.element == WeaponTrailElement::Lightning)
            {
                // A deterministic broken line keeps the arc sharp without
                // producing frame-to-frame shimmer in first person.
                const float side = std::sin(phase * 3.17f) * 0.024f;
                const float lift = std::sin(phase * 5.03f + 0.8f) * 0.019f;
                sample.rootPosition.x += side * 0.45f;
                sample.rootPosition.y += lift * 0.45f;
                sample.rootPosition.z -= side * 0.30f;
                sample.tipPosition.x += side;
                sample.tipPosition.y += lift;
                sample.tipPosition.z -= side * 0.68f;
            }
            else
            {
                // Fire licks upward and opens toward the blade tip, leaving a
                // softer, longer-lived silhouette than the electric arc.
                const float lick = (0.012f + 0.018f * std::sin(phase * 2.41f)) *
                    std::sqrt(std::max(0.0f, 1.0f - sample.age / std::max(sample.life, 0.001f)));
                sample.rootPosition.y += lick * 0.30f;
                sample.tipPosition.y += lick;
            }
        };
        applyElementMotion(a, firstSample + segment);
        applyElementMotion(b, firstSample + segment + 1);
        const float ageA = WeaponTrailClamp01Cpu(a.age / std::max(a.life, 0.001f));
        const float ageB = WeaponTrailClamp01Cpu(b.age / std::max(b.life, 0.001f));
        // Oldest section U=0, current weapon section U=1. The shader uses this
        // direction for a strong head and a dissolving tail.
        const float uA = static_cast<float>(segment) / static_cast<float>(std::max(liveSegments, 1));
        const float uB = static_cast<float>(segment + 1) / static_cast<float>(std::max(liveSegments, 1));
        // Geometry owns only the temporal envelope. Fine breakup belongs in
        // the pixel shader so it remains continuous instead of changing per
        // CPU section and exposing the ribbon tessellation.
        const float tailA = WeaponTrailSmoothStep01Cpu(uA / 0.14f);
        const float tailB = WeaponTrailSmoothStep01Cpu(uB / 0.14f);
        const float fadeA = (1.0f - ageA) * tailA;
        const float fadeB = (1.0f - ageB) * tailB;

        for (int layer = 0; layer < kLayers; ++layer)
        {
            const bool body = layer == 1;
            const bool core = layer == 2;
            const float rootInset = core
                ? (trail.kind == WeaponTrailKind::Blade ? 0.29f : 0.34f)
                : (body && trail.kind == WeaponTrailKind::Blade ? 0.055f : 0.0f);
            const float tipInset = core
                ? (trail.kind == WeaponTrailKind::Blade ? 0.12f : 0.34f)
                : (body && trail.kind == WeaponTrailKind::Blade ? 0.018f : 0.0f);
            XMFLOAT3 aLayerRoot = a.rootPosition;
            XMFLOAT3 aLayerTip = a.tipPosition;
            XMFLOAT3 bLayerRoot = b.rootPosition;
            XMFLOAT3 bLayerTip = b.tipPosition;
            if (!core && trail.kind != WeaponTrailKind::Blade && trail.width > 0.0001f)
            {
                const auto widen = [&trail](const XMFLOAT3& root, const XMFLOAT3& tip, XMFLOAT3& widenedRoot, XMFLOAT3& widenedTip)
                {
                    const XMFLOAT3 center{
                        (root.x + tip.x) * 0.5f,
                        (root.y + tip.y) * 0.5f,
                        (root.z + tip.z) * 0.5f};
                    const float dx = tip.x - root.x;
                    const float dy = tip.y - root.y;
                    const float dz = tip.z - root.z;
                    const float invLength = 1.0f / std::max(std::sqrt(dx * dx + dy * dy + dz * dz), 0.0001f);
                    const float half = trail.width * 1.85f;
                    widenedRoot = {center.x - dx * invLength * half, center.y - dy * invLength * half, center.z - dz * invLength * half};
                    widenedTip = {center.x + dx * invLength * half, center.y + dy * invLength * half, center.z + dz * invLength * half};
                };
                widen(a.rootPosition, a.tipPosition, aLayerRoot, aLayerTip);
                widen(b.rootPosition, b.tipPosition, bLayerRoot, bLayerTip);
            }
            const auto insetPoint = [](const XMFLOAT3& root, const XMFLOAT3& tip, float rootAmount, float tipAmount, bool rootSide)
            {
                const float t = rootSide ? rootAmount : (1.0f - tipAmount);
                return XMFLOAT3{
                    root.x + (tip.x - root.x) * t,
                    root.y + (tip.y - root.y) * t,
                    root.z + (tip.z - root.z) * t};
            };
            const XMFLOAT3 aRoot = insetPoint(aLayerRoot, aLayerTip, rootInset, tipInset, true);
            const XMFLOAT3 aTip = insetPoint(aLayerRoot, aLayerTip, rootInset, tipInset, false);
            const XMFLOAT3 bRoot = insetPoint(bLayerRoot, bLayerTip, rootInset, tipInset, true);
            const XMFLOAT3 bTip = insetPoint(bLayerRoot, bLayerTip, rootInset, tipInset, false);
            const auto shrinkSection = [](const XMFLOAT3& root, const XMFLOAT3& tip, float amount, XMFLOAT3& outRoot, XMFLOAT3& outTip)
            {
                const XMFLOAT3 center{
                    (root.x + tip.x) * 0.5f,
                    (root.y + tip.y) * 0.5f,
                    (root.z + tip.z) * 0.5f};
                outRoot = {
                    center.x + (root.x - center.x) * amount,
                    center.y + (root.y - center.y) * amount,
                    center.z + (root.z - center.z) * amount};
                outTip = {
                    center.x + (tip.x - center.x) * amount,
                    center.y + (tip.y - center.y) * amount,
                    center.z + (tip.z - center.z) * amount};
            };
            XMFLOAT3 aShrunkRoot{};
            XMFLOAT3 aShrunkTip{};
            XMFLOAT3 bShrunkRoot{};
            XMFLOAT3 bShrunkTip{};
            shrinkSection(aRoot, aTip, std::sqrt(std::max(0.0f, 1.0f - ageA)), aShrunkRoot, aShrunkTip);
            shrinkSection(bRoot, bTip, std::sqrt(std::max(0.0f, 1.0f - ageB)), bShrunkRoot, bShrunkTip);
            const XMFLOAT3 rootColor = core
                ? white
                : (body ? trail.rootColor : XMFLOAT3{trail.rootColor.x * 0.54f, trail.rootColor.y * 0.68f, trail.rootColor.z});
            const XMFLOAT3 tipColor = core
                ? white
                : (body ? trail.tipColor : XMFLOAT3{trail.tipColor.x * 0.62f, trail.tipColor.y * 0.72f, trail.tipColor.z});
            const float layerAlpha = (core ? 0.88f : (body ? 0.46f : 0.16f)) * trail.intensity;
            const std::size_t vertexBase = static_cast<std::size_t>((segment * kLayers + layer) * 4);
            // 3..5 select absorbing cannon smoke without changing geometry or age.
            const float layerFlag = static_cast<float>(layer) +
                (trail.kind == WeaponTrailKind::CannonSmoke ? 3.0f : 0.0f);
            // flags.x carries normalized age above the old reserved value 3;
            // the shared VS ignores it while the trail PS gets per-vertex life.
            mesh.vertices[vertexBase + 0] = {aShrunkRoot, {rootColor.x, rootColor.y, rootColor.z, layerAlpha * fadeA}, {uA, 0.0f}, {3.0f + ageA, layerFlag}};
            mesh.vertices[vertexBase + 1] = {aShrunkTip, {tipColor.x, tipColor.y, tipColor.z, layerAlpha * fadeA}, {uA, 1.0f}, {3.0f + ageA, layerFlag}};
            mesh.vertices[vertexBase + 2] = {bShrunkTip, {tipColor.x, tipColor.y, tipColor.z, layerAlpha * fadeB}, {uB, 1.0f}, {3.0f + ageB, layerFlag}};
            mesh.vertices[vertexBase + 3] = {bShrunkRoot, {rootColor.x, rootColor.y, rootColor.z, layerAlpha * fadeB}, {uB, 0.0f}, {3.0f + ageB, layerFlag}};
        }
    }
    return mesh;
}
} // namespace PirateRender
