#pragma once
#include "rendering/water/pirate_render_water_particle_batch_shader.h"
#include <cmath>

bool StaticMeshBridgeReflectionConsumerActive();

// Only adjacent entries of the original sorted water stream are instanced.
// Every row is the unmodified 656-byte payload built by the scalar path.
namespace WaterParticleBatchDX11
{
static_assert(sizeof(ConstantBuffer) == 656);
static_assert(sizeof(ConstantBuffer) * WaterParticleBatchShader::kCapacity <= 65536);

inline bool Ready()
{
    return g_renderer.waterParticleBatchVs && g_renderer.waterParticleBatchSoftPs &&
        g_renderer.waterParticleBatchRibbonPs && g_renderer.waterParticleBatchConstants;
}

inline void Initialize(const std::string& mesh, const std::string& soft, const std::string& ribbon)
{
    g_renderer.waterParticleBatchVs.Reset();
    g_renderer.waterParticleBatchSoftPs.Reset();
    g_renderer.waterParticleBatchRibbonPs.Reset();
    g_renderer.waterParticleBatchConstants.Reset();
    try
    {
        const auto vs = CompileShader(WaterParticleBatchShader::BuildWaterParticleBatchShader(mesh, true),
            "VSWaterParticleBatch", "vs_5_0");
        const auto softPs = CompileShader(WaterParticleBatchShader::BuildWaterParticleBatchShader(soft, false),
            "PSWaterParticleBatch", "ps_5_0");
        const auto ribbonPs = CompileShader(WaterParticleBatchShader::BuildWaterParticleBatchShader(ribbon, false),
            "PSWaterParticleBatch", "ps_5_0");
        ComPtr<ID3D11VertexShader> vertex;
        ComPtr<ID3D11PixelShader> softPixel, ribbonPixel;
        ComPtr<ID3D11Buffer> constants;
        if (FAILED(g_renderer.device->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), nullptr, &vertex)) ||
            FAILED(g_renderer.device->CreatePixelShader(softPs->GetBufferPointer(), softPs->GetBufferSize(), nullptr, &softPixel)) ||
            FAILED(g_renderer.device->CreatePixelShader(ribbonPs->GetBufferPointer(), ribbonPs->GetBufferSize(), nullptr, &ribbonPixel))) return;
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = sizeof(ConstantBuffer) * WaterParticleBatchShader::kCapacity;
        desc.Usage = D3D11_USAGE_DYNAMIC;
        desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        if (FAILED(g_renderer.device->CreateBuffer(&desc, nullptr, &constants))) return;
        g_renderer.waterParticleBatchVs = vertex;
        g_renderer.waterParticleBatchSoftPs = softPixel;
        g_renderer.waterParticleBatchRibbonPs = ribbonPixel;
        g_renderer.waterParticleBatchConstants = constants;
    }
    catch (const std::exception&)
    {
        OutputDebugStringA("Water particle batch unavailable; original scalar draws retained.\n");
    }
}

inline bool Eligible(const Object& object)
{
    const auto& showcase = PirateGraphics::showcase;
    // New bubble/air-splash materials own different PS/depth contracts.
    // Unknown future tags also retain the exact scalar path.
    const bool ordinarySoft = object.softWaterParticle && !object.waterSpray &&
        std::isfinite(object.softParticleKind) && object.softParticleKind >= 0.0f && object.softParticleKind < 256.0f;
    const bool ordinaryRibbon = object.waterSpray && !object.softWaterParticle;
    return Ready() && !showcase.meshView && !showcase.wireframe && showcase.cullBackFaces &&
        !StaticMeshBridgeReflectionConsumerActive() && !g_authoredMaterial.reflectionPass &&
        !g_townAuthoredBinding.bound && !g_townAuthoredBinding.scoped && !TownPixelCostProbe::requested &&
        (ordinarySoft || ordinaryRibbon) && !IsPostAtmosphereTransparent(object) && !object.mesh.authoredSurface &&
        !object.mesh.townLodIndexBuffer && !object.mesh.goldenwakeStaticZeroSailFlags &&
        !object.foliageSurface && !object.windResponsive &&
        !object.firstPersonViewmodel && !object.renderAfterWeather && !object.explosionTransparent &&
        !object.alphaBlended && !object.additiveBlended && object.stylizedEffectKind <= 0.5f &&
        object.mesh.vertexBuffer && object.mesh.indexCount && ResolveMeshIndexBinding(object.mesh).buffer &&
        PirateGraphicsDX11::AllowObject(object);
}

inline bool Compatible(const Object& first, const Object& next)
{
    if (!Eligible(next) || first.softWaterParticle != next.softWaterParticle ||
        first.mesh.vertexBuffer.Get() != next.mesh.vertexBuffer.Get() ||
        first.mesh.indexCount != next.mesh.indexCount) return false;
    const auto a = ResolveMeshIndexBinding(first.mesh), b = ResolveMeshIndexBinding(next.mesh);
    return a.buffer == b.buffer && a.format == b.format;
}

