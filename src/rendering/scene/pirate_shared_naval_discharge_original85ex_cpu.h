#pragma once
// Full original helper, only existing graphics tail supplied by backend.
namespace PirateSharedNavalDischargeOriginal85exCpu
{
template<class Backend>
typename Backend::Result CreateNavalCannonDischargeRenderMeshCpu(Backend& backend,CpuMesh mesh)
{
    auto prepared=PirateRender::PrepareRenderMeshCpu(std::move(mesh));
    PirateRender::NavalCannonDischargeGeometryStorageCpu()=
        PirateRender::CaptureNavalCannonDischargeGeometryCpu(prepared);
    return backend.CreateRenderMesh(std::move(prepared.mesh));
}
}
