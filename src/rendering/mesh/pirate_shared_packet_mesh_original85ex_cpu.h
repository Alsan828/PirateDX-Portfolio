#pragma once
// Full original helper, only existing graphics tail supplied by backend.
namespace PirateSharedPacketMeshOriginal85exCpu
{
template<class Backend>
typename Backend::Result CreatePacketRenderMesh(Backend& backend,CpuMesh cpu)
{
    return backend.CreateRenderMesh(std::move(cpu), true);
}
}
