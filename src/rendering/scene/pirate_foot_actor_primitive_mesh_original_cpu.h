#pragma once
#include "pirate_render_worldmap_foot_actor_primitive_cpu.h"

// Geometry recipes used by the DX11 scene mesh builders.
inline CpuMesh MakeFootActorPrimitiveOriginalMeshCpu(
    PirateRender::WorldFootActorPrimitiveKindCpu kind,const CubeRigModelPose* ownedOriginalRest=nullptr)
{
    using Kind=PirateRender::WorldFootActorPrimitiveKindCpu;
    CpuMesh mesh;
    switch (kind)
    {
    case Kind::Crab: mesh = MakeWorldIslandPreviewMeshCpu(PirateRender::WorldIslandPreviewMeshKindCpu::Crab); break;
    case Kind::Seabird: mesh = MakeWorldIslandPreviewMeshCpu(PirateRender::WorldIslandPreviewMeshKindCpu::Seabird); break;
    case Kind::GrappleLine: mesh = MakeGrappleLineMesh(); break;
    case Kind::TrollBody: mesh = MakeTrollCoreMesh(Color(0.42f,0.33f,0.22f)); break;
    case Kind::TrollArm: mesh = MakeBoxMesh({0.125f,0.31f,0.092f},Color(0.42f,0.33f,0.22f)); break;
    case Kind::TrollLeg: mesh = MakeBoxMesh({0.105f,0.28f,0.100f},Color(0.22f,0.17f,0.12f)); break;
    case Kind::LegacyHumanBody: mesh = ownedOriginalRest
            ? MakeStaticCubeRigCharacterMeshOriginalCpu({1,3,2,1},*ownedOriginalRest)
            : MakeStaticCubeRigCharacterMesh({1,3,2,1}); break;
    case Kind::TrollHeldRock: mesh = MakeExplosionDebrisMesh(Color(0.34f,0.32f,0.29f),0); break;
    default: throw std::runtime_error("FootActor selected primitive recipe is unknown.");
    }
    return mesh;
}
