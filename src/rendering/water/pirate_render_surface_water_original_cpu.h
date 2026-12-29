#pragma once

// Original ShipDeckWater, rebuilt splash and SwimmerWater emission in their
// WaterEffects order, plus the inline original rebuilt contact debug markers.
// Not explosions, WorldShips/legacy water or a full pass.
#include "rendering/scene/pirate_render_world_ship_bow_water_cpu.h"
#include "pirate_render_legacy_ship_water_cpu.h"
#include <tuple>

namespace PirateRender
{
enum class SurfaceWaterGroupCpu : std::uint8_t
{ DeckRipple, DeckRunoff, DeckDrip, DeckFlight, RebuiltRoot, RebuiltParticle, SwimmerDrop, Count };
enum class SurfaceWaterMeshCpu : std::uint8_t
{ Impact0, Impact1, Impact2, ImpactStream, Mist, ReturnRipple, Count };
inline constexpr std::size_t kSurfaceWaterGroupCountCpu=static_cast<std::size_t>(SurfaceWaterGroupCpu::Count);
inline constexpr std::size_t kSurfaceWaterFrameBytesCpu=4u*1024u*1024u;
inline auto& SurfaceWaterImpactStreamGeometryCpu()
{
    static std::shared_ptr<const SceneHumanPartGeometryCpu> source;
    return source;
}
struct SurfaceWaterOriginalCpu
{
    SurfaceWaterGroupCpu group=SurfaceWaterGroupCpu::DeckRipple;
    SurfaceWaterMeshCpu kind=SurfaceWaterMeshCpu::ReturnRipple;
    std::size_t sourceOrdinal=0,layerOrdinal=0;
    WorldFootActorNonOverrideCpu placement;
    bool useWorldOverride=false;
    DirectX::XMFLOAT4X4 worldOverride{};
    float age=0,kindParameter=0,strength=0,layer=0,lodFade=0;
    WaterParticleObjectInputsCpu meshObjectInputs;
    std::shared_ptr<const SceneHumanPartGeometryCpu> geometry;
    OriginalObjectMaterializationCpu41 originalObject79q;
};
inline WorldFootActorNonOverrideCpu RebuiltShipSplashContactPlacementCpu(
    const DirectX::XMFLOAT3& position,bool armed)
{
    WorldFootActorNonOverrideCpu placement;placement.position=position;
    const float size=armed ? 0.13f : 0.075f;
    placement.scale={size,size,size};return placement;
}
struct SurfaceWaterContactOriginalCpu
{
    std::size_t sourceOrdinal=0;
    bool armed=false;
    WorldFootActorNonOverrideCpu placement;
    // Actual editor-aware g_hitEffectMesh upload source, not a water card.
    std::shared_ptr<const SceneHumanPartGeometryCpu> geometry;
    OriginalObjectMaterializationCpu41 originalObject79q;
};
struct SurfaceWaterFrameCpu
{
    bool captured=false,deckEnabled=false,rebuiltEnabled=false,debugContactsEnabled=false;
    std::uint32_t worldSeed=0;
    std::uint64_t characterSceneEpoch=0,renderOwnerSerial=0,visitSignature=0;
    float simulationTimeSeconds=0,gameClockSeconds=0;
    DirectX::XMFLOAT3 rebuildRenderEye{};
    // Full live vectors/array, including candidates excluded by the original
    // gates. Disabled producer groups have zero visits, not fabricated empties.
    std::array<std::size_t,kSurfaceWaterGroupCountCpu> sourceCounts{},visitCounts{};
    std::vector<SurfaceWaterOriginalCpu> objects;
    std::size_t sourceContactCount=0;
    // Inserted after RebuiltParticle and before SwimmerDrop in the full dynamic
    // list. Deliberately absent from the soft-water-only roster/pass.
    std::vector<SurfaceWaterContactOriginalCpu> contacts;
};
inline std::uint64_t SurfaceWaterFrameSignatureCpu(const SurfaceWaterFrameCpu& frame)
{
    if(!frame.captured)return 0;
    if(!frame.worldSeed || !frame.renderOwnerSerial || !frame.visitSignature ||
        frame.objects.size()>kSurfaceWaterFrameBytesCpu/sizeof(SurfaceWaterOriginalCpu) ||
        frame.contacts.size()>(kSurfaceWaterFrameBytesCpu-frame.objects.size()*sizeof(SurfaceWaterOriginalCpu))/
            sizeof(SurfaceWaterContactOriginalCpu) ||
        frame.contacts.size()!=((frame.rebuiltEnabled && frame.debugContactsEnabled) ? frame.sourceContactCount : 0))
        throw std::runtime_error("Original surface water has no complete actual capture.");
    std::uint64_t hash=14695981039346656037ull;
    const auto add=[&](const auto& value){SceneHumanHashBytesCpu(hash,&value,sizeof(value));};
    const auto scalar=[&](float value){
        if(!std::isfinite(value))throw std::runtime_error("Original surface water field is nonfinite.");
        add(value);
    };
    const auto point=[&](const DirectX::XMFLOAT3& value){scalar(value.x);scalar(value.y);scalar(value.z);};
    add(frame.worldSeed);add(frame.characterSceneEpoch);add(frame.renderOwnerSerial);add(frame.visitSignature);
    add(frame.deckEnabled);add(frame.rebuiltEnabled);add(frame.debugContactsEnabled);
    scalar(frame.simulationTimeSeconds);scalar(frame.gameClockSeconds);
    point(frame.rebuildRenderEye);add(frame.objects.size());
    for(std::size_t group=0;group<kSurfaceWaterGroupCountCpu;++group) {
        const bool enabled=group<4 ? frame.deckEnabled : (group<6 ? frame.rebuiltEnabled : true);
        if(frame.visitCounts[group]!=(enabled ? frame.sourceCounts[group] : 0))
            throw std::runtime_error("Original surface water lost a complete live traversal.");
        add(frame.sourceCounts[group]);add(frame.visitCounts[group]);
    }
    std::array<std::size_t,kSurfaceWaterGroupCountCpu> objectCounts{};
    std::size_t payloadBytes=frame.objects.size()*sizeof(SurfaceWaterOriginalCpu)+
        frame.contacts.size()*sizeof(SurfaceWaterContactOriginalCpu);
    add(frame.sourceContactCount);add(frame.contacts.size());
    for(std::size_t ordinal=0;ordinal<frame.contacts.size();++ordinal) {
        const auto& contact=frame.contacts[ordinal];
        const auto expected=RebuiltShipSplashContactPlacementCpu(contact.placement.position,contact.armed);
        if(contact.sourceOrdinal!=ordinal || !contact.geometry || !contact.geometry->contentHash ||
            contact.placement.worldOverride ||
            std::memcmp(&contact.placement.rotation,&expected.rotation,sizeof(expected.rotation)) ||
            std::memcmp(&contact.placement.scale,&expected.scale,sizeof(expected.scale)) ||
            (ordinal && contact.geometry!=frame.contacts.front().geometry))
            throw std::runtime_error("Surface water contact marker lost its original ordinal/source/SRT.");
        add(contact.sourceOrdinal);add(contact.armed);point(contact.placement.position);
        point(contact.placement.rotation);point(contact.placement.scale);add(contact.geometry->contentHash);
        if(!SameOriginalObjectMaterializationCpu41(contact.originalObject79q,
            CaptureWorldFootActorPlainObjectCpu79j(contact.placement)))
            throw std::runtime_error("Rebuilt contact lost its actual complete fresh Object.");
        VisitOriginalObjectMaterializationCpu41(contact.originalObject79q,add);
    }
    for(std::size_t i=0;i<frame.objects.size();++i) {
        const auto& object=frame.objects[i];
        const auto group=static_cast<std::size_t>(object.group);
        if(group>=kSurfaceWaterGroupCountCpu || object.kind>=SurfaceWaterMeshCpu::Count ||
            object.sourceOrdinal>=frame.visitCounts[group] || !object.geometry || !object.geometry->contentHash)
            throw std::runtime_error("Original surface water lost its ordinal/selected geometry.");
        if(i && std::tie(object.group,object.sourceOrdinal,object.layerOrdinal)<=
            std::tie(frame.objects[i-1].group,frame.objects[i-1].sourceOrdinal,frame.objects[i-1].layerOrdinal))
            throw std::runtime_error("Original surface water changed its source/layer order.");
        if(object.useWorldOverride!=(object.group==SurfaceWaterGroupCpu::DeckFlight))
            throw std::runtime_error("Original surface water changed its world-override route.");
        const auto stream=SurfaceWaterMeshCpu::ImpactStream;
        const auto& geometry=*object.geometry;
        if(object.group==SurfaceWaterGroupCpu::DeckRipple) {
            const auto bounds=DynamicRibbonOriginalLocalBoundsCpu();
            if(object.kind!=SurfaceWaterMeshCpu::ReturnRipple || object.layerOrdinal ||
                geometry.vertices.size()!=160 || geometry.indices.size()!=768 ||
                std::memcmp(&geometry.localBounds.center,&bounds.center,sizeof(bounds.center)) ||
                geometry.localBounds.minY!=bounds.minY || geometry.localBounds.maxY!=bounds.maxY ||
                geometry.localBounds.radius!=0.6f)
                throw std::runtime_error("Deck return ripple changed its original raw topology/bounds.");
            const auto bytes=geometry.vertices.size()*sizeof(MeshVertex)+geometry.indices.size()*sizeof(std::uint16_t);
            if(bytes>kSurfaceWaterFrameBytesCpu-payloadBytes)
                throw std::runtime_error("Original surface water exceeds its full-source payload budget.");
            payloadBytes+=bytes;
        } else if(object.group==SurfaceWaterGroupCpu::DeckFlight) {
            if(object.layerOrdinal>4 || (object.layerOrdinal ? object.kind!=stream :
                (object.kind!=SurfaceWaterMeshCpu::Impact1 && object.kind!=SurfaceWaterMeshCpu::Impact2)) ||
                (!object.layerOrdinal && i && frame.objects[i-1].group==object.group &&
                    frame.objects[i-1].layerOrdinal!=4) ||
                (object.layerOrdinal && (!i || frame.objects[i-1].group!=object.group ||
                    frame.objects[i-1].sourceOrdinal!=object.sourceOrdinal ||
                    frame.objects[i-1].layerOrdinal+1!=object.layerOrdinal)))
                throw std::runtime_error("Deck flight lost its original sheet/four-drop sequence.");
        } else if(object.layerOrdinal ||
            ((object.group==SurfaceWaterGroupCpu::DeckRunoff || object.group==SurfaceWaterGroupCpu::DeckDrip ||
                object.group==SurfaceWaterGroupCpu::SwimmerDrop) && object.kind!=stream) ||
            (object.group==SurfaceWaterGroupCpu::RebuiltRoot &&
                object.kind!=static_cast<SurfaceWaterMeshCpu>(object.sourceOrdinal)) ||
            (object.group==SurfaceWaterGroupCpu::RebuiltParticle && object.kind>SurfaceWaterMeshCpu::Mist))
            throw std::runtime_error("Original surface water changed its selected static producer.");
        if(i && frame.objects[i-1].group==SurfaceWaterGroupCpu::DeckFlight &&
            object.group!=SurfaceWaterGroupCpu::DeckFlight && frame.objects[i-1].layerOrdinal!=4)
            throw std::runtime_error("Deck flight omits its final original drop.");
        ++objectCounts[group];add(object.group);add(object.kind);add(object.sourceOrdinal);add(object.layerOrdinal);
        point(object.placement.position);point(object.placement.rotation);point(object.placement.scale);
        add(object.useWorldOverride);
        if(object.useWorldOverride)for(const auto& row:object.worldOverride.m)for(float value:row)scalar(value);
        scalar(object.age);scalar(object.kindParameter);scalar(object.strength);scalar(object.layer);scalar(object.lodFade);
        add(WaterParticleObjectInputsSignatureCpu(object.meshObjectInputs));
        add(geometry.contentHash);
        RequireOriginalWaterObjectCpu79q(object,true,false,object.useWorldOverride,object.worldOverride);
        VisitOriginalObjectMaterializationCpu41(object.originalObject79q,add);
    }
    if(objectCounts[3]/5!=frame.visitCounts[3] || objectCounts[3]%5 || objectCounts[6]!=frame.visitCounts[6] ||
        (!frame.objects.empty() && frame.objects.back().group==SurfaceWaterGroupCpu::DeckFlight &&
            frame.objects.back().layerOrdinal!=4))
        throw std::runtime_error("Original surface water omits a flight or swimmer original.");
    return hash ? hash : 1;
}
} // namespace PirateRender
