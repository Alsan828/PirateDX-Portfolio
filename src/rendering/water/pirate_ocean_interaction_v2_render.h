#pragma once
#include "rendering/water/pirate_ocean_interaction_v2_controls.h"
#include "rendering/water/pirate_ocean_interaction_v2.h"
#include "rendering/water/pirate_ocean_interaction_v2_material.h"

namespace OceanInteractionRender
{
// Preserve the exact original pixel material. Only the generic and settled
// voyage domain shaders have experimental copies, loaded on first use.
inline std::string baseWater;
inline ComPtr<ID3D11DomainShader> general, nearDomainShader;
inline ComPtr<ID3D11Buffer> domainConstants;
inline void Disable(const char* reason)
{
    OceanInteractionV2Controls::error = reason;
    OceanInteractionV2Controls::enabled = false;
    OceanInteractionV2Controls::pulseRequested = false;
    OceanInteractionV2::Reset();
    OutputDebugStringA(reason);
}
inline ID3D11DomainShader* Resolve(ID3D11DomainShader* original)
{
    const bool specialized = original && original == NearWaterDomainMaterial::shader.Get();
    if (!specialized && original != g_renderer.waterDs.Get())
        throw std::runtime_error("Unhandled experimental water domain shader.");
    auto& shader = specialized ? nearDomainShader : general;
    if (!shader) {
        const auto source = OceanInteractionMaterial::Source(
            specialized ? NearWaterDomainMaterial::Source(baseWater) : baseWater);
#if defined(_DEBUG)
        const auto access = specialized ? ShaderCacheAccess::OptionalOptimized : ShaderCacheAccess::OptionalFast;
#else
        constexpr auto access = ShaderCacheAccess::OptionalOptimized;
#endif
        const auto blob = CompileShader(source.c_str(),"DSMain","ds_5_0",access);
        if (!blob) throw std::runtime_error(specialized ?
            "Missing precompiled Ocean Interaction V2 near DSMain. Rebuild the experimental shader_cache." :
            "Missing precompiled Ocean Interaction V2 general DSMain. Rebuild the experimental shader_cache.");
        ThrowIfFailed(g_renderer.device->CreateDomainShader(blob->GetBufferPointer(),blob->GetBufferSize(),
            nullptr,&shader), "Creating ocean interaction water domain shader");
    }
    return shader.Get();
}

struct DrawBinding
{
    ComPtr<ID3D11Buffer> previousConstants;
    ComPtr<ID3D11ShaderResourceView> previousField;
    bool active = false;
    void Apply(ID3D11DomainShader*& ds)
    {
        if (!OceanInteractionV2::View()) return;
        auto* field = OceanInteractionV2::gpu.display.input.Get();
        ID3D11DomainShader* displaced = nullptr;
        try {
            displaced = Resolve(ds);
            if (!domainConstants) {
                D3D11_BUFFER_DESC desc{};
                desc.ByteWidth = 2 * sizeof(XMFLOAT4);
                desc.Usage = D3D11_USAGE_DEFAULT;
                desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
                ThrowIfFailed(g_renderer.device->CreateBuffer(&desc,nullptr,&domainConstants),
                    "Creating ocean interaction domain constants");
            }
        } catch (const std::exception& error) {
            Disable(error.what());
            return;
        }
        ds = displaced;
        auto* c = g_renderer.context.Get();
        const XMFLOAT4 values[]{OceanInteractionV2::Domain(),
            {2.0f / std::max(1.0f,static_cast<float>(SceneRenderHeight())),0,0,0}};
        c->UpdateSubresource(domainConstants.Get(),0,nullptr,values,0,0);
        c->DSGetConstantBuffers(13,1,&previousConstants);
        c->DSGetShaderResources(34,1,&previousField);
        c->DSSetConstantBuffers(13,1,domainConstants.GetAddressOf());
        c->DSSetShaderResources(34,1,&field);
        active = true;
    }
    ~DrawBinding()
    {
        if (!active) return;
        auto* c = g_renderer.context.Get();
        c->DSSetShaderResources(34,1,previousField.GetAddressOf());
        c->DSSetConstantBuffers(13,1,previousConstants.GetAddressOf());
    }
};

inline void CheckVoyage()
{
    static bool wasPlaying = false;
    static uint32_t previousSeed = 0;
    const bool playing = g_game.scene == SceneKind::WorldMap && g_game.flow == GameFlow::Playing;
    if ((wasPlaying && !playing) || (playing && previousSeed != g_game.weatherSeed)) {
        OceanInteractionV2::Reset();
        if (!playing) OceanInteractionV2Controls::pulseRequested = false;
    }
    wasPlaying = playing;
    previousSeed = g_game.weatherSeed;
}

inline bool Update(const XMFLOAT3& eye, bool visibleWater)
{
    using namespace OceanInteractionV2Controls;
    static bool updatedLastFrame = false;
    if (!enabled) {
        if (updatedLastFrame) OceanInteractionV2::Reset();
        updatedLastFrame = false;
        return false;
    }
    updatedLastFrame = true;
    const bool voyage = g_game.scene == SceneKind::WorldMap && g_game.flow == GameFlow::Playing;
    const auto& ship = g_game.shipPosition;
    float weight = 0;
    if (voyage && visibleWater && PirateGraphics::showcase.water &&
        PirateGraphics::showcase.waterShading && PirateGraphics::showcase.tessellation == 0 &&
        PirateGraphics::showcase.displacement == 1.0f && !PirateSkyRavager::Vision::WaterShader()) {
        const auto fade = [](float a,float b,float x) {
            const float t = std::clamp((x-a)/(b-a),0.0f,1.0f);
            return 1.0f-t*t*(3.0f-2.0f*t);
        };
        const float height = eye.y - OceanQuery::Math::WorldSeaBaseHeight;
        weight = fade(20,30,std::abs(height)) * fade(40,64,std::hypot(eye.x-ship.x,eye.z-ship.z));
    }
    if (pulseRequested) {
        pulseRequested = false;
        if (weight > 0) {
            // Place the controlled source beside the hull in visible open water.
            const auto forward = ShipForward(g_game.shipYaw);
            const float reach = 15.0f * OceanInteractionV2::Metre;
            const XMFLOAT2 source{ship.x+forward.z*reach, ship.z-forward.x*reach};
            OceanInteractionV2::AddImpulse(source,1.8f,0.48f);
        }
    }
    try {
        return OceanInteractionV2::Update(voyage,g_game.timeSeconds,{ship.x,ship.z},weight,hz,shipSources && followTurningWake);
    } catch (const std::exception& error) {
        Disable(error.what());
        return false;
    }
}
}
