#pragma once

#include "pirate_rain_instanced_shader.h"
#include "diagnostics/performance/pirate_rain_observation.h"
#include "rendering/scene/pirate_world_curvature_shader.h"
#include "rendering/atmosphere/pirate_atmosphere_cut_shader.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <iterator>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

ComPtr<ID3DBlob> CompileShader(const char*, const char*, const char*);

// CPU rain still owns placement, weather, cover tests and depth ordering. This
// pass only transforms the actual source mesh once per GPU instance; it never
// advances weather or reads/writes the ocean, cloud history or saved settings.
namespace PirateRainInstances
{
struct Instance
{
    XMFLOAT4 worldRow0, worldRow1, worldRow2, worldRow3;
    XMFLOAT4 color; // RGB lighting and alpha multiplier (may exceed one).
};
inline constexpr UINT Capacity = 34560;
static_assert(sizeof(Instance) == 80 && offsetof(Instance, color) == 64);
static_assert(std::is_trivially_copyable_v<Instance>);

struct Frame
{
    XMMATRIX view, projection;
    XMFLOAT4 cameraPositionTime, fogColor, fogParams;
    XMFLOAT4 fogSunDirection, fogSunColorIntensity, fogAmbientColor;
    XMFLOAT4 fogNoiseParams, fogShadowParams, fogPhysicalParams;
    XMFLOAT4 grassInteractionParams{};
};
static_assert(sizeof(Frame) == 288);

struct Resources
{
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11VertexShader> vs;
    ComPtr<ID3D11PixelShader> ps;
    ComPtr<ID3D11InputLayout> layout;
    ComPtr<ID3D11Buffer> constants, instances;
    ComPtr<ID3D11RasterizerState> raster;
};
inline Resources resources;

inline void Initialize()
{
    auto* device = g_renderer.device.Get();
    if (!device) return;
    if (resources.device.Get() == device && resources.vs && resources.ps &&
        resources.layout && resources.constants && resources.instances && resources.raster) return;
    // Build everything against the new device before replacing the old owner.
    // Shader compilation/cache lookup is explicit at startup, never in Draw.
    Resources next;
    next.device = g_renderer.device;
    const std::string source = std::string(kWorldCurvatureShader) + kAtmosphereCutShader + kRainInstancedShader;
    const auto vs = CompileShader(source.c_str(), "VSRainInstanced", "vs_5_0");
    const auto ps = CompileShader(source.c_str(), "PSRainInstanced", "ps_5_0");
    ThrowIfFailed(device->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), nullptr, &next.vs),
        "Failed to create rain instance VS.");
    ThrowIfFailed(device->CreatePixelShader(ps->GetBufferPointer(), ps->GetBufferSize(), nullptr, &next.ps),
        "Failed to create rain instance PS.");
    const D3D11_INPUT_ELEMENT_DESC layout[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, static_cast<UINT>(offsetof(Vertex, position)), D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, static_cast<UINT>(offsetof(Vertex, color)), D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"WORLD", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 0, D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"WORLD", 1, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 16, D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"WORLD", 2, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 32, D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"WORLD", 3, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 48, D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"COLOR", 1, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 64, D3D11_INPUT_PER_INSTANCE_DATA, 1}};
    ThrowIfFailed(device->CreateInputLayout(layout, static_cast<UINT>(std::size(layout)),
        vs->GetBufferPointer(), vs->GetBufferSize(), &next.layout), "Failed to create rain instance layout.");
    D3D11_BUFFER_DESC buffer{};
    buffer.ByteWidth = sizeof(Frame);
    buffer.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    ThrowIfFailed(device->CreateBuffer(&buffer, nullptr, &next.constants), "Failed to create rain constants.");
    buffer.ByteWidth = Capacity * sizeof(Instance);
    buffer.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    buffer.Usage = D3D11_USAGE_DYNAMIC;
    buffer.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    ThrowIfFailed(device->CreateBuffer(&buffer, nullptr, &next.instances), "Failed to create rain instance buffer.");
    D3D11_RASTERIZER_DESC raster{};
    raster.FillMode = D3D11_FILL_SOLID;
    raster.CullMode = D3D11_CULL_NONE;
    raster.DepthClipEnable = TRUE;
    ThrowIfFailed(device->CreateRasterizerState(&raster, &next.raster), "Failed to create rain rasterizer.");
    resources = std::move(next);
}

