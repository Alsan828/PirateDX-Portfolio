#pragma once

// Original feathered weapon/impact discharge geometry. No backend, gameplay
// mutation, blade commit, weather lightning or full local-light readiness.
#include "rendering/mesh/pirate_render_mesh_upload.h"
#include "rendering/scene/pirate_render_original_object_scalars_cpu.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <vector>

namespace PirateRender
{
using DirectX::XMFLOAT2;
using DirectX::XMFLOAT3;
inline constexpr std::size_t kWeaponArcRibbonCapacityCpu=256;
inline constexpr std::size_t kImpactArcRibbonCapacityCpu=1024;
inline constexpr float kWeaponArcPiCpu=3.1415926535f;
inline constexpr std::size_t kWeaponArcVertexPerRibbonCpu=10;
inline constexpr std::size_t kWeaponArcIndexPerRibbonCpu=24;
inline constexpr std::size_t kWeaponArcBytesPerRibbonCpu=
    kWeaponArcVertexPerRibbonCpu*sizeof(MeshVertex)+kWeaponArcIndexPerRibbonCpu*sizeof(std::uint16_t);
static_assert(kWeaponArcBytesPerRibbonCpu==488 && kImpactArcRibbonCapacityCpu*10<65536);
struct WeaponLightningGeometryCpu
{
    std::vector<MeshVertex> vertices;
    std::vector<std::uint16_t> indices;
};
struct WeaponArcObjectPassCpu
{
    bool alphaBlended=true,additiveBlended=true,renderAfterWeather=true,
        excludeFromWaterReflection=true,firstPersonViewmodel=false;
};
inline WeaponArcObjectPassCpu OriginalWeaponArcObjectPassCpu(bool firstPerson)
{
    WeaponArcObjectPassCpu pass;pass.firstPersonViewmodel=firstPerson;return pass;
}
template<class Object>
inline void ApplyOriginalWeaponArcObjectPassCpu(Object& object,bool firstPerson)
{
    const auto pass=OriginalWeaponArcObjectPassCpu(firstPerson);
    object.alphaBlended=pass.alphaBlended;object.additiveBlended=pass.additiveBlended;
    object.renderAfterWeather=pass.renderAfterWeather;object.excludeFromWaterReflection=pass.excludeFromWaterReflection;
    object.firstPersonViewmodel=pass.firstPersonViewmodel;
}
inline OriginalObjectMaterializationCpu41 CaptureOriginalWeaponArcObjectCpu79r(bool firstPerson)
{
    // The same fresh Object initializers and five actual SubmitWeaponArcMesh
    // assignments; no pulse/age/seed is set on the Object (they live in vertices).
    OriginalObjectScalarsCpu42 object;
    ApplyOriginalWeaponArcObjectPassCpu(object,firstPerson);
    return CaptureOriginalObjectMaterializationFromScalarsCpu42(object,false,false);
}
struct WeaponArcLightCpu
{
    float pulse=0;
    bool positionWritten=false;
    DirectX::XMFLOAT3 position{};
};
template<class Mesh>
struct WeaponLightningOriginalsCpu
{
    Mesh weapon,impacts;
    bool weaponEligible=false,weaponFirstPerson=false;
    std::size_t effectSourceCount=0,lightningEffectCount=0;
    DirectX::XMFLOAT3 cameraPosition{};
    WeaponArcLightCpu light;
    std::optional<OriginalObjectMaterializationCpu41> weaponObject79s,impactObject79s;
};
template<class Mesh>
inline void AddLightningRibbonSegmentCpu(Mesh& mesh, const XMFLOAT2& a, const XMFLOAT2& b, float halfWidth, const XMFLOAT3& color, float alpha)
{
    using namespace DirectX;
    const float dx = b.x - a.x;
    const float dy = b.y - a.y;
    const float length = std::sqrt(dx * dx + dy * dy);
    if (length <= 0.0001f)
    {
        return;
    }
    const float nx = -dy / length;
    const float ny = dx / length;
    // Feather both sides of every bolt ribbon. Adjacent segments share the
    // luminous center visually, while their outer vertices are transparent;
    // the glow can no longer expose a chain of rectangular cards.
    constexpr std::array<float, 5> offsets{{-1.0f, -0.42f, 0.0f, 0.42f, 1.0f}};
    constexpr std::array<float, 5> alphaScales{{0.0f, 0.46f, 1.0f, 0.46f, 0.0f}};
    const uint16_t base = static_cast<uint16_t>(mesh.vertices.size());
    for (float endpoint = 0.0f; endpoint <= 1.0f; endpoint += 1.0f)
    {
        const float px = endpoint < 0.5f ? a.x : b.x;
        const float py = endpoint < 0.5f ? a.y : b.y;
        for (size_t i = 0; i < offsets.size(); ++i)
        {
            const float offset = offsets[i] * halfWidth;
            mesh.vertices.push_back({
                {px + nx * offset, py + ny * offset, 0.0f},
                {color.x, color.y, color.z, alpha * alphaScales[i]}});
        }
    }
    for (uint16_t column = 0; column < 4; ++column)
    {
        const uint16_t i0 = static_cast<uint16_t>(base + column);
        const uint16_t i1 = static_cast<uint16_t>(i0 + 1);
        const uint16_t i2 = static_cast<uint16_t>(base + 5 + column);
        const uint16_t i3 = static_cast<uint16_t>(i2 + 1);
        mesh.indices.push_back(i0);
        mesh.indices.push_back(i2);
        mesh.indices.push_back(i3);
        mesh.indices.push_back(i0);
        mesh.indices.push_back(i3);
        mesh.indices.push_back(i1);
    }
}

inline float WeaponArcRandomCpu(uint32_t seed, uint32_t index)
{
    uint32_t value = seed ^ (index * 747796405u + 2891336453u);
    value = (value ^ (value >> 16u)) * 2246822519u;
    value = (value ^ (value >> 13u)) * 3266489917u;
    return static_cast<float>((value ^ (value >> 16u)) & 0xffffu) / 65535.0f;
}

inline float WeaponArcPulseCpu(float age)
{
    if (age < 0.0f) return 0.0f;
    const float primary = age < 0.075f ? std::exp(-age / 0.024f) : 0.0f;
    const float secondaryAge = age - 0.092f;
    const float secondary = secondaryAge >= 0.0f && secondaryAge < 0.042f
        ? 0.48f * std::exp(-secondaryAge / 0.014f) : 0.0f;
    return std::max(primary, secondary);
}

template<class Mesh>
inline void AppendWeaponArcRibbonCpu(Mesh& mesh, const DirectX::XMFLOAT3& cameraPosition, const XMFLOAT3& a, const XMFLOAT3& b,
    float width, const XMFLOAT3& color, float strength, size_t capacity)
{
    using namespace DirectX;
    if (mesh.vertices.size() / 10 >= capacity) return;
    const XMVECTOR start = XMLoadFloat3(&a);
    const XMVECTOR delta = XMLoadFloat3(&b) - start;
    const float length = XMVectorGetX(XMVector3Length(delta));
    if (length < 0.0001f) return;
    const XMVECTOR tangent = delta / length;
    XMVECTOR side = XMVector3Cross(tangent, XMLoadFloat3(&cameraPosition) - start);
    if (XMVectorGetX(XMVector3LengthSq(side)) < 0.000001f)
        side = XMVector3Cross(tangent, std::abs(XMVectorGetY(tangent)) < 0.9f
            ? XMVectorSet(0, 1, 0, 0) : XMVectorSet(1, 0, 0, 0));
    side = XMVector3Normalize(side);
    const size_t first = mesh.vertices.size();
    AddLightningRibbonSegmentCpu(mesh, {0.0f, 0.0f}, {0.0f, length}, width, color, strength);
    for (size_t i = first; i < mesh.vertices.size(); ++i)
    {
        auto& vertex = mesh.vertices[i];
        const XMVECTOR point = start + side * vertex.position.x + tangent * vertex.position.y;
        XMStoreFloat3(&vertex.position, point);
        vertex.flags = {8.0f, 0.0f}; // dedicated clean-emission shader branch
    }
}

template<class Mesh>
inline void AppendWeaponArcCpu(Mesh& mesh, const DirectX::XMFLOAT3& cameraPosition, const XMFLOAT3& root, const XMFLOAT3& tip,
    uint32_t seed, float strength, float width, size_t capacity)
{
    using namespace DirectX;
    if (strength < 0.015f || mesh.vertices.size() / 10 + 36 > capacity) return;
    const XMVECTOR a = XMLoadFloat3(&root);
    const XMVECTOR delta = XMLoadFloat3(&tip) - a;
    const float length = XMVectorGetX(XMVector3Length(delta));
    if (length < 0.02f) return;
    const XMVECTOR axis = delta / length;
    const XMVECTOR side = XMVector3Normalize(XMVector3Cross(axis,
        std::abs(XMVectorGetY(axis)) < 0.9f ? XMVectorSet(0, 1, 0, 0) : XMVectorSet(1, 0, 0, 0)));
    const XMVECTOR across = XMVector3Cross(axis, side);
    std::array<XMFLOAT3, 13> points{};
    for (size_t i = 0; i < points.size(); ++i)
    {
        const float t = static_cast<float>(i) / 12.0f;
        const float envelope = std::sin(t * kWeaponArcPiCpu);
        const float wander = (WeaponArcRandomCpu(seed, static_cast<uint32_t>(i / 3) + 50u) - 0.5f) * 0.08f;
        const float jitter = (WeaponArcRandomCpu(seed, static_cast<uint32_t>(i)) - 0.5f) * 0.045f;
        const float depth = (WeaponArcRandomCpu(seed, static_cast<uint32_t>(i) + 20u) - 0.5f) * 0.04f;
        XMStoreFloat3(&points[i], a + delta * t +
            (side * (wander + jitter) + across * depth) * (length * envelope));
    }
    const auto segment = [&](const XMFLOAT3& from, const XMFLOAT3& to, float taper, float power)
    {
        AppendWeaponArcRibbonCpu(mesh, cameraPosition, from, to, width * taper * 3.2f,
            XMFLOAT3(0.48f, 0.60f, 0.86f), strength * power * 0.12f, capacity);
        AppendWeaponArcRibbonCpu(mesh, cameraPosition, from, to, width * taper,
            XMFLOAT3(0.90f, 0.95f, 1.0f), strength * power, capacity);
    };
    for (size_t i = 0; i + 1 < points.size(); ++i)
        segment(points[i], points[i + 1], 1.0f - static_cast<float>(i) * 0.022f, 1.0f);
    // One or two short, dimmer branches; no radial starburst or closed loops.
    const int branchCount = 1 + static_cast<int>(seed & 1u);
    for (int branch = 0; branch < branchCount; ++branch)
    {
        const size_t junction = 3 + static_cast<size_t>(branch) * 4;
        XMFLOAT3 previous = points[junction];
        const float sign = branch == 0 ? -1.0f : 1.0f;
        for (int step = 1; step <= 3; ++step)
        {
            XMFLOAT3 next;
            XMStoreFloat3(&next, XMLoadFloat3(&previous) +
                (axis * 0.035f + side * (sign * (0.025f + WeaponArcRandomCpu(seed, 80u + step + branch * 4) * 0.025f))) * length);
            segment(previous, next, 0.55f - step * 0.11f, 0.42f - step * 0.08f);
            previous = next;
        }
    }
}

template<class Mesh>
inline void BuildWeaponArcCoronaCpu(Mesh& weapon,WeaponArcLightCpu& light,float timeSeconds,
    const DirectX::XMFLOAT3& cameraPosition,const DirectX::XMFLOAT3& bladeRoot,
    const DirectX::XMFLOAT3& bladeTip)
{
    using namespace DirectX;
    const float cycle = timeSeconds / 0.67f;
    const uint32_t seed = static_cast<uint32_t>(std::floor(cycle)) + 911u;
    const float age = (cycle - std::floor(cycle)) * 0.67f - WeaponArcRandomCpu(seed, 400u) * 0.22f;
    const XMVECTOR root = XMLoadFloat3(&bladeRoot);
    const XMVECTOR tip = XMLoadFloat3(&bladeTip);
    const XMVECTOR bladeAxis = XMVector3Normalize(tip - root);
    XMVECTOR surface = XMLoadFloat3(&cameraPosition) - (root + tip) * 0.5f;
    surface -= bladeAxis * XMVectorGetX(XMVector3Dot(surface, bladeAxis));
    if (XMVectorGetX(XMVector3LengthSq(surface)) < 0.000001f)
        surface = XMVector3Cross(bladeAxis, std::abs(XMVectorGetY(bladeAxis)) < 0.9f
            ? XMVectorSet(0, 1, 0, 0) : XMVectorSet(1, 0, 0, 0));
    surface = XMVector3Normalize(surface);
    const XMVECTOR lateral = XMVector3Normalize(XMVector3Cross(bladeAxis, surface));
    const XMVECTOR skin = surface * 0.045f;
    // Change the small corona's attachment only in the dark gap before a
    // restrike, not on every frame of the visible channel.
    for (int arc = 0; arc < 3; ++arc)
    {
        const float arcAge = age - arc * 0.012f;
        const uint32_t jumpSeed = seed + arc * 37u + (arcAge >= 0.085f ? 193u : 0u);
        const float pulse = WeaponArcPulseCpu(arcAge) * (arc == 0 ? 0.90f : (arc == 1 ? 0.80f : 0.48f));
        if (pulse < 0.015f) continue;
        XMFLOAT3 from, to;
        if (arc == 0)
        {
            const float start = 0.68f + WeaponArcRandomCpu(jumpSeed, 100u) * 0.13f;
            XMStoreFloat3(&from, XMVectorLerp(root, tip, start) + skin);
            XMStoreFloat3(&to, tip + skin);
        }
        else
        {
            const float sign = arc == 1 ? -1.0f : 1.0f;
            const float spread = 0.045f + WeaponArcRandomCpu(jumpSeed, 101u) * 0.075f;
            XMStoreFloat3(&from, tip + skin - bladeAxis * (arc == 1 ? 0.0f : 0.025f));
            XMStoreFloat3(&to, tip + skin + lateral * (sign * spread) +
                bladeAxis * (0.035f + WeaponArcRandomCpu(jumpSeed, 102u) * 0.08f) +
                surface * (0.015f + WeaponArcRandomCpu(jumpSeed, 103u) * 0.035f));
        }
        AppendWeaponArcCpu(weapon, cameraPosition, from, to, jumpSeed, pulse,
            arc == 0 ? 0.0022f : 0.0018f, kWeaponArcRibbonCapacityCpu);
        light.pulse = std::max(light.pulse, pulse);
    }
    XMStoreFloat3(&light.position, tip + skin + bladeAxis * 0.025f);
    light.positionWritten=true;
}
template<class Mesh,class ShipWorldProvider>
inline void AppendWeaponImpactArcCpu(Mesh& impacts,float age,const DirectX::XMFLOAT3& position,
    float scale,bool shipLocal,const DirectX::XMFLOAT3& shipRight,const DirectX::XMFLOAT3& shipForward,
    const DirectX::XMFLOAT3& cameraPosition,ShipWorldProvider&& shipWorldProvider)
{
    using namespace DirectX;
    const float pulse = WeaponArcPulseCpu(age);
    if (pulse < 0.015f) return;
    const uint32_t seed = static_cast<uint32_t>(std::abs(position.x * 131.0f + position.z * 79.0f)) + 137u;
    for (int arc = 0; arc < 3; ++arc)
    {
        const float angle = WeaponArcRandomCpu(seed, arc + 200u) * XM_2PI;
        const float reach = std::clamp(scale * (arc == 0 ? 0.42f : 0.24f), 0.12f, 0.65f);
        const XMFLOAT3 right = shipRight;
        const XMFLOAT3 forward = shipForward;
        XMFLOAT3 origin = position;
        XMFLOAT3 end{origin.x + right.x * std::cos(angle) * reach - forward.x * 0.025f,
            origin.y + std::sin(angle) * reach,
            origin.z + right.z * std::cos(angle) * reach - forward.z * 0.025f};
        if (shipLocal)
        {
            const XMMATRIX shipWorld = shipWorldProvider();
            XMStoreFloat3(&origin, XMVector3TransformCoord(XMLoadFloat3(&origin), shipWorld));
            XMStoreFloat3(&end, XMVector3TransformCoord(XMLoadFloat3(&end), shipWorld));
        }
        AppendWeaponArcCpu(impacts, cameraPosition, origin, end, seed + arc * 43u,
            pulse * (arc == 0 ? 1.0f : 0.60f), 0.0030f, kImpactArcRibbonCapacityCpu);
    }
}
} // namespace PirateRender
