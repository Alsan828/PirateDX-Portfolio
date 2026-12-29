#pragma once

#include "pirate_render_cloud_lighting_original_cpu.h"

namespace CloudVolume
{
// b9 is owned by the cloud pass. Keep the shared post/fog layout unchanged.
using LightingConstants = PirateRender::OriginalCloudLightingConstantsCpu;
static_assert(sizeof(LightingConstants)==64, "Cloud lighting CPU/HLSL layout mismatch");
inline ComPtr<ID3D11Buffer> lightingBuffer;
inline LightingConstants lastLighting{};
inline bool lightingHistoryValid=false, selectedMoon=false;
inline uint64_t lightingCuts=0;
inline bool heightVariation=true;

inline void InitializeLighting()
{
    lightingBuffer.Reset(); lightingHistoryValid=false; selectedMoon=false;
    D3D11_BUFFER_DESC desc{};
    desc.ByteWidth=sizeof(LightingConstants); desc.Usage=D3D11_USAGE_DEFAULT;
    desc.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
    if (FAILED(g_renderer.device->CreateBuffer(&desc,nullptr,&lightingBuffer)))
        throw std::runtime_error("Cloud lighting constant buffer creation failed");
}

struct OriginalCloudLightingGameFunctionsCpu
{
    auto GameClockSeconds() const { return ::GameClockSeconds(); }
    auto WeatherStateAtTime(float t) const { return ::WeatherStateAtTime(t); }
    auto WeatherSunWorldDirection(float t) const { return ::WeatherSunWorldDirection(t); }
    auto WeatherMoonWorldDirection(float t) const { return ::WeatherMoonWorldDirection(t); }
    auto WeatherMoonPhaseIllumination(float p) const { return ::WeatherMoonPhaseIllumination(p); }
    auto WeatherMoonPhase(float t) const { return ::WeatherMoonPhase(t); }
    auto WeatherSunColor(const WeatherState& w) const { return ::WeatherSunColor(w); }
};
inline PirateRender::OriginalCloudLightingStateCpu CaptureLightingCpuState()
{
    return {lastLighting, lightingHistoryValid, selectedMoon, lightingCuts, heightVariation};
}
inline LightingConstants ResolveLighting(const PostProcessConstantBuffer& cb)
{
    auto state = CaptureLightingCpuState();
    OriginalCloudLightingGameFunctionsCpu source;
    const auto result = PirateRender::ResolveOriginalCloudLightingCpu(cb, state, source);
    selectedMoon = state.selectedMoon; // original Resolve mutates only hysteresis
    return result;
}
inline float LightingDistance(const LightingConstants& a, const LightingConstants& b)
{
    return PirateRender::OriginalCloudLightingDistanceCpu(a, b);
}
inline bool BindLighting(PostProcessConstantBuffer& cb)
{
    OriginalCloudLightingGameFunctionsCpu source;
    const auto prepared = PirateRender::PrepareOriginalCloudLightingCpu(cb, CaptureLightingCpuState(), source);
    const auto& now = prepared.constants;
    cb.temporalParams0.z *= prepared.temporalWeightScale;
    g_renderer.context->UpdateSubresource(lightingBuffer.Get(),0,nullptr,&now,0,0);
    ID3D11Buffer* buffer=lightingBuffer.Get();
    g_renderer.context->PSSetConstantBuffers(9,1,&buffer);
    const auto& state = prepared.nextState;
    lastLighting=state.last; lightingHistoryValid=state.historyValid;
    selectedMoon=state.selectedMoon; lightingCuts=state.cuts;
    return !prepared.cut;
}

inline const char* LightingLabel()
{
    if (lastLighting.direct.w<=0) return "NO DIRECT";
    return lastLighting.direction.w>.5f ? "MOON" : "SUN";
}
}
