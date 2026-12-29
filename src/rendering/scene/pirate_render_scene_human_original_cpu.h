#pragma once

// Current CubeRig rigid-part, port NPC, board and marker originals, not
// weighted skinning or a complete dynamic/CSM roster. Immutable geometry
// outlives scene rebuilds; markers retain their required PMESH producer.
#include "rendering/mesh/pirate_render_mesh_cpu_bounds.h"
#include "pirate_render_original_object_scalars_cpu.h"
#include <array>
#include <memory>
#include <stdexcept>

namespace PirateRender
{
inline void SceneHumanHashBytesCpu(std::uint64_t& hash, const void* data,
    std::size_t bytes) noexcept
{
    const auto* input = static_cast<const unsigned char*>(data);
    for (std::size_t i = 0; i < bytes; ++i)
    {
        hash ^= input[i];
        hash *= 1099511628211ull;
    }
}

struct SceneHumanPartGeometryCpu
{
    std::vector<MeshVertex> vertices;
    std::vector<std::uint16_t> indices;
    RenderMeshLocalBoundsCpu localBounds{};
    std::uint64_t contentHash = 0;
};

template<std::size_t MaximumBytes = 256u * 1024u, class Mesh>
inline std::shared_ptr<const SceneHumanPartGeometryCpu>
CaptureSceneHumanPartGeometryCpu(const PreparedRenderMeshCpu<Mesh>& prepared)
{
    const auto& mesh = prepared.mesh;
    static_assert(MaximumBytes > 0 && MaximumBytes <= 1024u * 1024u);
    constexpr std::size_t maximumPartBytes = MaximumBytes;
    if (mesh.vertices.empty() || mesh.indices.empty() || mesh.indices.size() % 3 ||
        mesh.vertices.size() > maximumPartBytes / sizeof(MeshVertex) ||
        mesh.indices.size() > (maximumPartBytes - mesh.vertices.size() * sizeof(MeshVertex)) /
            sizeof(std::uint16_t) ||
        !MeshUploadSizeFits(mesh.vertices.size(), mesh.indices.size(), MeshIndexFormat::UInt16) ||
        !std::all_of(mesh.indices.begin(), mesh.indices.end(),
            [&mesh](std::uint16_t index) { return index < mesh.vertices.size(); }))
        throw std::runtime_error("Scene human original part is invalid or oversized.");
    const auto& bounds = prepared.localBounds;
    if (!std::isfinite(bounds.center.x) || !std::isfinite(bounds.center.y) ||
        !std::isfinite(bounds.center.z) || !std::isfinite(bounds.radius) || bounds.radius < 0.0f ||
        !std::isfinite(bounds.minY) || !std::isfinite(bounds.maxY))
        throw std::runtime_error("Scene human original bounds are invalid.");
    for (const auto& vertex : mesh.vertices)
        for (float value : {vertex.position.x, vertex.position.y, vertex.position.z,
            vertex.color.x, vertex.color.y, vertex.color.z, vertex.color.w,
            vertex.uv.x, vertex.uv.y, vertex.flags.x, vertex.flags.y})
            if (!std::isfinite(value))
                throw std::runtime_error("Scene human original vertex is nonfinite.");
    auto source = std::make_shared<SceneHumanPartGeometryCpu>();
    source->vertices = mesh.vertices;
    source->indices = mesh.indices;
    source->localBounds = bounds;
    std::uint64_t hash = 14695981039346656037ull;
    SceneHumanHashBytesCpu(hash, source->vertices.data(), source->vertices.size() * sizeof(MeshVertex));
    SceneHumanHashBytesCpu(hash, source->indices.data(), source->indices.size() * sizeof(std::uint16_t));
    for (float value : {bounds.center.x, bounds.center.y, bounds.center.z,
        bounds.minY, bounds.maxY, bounds.radius})
        SceneHumanHashBytesCpu(hash, &value, sizeof(value));
    source->contentHash = hash ? hash : 1;
    return source;
}

struct SceneHumanVisualGeometryCpu
{
    std::array<int, 4> appearance{};
    // Ten actual shapes, reused in the original sixteen body-node draws.
    std::array<std::shared_ptr<const SceneHumanPartGeometryCpu>, 10> parts{};
};

// Relative source order, including the board between guide and dispatcher.
enum class WorldSceneHumanKindCpu : std::uint8_t
{ Merchant, Guide, NoticeBoard, HarborDispatcher, TownCourier, PriorityCourier, Recruit };

struct WorldSceneHumanPartOriginalCpu
{
    std::uint8_t shapeIndex = 0;
    std::uint8_t nodeIndex = 0;
    DirectX::XMFLOAT4X4 world{};
    OriginalObjectMaterializationCpu41 originalObject79o;
};

struct WorldSceneHumanMarkerOriginalCpu
{
    int selectedKind = -1; // Coin=-1, landing=-2, board=-3; others actual ShopKind.
    std::shared_ptr<const SceneHumanPartGeometryCpu> geometry;
    DirectX::XMFLOAT3 position{};
    float yaw = 0.0f, uniformScale = 0.0f;
    OriginalObjectMaterializationCpu41 originalObject79o;
};

inline OriginalObjectMaterializationCpu41 CaptureWorldSceneHumanMarkerObjectCpu79o(
    const WorldSceneHumanMarkerOriginalCpu& marker)
{
    return MakeOriginalFreshOrdinaryObjectCpu43(marker.position,{0,marker.yaw,0},
        {marker.uniformScale,marker.uniformScale,marker.uniformScale});
}

// Non-override ObjectWorldBoundsSphere uses a scaled/rotated normal followed
// by component-wise translation, including these existing near-zero skips.
inline DirectX::XMFLOAT3 WorldSceneUniformOriginalBoundsCenterCpu(
    const DirectX::XMFLOAT3& center, const DirectX::XMFLOAT3& position,
    float yaw, float uniformScale)
{
    DirectX::XMFLOAT3 offset{};
    if (std::abs(center.x) + std::abs(center.y) + std::abs(center.z) > 0.00001f)
    {
        offset = {center.x * uniformScale, center.y * uniformScale,
            center.z * uniformScale};
        if (std::abs(yaw) > 0.00001f)
        {
            const auto rotation = DirectX::XMMatrixRotationRollPitchYaw(0.0f, yaw, 0.0f);
            DirectX::XMStoreFloat3(&offset, DirectX::XMVector3TransformNormal(
                DirectX::XMLoadFloat3(&offset), rotation));
        }
    }
    return {position.x + offset.x, position.y + offset.y, position.z + offset.z};
}

inline DirectX::XMFLOAT3 WorldSceneHumanMarkerBoundsCenterCpu(
    const WorldSceneHumanMarkerOriginalCpu& marker)
{
    return WorldSceneUniformOriginalBoundsCenterCpu(marker.geometry->localBounds.center,
        marker.position, marker.yaw, marker.uniformScale);
}

struct WorldSceneHumanOriginalCpu
{
    WorldSceneHumanKindCpu kind = WorldSceneHumanKindCpu::Merchant;
    int sourceIndex = -1;
    int meshSlot = -1;
    bool poseAvailable = false;
    std::shared_ptr<const SceneHumanVisualGeometryCpu> geometry;
    std::array<WorldSceneHumanPartOriginalCpu, 16> parts{};
    // Board is a real non-override Object, not a fabricated humanoid pose.
    WorldSceneHumanMarkerOriginalCpu sceneProp{};
    WorldSceneHumanMarkerOriginalCpu marker{};
};

template<class Visitor>
inline void EmitWorldSceneHumanMarkerMeshCpu(
    const WorldSceneHumanMarkerOriginalCpu& marker, Visitor&& visit)
{
    const auto world = DirectX::XMMatrixScaling(marker.uniformScale,
        marker.uniformScale, marker.uniformScale) *
        DirectX::XMMatrixRotationRollPitchYaw(0.0f, marker.yaw, 0.0f) *
        DirectX::XMMatrixTranslation(marker.position.x, marker.position.y, marker.position.z);
    visit(marker.geometry, world, marker.uniformScale, 1024u * 1024u, &marker,&marker.originalObject79o);
}

// Same ObjectWorld chain and original group order: body nodes (if a pose was
// actually available), then its marker even when clip sampling failed.
template<class Visitor>
inline void EmitWorldSceneHumanSelectedMeshesCpu(
    const WorldSceneHumanOriginalCpu& actor, Visitor&& visit)
{
    if (actor.kind == WorldSceneHumanKindCpu::NoticeBoard)
        EmitWorldSceneHumanMarkerMeshCpu(actor.sceneProp, visit);
    else if (actor.poseAvailable)
        for (const auto& part : actor.parts)
            visit(actor.geometry->parts[part.shapeIndex],
                DirectX::XMLoadFloat4x4(&part.world), 1.0f, 256u * 1024u,
                static_cast<const WorldSceneHumanMarkerOriginalCpu*>(nullptr),&part.originalObject79o);
    if (actor.marker.geometry) EmitWorldSceneHumanMarkerMeshCpu(actor.marker, visit);
}

struct WorldSceneHumanOriginalFrameCpu
{
    bool captured = false;
    bool interactionGate = false;
    std::uint32_t worldSeed = 0, islandSeed = 0;
    int islandIndex = -1;
    std::uint64_t sourceEpoch = 0;
    // Only the actual native Render may attest the original closed branch
    // without an island lifecycle. Missing actor data is not this omission.
    std::uint64_t closedGateRenderOwnerSerial = 0;
    float simulationTimeSeconds = 0.0f;
    float gameClockSeconds = 0.0f;
    std::size_t visitedShopCount = 0, visitedRecruitCount = 0;
    std::size_t visitedNpcCount = 0;
    std::array<bool, 4> npcAvailable{}; // Actual guide, dispatcher, Town, Priority predicates.
    bool noticeBoardObserved = false, noticeBoardAvailable = false, noticeBoardHasMarker = false;
    // Live exclusions retained; an empty display is not a missing traversal.
    std::vector<int> hiredRecruitIndices;
    std::vector<WorldSceneHumanOriginalCpu> actors;
};

inline std::uint64_t WorldSceneHumanOriginalFrameSignatureCpu(
    const WorldSceneHumanOriginalFrameCpu& source) noexcept
{
    const bool closedRenderGate = source.closedGateRenderOwnerSerial && !source.interactionGate &&
        !source.sourceEpoch && source.islandIndex == -1 && !source.islandSeed;
    if (!source.captured || (!closedRenderGate && (!source.sourceEpoch || source.islandIndex < 0)) ||
        (source.closedGateRenderOwnerSerial && !closedRenderGate) ||
        !std::isfinite(source.simulationTimeSeconds) || !std::isfinite(source.gameClockSeconds) ||
        source.visitedShopCount > 6 || source.visitedRecruitCount > 10 ||
        source.actors.size() > 21 ||
        source.visitedNpcCount != (source.interactionGate ? 4u : 0u) ||
        source.noticeBoardObserved != source.interactionGate ||
        (source.noticeBoardHasMarker && !source.noticeBoardAvailable) ||
        (!source.interactionGate && (!source.actors.empty() || !source.hiredRecruitIndices.empty() ||
            source.visitedShopCount || source.visitedRecruitCount ||
            source.noticeBoardAvailable || std::any_of(source.npcAvailable.begin(),
                source.npcAvailable.end(), [](bool available) { return available; }))))
        return 0;
    std::uint64_t hash = 14695981039346656037ull;
    const auto add = [&hash](const auto& value) {
        SceneHumanHashBytesCpu(hash, &value, sizeof(value));
    };
    add(source.worldSeed); add(source.islandSeed); add(source.islandIndex);
    add(source.sourceEpoch); add(source.interactionGate); add(source.closedGateRenderOwnerSerial);
    add(source.simulationTimeSeconds); add(source.gameClockSeconds);
    add(source.visitedShopCount); add(source.visitedRecruitCount);
    add(source.visitedNpcCount);
    for (bool available : source.npcAvailable) add(available);
    add(source.noticeBoardObserved); add(source.noticeBoardAvailable); add(source.noticeBoardHasMarker);
    int previousShop = -1, previousRecruit = -1;
    auto previousKind = WorldSceneHumanKindCpu::Merchant;
    std::array<bool, 4> npcVisited{};
    bool boardVisited = false;
    std::array<bool, 10> recruitVisited{};
    int previousHired = -1;
    for (int index : source.hiredRecruitIndices)
    {
        if (index <= previousHired || static_cast<std::size_t>(index) >= source.visitedRecruitCount ||
            recruitVisited[static_cast<std::size_t>(index)]) return 0;
        previousHired = index;
        recruitVisited[static_cast<std::size_t>(index)] = true;
        add(index);
    }
    std::size_t shops = 0;
    const auto addMarker = [&add](const WorldSceneHumanMarkerOriginalCpu& marker) {
        if (!marker.geometry || !marker.geometry->contentHash || marker.uniformScale <= 0.0f)
            return false;
        add(marker.selectedKind); add(marker.geometry->contentHash);
        for (float value : {marker.position.x, marker.position.y, marker.position.z,
            marker.yaw, marker.uniformScale})
        {
            if (!std::isfinite(value)) return false;
            add(value);
        }
        if(!SameOriginalObjectMaterializationCpu41(marker.originalObject79o,
            CaptureWorldSceneHumanMarkerObjectCpu79o(marker)))return false;
        VisitOriginalObjectMaterializationCpu41(marker.originalObject79o,add);
        return true;
    };
    for (const auto& actor : source.actors)
    {
        if (actor.sourceIndex < 0 || actor.kind < previousKind) return 0;
        previousKind = actor.kind;
        if (actor.kind == WorldSceneHumanKindCpu::Merchant)
        {
            if (actor.meshSlot != -1 || actor.sourceIndex != previousShop + 1 ||
                static_cast<std::size_t>(actor.sourceIndex) >= source.visitedShopCount) return 0;
            previousShop = actor.sourceIndex; ++shops;
        }
        else if (actor.kind == WorldSceneHumanKindCpu::Recruit)
        {
            if (actor.sourceIndex <= previousRecruit || actor.meshSlot != actor.sourceIndex ||
                static_cast<std::size_t>(actor.sourceIndex) >= source.visitedRecruitCount ||
                recruitVisited[static_cast<std::size_t>(actor.sourceIndex)]) return 0;
            previousRecruit = actor.sourceIndex;
            recruitVisited[static_cast<std::size_t>(actor.sourceIndex)] = true;
        }
        else if (actor.kind == WorldSceneHumanKindCpu::NoticeBoard)
        {
            if (boardVisited || !source.noticeBoardAvailable || actor.sourceIndex != 0 ||
                actor.meshSlot != -1 || actor.poseAvailable || actor.geometry ||
                actor.sceneProp.selectedKind != -3 || !addMarker(actor.sceneProp) ||
                bool(actor.marker.geometry) != source.noticeBoardHasMarker) return 0;
            boardVisited = true;
        }
        else
        {
            int slot = -1;
            switch (actor.kind)
            {
            case WorldSceneHumanKindCpu::Guide: slot = 0; break;
            case WorldSceneHumanKindCpu::HarborDispatcher: slot = 1; break;
            case WorldSceneHumanKindCpu::TownCourier: slot = 2; break;
            case WorldSceneHumanKindCpu::PriorityCourier: slot = 3; break;
            default: return 0;
            }
            if (!source.npcAvailable[slot] || npcVisited[slot] ||
                actor.sourceIndex != slot || actor.meshSlot != -1) return 0;
            npcVisited[slot] = true;
        }
        add(actor.kind); add(actor.sourceIndex); add(actor.meshSlot); add(actor.poseAvailable);
        const auto& marker = actor.marker;
        if ((actor.kind == WorldSceneHumanKindCpu::Merchant &&
                (marker.selectedKind < 0 || marker.selectedKind >= 8 || marker.uniformScale != 0.32f)) ||
            (actor.kind == WorldSceneHumanKindCpu::Recruit &&
                (marker.selectedKind != -1 || marker.uniformScale != 0.28f)) ||
            (actor.kind != WorldSceneHumanKindCpu::Merchant && actor.kind != WorldSceneHumanKindCpu::Recruit &&
                (marker.selectedKind != -1 && marker.selectedKind != -2))) return 0;
        if (actor.kind == WorldSceneHumanKindCpu::NoticeBoard)
        {
            if (marker.geometry && (marker.selectedKind != -2 || marker.uniformScale != 0.32f ||
                !addMarker(marker))) return 0;
            continue;
        }
        if (!actor.geometry || !addMarker(marker) || actor.sceneProp.geometry) return 0;
        for (int value : actor.geometry->appearance) add(value);
        for (const auto& geometry : actor.geometry->parts)
        {
            if (!geometry || !geometry->contentHash) return 0;
            add(geometry->contentHash);
        }
        if (!actor.poseAvailable) continue; // Same failed clip sample means no DX11 body draws.
        constexpr std::array<std::uint8_t, 16> originalShapes{
            0, 1, 2, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9};
        std::array<bool, 29> visitedNodes{};
        for (std::size_t i = 0; i < actor.parts.size(); ++i)
        {
            const auto& part = actor.parts[i];
            if (part.shapeIndex != originalShapes[i] || part.nodeIndex >= visitedNodes.size() ||
                visitedNodes[part.nodeIndex]) return 0;
            visitedNodes[part.nodeIndex] = true;
            add(part.shapeIndex); add(part.nodeIndex);
            for (const auto& row : part.world.m)
                for (float value : row)
                {
                    if (!std::isfinite(value)) return 0;
                    add(value);
                }
            if(!SameOriginalObjectMaterializationCpu41(part.originalObject79o,
                MakeOriginalFreshWorldOverrideObjectCpu79o(DirectX::XMLoadFloat4x4(&part.world))))return 0;
            VisitOriginalObjectMaterializationCpu41(part.originalObject79o,add);
        }
    }
    if (shops != source.visitedShopCount) return 0;
    if (npcVisited != source.npcAvailable || boardVisited != source.noticeBoardAvailable) return 0;
    for (std::size_t i = 0; i < source.visitedRecruitCount; ++i)
        if (!recruitVisited[i]) return 0;
    return hash ? hash : 1;
}
} // namespace PirateRender
