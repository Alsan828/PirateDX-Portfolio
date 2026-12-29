#pragma once
// Full original helper, only existing graphics tail supplied by backend.
namespace PirateSharedEnemyAttachmentOriginal85exCpu
{
template<class Backend>
typename Backend::Result CreateEnemyShipAttachmentRenderMeshCpu(Backend& backend,PirateRender::EnemyShipAttachmentMeshCpu kind,CpuMesh mesh)
{
    auto prepared=PirateRender::PrepareRenderMeshCpu(std::move(mesh));
    PirateRender::StoreEnemyShipAttachmentGeometryCpu(kind,prepared);
    return backend.CreateRenderMesh(std::move(prepared.mesh));
}
}
