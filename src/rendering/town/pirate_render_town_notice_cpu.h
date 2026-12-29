#pragma once

// Complete original TownNotices inputs, not the 23-part main-eye GW03 plan.
// CPU retention does not certify GPU buffers, streaming-phase equivalence or
// a complete WorldMap/CSM list. Ink's SRGB mip chain remains a backend duty.
#include "rendering/mesh/pirate_render_authored_packet_identity.h"
#include "rendering/mesh/pirate_render_mesh_cpu_bounds.h"
#include "rendering/scene/pirate_render_original_object_scalars_cpu.h"
#include "pirate_render_goldenwake_notice_state.h"
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>

namespace PirateRender
{
inline constexpr std::size_t kTownNoticeSlotsCpu=8;
// This owns the whole post-batch tavern, not only the notice-paper subset.
// Current GW03 has >99 MiB of vertex/basis/R32 payload before capacities,
// optional R16 copies, descriptors and paths. Keep a finite complete-source
// budget without dropping model parts or weakening per-allocation accounting.
inline constexpr std::size_t kTownNoticeModelBytesCpu=256u*1024u*1024u;
struct TownNoticeAnchorCpu { DirectX::XMFLOAT3 center,right,up; float width=0,height=0; };
struct TownNoticeCopyCpu { std::wstring title,objective,destination,reward,status; };
struct TownNoticeRgbaCpu
{
    static constexpr unsigned size=512,mipLevels=10;
    std::vector<std::uint8_t> pixels;
    // Same SRGB texture/full chain as DX11 GenerateMips, not a mipless PTEX.
    bool requiresSrgbMipGeneration=true;
};
inline int TownNoticePartIndexCpu(const std::string& name)
{
    if(name.rfind("notice_paper_",0)!=0 ||
        (name.find("_sheet")==std::string::npos && name.find("_seal")==std::string::npos))return -1;
    int row=-1,column=-1;
    if(sscanf_s(name.c_str(),"notice_paper_%d_%d",&row,&column)!=2 ||
        row<0 || row>1 || column<0 || column>3)return -1;
    return (1-row)*4+3-column;
}
inline bool TownNoticePartWorldCpu(const GoldenwakeNoticeFrameState& state,int slot,
    const DirectX::XMMATRIX& building,DirectX::XMMATRIX& result)
{
    result=building;
    if(slot<0 || slot==7)return true;
    if(slot>7 || !state.captured || state.takingSlot < -1 || state.takingSlot>7 ||
        state.selectedSlot<0 || state.selectedSlot>7 || !std::isfinite(state.gameTimeSeconds) ||
        !std::isfinite(state.takingStartedSeconds))throw std::runtime_error("Invalid original notice motion.");
    if(!state.available[std::size_t(slot)]) {
        const float t=(state.gameTimeSeconds-state.takingStartedSeconds)/.65f;
        if(state.takingSlot!=slot || t>=1)return false;
        const float ease=std::clamp(t,0.0f,1.0f);
        result=DirectX::XMMatrixTranslation(-ease*.80f,-ease*ease*.85f,0)*building;
    } else if(state.noticeVisualLabView && state.selectedSlot==slot)
        result=DirectX::XMMatrixTranslation(-.018f,0,0)*building;
    return true;
}
enum class TownNoticePhaseCpu : std::uint8_t { Inactive,World,Temporary,TemporaryExit };
inline TownNoticePhaseCpu ResolveTownNoticePhaseCpu(bool worldInstance,bool enabled,bool islandWalk,
    bool matchingWorld,bool matchingIsland) noexcept
{
    if(worldInstance)return enabled?TownNoticePhaseCpu::World:TownNoticePhaseCpu::Inactive;
    if(!enabled)return TownNoticePhaseCpu::Inactive;
    return islandWalk && matchingWorld && matchingIsland?TownNoticePhaseCpu::Temporary:TownNoticePhaseCpu::TemporaryExit;
}
struct TownNoticeModelPartCpu
{
    AuthoredStaticPartPacket packet;
    // packet.ownedIndices retains the actual selected R32 values, including
    // optional exact corner aliases; packedIndices is the actual R16 upload.
    std::vector<std::uint16_t> packedIndices;
    RenderMeshLocalBoundsCpu bounds{};
    std::array<float,4> emission{};
    bool use16=false;
};
inline TownNoticeModelPartCpu BuildTownNoticeModelPartCpu(AuthoredStaticPartPacket packet,
    const std::vector<std::uint32_t>& selectedIndices,const std::array<float,4>& emission,
    bool use16,const std::vector<std::uint16_t>& packedIndices)
{
    TownNoticeModelPartCpu result;
    packet.ownedIndices=selectedIndices;packet.sourceIndices=nullptr;packet.sourceIndexCount=0;
    result.use16=use16;result.packedIndices=packedIndices;result.emission=emission;
    result.bounds.center={(packet.boundsMin[0]+packet.boundsMax[0])*.5f,
        (packet.boundsMin[1]+packet.boundsMax[1])*.5f,(packet.boundsMin[2]+packet.boundsMax[2])*.5f};
    result.bounds.minY=packet.boundsMin[1];result.bounds.maxY=packet.boundsMax[1];
    float radiusSq=0;
    for(const auto& vertex:packet.vertices) {
        const float x=vertex.position.x-result.bounds.center.x,y=vertex.position.y-result.bounds.center.y,
            z=vertex.position.z-result.bounds.center.z;
        radiusSq=std::max(radiusSq,x*x+y*y+z*z);
    }
    result.bounds.radius=std::sqrt(radiusSq);result.packet=std::move(packet);return result;
}
struct TownNoticeModelCpu
{
    std::filesystem::path modelPath;
    std::uint64_t sourceSignature=0,verifiedHomeportSignature=0,openingSignature=0,performanceSignature=0,contentHash=0;
    int batchProfile=3;
    bool batchEnabled=false,indexReuseEnabled=false,fromDx11Upload=false;
    std::vector<TownNoticeModelPartCpu> parts;
};
namespace TownNoticeDetailCpu
{
struct Hash
{
    std::uint64_t value=14695981039346656037ull;
    void Bytes(const void* data,std::size_t size) {
        const auto* bytes=static_cast<const unsigned char*>(data);
        for(std::size_t i=0;i<size;++i){value^=bytes[i];value*=1099511628211ull;}
    }
    template<class T> void Add(const T& number){Bytes(&number,sizeof(number));}
    void String(const std::string& text){Add(text.size());Bytes(text.data(),text.size());}
    void Text(const std::wstring& text){Add(text.size());Bytes(text.data(),text.size()*sizeof(wchar_t));}
    void Float(float number){if(!std::isfinite(number))throw std::runtime_error("Nonfinite notice source.");Add(number);}
    void Bounds(const RenderMeshLocalBoundsCpu& bounds) {
        Float(bounds.center.x);Float(bounds.center.y);Float(bounds.center.z);
        Float(bounds.minY);Float(bounds.maxY);Float(bounds.radius);
        if(bounds.radius<0)throw std::runtime_error("Negative notice sphere.");
    }
};
inline void Spend(std::size_t& remaining,std::size_t count,std::size_t stride) {
    if(count>remaining/stride)throw std::runtime_error("Complete notice source exceeds its CPU payload budget.");
    remaining-=count*stride;
}
}
inline std::uint64_t TownNoticeModelSignatureCpu(const TownNoticeModelCpu& source)
{
    if(source.modelPath.empty() || source.modelPath.extension()!=L".ptown" || !source.sourceSignature ||
        source.parts.empty() || source.parts.size()>16384 || source.batchProfile<0 || source.batchProfile>5)
        throw std::runtime_error("Incomplete original notice model.");
    TownNoticeDetailCpu::Hash hash;hash.String(source.modelPath.u8string());hash.Add(source.sourceSignature);
    hash.Add(source.verifiedHomeportSignature);hash.Add(source.openingSignature);hash.Add(source.performanceSignature);
    hash.Add(source.batchProfile);hash.Add(source.batchEnabled);hash.Add(source.indexReuseEnabled);hash.Add(source.fromDx11Upload);
    hash.Add(source.parts.size());std::size_t remaining=kTownNoticeModelBytesCpu;
    TownNoticeDetailCpu::Spend(remaining,source.parts.capacity(),sizeof(TownNoticeModelPartCpu));
    for(const auto& part:source.parts) {
        const auto& packet=part.packet;
        if(packet.vertices.empty() || packet.vertices.size()!=packet.basis.size() || packet.sourceIndices ||
            packet.sourceIndexCount || packet.ownedIndices.empty() || packet.ownedIndices.size()%3 ||
            (part.use16?part.packedIndices.size()!=packet.ownedIndices.size():!part.packedIndices.empty()))
            throw std::runtime_error("Original notice upload streams are incomplete.");
        for(std::size_t i=0;i<packet.ownedIndices.size();++i)
            if(packet.ownedIndices[i]>=packet.vertices.size() || (part.use16 && part.packedIndices[i]!=packet.ownedIndices[i]))
                throw std::runtime_error("Original notice selected index differs.");
        TownNoticeDetailCpu::Spend(remaining,packet.vertices.capacity(),sizeof(MeshVertex));
        TownNoticeDetailCpu::Spend(remaining,packet.basis.capacity(),sizeof(AuthoredBasis));
        TownNoticeDetailCpu::Spend(remaining,packet.ownedIndices.capacity(),sizeof(std::uint32_t));
        TownNoticeDetailCpu::Spend(remaining,part.packedIndices.capacity(),sizeof(std::uint16_t));
        TownNoticeDetailCpu::Spend(remaining,packet.sourcePartName.capacity(),1);
        TownNoticeDetailCpu::Spend(remaining,packet.sourceMaterialName.capacity(),1);
        for(const auto& path:packet.texturePaths) {
            TownNoticeDetailCpu::Spend(remaining,path.native().capacity(),sizeof(std::filesystem::path::value_type));
            hash.String(path.u8string());
        }
        hash.Add(AuthoredPacketGeometryFnv64(packet));hash.Add(AuthoredPacketMaterialFnv64(packet));
        for(std::size_t i=0;i<packet.vertices.size();++i) {
            const auto& vertex=packet.vertices[i];const auto& basis=packet.basis[i];
            for(float value:{vertex.position.x,vertex.position.y,vertex.position.z,vertex.color.x,vertex.color.y,
                vertex.color.z,vertex.color.w,vertex.uv.x,vertex.uv.y,vertex.flags.x,vertex.flags.y,
                basis.normal.x,basis.normal.y,basis.normal.z,basis.tangent.x,basis.tangent.y,basis.tangent.z,basis.tangent.w})
                if(!std::isfinite(value))throw std::runtime_error("Original notice stream is nonfinite.");
        }
        hash.Bytes(packet.basis.data(),packet.basis.size()*sizeof(AuthoredBasis));
        hash.String(packet.sourcePartName);hash.String(packet.sourceMaterialName);hash.Add(packet.materialIndex);
        for(float value:packet.boundsMin)hash.Float(value);for(float value:packet.boundsMax)hash.Float(value);
        hash.Bounds(part.bounds);for(float value:part.emission)hash.Float(value);hash.Add(part.use16);
        hash.Bytes(part.packedIndices.data(),part.packedIndices.size()*sizeof(std::uint16_t));
    }
    return hash.value?hash.value:1;
}
struct TownNoticeInkMeshCpu
{
    std::vector<MeshVertex> vertices;
    std::vector<std::uint16_t> indices;
    std::array<AuthoredBasis,4> basis{};
    RenderMeshLocalBoundsCpu bounds{};
    std::array<float,4> surface{1,0,0,.18f},emission{0,0,0,1};
};
inline TownNoticeInkMeshCpu BuildTownNoticeInkMeshCpu(const TownNoticeAnchorCpu& anchor)
{
    TownNoticeInkMeshCpu result;
    for(const DirectX::XMFLOAT2 uv:{DirectX::XMFLOAT2{0,0},DirectX::XMFLOAT2{1,0},
        DirectX::XMFLOAT2{1,1},DirectX::XMFLOAT2{0,1}}) {
        const float r=(uv.x-.5f)*anchor.width,u=(.5f-uv.y)*anchor.height;
        result.vertices.push_back({{anchor.center.x-.0015f+anchor.right.x*r+anchor.up.x*u,
            anchor.center.y+anchor.right.y*r+anchor.up.y*u,anchor.center.z+anchor.right.z*r+anchor.up.z*u},
            {1,1,1,1},uv,{0,0}});
    }
    result.indices={0,1,2,0,2,3};
    for(auto& basis:result.basis){basis.normal={-1,0,0};basis.tangent={anchor.right.x,anchor.right.y,anchor.right.z,1};}
    result.bounds=ComputeRenderMeshLocalBoundsCpu(result.vertices);return result;
}
struct TownNoticeInkSourceCpu
{
    std::uint32_t worldSeed=0;
    std::array<int,32> key{}; // Original 2 + six quests * five fields.
    std::uint64_t modelSignature=0,anchorSignature=0,contentHash=0;
    std::array<TownNoticeAnchorCpu,8> anchors{};
    std::array<TownNoticeCopyCpu,8> copies{};
    std::array<TownNoticeInkMeshCpu,8> meshes{};
    std::array<TownNoticeRgbaCpu,8> textures{};
};
inline std::uint64_t TownNoticeInkSignatureCpu(const TownNoticeInkSourceCpu& source)
{
    if(!source.modelSignature || !source.anchorSignature)throw std::runtime_error("Missing notice anchor identity.");
    TownNoticeDetailCpu::Hash hash;hash.Add(source.worldSeed);for(int value:source.key)hash.Add(value);
    hash.Add(source.modelSignature);hash.Add(source.anchorSignature);
    std::size_t remaining=12u*1024u*1024u;
    TownNoticeDetailCpu::Spend(remaining,1,sizeof(TownNoticeInkSourceCpu));
    for(std::size_t i=0;i<8;++i) {
        const auto& anchor=source.anchors[i];const auto& copy=source.copies[i];const auto& mesh=source.meshes[i];
        const auto& texture=source.textures[i];
        for(float value:{anchor.center.x,anchor.center.y,anchor.center.z,anchor.right.x,anchor.right.y,anchor.right.z,
            anchor.up.x,anchor.up.y,anchor.up.z,anchor.width,anchor.height})hash.Float(value);
        if(anchor.width<=0 || anchor.height<=0 || mesh.vertices.size()!=4 || mesh.indices!=std::vector<std::uint16_t>{0,1,2,0,2,3} ||
            texture.pixels.size()!=512u*512u*4u || !texture.requiresSrgbMipGeneration ||
            mesh.surface!=std::array<float,4>{1,0,0,.18f} || mesh.emission!=std::array<float,4>{0,0,0,1})
            throw std::runtime_error("Incomplete original notice ink.");
        for(const auto* text:{&copy.title,&copy.objective,&copy.destination,&copy.reward,&copy.status}) {
            TownNoticeDetailCpu::Spend(remaining,text->capacity(),sizeof(wchar_t));hash.Text(*text);
        }
        TownNoticeDetailCpu::Spend(remaining,mesh.vertices.capacity(),sizeof(MeshVertex));
        TownNoticeDetailCpu::Spend(remaining,mesh.indices.capacity(),sizeof(std::uint16_t));
        TownNoticeDetailCpu::Spend(remaining,texture.pixels.capacity(),1);
        hash.Bytes(mesh.vertices.data(),mesh.vertices.size()*sizeof(MeshVertex));
        for(const auto& vertex:mesh.vertices)
            for(float value:{vertex.position.x,vertex.position.y,vertex.position.z})
                if(!std::isfinite(value))throw std::runtime_error("Original ink vertex is nonfinite.");
        hash.Bytes(mesh.basis.data(),sizeof(mesh.basis));hash.Bounds(mesh.bounds);
        hash.Bytes(texture.pixels.data(),texture.pixels.size());hash.Add(texture.requiresSrgbMipGeneration);
    }
    return hash.value?hash.value:1;
}
struct TownNoticeMeshFactsCpu46 { bool authored=false,thinGlass=false; };
inline OriginalObjectMaterializationCpu41 MakeTownNoticeOriginalObjectCpu46(
    const DirectX::XMMATRIX& world,TownNoticeMeshFactsCpu46 mesh)
{
    // Both real original producers create a fresh Object, set its real mesh,
    // and call SetObjectWorldOverride. Canonical declarations are that Object's
    // actual fields, not a fabricated DX11 mesh/read of guessed defaults.
    OriginalObjectScalarsCpu42 scalar;
    DirectX::XMStoreFloat4x4(&scalar.worldOverride,world);scalar.useWorldOverride=true;
    DirectX::XMStoreFloat3(&scalar.position,DirectX::XMVector3TransformCoord(DirectX::XMVectorZero(),world));
    return CaptureOriginalObjectMaterializationFromScalarsCpu42(scalar,mesh.authored,mesh.thinGlass);
}
template<class Parts,class Slot,class Facts,class Emit>
inline void EmitTownNoticePartOriginalObjectsCpu46(const Parts& parents,
    const GoldenwakeNoticeFrameState& motion,const DirectX::XMMATRIX& building,
    bool noticeOnly,Slot&& slotFor,Facts&& facts,Emit&& emit)
{
    std::size_t ordinal=0;
    for(const auto& parent:parents) {
        const auto sourceOrdinal=ordinal++;const int slot=slotFor(sourceOrdinal,parent);
        if(noticeOnly && slot<0)continue;
        DirectX::XMMATRIX world;
        if(!TownNoticePartWorldCpu(motion,slot,building,world))continue;
        const auto full=MakeTownNoticeOriginalObjectCpu46(world,facts(parent));
        emit(sourceOrdinal,parent,slot,full);
    }
}
struct TownNoticeOriginalCpu
{
    enum class Kind : std::uint8_t { Model,Ink } kind=Kind::Model;
    std::size_t sourceOrdinal=0;
    int slot=-1;
    DirectX::XMFLOAT4X4 world{};
    RenderMeshLocalBoundsCpu bounds{};
    bool emissive=false,thinGlass=false;
    OriginalObjectMaterializationCpu41 materialization46;
};
struct TownNoticeFrameCpu
{
    std::uint32_t worldSeed=0,previewWorldSeed=0;
    std::uint64_t characterSceneEpoch=0,renderOwnerSerial=0;
    float simulationTimeSeconds=0,gameClockSeconds=0,scale=0,yaw=0;
    std::array<float,3> position{};
    int activeIslandIndex=-1,previewIslandIndex=-1;
    bool worldInstance=false,enabled=false,islandWalk=false,captured=false;
    // Native currently has separate streaming/interaction activation. The
    // complete scene assembler must prove that earlier phase before certifying
    // this source as the complete original TownNotices CSM subgroup.
    bool completeOriginalRebuildStageVerified=false;
    GoldenwakeNoticeFrameState motion{};
    TownNoticePhaseCpu phase=TownNoticePhaseCpu::Inactive;
    std::shared_ptr<const TownNoticeModelCpu> model;
    std::shared_ptr<const TownNoticeInkSourceCpu> ink;
    std::vector<TownNoticeOriginalCpu> originals;
};
inline std::vector<TownNoticeOriginalCpu> BuildTownNoticeOriginalsCpu(const TownNoticeFrameCpu& source)
{
    std::vector<TownNoticeOriginalCpu> result;
    const auto phase=ResolveTownNoticePhaseCpu(source.worldInstance,source.enabled,source.islandWalk,
        source.worldSeed==source.previewWorldSeed,source.activeIslandIndex==source.previewIslandIndex);
    if(phase!=source.phase)throw std::runtime_error("Notice phase differs from its actual gate.");
    if(phase==TownNoticePhaseCpu::Inactive || phase==TownNoticePhaseCpu::TemporaryExit)return result;
    if(!source.model || !source.model->contentHash || !source.ink || !source.ink->contentHash ||
        source.ink->worldSeed!=source.worldSeed || source.ink->modelSignature!=source.model->sourceSignature ||
        !source.motion.captured || source.motion.gameTimeSeconds!=source.simulationTimeSeconds || source.scale<=0)
        throw std::runtime_error("Active notice phase lacks complete original model/ink sources.");
    const auto& p=source.position;
    const auto building=DirectX::XMMatrixScaling(source.scale,source.scale,source.scale)*
        DirectX::XMMatrixRotationY(source.yaw)*DirectX::XMMatrixTranslation(p[0],p[1],p[2]);
    const auto append=[&](TownNoticeOriginalCpu::Kind kind,std::size_t ordinal,int slot,
        const RenderMeshLocalBoundsCpu& bounds,bool emissive,const OriginalObjectMaterializationCpu41& full) {
        TownNoticeOriginalCpu entry;entry.kind=kind;entry.sourceOrdinal=ordinal;entry.slot=slot;
        DirectX::XMStoreFloat4x4(&entry.world,OriginalObjectWorldCpu41(full));
        entry.bounds=bounds;entry.emissive=emissive;entry.thinGlass=full.thinGlass;entry.materialization46=full;
        result.push_back(std::move(entry));
    };
    EmitTownNoticePartOriginalObjectsCpu46(source.model->parts,source.motion,building,phase==TownNoticePhaseCpu::World,
        [](std::size_t,const TownNoticeModelPartCpu& part){return TownNoticePartIndexCpu(part.packet.sourcePartName);},
        [](const TownNoticeModelPartCpu& part){return TownNoticeMeshFactsCpu46{true,part.packet.thinGlass};},
        [&](std::size_t i,const TownNoticeModelPartCpu& part,int slot,const OriginalObjectMaterializationCpu41& full) {
            append(TownNoticeOriginalCpu::Kind::Model,i,slot,part.bounds,part.emission[3]>.5f,full);
        });
    EmitTownNoticePartOriginalObjectsCpu46(source.ink->meshes,source.motion,building,false,
        [](std::size_t i,const TownNoticeInkMeshCpu&){return int(i);},
        [](const TownNoticeInkMeshCpu&){return TownNoticeMeshFactsCpu46{true,false};},
        [&](std::size_t i,const TownNoticeInkMeshCpu& ink,int slot,const OriginalObjectMaterializationCpu41& full) {
            append(TownNoticeOriginalCpu::Kind::Ink,i,slot,ink.bounds,true,full);
        });
    return result;
}
inline std::uint64_t TownNoticeFrameSignatureCpu(const TownNoticeFrameCpu& source)
{
    if(!source.captured || !source.renderOwnerSerial || source.completeOriginalRebuildStageVerified ||
        source.originals.size()>16392)throw std::runtime_error("Notice CPU source cannot certify a complete scene stage.");
    TownNoticeDetailCpu::Hash hash;hash.Add(source.worldSeed);hash.Add(source.previewWorldSeed);
    hash.Add(source.characterSceneEpoch);hash.Add(source.renderOwnerSerial);
    hash.Float(source.simulationTimeSeconds);hash.Float(source.gameClockSeconds);hash.Float(source.scale);hash.Float(source.yaw);
    for(float value:source.position)hash.Float(value);
    hash.Add(source.activeIslandIndex);hash.Add(source.previewIslandIndex);hash.Add(source.worldInstance);
    hash.Add(source.enabled);hash.Add(source.islandWalk);hash.Add(source.phase);hash.Add(source.completeOriginalRebuildStageVerified);
    hash.Add(source.model?source.model->contentHash:0ull);hash.Add(source.ink?source.ink->contentHash:0ull);
    hash.Add(source.motion.captured);for(bool available:source.motion.available)hash.Add(available);
    hash.Float(source.motion.gameTimeSeconds);hash.Add(source.motion.takingSlot);hash.Float(source.motion.takingStartedSeconds);
    hash.Add(source.motion.noticeVisualLabView);hash.Add(source.motion.selectedSlot);hash.Add(source.originals.size());
    const auto expected=BuildTownNoticeOriginalsCpu(source);
    if(expected.size()!=source.originals.size())throw std::runtime_error("Original notice order is incomplete.");
    for(std::size_t i=0;i<source.originals.size();++i) {
        const auto& entry=source.originals[i];const auto& compare=expected[i];
        if(entry.kind!=compare.kind || entry.sourceOrdinal!=compare.sourceOrdinal || entry.slot!=compare.slot ||
            std::memcmp(&entry.world,&compare.world,sizeof(entry.world)) ||
            std::memcmp(&entry.bounds,&compare.bounds,sizeof(entry.bounds)) || entry.emissive!=compare.emissive || entry.thinGlass!=compare.thinGlass ||
            !SameOriginalObjectMaterializationCpu41(entry.materialization46,compare.materialization46))
            throw std::runtime_error("Original notice placement/sphere/filter differs.");
        hash.Add(entry.kind);hash.Add(entry.sourceOrdinal);hash.Add(entry.slot);
        for(const auto& row:entry.world.m)for(float value:row)hash.Float(value);
        hash.Bounds(entry.bounds);hash.Add(entry.emissive);hash.Add(entry.thinGlass);
        VisitOriginalObjectMaterializationCpu41(entry.materialization46,[&](const auto& value){hash.Add(value);});
    }
    return hash.value?hash.value:1;
}
} // namespace PirateRender
