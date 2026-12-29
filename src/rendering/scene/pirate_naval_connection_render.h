#pragma once

#include "pirate_render_worldmap_naval_connection_cpu.h"

RenderMesh g_navalGangwayPlankMesh;
bool g_navalGangwayMeshReady=false;

CpuMesh MakeNavalGangwayPlankMeshCpu()
{
    CpuMesh plank;
    AddBox(plank,{0.0f,-0.045f,0.0f},{0.5f,0.045f,0.5f},Color(0.38f,0.23f,0.11f),1.0f,false,false,false);
    plank.collisionBoxes.clear();
    return plank;
}
std::shared_ptr<const PirateRender::SceneHumanPartGeometryCpu> ResolveNavalConnectionGeometryCpu(
    PirateRender::WorldNavalConnectionMeshCpu kind)
{
    if(kind==PirateRender::WorldNavalConnectionMeshCpu::Line)
        return ResolveFootActorPrimitiveGeometryCpu(PirateRender::WorldFootActorPrimitiveKindCpu::GrappleLine)->mesh;
    if(kind!=PirateRender::WorldNavalConnectionMeshCpu::Plank)
        throw std::runtime_error("Naval connection selected an unknown original mesh.");
    auto& source=PirateRender::WorldNavalConnectionPlankGeometryStorageCpu();
    if(!source) {
        if(g_renderer.device)throw std::runtime_error("Naval plank lost its retained DX11 upload source.");
        source=PirateRender::CaptureSceneHumanPartGeometryCpu(PirateRender::PrepareRenderMeshCpu(MakeNavalGangwayPlankMeshCpu()));
    }
    return source;
}
PirateRender::WorldNavalConnectionInputCpu CaptureNavalConnectionInputCpu(bool worldShipBattleGate)
{
    PirateRender::WorldNavalConnectionInputCpu input;
    input.worldShipBattleGate=worldShipBattleGate;
    input.phase=g_navalConnection.phase;input.enemySlot=g_navalConnection.enemy;
    input.side=g_navalConnection.side;input.progress=g_navalConnection.progress;
    input.targetValid=worldShipBattleGate && NavalConnectionTargetValid();
    if(PirateRender::WorldNavalConnectionEmitsCpu(input)) {
        NavalConnectionEnds(input.start,input.end);
        input.width=NavalConnectionWidth();
    }
    return input;
}
std::shared_ptr<const PirateRender::WorldNavalConnectionFrameCpu> CaptureWorldNavalConnectionFrameCpu(
    float timeSeconds,std::uint64_t renderOwnerSerial)
{
    if(g_game.flow!=GameFlow::Playing || g_game.scene!=SceneKind::WorldMap)
        throw std::runtime_error("Native naval connection capture requires the actual WorldMap.");
    auto frame=std::make_shared<PirateRender::WorldNavalConnectionFrameCpu>();
    frame->captured=true;frame->worldSeed=g_game.worldSeed;frame->characterSceneEpoch=g_polygonCharacterSceneEpoch;
    frame->simulationTimeSeconds=timeSeconds;frame->gameClockSeconds=GameClockSeconds();frame->renderOwnerSerial=renderOwnerSerial;
    frame->input=CaptureNavalConnectionInputCpu(IsShipBattleActive());
    PirateRender::EmitWorldNavalConnectionOriginalObjectsCpu50(frame->input,[&](auto kind,const auto& placement,const auto& full) {
        if(frame->originals.size()>=PirateRender::kWorldNavalConnectionFrameBytesCpu/sizeof(PirateRender::WorldNavalConnectionOriginalCpu))
            throw std::runtime_error("Naval connection complete original payload exceeds its bound.");
        std::shared_ptr<const PirateRender::SceneHumanPartGeometryCpu> geometry;
        if(kind==PirateRender::WorldNavalConnectionMeshCpu::Line) {
            if(!frame->lineGeometry)frame->lineGeometry=ResolveFootActorPrimitiveGeometryCpu(PirateRender::WorldFootActorPrimitiveKindCpu::GrappleLine);
            geometry=frame->lineGeometry->mesh;
        } else {
            if(!frame->plankGeometry)frame->plankGeometry=ResolveNavalConnectionGeometryCpu(kind);
            geometry=frame->plankGeometry;
        }
        frame->originals.push_back({frame->originals.size(),kind,placement,std::move(geometry),full});
    });
    PirateRender::WorldNavalConnectionFrameSignatureCpu(*frame);
    return frame;
}

void AddNavalConnectionObjects()
{
    if (!NavalConnectionTargetValid() || g_navalConnection.phase<NavalConnectionPhase::Lines) return;
    if (!g_navalGangwayMeshReady)
    {
        auto plank=PirateRender::PrepareRenderMeshCpu(MakeNavalGangwayPlankMeshCpu());
        PirateRender::WorldNavalConnectionPlankGeometryStorageCpu()=PirateRender::CaptureSceneHumanPartGeometryCpu(plank);
        g_navalGangwayPlankMesh=CreateRenderMesh(std::move(plank.mesh));
        g_navalGangwayMeshReady=true;
    }
    // The original caller gate is retained above. Sharing the CPU recipe does
    // not add a new battle/scene condition to this DX11 helper.
    const auto input=CaptureNavalConnectionInputCpu(true);
    PirateRender::EmitWorldNavalConnectionOriginalObjectsCpu50(input,[](auto kind,const auto&,const auto& full) {
        Object object;
        object.mesh=kind==PirateRender::WorldNavalConnectionMeshCpu::Line?g_grappleLineMesh:g_navalGangwayPlankMesh;
        g_dynamicObjects.push_back(PirateRender::MaterializeOriginalObjectCpu41(object,full));
    });
}
