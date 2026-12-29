#pragma once

// Original lantern and player grapple only. Captain bodies/equipment, full
// first-person and directional-shadow passes remain separate and incomplete.
#include "pirate_render_player_lantern_original_cpu.h"
#include "pirate_render_worldmap_foot_actor_primitive_cpu.h"
#include "pirate_render_worldmap_pickup_loot_original_cpu.h"

namespace PirateRender
{
struct WorldPlayerGrappleHookPlacementCpu
{
    int itemIndex = -1;
    DirectX::XMFLOAT3 position{};
    DirectX::XMFLOAT4X4 world{};
    OriginalObjectMaterializationCpu41 originalObject79n;
};
struct WorldPlayerAttachmentFrameCpu
{
    bool captured = false;
    std::uint32_t worldSeed = 0;
    float simulationTimeSeconds = 0, gameClockSeconds = 0;
    bool hasLantern = false, firstPerson = false, firstPersonLantern = false;
    PlayerLanternOriginalFrameCpu lantern;
    std::shared_ptr<const WorldPickupLootGeometryCpu> lanternGeometry;
    bool grappleActive = false, grappleFiring = false, grappleRetracting = false;
    DirectX::XMFLOAT3 grappleStart{}, grappleEnd{};
    float grappleArcHeight = 0;
    int grappleItemIndex = -1;
    bool grappleHookMeshAvailable = false;
    std::vector<WorldFootActorPrimitiveOriginalCpu> grappleLines;
    std::optional<WorldPlayerGrappleHookPlacementCpu> grappleHook;
    std::shared_ptr<const WorldPickupLootGeometryCpu> grappleHookGeometry;
};
inline WorldFootActorNonOverrideCpu PlayerLanternPlacementCpu(const PlayerLanternOriginalObjectCpu& original)
{
    return {{original.position[0],original.position[1],original.position[2]},
        {original.rotation[0],original.rotation[1],original.rotation[2]},
        {original.scale[0],original.scale[1],original.scale[2]}};
}
inline std::uint64_t WorldPlayerAttachmentSignatureCpu(const WorldPlayerAttachmentFrameCpu& frame)
{
    if (!frame.captured) return 0;
    if (!frame.worldSeed || !std::isfinite(frame.simulationTimeSeconds) || !std::isfinite(frame.gameClockSeconds) ||
        (frame.firstPersonLantern && !frame.firstPerson))
        throw std::runtime_error("Player attachment frame identity is invalid.");
    std::uint64_t hash = 14695981039346656037ull;
    const auto add = [&hash](const auto& value) { SceneHumanHashBytesCpu(hash,&value,sizeof(value)); };
    const auto transform = [&add](const WorldFootActorNonOverrideCpu& placement) {
        for (const auto& v : {placement.position,placement.rotation,placement.scale})
            for (float value : {v.x,v.y,v.z})
            {
                if (!std::isfinite(value)) throw std::runtime_error("Player attachment transform is nonfinite.");
                add(value);
            }
        if (placement.scale.x <= 0 || placement.scale.y <= 0 || placement.scale.z <= 0)
            throw std::runtime_error("Player attachment scale is invalid.");
    };
    add(frame.worldSeed); add(frame.simulationTimeSeconds); add(frame.gameClockSeconds);
    add(frame.hasLantern); add(frame.firstPerson); add(frame.firstPersonLantern);
    if (frame.lantern.visible.has_value() != frame.hasLantern ||
        frame.lantern.thirdPersonShadow.has_value() != (frame.hasLantern && frame.firstPerson) ||
        bool(frame.lanternGeometry) != frame.hasLantern)
        throw std::runtime_error("Player lantern traversal is incomplete or substituted.");
    if (frame.hasLantern)
    {
        if (frame.lanternGeometry->key != WorldPickupLootGeometryKeyCpu{WorldPickupLootMeshCpu::Lantern,-1} ||
            !frame.lanternGeometry->contentHash ||
            frame.lantern.visible->directionalShadowDisabled != frame.firstPerson ||
            (frame.lantern.thirdPersonShadow && frame.lantern.thirdPersonShadow->directionalShadowDisabled))
            throw std::runtime_error("Player lantern lost its original producer/pass.");
        add(frame.lanternGeometry->contentHash);
        const auto lantern=[&](const PlayerLanternOriginalObjectCpu& object) {
            transform(PlayerLanternPlacementCpu(object));
            if(!SameOriginalObjectMaterializationCpu41(object.originalObject79n,
                CapturePlayerLanternOriginalObjectCpu79n(object)))
                throw std::runtime_error("Player lantern lost its source-produced full Object.");
            VisitOriginalObjectMaterializationCpu41(object.originalObject79n,add);
        };
        lantern(*frame.lantern.visible);
        if (frame.lantern.thirdPersonShadow) lantern(*frame.lantern.thirdPersonShadow);
    }
    const bool grapple = frame.grappleActive || frame.grappleFiring || frame.grappleRetracting;
    add(frame.grappleActive); add(frame.grappleFiring); add(frame.grappleRetracting);
    if (!grapple)
    {
        if (!frame.grappleLines.empty() || frame.grappleHook || frame.grappleHookGeometry || frame.grappleHookMeshAvailable)
            throw std::runtime_error("Player grapple escaped its original activation gate.");
        return hash ? hash : 1;
    }
    const auto expected = BuildWorldFootActorGrapplePlacementsCpu(
        frame.grappleStart,frame.grappleEnd,frame.grappleArcHeight);
    if (expected.size() != frame.grappleLines.size())
        throw std::runtime_error("Player grapple line traversal is incomplete.");
    add(expected.size()); add(frame.grappleItemIndex); add(frame.grappleHookMeshAvailable);
    for (std::size_t i = 0; i < expected.size(); ++i)
    {
        const auto& original = frame.grappleLines[i];
        if (!original.geometry || original.geometry->kind != WorldFootActorPrimitiveKindCpu::GrappleLine ||
            !original.geometry->mesh || !original.geometry->mesh->contentHash || original.placement.kind != expected[i].kind)
            throw std::runtime_error("Player grapple line lost its original producer.");
        const auto& p = original.placement;
        const auto& e = expected[i];
        for (const auto& pair : {std::pair{p.position,e.position},std::pair{p.rotation,e.rotation},std::pair{p.scale,e.scale}})
            if (pair.first.x != pair.second.x || pair.first.y != pair.second.y || pair.first.z != pair.second.z)
                throw std::runtime_error("Player grapple line differs from original ordered placement.");
        add(original.geometry->mesh->contentHash); transform(p);
        if(!SameOriginalObjectMaterializationCpu41(original.originalObject79j,CaptureWorldFootActorPlainObjectCpu79j(p)))
            throw std::runtime_error("Player grapple line lost its source-produced full Object.");
        VisitOriginalObjectMaterializationCpu41(original.originalObject79j,add);
    }
    const float dx = frame.grappleEnd.x-frame.grappleStart.x, dy = frame.grappleEnd.y-frame.grappleStart.y,
        dz = frame.grappleEnd.z-frame.grappleStart.z;
    const bool eligible = frame.grappleItemIndex >= 0 && frame.grappleItemIndex < 80 &&
        std::sqrt(dx*dx+dy*dy+dz*dz) >= 0.20f;
    if ((!eligible && frame.grappleHookMeshAvailable) ||
        frame.grappleHook.has_value() != (eligible && frame.grappleHookMeshAvailable) ||
        bool(frame.grappleHookGeometry) != frame.grappleHook.has_value())
        throw std::runtime_error("Player grapple hook selection differs from its original gate.");
    if (frame.grappleHook)
    {
        const auto& hook = *frame.grappleHook;
        if (hook.itemIndex != frame.grappleItemIndex || !frame.grappleHookGeometry->contentHash ||
            frame.grappleHookGeometry->key != WorldPickupLootGeometryKeyCpu{WorldPickupLootMeshCpu::ItemDisplay,hook.itemIndex})
            throw std::runtime_error("Player grapple hook used a fallback or wrong catalog mesh.");
        transform({hook.position,{},{1,1,1}});
        add(frame.grappleHookGeometry->contentHash);
        for (const auto& row : hook.world.m) for (float value : row)
        {
            if (!std::isfinite(value)) throw std::runtime_error("Player grapple hook world is nonfinite.");
            add(value);
        }
        if(!SameOriginalObjectMaterializationCpu41(hook.originalObject79n,
            CaptureWorldFootActorFreshOverrideCpu79j(DirectX::XMLoadFloat4x4(&hook.world))))
            throw std::runtime_error("Player grapple hook lost its actual fresh override Object.");
        VisitOriginalObjectMaterializationCpu41(hook.originalObject79n,add);
    }
    return hash ? hash : 1;
}
template<class Emit>
inline void EmitWorldPlayerAttachmentMainMeshesCpu(const WorldPlayerAttachmentFrameCpu& frame, Emit&& emit)
{
    if (frame.lantern.visible)
    {
        const auto placement = PlayerLanternPlacementCpu(*frame.lantern.visible);
        const auto& full=frame.lantern.visible->originalObject79n;
        emit(frame.lanternGeometry,OriginalObjectWorldCpu41(full),4u*1024u*1024u,&placement,&full);
    }
    // The third-person lantern shadow is a distinct, retained source. It must
    // not be drawn in main color, nor taken as a complete player shadow roster.
    for (const auto& line : frame.grappleLines)
        emit(line.geometry->mesh,OriginalObjectWorldCpu41(line.originalObject79j),256u*1024u,&line.placement,&line.originalObject79j);
    if (frame.grappleHook)
        emit(frame.grappleHookGeometry,OriginalObjectWorldCpu41(frame.grappleHook->originalObject79n),4u*1024u*1024u,
            static_cast<const WorldFootActorNonOverrideCpu*>(nullptr),&frame.grappleHook->originalObject79n);
}
} // namespace PirateRender