template<class Shader>
struct ShaderBinding
{
    ComPtr<Shader> shader;
    std::array<ComPtr<ID3D11ClassInstance>, 256> classes;
    std::array<ID3D11ClassInstance*, 256> pointers{};
    UINT count = static_cast<UINT>(pointers.size());

    template<class Get>
    void Capture(Get get)
    {
        get(shader.GetAddressOf(), pointers.data(), &count);
        for (UINT i = 0; i < count; ++i) classes[i].Attach(pointers[i]);
    }
    template<class Set>
    void Restore(Set set) const { set(shader.Get(), pointers.data(), count); }
};

// Capture only bindings modified here, including dynamic shader classes. b3
// and b8 are already supplied by the active scene pass and remain untouched.
struct DrawScope
{
    ID3D11DeviceContext* context;
    ShaderBinding<ID3D11VertexShader> vs;
    ShaderBinding<ID3D11PixelShader> ps;
    ShaderBinding<ID3D11HullShader> hs;
    ShaderBinding<ID3D11DomainShader> ds;
    ShaderBinding<ID3D11GeometryShader> gs;
    ComPtr<ID3D11InputLayout> layout;
    std::array<ComPtr<ID3D11Buffer>, 2> vertices;
    std::array<UINT, 2> strides{}, offsets{};
    ComPtr<ID3D11Buffer> indices, vs0, ps0;
    DXGI_FORMAT indexFormat{};
    UINT indexOffset = 0;
    D3D11_PRIMITIVE_TOPOLOGY topology{};
    ComPtr<ID3D11BlendState> blend;
    ComPtr<ID3D11DepthStencilState> depth;
    ComPtr<ID3D11RasterizerState> raster;
    FLOAT blendFactor[4]{};
    UINT sampleMask = 0, stencil = 0;

    explicit DrawScope(ID3D11DeviceContext* c) : context(c)
    {
        vs.Capture([&](auto a, auto b, auto n) { c->VSGetShader(a, b, n); });
        ps.Capture([&](auto a, auto b, auto n) { c->PSGetShader(a, b, n); });
        hs.Capture([&](auto a, auto b, auto n) { c->HSGetShader(a, b, n); });
        ds.Capture([&](auto a, auto b, auto n) { c->DSGetShader(a, b, n); });
        gs.Capture([&](auto a, auto b, auto n) { c->GSGetShader(a, b, n); });
        c->IAGetInputLayout(&layout);
        c->IAGetPrimitiveTopology(&topology);
        ID3D11Buffer* buffers[2]{};
        c->IAGetVertexBuffers(0, 2, buffers, strides.data(), offsets.data());
        for (std::size_t i = 0; i < vertices.size(); ++i) vertices[i].Attach(buffers[i]);
        c->IAGetIndexBuffer(&indices, &indexFormat, &indexOffset);
        c->VSGetConstantBuffers(0, 1, &vs0);
        c->PSGetConstantBuffers(0, 1, &ps0);
        c->OMGetBlendState(&blend, blendFactor, &sampleMask);
        c->OMGetDepthStencilState(&depth, &stencil);
        c->RSGetState(&raster);
    }
    DrawScope(const DrawScope&) = delete;
    DrawScope& operator=(const DrawScope&) = delete;
    ~DrawScope()
    {
        auto* c = context;
        vs.Restore([&](auto a, auto b, auto n) { c->VSSetShader(a, b, n); });
        ps.Restore([&](auto a, auto b, auto n) { c->PSSetShader(a, b, n); });
        hs.Restore([&](auto a, auto b, auto n) { c->HSSetShader(a, b, n); });
        ds.Restore([&](auto a, auto b, auto n) { c->DSSetShader(a, b, n); });
        gs.Restore([&](auto a, auto b, auto n) { c->GSSetShader(a, b, n); });
        c->IASetInputLayout(layout.Get());
        c->IASetPrimitiveTopology(topology);
        ID3D11Buffer* buffers[2] = {vertices[0].Get(), vertices[1].Get()};
        c->IASetVertexBuffers(0, 2, buffers, strides.data(), offsets.data());
        c->IASetIndexBuffer(indices.Get(), indexFormat, indexOffset);
        auto* cb = vs0.Get(); c->VSSetConstantBuffers(0, 1, &cb);
        cb = ps0.Get(); c->PSSetConstantBuffers(0, 1, &cb);
        c->OMSetBlendState(blend.Get(), blendFactor, sampleMask);
        c->OMSetDepthStencilState(depth.Get(), stencil);
        c->RSSetState(raster.Get());
    }
};

