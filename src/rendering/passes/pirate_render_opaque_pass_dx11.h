#pragma once

#include "pirate_render_opaque_pass.h"
#include "rendering/mesh/pirate_render_mesh_packet.h"
#include "rendering/mesh/pirate_render_mesh_resources_dx11.h"
#include <array>
#include <cmath>
#include <stdexcept>

// Borrowed backend inputs for one synchronous pass. Enclosing scene/light
// scopes own these resources and their contents; do not retain across frames.
// No getters, Object references, g_game or g_renderer reads in the executor.
struct OpaqueMeshBindingsDX11
{
    ID3D11Device* device = nullptr;
    ID3D11DeviceContext* context = nullptr;
    std::shared_ptr<PirateRenderDX11::MeshRegistry> meshes;
    std::array<ID3D11RenderTargetView*, 2> targets{};
    ID3D11DepthStencilView* depth = nullptr;
    ID3D11VertexShader* vs = nullptr;
    ID3D11PixelShader* ps = nullptr;
    ID3D11InputLayout* layout = nullptr;
    ID3D11RasterizerState* raster = nullptr;
    ID3D11DepthStencilState* depthState = nullptr;
    ID3D11Buffer* constants = nullptr;
    std::array<ID3D11ShaderResourceView*, 3> sceneMaps{};
    std::array<ID3D11SamplerState*, 3> sceneSamplers{};
    std::array<ID3D11Buffer*, 3> lightConstants{}; // b5 town, b6 ship, b7 world
    std::array<ID3D11ShaderResourceView*, 3> townMaps{}; // t20..22
    std::array<ID3D11SamplerState*, 2> townSamplers{}; // s5..6
    std::array<ID3D11ShaderResourceView*, 9> worldMaps{}; // t24..32
    ID3D11Buffer* shadowConstants = nullptr; // b11
    ID3D11SamplerState* shadowComparison = nullptr; // s7
    ID3D11Buffer* bakedConstants = nullptr; // b10
    std::array<ID3D11ShaderResourceView*, 4> bakedMaps{}; // t47..50
    ID3D11SamplerState* bakedSampler = nullptr; // s12
};

class OpaqueMeshRunDX11
{
    const OpaqueMeshBindingsDX11 bindings;
    const PirateRender::OpaqueMeshPassDescription description;
    bool active = false;

    void ValidatePass() const
    {
        const auto preserves = [](const PirateRender::OpaqueMeshAttachmentUse& attachment)
        {
            return attachment.load == PirateRender::AttachmentLoadOp::Load &&
                attachment.store == PirateRender::AttachmentStoreOp::Store;
        };
        if (!std::isfinite(description.width) || !std::isfinite(description.height) ||
            description.width <= 0.0f || description.height <= 0.0f ||
            description.sceneColor.format != PirateRender::AttachmentFormat::Rgba16Float ||
            description.stylizedNormalMask.format != PirateRender::AttachmentFormat::Rgba8Unorm ||
            description.sceneDepth.format != PirateRender::AttachmentFormat::D24UnormS8Uint ||
            !preserves(description.sceneColor) || !preserves(description.stylizedNormalMask) ||
            !preserves(description.sceneDepth))
            throw std::runtime_error("Unsupported local opaque mesh pass attachments.");
        if (!bindings.device || !bindings.context || !bindings.meshes ||
            !bindings.targets[0] || !bindings.targets[1] || !bindings.depth)
            throw std::runtime_error("Missing local opaque mesh pass resource.");
    }

    void Begin()
    {
        ValidatePass();
        auto* c = bindings.context;
        c->SetPredication(nullptr, FALSE); // This local-scene pass has no visibility predicate.
        c->OMSetRenderTargets(2, bindings.targets.data(), bindings.depth);
        const D3D11_VIEWPORT viewport{0, 0, description.width, description.height, 0, 1};
        c->RSSetViewports(1, &viewport);
        c->RSSetState(bindings.raster);
        c->OMSetDepthStencilState(bindings.depthState, 0);
        c->OMSetBlendState(nullptr, nullptr, 0xffffffff);
        c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        c->IASetInputLayout(bindings.layout);
        c->VSSetShader(bindings.vs, nullptr, 0);
        c->HSSetShader(nullptr, nullptr, 0);
        c->DSSetShader(nullptr, nullptr, 0);
        c->GSSetShader(nullptr, nullptr, 0);
        c->PSSetShader(bindings.ps, nullptr, 0);
        c->VSSetConstantBuffers(0, 1, &bindings.constants);
        c->PSSetConstantBuffers(0, 1, &bindings.constants);
        c->PSSetShaderResources(0, 3, bindings.sceneMaps.data());
        c->PSSetSamplers(0, 3, bindings.sceneSamplers.data());
        c->PSSetConstantBuffers(5, 3, bindings.lightConstants.data());
        c->PSSetShaderResources(20, 3, bindings.townMaps.data());
        c->PSSetSamplers(5, 2, bindings.townSamplers.data());
        c->PSSetShaderResources(24, 9, bindings.worldMaps.data());
        c->PSSetConstantBuffers(10, 1, &bindings.bakedConstants);
        c->PSSetShaderResources(47, 4, bindings.bakedMaps.data());
        c->PSSetSamplers(12, 1, &bindings.bakedSampler);
        c->PSSetConstantBuffers(11, 1, &bindings.shadowConstants);
        c->PSSetSamplers(7, 1, &bindings.shadowComparison);
        active = true;
    }

public:
    OpaqueMeshRunDX11(OpaqueMeshBindingsDX11 inputs, PirateRender::OpaqueMeshPassDescription pass)
        : bindings(std::move(inputs)), description(pass) {}
    OpaqueMeshRunDX11(const OpaqueMeshRunDX11&) = delete;
    OpaqueMeshRunDX11& operator=(const OpaqueMeshRunDX11&) = delete;

    // A fallback draw can change any pipeline state; never reuse this run's
    // binding cache across it. No draws are queued, reordered or duplicated.
    void Invalidate() noexcept { active = false; }

    void Submit(const PirateRender::MeshDrawPacket& packet)
    {
        if (!bindings.meshes)
            throw std::runtime_error("Missing local opaque mesh registry.");
        const auto* mesh = bindings.meshes->Resolve(packet.mesh);
        if (!mesh || mesh->device.Get() != bindings.device)
            throw std::runtime_error("Invalid static mesh packet resource.");
        if (packet.indexCount > mesh->indexCapacity || !packet.sceneLit)
            throw std::runtime_error("Invalid opaque mesh packet range or lighting mode.");
        if (!active) Begin();
        auto* c = bindings.context;
        const UINT stride = sizeof(Vertex), offset = 0;
        auto* vertices = mesh->vertices.Get();
        c->IASetVertexBuffers(0, 1, &vertices, &stride, &offset);
        c->IASetIndexBuffer(mesh->indices.Get(), mesh->indexFormat, 0);
        c->UpdateSubresource(bindings.constants, 0, nullptr, &packet.constants, 0, 0);
        c->DrawIndexed(packet.indexCount, 0, 0);
    }
};
