#pragma once
// Full original helper, only existing graphics tail supplied by backend.
namespace PirateSharedSceneDirectMeshOriginal85exCpu
{
template<class Backend>
typename Backend::Result CreateWorldProjectileRenderMeshCpu(Backend& backend,PirateRender::WorldProjectileMeshCpu kind, CpuMesh mesh)
{
    auto prepared = PirateRender::PrepareRenderMeshCpu(std::move(mesh));
    auto source = PirateRender::CaptureWorldProjectileGeometryCpu(kind, prepared);
    PirateRender::WorldProjectileGeometryStorageCpu().at(static_cast<std::size_t>(kind)) = std::move(source);
    return backend.CreateRenderMesh(std::move(prepared.mesh));
}
template<class Backend>
typename Backend::Result CreateWorldPickupLootRenderMesh(Backend& backend,PirateRender::WorldPickupLootGeometryKeyCpu key,
    CpuMesh mesh)
{
    auto prepared = PirateRender::PrepareRenderMeshCpu(std::move(mesh));
    PirateRender::StoreWorldPickupLootGeometryCpu(key, prepared);
    return backend.CreateRenderMesh(std::move(prepared.mesh));
}
}
