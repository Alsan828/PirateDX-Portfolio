#pragma once

#include "pirate_render_mesh_packet.h"
#include "pirate_render_mesh_import_dx11.h"

// Transitional DX11 bridge, included after the legacy scene declarations.
// The caller owns shaders, topology, targets, viewport, blend/depth/raster state
// and resource lifetime. Submit synchronously; do not retain mesh or packet.
inline void BindMeshPacketDX11(ID3D11Buffer* vb, ID3D11Buffer* ib,
    DXGI_FORMAT indexFormat, const PirateRender::MeshDrawPacket& packet)
{
    ShadowCSM::Bind();
    const UINT stride = sizeof(Vertex);
    const UINT offset = 0;
    g_renderer.context->IASetVertexBuffers(0, 1, &vb, &stride, &offset);
    g_renderer.context->IASetIndexBuffer(ib, indexFormat, 0);

    g_renderer.context->UpdateSubresource(g_renderer.constants.Get(), 0, nullptr, &packet.constants, 0, 0);
    ID3D11ShaderResourceView* resources[] = {
        packet.sceneLit ? g_renderer.shadowDepthSrv.Get() : nullptr,
        nullptr,
        packet.sceneLit ? g_renderer.weatherFieldSrv.Get() : nullptr};
    g_renderer.context->PSSetShaderResources(0, static_cast<UINT>(std::size(resources)), resources);
    ID3D11SamplerState* samplers[] = {
        g_renderer.shadowSampler.Get(),
        g_renderer.linearSampler.Get(),
        g_renderer.weatherFieldSampler.Get()};
    g_renderer.context->PSSetSamplers(0, static_cast<UINT>(std::size(samplers)), samplers);
}

inline void SubmitLegacyMeshPacketDX11(
    const RenderMesh& mesh, const PirateRender::MeshDrawPacket& packet)
{
    const auto indexBinding = ResolveMeshIndexBinding(mesh);
    BindMeshPacketDX11(mesh.vertexBuffer.Get(), indexBinding.buffer, indexBinding.format, packet);
    GoldenwakeIndexBindingAudit::Record(mesh, g_authoredMaterial.reflectionPass ? 1u : 0u);
    // Retain the existing predication scope; replacing this with a raw draw
    // would bypass the late-reflection visibility decision.
    DrawReflectionCandidateIndexed(packet.indexCount, true);
}

inline void SubmitHandleMeshPacketDX11(const PirateRender::MeshDrawPacket& packet)
{
    const auto* resource = PirateRenderDX11::MeshTable()->Resolve(packet.mesh);
    if (!resource || resource->device.Get() != g_renderer.device.Get())
        throw std::runtime_error("Invalid or stale mesh handle.");
    if (packet.indexCount > resource->indexCapacity)
        throw std::runtime_error("Mesh draw exceeds its index buffer.");
    BindMeshPacketDX11(resource->vertices.Get(), resource->indices.Get(), resource->indexFormat, packet);
    // Only non-authored, non-GWALK meshes are imported; their IA audit is a
    // no-op. The reflection predication wrapper remains identical to legacy.
    DrawReflectionCandidateIndexed(packet.indexCount, true);
}
