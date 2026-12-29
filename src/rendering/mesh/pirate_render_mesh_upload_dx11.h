#pragma once

#include "pirate_render_mesh_upload.h"
#include "pirate_render_mesh_resources_dx11.h"

namespace PirateRenderDX11
{
// Keeps DEFAULT usage (including later UpdateSubresource consumers), original
// bytes and initial-data upload. Local COM owners unwind if either allocation
// fails. The diagnostic callback runs only on failure, before the fallback throw.
template<class ReportFailure>
MeshResource UploadDefaultMesh(ID3D11Device* device, const PirateRender::MeshUploadView& input,
    ReportFailure&& reportFailure)
{
    if (!device || !input.vertices || !input.indices ||
        !PirateRender::MeshUploadSizeFits(input.vertexCount, input.indexCount, input.indexFormat))
        throw std::runtime_error("Invalid mesh upload input or buffer byte width.");

    MeshResource resource;
    resource.device = device;
    resource.indexFormat = input.indexFormat == PirateRender::MeshIndexFormat::UInt16
        ? DXGI_FORMAT_R16_UINT : DXGI_FORMAT_R32_UINT;
    resource.indexCapacity = static_cast<UINT>(input.indexCount);
    D3D11_BUFFER_DESC vertexDesc{};
    vertexDesc.ByteWidth = static_cast<UINT>(sizeof(PirateRender::MeshVertex) * input.vertexCount);
    vertexDesc.Usage = D3D11_USAGE_DEFAULT;
    vertexDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    D3D11_SUBRESOURCE_DATA vertexData{};
    vertexData.pSysMem = input.vertices;
    const HRESULT vertexResult = device->CreateBuffer(&vertexDesc, &vertexData, &resource.vertices);
    if (FAILED(vertexResult))
    {
        reportFailure(vertexResult, "vertex", vertexDesc.ByteWidth);
        throw std::runtime_error("Failed to upload mesh vertices.");
    }
    D3D11_BUFFER_DESC indexDesc{};
    indexDesc.ByteWidth = static_cast<UINT>(PirateRender::MeshIndexStride(input.indexFormat) * input.indexCount);
    indexDesc.Usage = D3D11_USAGE_DEFAULT;
    indexDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;
    D3D11_SUBRESOURCE_DATA indexData{};
    indexData.pSysMem = input.indices;
    const HRESULT indexResult = device->CreateBuffer(&indexDesc, &indexData, &resource.indices);
    if (FAILED(indexResult))
    {
        reportFailure(indexResult, "index", indexDesc.ByteWidth);
        throw std::runtime_error("Failed to upload mesh indices.");
    }
    return resource;
}
}
