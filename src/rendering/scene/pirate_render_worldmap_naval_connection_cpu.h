#pragma once

// The original WorldShips -> AddNavalConnectionObjects group only. This
// neither advances the connection/AI nor certifies the later deck actors or
// a complete WorldMap dynamic/CSM roster.
#include "gameplay/naval/pirate_naval_connection_policy.h"
#include "pirate_render_worldmap_foot_actor_primitive_cpu.h"
#include "pirate_render_original_object_scalars_cpu.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <utility>
#include <vector>

namespace PirateRender
{
enum class WorldNavalConnectionMeshCpu : std::uint8_t { Line, Plank, Count };
constexpr std::size_t kWorldNavalConnectionFrameBytesCpu = 4u * 1024u * 1024u;
struct WorldNavalConnectionInputCpu
{
    bool worldShipBattleGate=false,targetValid=false;
    NavalConnectionPhase phase=NavalConnectionPhase::None;
    int enemySlot=-1;
    float side=1,progress=0,width=0;
    DirectX::XMFLOAT3 start{},end{};
};
inline bool WorldNavalConnectionEmitsCpu(const WorldNavalConnectionInputCpu& input) noexcept
{
    return input.worldShipBattleGate && input.targetValid && input.phase>=NavalConnectionPhase::Lines;
}
// Preserve the exact line-side/segment then board order and all original
// arithmetic, including Releasing (not just Deploying/Open) and zero progress.
template<class Emit>
inline void EmitWorldNavalConnectionPlacementsCpu(const WorldNavalConnectionInputCpu& input,Emit&& emit)
{
    if(!WorldNavalConnectionEmitsCpu(input))return;
    const auto& a=input.start;const auto& b=input.end;
    for(float value:{a.x,a.y,a.z,b.x,b.y,b.z,input.width,input.progress})
        if(!std::isfinite(value))throw std::runtime_error("Naval connection original input is nonfinite.");
    if(input.width<=0)throw std::runtime_error("Naval connection original width is invalid.");
    const float dx=b.x-a.x,dy=b.y-a.y,dz=b.z-a.z;
    const float flat=std::max(0.01f,std::sqrt(dx*dx+dz*dz)),length=std::sqrt(flat*flat+dy*dy);
    const float width=input.width;
    const float acrossX=dz/flat,acrossZ=-dx/flat;
    const float lineProgress=input.phase==NavalConnectionPhase::Lines?std::clamp(input.progress,0.0f,1.0f):1.0f;
    for(float side:{-1.0f,1.0f})
    {
        DirectX::XMFLOAT3 start{a.x+acrossX*side*(width*0.5f+0.13f),a.y+0.12f,a.z+acrossZ*side*(width*0.5f+0.13f)};
        DirectX::XMFLOAT3 end{b.x+acrossX*side*(width*0.5f+0.13f),b.y+0.12f,b.z+acrossZ*side*(width*0.5f+0.13f)};
        end={start.x+(end.x-start.x)*lineProgress,start.y+(end.y-start.y)*lineProgress,start.z+(end.z-start.z)*lineProgress};
        for(const auto& placement:BuildWorldFootActorGrapplePlacementsCpu(start,end,-0.07f))
            emit(WorldNavalConnectionMeshCpu::Line,static_cast<const WorldFootActorNonOverrideCpu&>(placement));
    }
    if(input.phase==NavalConnectionPhase::Lines)return;
    const float deployed=input.phase==NavalConnectionPhase::Open?1.0f:std::clamp(input.progress,0.0f,1.0f);
    const float boardEstimate=std::ceil(length/0.24f);
    if(!std::isfinite(boardEstimate) || boardEstimate>=static_cast<float>((std::numeric_limits<int>::max)()))
        throw std::runtime_error("Naval connection original board conversion is invalid.");
    const int boards=std::max(1,static_cast<int>(boardEstimate));
    for(int i=0;i<boards;++i)
    {
        const float t0=static_cast<float>(i)/boards,t1=std::min(deployed,static_cast<float>(i+1)/boards);
        if(t0>=deployed)break;
        const float t=(t0+t1)*0.5f;
        WorldFootActorNonOverrideCpu board;
        board.position={a.x+dx*t,a.y+dy*t,a.z+dz*t};
        board.rotation={-std::atan2(dy,flat),std::atan2(dx,dz),0.0f};
        board.scale={width,1.0f,std::max(0.002f,length*(t1-t0)-0.008f)};
        emit(WorldNavalConnectionMeshCpu::Plank,board);
    }
}
template<class Emit>
inline void EmitWorldNavalConnectionOriginalObjectsCpu50(const WorldNavalConnectionInputCpu& input,Emit&& emit)
{
    EmitWorldNavalConnectionPlacementsCpu(input,[&](auto kind,const auto& placement) {
        const auto full=MakeOriginalFreshOrdinaryObjectCpu43(placement.position,placement.rotation,placement.scale);
        emit(kind,placement,full);
    });
}
inline auto& WorldNavalConnectionPlankGeometryStorageCpu()
{
    static std::shared_ptr<const SceneHumanPartGeometryCpu> source;
    return source;
}
struct WorldNavalConnectionOriginalCpu
{
    std::size_t originalOrdinal=0;
    WorldNavalConnectionMeshCpu kind=WorldNavalConnectionMeshCpu::Line;
    WorldFootActorNonOverrideCpu placement;
    std::shared_ptr<const SceneHumanPartGeometryCpu> geometry;
    OriginalObjectMaterializationCpu41 materialization50;
};
inline WorldFootActorNonOverrideCpu WorldNavalConnectionOriginalPlacementCpu50(const WorldNavalConnectionOriginalCpu& original)
{
    const auto& full=original.materialization50;
    return {full.position,full.rotation,full.scale};
}
struct WorldNavalConnectionFrameCpu
{
    bool captured=false;
    std::uint32_t worldSeed=0;
    std::uint64_t characterSceneEpoch=0,renderOwnerSerial=0;
    float simulationTimeSeconds=0,gameClockSeconds=0;
    WorldNavalConnectionInputCpu input;
    std::shared_ptr<const WorldFootActorPrimitiveGeometryCpu> lineGeometry;
    std::shared_ptr<const SceneHumanPartGeometryCpu> plankGeometry;
    std::vector<WorldNavalConnectionOriginalCpu> originals;
};
inline std::uint64_t WorldNavalConnectionFrameSignatureCpu(const WorldNavalConnectionFrameCpu& frame)
{
    if(!frame.captured)return 0;
    // Epoch zero is a real cold StateOnly value; the captured flag, world and
    // actual Render serial prove existence. Consumers compare the exact epoch.
    if(!frame.worldSeed || !frame.renderOwnerSerial || !std::isfinite(frame.simulationTimeSeconds) ||
        !std::isfinite(frame.gameClockSeconds) || frame.input.phase<NavalConnectionPhase::None ||
        frame.input.phase>NavalConnectionPhase::Releasing ||
        frame.originals.size()>kWorldNavalConnectionFrameBytesCpu/sizeof(WorldNavalConnectionOriginalCpu) ||
        (WorldNavalConnectionEmitsCpu(frame.input) && frame.input.enemySlot<0))
        throw std::runtime_error("Naval connection original frame identity is invalid.");
    std::uint64_t hash=14695981039346656037ull;
    const auto add=[&hash](const auto& value){SceneHumanHashBytesCpu(hash,&value,sizeof(value));};
    const auto add3=[&add](const DirectX::XMFLOAT3& value){add(value.x);add(value.y);add(value.z);};
    add(frame.worldSeed);add(frame.characterSceneEpoch);add(frame.renderOwnerSerial);
    add(frame.simulationTimeSeconds);add(frame.gameClockSeconds);
    const auto& input=frame.input;
    add(input.worldShipBattleGate);add(input.targetValid);add(input.phase);add(input.enemySlot);
    add(input.side);add(input.progress);add(input.width);add3(input.start);add3(input.end);add(frame.originals.size());
    std::size_t ordinal=0;
    bool hasLines=false,hasPlanks=false;
    EmitWorldNavalConnectionOriginalObjectsCpu50(input,[&](WorldNavalConnectionMeshCpu kind,const auto& expected,const auto& full){
        if(ordinal>=frame.originals.size())throw std::runtime_error("Naval connection original list is incomplete.");
        const auto& object=frame.originals[ordinal];
        if(object.originalOrdinal!=ordinal || object.kind!=kind || !object.geometry || !object.geometry->contentHash)
            throw std::runtime_error("Naval connection original mesh or order changed.");
        if(kind==WorldNavalConnectionMeshCpu::Line) {
            if(!frame.lineGeometry || frame.lineGeometry->kind!=WorldFootActorPrimitiveKindCpu::GrappleLine ||
                object.geometry!=frame.lineGeometry->mesh)
                throw std::runtime_error("Naval connection line lost its original GrappleLine producer.");
            hasLines=true;
        } else {
            if(!frame.plankGeometry || frame.plankGeometry!=WorldNavalConnectionPlankGeometryStorageCpu() ||
                object.geometry!=frame.plankGeometry)
                throw std::runtime_error("Naval connection plank lost its actual prepared upload source.");
            hasPlanks=true;
        }
        if(!SameOriginalObjectMaterializationCpu41(object.materialization50,full))
            throw std::runtime_error("Naval connection complete Object fields differ from their actual original emitter.");
        for(const auto& pair:{std::pair{object.placement.position,expected.position},
            std::pair{object.placement.rotation,expected.rotation},std::pair{object.placement.scale,expected.scale}})
            if(pair.first.x!=pair.second.x || pair.first.y!=pair.second.y || pair.first.z!=pair.second.z)
                throw std::runtime_error("Naval connection differs from the original deployment placement.");
        add(ordinal);add(kind);add(object.geometry->contentHash);
        add3(object.placement.position);add3(object.placement.rotation);add3(object.placement.scale);
        VisitOriginalObjectMaterializationCpu41(object.materialization50,add);
        ++ordinal;
    });
    if(ordinal!=frame.originals.size() || bool(frame.lineGeometry)!=hasLines || bool(frame.plankGeometry)!=hasPlanks)
        throw std::runtime_error("Naval connection has extra original Objects or selected meshes.");
    return hash?hash:1;
}
} // namespace PirateRender