class PassScope
{
    bool bound = false, softBound = false;
    ComPtr<ID3D11VertexShader> previousVs;
    ComPtr<ID3D11PixelShader> previousPs;
    ComPtr<ID3D11Buffer> previousVsConstants, previousPsConstants;
public:
    ~PassScope() { Restore(); }
    bool Active() const { return bound; }
    void Restore()
    {
        if (!bound) return;
        auto* vsConstants = previousVsConstants.Get();
        auto* psConstants = previousPsConstants.Get();
        g_renderer.context->VSSetConstantBuffers(WaterParticleBatchShader::kConstantBufferSlot, 1, &vsConstants);
        g_renderer.context->PSSetConstantBuffers(WaterParticleBatchShader::kConstantBufferSlot, 1, &psConstants);
        g_renderer.context->VSSetShader(previousVs.Get(), nullptr, 0);
        g_renderer.context->PSSetShader(previousPs.Get(), nullptr, 0);
        previousVs.Reset(); previousPs.Reset();
        previousVsConstants.Reset(); previousPsConstants.Reset();
        bound = false;
    }

    bool Draw(const std::vector<std::pair<float, const Object*>>& ordered, size_t first, size_t count,
        const XMMATRIX& view, const XMMATRIX& projection, const PirateRender::MeshFrameInputs& frame,
        uint64_t* shaderSwitches = nullptr)
    {
        if (count < 2 || count > WaterParticleBatchShader::kCapacity || !Ready()) return false;
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(g_renderer.context->Map(g_renderer.waterParticleBatchConstants.Get(), 0,
            D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return false;
        try
        {
            auto* constants = static_cast<ConstantBuffer*>(mapped.pData);
            for (size_t i = 0; i < count; ++i)
                PrepareMeshObjectDraw(*ordered[first + i].second, view, projection,
                    false, nullptr, &constants[i], &frame);
        }
        catch (...)
        {
            g_renderer.context->Unmap(g_renderer.waterParticleBatchConstants.Get(), 0);
            throw;
        }
        g_renderer.context->Unmap(g_renderer.waterParticleBatchConstants.Get(), 0);
        const Object& object = *ordered[first].second;
        if (!bound)
        {
            g_renderer.context->VSGetShader(&previousVs, nullptr, nullptr);
            g_renderer.context->PSGetShader(&previousPs, nullptr, nullptr);
            g_renderer.context->VSGetConstantBuffers(WaterParticleBatchShader::kConstantBufferSlot, 1, &previousVsConstants);
            g_renderer.context->PSGetConstantBuffers(WaterParticleBatchShader::kConstantBufferSlot, 1, &previousPsConstants);
            auto* buffer = g_renderer.waterParticleBatchConstants.Get();
            g_renderer.context->VSSetConstantBuffers(WaterParticleBatchShader::kConstantBufferSlot, 1, &buffer);
            g_renderer.context->PSSetConstantBuffers(WaterParticleBatchShader::kConstantBufferSlot, 1, &buffer);
            g_renderer.context->VSSetShader(g_renderer.waterParticleBatchVs.Get(), nullptr, 0);
        }
        if (!bound || softBound != object.softWaterParticle)
        {
            if (shaderSwitches) ++*shaderSwitches;
            g_renderer.context->PSSetShader(object.softWaterParticle ? g_renderer.waterParticleBatchSoftPs.Get() :
                g_renderer.waterParticleBatchRibbonPs.Get(), nullptr, 0);
            softBound = object.softWaterParticle;
        }
        bound = true;
        const UINT stride = sizeof(Vertex), offset = 0;
        auto* vertex = object.mesh.vertexBuffer.Get();
        const auto index = ResolveMeshIndexBinding(object.mesh);
        g_renderer.context->IASetVertexBuffers(0, 1, &vertex, &stride, &offset);
        g_renderer.context->IASetIndexBuffer(index.buffer, index.format, 0);
        // Preserve original per-object diagnostics, including showcase counts.
        for (size_t i = 0; i < count; ++i)
        {
            const auto& item = *ordered[first + i].second;
            TownShadowReceiver::DrawScope receiverScope(item);
            RecordTownEarlyDepthDraw(g_authoredMaterial.reflectionPass ? 1u : 0u);
            TownStaticVertex::RecordDraw(item);
            TownCompactVertex::RecordDraw(item.mesh, false);
            TownShadowReceiver::RecordDraw(receiverScope.Active());
            GoldenwakeIndexBindingAudit::Record(item.mesh, g_authoredMaterial.reflectionPass ? 1u : 0u);
            PirateGraphicsDX11::DrawScope showcaseScope(item);
        }
        // Instance order follows the unchanged sorted object order. Each
        // upload starts at row zero; no population truncation or type buckets.
        g_renderer.context->DrawIndexedInstanced(object.mesh.indexCount, static_cast<UINT>(count), 0, 0, 0);
        return true;
    }
};
} // namespace WaterParticleBatchDX11
