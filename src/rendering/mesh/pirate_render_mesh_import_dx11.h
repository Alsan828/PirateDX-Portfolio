#pragma once

#include "pirate_render_mesh_resources_dx11.h"

// Transitional adapter; only this layer knows RenderMesh and the legacy
// renderer/index-selection globals. Resource allocation and the table do not.
namespace PirateRenderDX11
{
inline PirateRender::MeshHandle RetainMesh(const RenderMesh& mesh)
{
    // Authored/GWALK meshes retain their original material and IA audit path.
    if (mesh.authoredSurface || mesh.goldenwakeStaticZeroSailFlags ||
        !mesh.vertexBuffer || !mesh.indexBuffer)
    {
        mesh.renderMeshLease.reset();
        return {};
    }
    const auto binding = ResolveMeshIndexBinding(mesh);
    if (mesh.renderMeshLease)
    {
        const auto* resource = mesh.renderMeshLease->table->Resolve(mesh.renderMeshLease->handle);
        if (resource && resource->vertices.Get() == mesh.vertexBuffer.Get() &&
            resource->indices.Get() == binding.buffer && resource->indexFormat == binding.format &&
            resource->device.Get() == g_renderer.device.Get())
            return mesh.renderMeshLease->handle;
    }

    MeshResource resource;
    resource.vertices = mesh.vertexBuffer;
    resource.indices = binding.buffer;
    resource.indexFormat = binding.format;
    resource.vertices->GetDevice(&resource.device);
    ComPtr<ID3D11Device> indexDevice;
    resource.indices->GetDevice(&indexDevice);
    if (resource.device.Get() != g_renderer.device.Get() || indexDevice.Get() != resource.device.Get())
        throw std::runtime_error("Mesh belongs to a different DX11 device.");
    if (binding.format != DXGI_FORMAT_R16_UINT && binding.format != DXGI_FORMAT_R32_UINT)
        throw std::runtime_error("Mesh has an unsupported index format.");
    D3D11_BUFFER_DESC desc{};
    resource.indices->GetDesc(&desc);
    resource.indexCapacity = desc.ByteWidth / (binding.format == DXGI_FORMAT_R16_UINT ? 2u : 4u);

    // Replacing one legacy copy leaves the other copies' leases alive.
    mesh.renderMeshLease = OwnMesh(std::move(resource), false);
    return mesh.renderMeshLease->handle;
}
}