inline void Draw(const RenderMesh& mesh, const std::vector<Instance>& instances,
    const XMMATRIX& view, const XMMATRIX& projection, float timeSeconds)
{
    auto* c = g_renderer.context.Get();
    if (!c || instances.empty() || !mesh.vertexBuffer || !mesh.indexBuffer || !mesh.indexCount ||
        resources.device.Get() != g_renderer.device.Get() || !resources.vs || !resources.ps) return;
    Frame frame{};
    frame.view = XMMatrixTranspose(view);
    frame.projection = XMMatrixTranspose(projection);
    frame.cameraPositionTime = {g_renderCameraPosition.x, g_renderCameraPosition.y, g_renderCameraPosition.z, timeSeconds};
    frame.fogColor = g_renderFogColor; frame.fogParams = g_renderFogParams;
    frame.fogSunDirection = g_renderFogSunDirection; frame.fogSunColorIntensity = g_renderFogSunColorIntensity;
    frame.fogAmbientColor = g_renderFogAmbientColor; frame.fogNoiseParams = g_renderFogNoiseParams;
    frame.fogShadowParams = g_renderFogShadowParams; frame.fogPhysicalParams = g_renderFogPhysicalParams;
    DrawScope restore(c);
    c->UpdateSubresource(resources.constants.Get(), 0, nullptr, &frame, 0, 0);
    auto* cb = resources.constants.Get();
    c->VSSetConstantBuffers(0, 1, &cb); c->PSSetConstantBuffers(0, 1, &cb);
    c->VSSetShader(resources.vs.Get(), nullptr, 0); c->PSSetShader(resources.ps.Get(), nullptr, 0);
    c->HSSetShader(nullptr, nullptr, 0); c->DSSetShader(nullptr, nullptr, 0); c->GSSetShader(nullptr, nullptr, 0);
    c->IASetInputLayout(resources.layout.Get());
    c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ID3D11Buffer* buffers[2] = {mesh.vertexBuffer.Get(), resources.instances.Get()};
    const UINT strides[2] = {sizeof(Vertex), sizeof(Instance)}, offsets[2]{};
    c->IASetVertexBuffers(0, 2, buffers, strides, offsets);
    c->IASetIndexBuffer(mesh.indexBuffer.Get(), mesh.indexFormat, 0);
    c->OMSetBlendState(g_renderer.alphaBlendState.Get(), nullptr, 0xffffffff);
    c->OMSetDepthStencilState(g_renderer.fogDepthState.Get(), 0);
    c->RSSetState(resources.raster.Get());
    bool gpuTiming = false;
    for (std::size_t first = 0; first < instances.size(); first += Capacity)
    {
        const auto count = static_cast<UINT>(std::min<std::size_t>(Capacity, instances.size() - first));
        D3D11_MAPPED_SUBRESOURCE mapped{};
        ThrowIfFailed(c->Map(resources.instances.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped),
            "Failed to upload rain instances.");
        std::memcpy(mapped.pData, instances.data() + first, sizeof(Instance) * count);
        c->Unmap(resources.instances.Get(), 0);
        // Begin after CPU generation, packing and the first upload. Current
        // rain fits one batch; any future extra batches stay in this interval.
        if (first == 0) gpuTiming = PirateRainObservation::BeginGpu(PirateRainObservation::GpuStage::Airborne);
        c->DrawIndexedInstanced(mesh.indexCount, count, 0, 0, 0);
    }
    if (gpuTiming) PirateRainObservation::EndGpu(PirateRainObservation::GpuStage::Airborne);
}
}
