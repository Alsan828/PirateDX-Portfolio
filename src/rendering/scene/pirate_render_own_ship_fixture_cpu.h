#pragma once

// Original OwnShip station chests, cannon pairs and breach/service pieces.
// This is an ordered CPU source, not a complete ship, draw or caster roster.
#include "rendering/mesh/pirate_render_authored_packet_identity.h"
#include "pirate_render_original_object_scalars_cpu.h"
#include "pirate_render_enemy_ship_attachment_cpu.h"
#include <cstring>

namespace PirateRender
{
enum class OwnShipAuthoredFixtureCpu : std::uint8_t { Chest, Breaches, Count };
inline constexpr std::size_t kOwnShipFixtureModelBytesCpu=8u*1024u*1024u;
inline constexpr std::size_t kOwnShipFixtureFrameBytesCpu=4u*1024u*1024u;
inline constexpr std::size_t kOwnShipFixtureBreachCountCpu=4;

inline bool AuthoredShipTimberMaterialCpu(const std::string& name)
{
    return name=="Hull dark timber" || name=="Deck timber" || name=="Timber trim" ||
        name.rfind("Breach timber ",0)==0;
}
struct OwnShipFixtureAuthoredPartCpu
{
    AuthoredStaticPartPacket packet;
    RenderMeshLocalBoundsCpu bounds{};
    bool physicalLighting=true,shipTimberWeathering=false;
};
inline OwnShipFixtureAuthoredPartCpu BuildOwnShipFixtureAuthoredPartCpu(AuthoredStaticPartPacket packet)
{
    OwnShipFixtureAuthoredPartCpu part;
    packet.OwnIndices();
    part.bounds.center={(packet.boundsMin[0]+packet.boundsMax[0])*.5f,
        (packet.boundsMin[1]+packet.boundsMax[1])*.5f,(packet.boundsMin[2]+packet.boundsMax[2])*.5f};
    part.bounds.minY=packet.boundsMin[1];part.bounds.maxY=packet.boundsMax[1];
    float radiusSq=0;
    for(const auto& vertex:packet.vertices) {
        const float x=vertex.position.x-part.bounds.center.x,y=vertex.position.y-part.bounds.center.y,
            z=vertex.position.z-part.bounds.center.z;
        radiusSq=std::max(radiusSq,x*x+y*y+z*z);
    }
    part.bounds.radius=std::sqrt(radiusSq);
    part.shipTimberWeathering=AuthoredShipTimberMaterialCpu(packet.sourceMaterialName);
    part.packet=std::move(packet);return part;
}
// Only the loader's successful, unbatched/no-callback physical upload opts in.
// Both complete streams and the actual original R32 indices are retained.
template<class RenderMesh>
inline OwnShipFixtureAuthoredPartCpu CaptureOwnShipFixtureAuthoredPartCpu(
    const AuthoredStaticPartPacket& packet,const RenderMesh& mesh)
{
    auto part=BuildOwnShipFixtureAuthoredPartCpu(packet);
    const auto& surface=mesh.authoredSurface;
    if(!mesh.vertexBuffer || !mesh.indexBuffer || !surface || !surface->normalTangentBuffer ||
        mesh.vertexCount!=packet.vertices.size() || mesh.indexCount!=packet.IndexCount() ||
        !surface->physicalLighting || surface->townBuilding || surface->townStaticZeroFlags ||
        surface->shipBreachCutout || surface->shipRopeWeathering || surface->thinGlass!=packet.thinGlass ||
        surface->shipTimberWeathering!=part.shipTimberWeathering || surface->sourceName!=packet.sourcePartName ||
        surface->baseAlpha!=packet.baseFactor[3] ||
        surface->surface.x!=packet.surface[0] || surface->surface.y!=packet.surface[1] ||
        surface->surface.z!=packet.surface[2] || surface->surface.w!=packet.surface[3] ||
        surface->emission.x || surface->emission.y || surface->emission.z || surface->emission.w ||
        std::memcmp(&mesh.localBoundsCenter,&part.bounds.center,sizeof(part.bounds.center)) ||
        mesh.localBoundsRadius!=part.bounds.radius || mesh.localBoundsMinY!=part.bounds.minY ||
        mesh.localBoundsMaxY!=part.bounds.maxY)
        throw std::runtime_error("OwnShip authored fixture differs from the actual original upload.");
    return part;
}
struct OwnShipFixtureAuthoredModelCpu
{
    OwnShipAuthoredFixtureCpu kind=OwnShipAuthoredFixtureCpu::Count;
    std::filesystem::path modelPath;
    std::vector<OwnShipFixtureAuthoredPartCpu> parts;
    std::uint64_t contentHash=0;
    bool fromDx11Upload=false;
};
inline auto& OwnShipFixtureAuthoredStorageCpu()
{
    static std::array<std::shared_ptr<const OwnShipFixtureAuthoredModelCpu>,2> sources{};
    return sources;
}
inline std::uint64_t OwnShipFixtureAuthoredModelSignatureCpu(const OwnShipFixtureAuthoredModelCpu& model)
{
    if(static_cast<std::size_t>(model.kind)>=2 || model.modelPath.empty() ||
        model.modelPath.extension()!=L".ptown" || model.parts.empty() || model.parts.size()>64)
        throw std::runtime_error("OwnShip authored fixture has no complete original model.");
    std::uint64_t hash=14695981039346656037ull;
    const auto add=[&](const auto& value){SceneHumanHashBytesCpu(hash,&value,sizeof(value));};
    const auto number=[&](float value){if(!std::isfinite(value))throw std::runtime_error("OwnShip model is nonfinite.");add(value);};
    const auto string=[&](const std::string& value){add(value.size());SceneHumanHashBytesCpu(hash,value.data(),value.size());};
    add(model.kind);add(model.fromDx11Upload);string(model.modelPath.u8string());add(model.parts.size());
    std::size_t remaining=kOwnShipFixtureModelBytesCpu;
    for(const auto& part:model.parts) {
        const auto& packet=part.packet;
        if(packet.sourceIndices || packet.sourceIndexCount || packet.ownedIndices.empty() ||
            packet.vertices.empty() || packet.vertices.size()!=packet.basis.size() ||
            packet.IndexCount()%3 || packet.sourcePartName.empty() || packet.sourceMaterialName.empty() ||
            !part.physicalLighting || part.shipTimberWeathering!=AuthoredShipTimberMaterialCpu(packet.sourceMaterialName))
            throw std::runtime_error("OwnShip model lost its owned original streams/material.");
        for(const auto bytes:{packet.vertices.size()*sizeof(MeshVertex),packet.basis.size()*sizeof(AuthoredBasis),
            packet.IndexCount()*sizeof(std::uint32_t)}) {
            if(bytes>remaining)throw std::runtime_error("OwnShip model exceeds source payload; no truncation.");
            remaining-=bytes;
        }
        if(std::any_of(packet.ownedIndices.begin(),packet.ownedIndices.end(),
            [&](std::uint32_t index){return index>=packet.vertices.size();}))
            throw std::runtime_error("OwnShip authored fixture index is out of range.");
        for(const auto& vertex:packet.vertices)
            for(float value:{vertex.position.x,vertex.position.y,vertex.position.z,vertex.color.x,vertex.color.y,
                vertex.color.z,vertex.color.w,vertex.uv.x,vertex.uv.y,vertex.flags.x,vertex.flags.y})number(value);
        for(const auto& basis:packet.basis)
            for(float value:{basis.normal.x,basis.normal.y,basis.normal.z,basis.tangent.x,basis.tangent.y,
                basis.tangent.z,basis.tangent.w})number(value);
        add(AuthoredPacketGeometryFnv64(packet));
        add(packet.materialIndex);string(packet.sourcePartName);string(packet.sourceMaterialName);
        for(float value:packet.baseFactor)number(value);
        for(float value:packet.surface)number(value);
        for(std::size_t axis=0;axis<3;++axis) {
            number(packet.boundsMin[axis]);number(packet.boundsMax[axis]);
            if(packet.boundsMin[axis]>packet.boundsMax[axis])throw std::runtime_error("OwnShip authored AABB is reversed.");
        }
        add(packet.thinGlass);add(part.physicalLighting);add(part.shipTimberWeathering);
        for(const auto& path:packet.texturePaths) {
            if(!path.empty() && (path.extension()!=L".ptex" || path.parent_path()!=model.modelPath.parent_path()))
                throw std::runtime_error("OwnShip material map escaped its original sibling library.");
            string(path.u8string());
        }
        for(float value:{part.bounds.center.x,part.bounds.center.y,part.bounds.center.z,
            part.bounds.radius,part.bounds.minY,part.bounds.maxY})number(value);
    }
    return hash ? hash : 1;
}
inline void SealOwnShipFixtureAuthoredModelCpu(std::shared_ptr<OwnShipFixtureAuthoredModelCpu> source)
{
    if(!source)throw std::runtime_error("OwnShip fixture model is absent.");
    source->contentHash=OwnShipFixtureAuthoredModelSignatureCpu(*source);
    const auto kind=static_cast<std::size_t>(source->kind);
    OwnShipFixtureAuthoredStorageCpu().at(kind)=std::move(source);
}

struct OwnShipFixturePlacementCpu
{
    DirectX::XMFLOAT3 position{},rotation{},scale{1,1,1};
    DirectX::XMFLOAT4X4 world{};
    bool useWorldOverride=false;
};
inline OwnShipFixturePlacementCpu MakeOwnShipFixturePlacementCpu(const DirectX::XMFLOAT3& position,
    float yaw,float scale,const DirectX::XMMATRIX* shipWorld)
{
    using namespace DirectX;
    OwnShipFixturePlacementCpu result;result.position=position;result.rotation={0,yaw,0};result.scale={scale,scale,scale};
    XMStoreFloat4x4(&result.world,XMMatrixIdentity());
    if(shipWorld) {
        XMStoreFloat4x4(&result.world,XMMatrixScaling(scale,scale,scale)*XMMatrixRotationRollPitchYaw(0,yaw,0)*
            XMMatrixTranslation(position.x,position.y,position.z)*(*shipWorld));
        result.useWorldOverride=true;
    }
    return result;
}
// Breaches use SetObjectWorldOverride in the original materializer, which
// also publishes the transformed world origin as Object.position. Chests
// deliberately keep their local position despite having a world override.
inline OwnShipFixturePlacementCpu MakeOwnShipBreachPlacementCpu(const DirectX::XMFLOAT3& position,
    float scale,const DirectX::XMMATRIX* shipWorld)
{
    auto placement=MakeOwnShipFixturePlacementCpu(position,0,scale,shipWorld);
    if(shipWorld)DirectX::XMStoreFloat3(&placement.position,DirectX::XMVector3TransformCoord(
        DirectX::XMVectorZero(),DirectX::XMLoadFloat4x4(&placement.world)));
    return placement;
}
template<class Object>
inline void ApplyOwnShipFixturePlacementCpu(Object& object,const OwnShipFixturePlacementCpu& placement)
{
    object.position=placement.position;object.rotation=placement.rotation;object.scale=placement.scale;
    object.worldOverride=placement.world;object.useWorldOverride=placement.useWorldOverride;
}
inline OriginalObjectMaterializationCpu41 MakeOwnShipFixtureFullObjectCpu42(
    const OwnShipFixturePlacementCpu& placement,bool actualAuthored,bool actualThinGlass)
{
    // These are THE actual Object declarations/initializers, not a fake Object,
    // and no mesh/pair/material readiness is inferred from this scalar product.
    OriginalObjectScalarsCpu42 scalar;
    ApplyOwnShipFixturePlacementCpu(scalar,placement);
    return CaptureOriginalObjectMaterializationFromScalarsCpu42(scalar,actualAuthored,actualThinGlass);
}
template<class Object>
inline Object MaterializeOwnShipFixtureFullObjectCpu42(Object meshParent,
    const OwnShipFixturePlacementCpu& placement)
{
    const bool authored=bool(meshParent.mesh.authoredSurface);
    const bool thin=meshParent.mesh.authoredSurface && meshParent.mesh.authoredSurface->thinGlass;
    const auto full=MakeOwnShipFixtureFullObjectCpu42(placement,authored,thin);
    return MaterializeOriginalObjectCpu41(std::move(meshParent),full);
}
template<class PartName,class Visible,class RepairNeeded,class ServicePosition,class Append>
inline void EmitOwnShipBreachPartsCpu(std::size_t partCount,PartName&& name,Visible&& visible,
    RepairNeeded&& repairNeeded,ServicePosition&& servicePosition,Append&& append)
{
    for(int i=0;i<static_cast<int>(kOwnShipFixtureBreachCountCpu);++i) {
        if(!visible(i) && !repairNeeded(i))continue;
        const auto prefix="breach"+std::to_string(i)+"_";
        for(std::size_t part=0;part<partCount;++part) {
            const auto& sourceName=name(part);
            if(visible(i) && sourceName.rfind(prefix,0)==0)append(i,part,false,DirectX::XMFLOAT3{});
            if((i>=2 || !visible(i)) && sourceName.rfind("service_",0)==0)append(i,part,true,servicePosition(i));
        }
    }
}
enum class OwnShipStationFixtureKindCpu : std::uint8_t { Other, Chest, Cannon };
struct OwnShipStationFixtureInputCpu
{
    std::uint64_t stableId=0;
    int originalKind=0;
    OwnShipStationFixtureKindCpu kind=OwnShipStationFixtureKindCpu::Other;
    bool deck=false,builtIn=false,available=false;
    DirectX::XMFLOAT3 position{};
    float yaw=0,chestYaw=0;
    std::optional<NavalCannonMountDischargeCpu> discharge;
};
struct OwnShipStationFixtureVisitCpu
{
    OwnShipStationFixtureInputCpu input;
    std::size_t firstObject=0,objectCount=0;
};
struct OwnShipBreachFixtureInputCpu
{
    bool visible=false,repairNeeded=false,servicePositionCaptured=false;
    DirectX::XMFLOAT3 servicePosition{};
};
enum class OwnShipFixtureObjectKindCpu : std::uint8_t { Chest, Carriage, Barrel, Breach, Service };
struct OwnShipFixtureOriginalCpu
{
    OwnShipFixtureObjectKindCpu kind=OwnShipFixtureObjectKindCpu::Chest;
    std::size_t sourceOrdinal=0,partOrdinal=0;
    OwnShipFixturePlacementCpu placement;
    std::shared_ptr<const OwnShipFixtureAuthoredModelCpu> authored;
    std::shared_ptr<const SceneHumanPartGeometryCpu> cannon;
    std::optional<OriginalObjectMaterializationCpu41> materialization41;
};
struct OwnShipFixtureFrameCpu
{
    bool captured=false;
    std::uint32_t worldSeed=0;
    std::uint64_t characterSceneEpoch=0,renderOwnerSerial=0;
    float simulationTimeSeconds=0,rebuildTimeSeconds=0,gameClockSeconds=0,assetScale=0;
    DirectX::XMFLOAT4X4 shipWorld{};
    std::array<std::shared_ptr<const OwnShipFixtureAuthoredModelCpu>,2> authored{};
    std::array<std::shared_ptr<const SceneHumanPartGeometryCpu>,2> cannons{};
    std::vector<OwnShipStationFixtureVisitCpu> stations;
    std::array<OwnShipBreachFixtureInputCpu,kOwnShipFixtureBreachCountCpu> breaches{};
    std::vector<OwnShipFixtureOriginalCpu> objects;
};
inline std::uint64_t OwnShipFixtureFrameSignatureCpu(const OwnShipFixtureFrameCpu& frame)
{
    using namespace DirectX;
    if(!frame.captured)return 0;
    if(!frame.worldSeed || !frame.renderOwnerSerial || !frame.authored[1] ||
        frame.stations.size()>kOwnShipFixtureFrameBytesCpu/sizeof(OwnShipStationFixtureVisitCpu) ||
        frame.objects.size()>kOwnShipFixtureFrameBytesCpu/sizeof(OwnShipFixtureOriginalCpu))
        throw std::runtime_error("OwnShip fixtures have no complete bounded actual frame.");
    std::uint64_t hash=14695981039346656037ull;
    const auto add=[&](const auto& value){SceneHumanHashBytesCpu(hash,&value,sizeof(value));};
    const auto number=[&](float value){if(!std::isfinite(value))throw std::runtime_error("OwnShip frame is nonfinite.");add(value);};
    const auto point=[&](const XMFLOAT3& value){number(value.x);number(value.y);number(value.z);};
    const auto matrix=[&](const XMFLOAT4X4& value){std::array<float,16> fields{};
        std::memcpy(fields.data(),&value,sizeof(value));for(float field:fields)number(field);};
    add(frame.worldSeed);add(frame.characterSceneEpoch);add(frame.renderOwnerSerial);
    number(frame.simulationTimeSeconds);number(frame.rebuildTimeSeconds);number(frame.gameClockSeconds);
    number(frame.assetScale);matrix(frame.shipWorld);
    if(frame.assetScale<=0)throw std::runtime_error("OwnShip fixture scale is invalid.");
    for(std::size_t kind=0;kind<2;++kind) {
        const auto& source=frame.authored[kind];add(bool(source));
        if(!source)continue;
        if(!source->contentHash || source->kind!=static_cast<OwnShipAuthoredFixtureCpu>(kind) ||
            source!=OwnShipFixtureAuthoredStorageCpu()[kind])
            throw std::runtime_error("OwnShip model lost its sealed actual original source.");
        add(source->contentHash);add(source->parts.size());
    }
    bool chestSelected=false,cannonSelected=false;std::size_t cursor=0;
    add(frame.stations.size());add(frame.objects.size());
    const auto expect=[&](OwnShipFixtureObjectKindCpu kind,std::size_t ordinal,std::size_t part,
        const OwnShipFixturePlacementCpu& placement,const auto& authored,const auto& cannon) {
        if(cursor>=frame.objects.size())throw std::runtime_error("OwnShip fixtures lost an original object.");
        const auto& actual=frame.objects[cursor++];
        if(actual.kind!=kind || actual.sourceOrdinal!=ordinal || actual.partOrdinal!=part ||
            actual.authored!=authored || actual.cannon!=cannon ||
            std::memcmp(&actual.placement.position,&placement.position,sizeof(placement.position)) ||
            std::memcmp(&actual.placement.rotation,&placement.rotation,sizeof(placement.rotation)) ||
            std::memcmp(&actual.placement.scale,&placement.scale,sizeof(placement.scale)) ||
            std::memcmp(&actual.placement.world,&placement.world,sizeof(placement.world)) ||
            actual.placement.useWorldOverride!=placement.useWorldOverride || !placement.useWorldOverride)
            throw std::runtime_error("OwnShip fixtures changed original order/part/placement/source.");
        const bool authoredFact=bool(actual.authored);
        const bool thinFact=authoredFact && actual.authored->parts.at(actual.partOrdinal).packet.thinGlass;
        const auto full=MakeOwnShipFixtureFullObjectCpu42(placement,authoredFact,thinFact);
        if(!actual.materialization41 || !SameOriginalObjectMaterializationCpu41(*actual.materialization41,full) ||
            full.fields.windResponsive || full.fields.foliageSurface || full.fields.softWaterParticle || full.fields.waterSpray)
            throw std::runtime_error("Full original fixture scalar/material producer is genuinely Missing or changed.");
        VisitOriginalObjectMaterializationCpu41(full,[&](const auto& value) {
            if constexpr(std::is_floating_point_v<std::decay_t<decltype(value)>>)number(value);else add(value);
        });
        add(kind);add(ordinal);add(part);point(placement.position);point(placement.rotation);point(placement.scale);matrix(placement.world);
    };
    const std::shared_ptr<const OwnShipFixtureAuthoredModelCpu> noAuthored;
    const std::shared_ptr<const SceneHumanPartGeometryCpu> noCannon;
    const auto world=XMLoadFloat4x4(&frame.shipWorld);
    for(std::size_t ordinal=0;ordinal<frame.stations.size();++ordinal) {
        const auto& visit=frame.stations[ordinal];const auto& input=visit.input;
        const auto begin=cursor;
        if(visit.firstObject!=cursor || input.available!=(input.deck &&
            (input.kind==OwnShipStationFixtureKindCpu::Chest || (input.kind==OwnShipStationFixtureKindCpu::Cannon && input.builtIn))))
            throw std::runtime_error("OwnShip station visit lost its actual gate/order.");
        add(input.stableId);add(input.originalKind);add(input.kind);add(input.deck);add(input.builtIn);add(input.available);
        point(input.position);number(input.yaw);number(input.chestYaw);add(bool(input.discharge));
        if(input.discharge) {
            const auto& d=*input.discharge;number(d.age);number(d.yaw);number(d.pitch);add(d.manualAim);
            if(!input.available || input.kind!=OwnShipStationFixtureKindCpu::Cannon || d.age<0 || d.age>=1.7f)
                throw std::runtime_error("OwnShip cannon escaped its original discharge gate.");
        }
        if(input.available && input.kind==OwnShipStationFixtureKindCpu::Chest) {
            chestSelected=true;if(!frame.authored[0])throw std::runtime_error("OwnShip chest model is absent.");
            const auto placement=MakeOwnShipFixturePlacementCpu(input.position,input.chestYaw,.5f,&world);
            for(std::size_t part=0;part<frame.authored[0]->parts.size();++part)
                expect(OwnShipFixtureObjectKindCpu::Chest,ordinal,part,placement,frame.authored[0],noCannon);
        } else if(input.available && input.kind==OwnShipStationFixtureKindCpu::Cannon) {
            cannonSelected=true;const auto pose=EmitNavalCannonMountPoseCpu(input.position,input.yaw,world,
                input.discharge ? &*input.discharge : nullptr);
            for(std::size_t part=0;part<pose.parts.size();++part) {
                OwnShipFixturePlacementCpu placement;placement.scale=pose.parts[part].scale;
                placement.world=pose.parts[part].worldOverride;placement.useWorldOverride=pose.parts[part].useWorldOverride;
                expect(part ? OwnShipFixtureObjectKindCpu::Barrel : OwnShipFixtureObjectKindCpu::Carriage,
                    ordinal,part,placement,noAuthored,frame.cannons[part]);
            }
        }
        if(visit.objectCount!=cursor-begin)throw std::runtime_error("OwnShip station lost original emission count.");
    }
    if(bool(frame.authored[0])!=chestSelected)throw std::runtime_error("OwnShip frame retains an unselected chest model.");
    for(std::size_t part=0;part<2;++part) {
        const auto& geometry=frame.cannons[part];add(bool(geometry));
        if(bool(geometry)!=cannonSelected)throw std::runtime_error("OwnShip cannon original selection is incomplete.");
        if(!geometry)continue;
        const auto expectedKind=part ? EnemyShipAttachmentMeshCpu::Barrel : EnemyShipAttachmentMeshCpu::Carriage;
        if(geometry!=EnemyShipAttachmentGeometryStorageCpu()[static_cast<std::size_t>(expectedKind)] || !geometry->contentHash)
            throw std::runtime_error("OwnShip cannon lost its original post-Prepare geometry.");
        add(geometry->contentHash);
    }
    for(const auto& input:frame.breaches) {
        add(input.visible);add(input.repairNeeded);add(input.servicePositionCaptured);
        if(input.servicePositionCaptured)point(input.servicePosition);
    }
    std::array<bool,kOwnShipFixtureBreachCountCpu> serviceSelected{};
    const auto& model=*frame.authored[1];
    EmitOwnShipBreachPartsCpu(model.parts.size(),[&](std::size_t part)->const std::string& {
        return model.parts[part].packet.sourcePartName;
    },[&](int spot){return frame.breaches[spot].visible;},[&](int spot){return frame.breaches[spot].repairNeeded;},
    [&](int spot){serviceSelected[spot]=true;if(!frame.breaches[spot].servicePositionCaptured)
        throw std::runtime_error("OwnShip service cover has no original support observation.");return frame.breaches[spot].servicePosition;},
    [&](int spot,std::size_t part,bool service,const XMFLOAT3& position) {
        expect(service ? OwnShipFixtureObjectKindCpu::Service : OwnShipFixtureObjectKindCpu::Breach,
            static_cast<std::size_t>(spot),part,MakeOwnShipBreachPlacementCpu(position,frame.assetScale,&world),frame.authored[1],noCannon);
    });
    for(std::size_t spot=0;spot<serviceSelected.size();++spot)
        if(serviceSelected[spot]!=frame.breaches[spot].servicePositionCaptured)
            throw std::runtime_error("OwnShip frame retains an unselected service support observation.");
    if(cursor!=frame.objects.size())throw std::runtime_error("OwnShip fixtures contain extra original objects.");
    return hash ? hash : 1;
}
} // namespace PirateRender
