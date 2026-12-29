#pragma once

// Original cloud b9 CPU policy only. Native owns an independent instance;
// no DX11 buffer, renderer, target allocation, or history readiness is borrowed.
#include <DirectXMath.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstddef>
#include "pirate_environment_palette.h"
#include "pirate_environment_style.h"

namespace PirateRender
{
using namespace DirectX;
struct OriginalCloudLightingConstantsCpu
{
    XMFLOAT4 direction; // toward selected light, w: sun=0 moon=1
    XMFLOAT4 direct; // rgb, intensity
    XMFLOAT4 ambientBottom; // sunset palette strength
    XMFLOAT4 ambientTop; // actual height-variation choice
};
static_assert(sizeof(OriginalCloudLightingConstantsCpu) == 64, "Original b9 is four registers");
static_assert(offsetof(OriginalCloudLightingConstantsCpu, ambientTop) == 48, "Original b9 packing");
struct OriginalCloudLightingStateCpu
{
    OriginalCloudLightingConstantsCpu last{};
    bool historyValid = false, selectedMoon = false;
    std::uint64_t cuts = 0;
    bool heightVariation = true;
};
namespace OriginalCloudLightingCpuDetail
{
inline float Clamp01(float v) { return std::clamp(v, 0.0f, 1.0f); }
inline float SmoothStep01(float v) { v = Clamp01(v); return v*v*(3.0f-2.0f*v); }
inline XMFLOAT3 ScaleColor(const XMFLOAT3& color, float scale)
{
    return {color.x*scale, color.y*scale, color.z*scale};
}
inline XMFLOAT3 LerpColor(const XMFLOAT3& a, const XMFLOAT3& b, float t)
{
    // Preserve original LerpColor's ternary, including nonfinite input behaviour.
    const float clamped = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
    return {a.x+(b.x-a.x)*clamped, a.y+(b.y-a.y)*clamped, a.z+(b.z-a.z)*clamped};
}
}
template<class Constants, class Source>
inline OriginalCloudLightingConstantsCpu ResolveOriginalCloudLightingCpu(
    const Constants& cb, OriginalCloudLightingStateCpu& state, Source& source)
{
    using namespace OriginalCloudLightingCpuDetail;
    OriginalCloudLightingConstantsCpu result{};

    const float clock=source.GameClockSeconds();
    auto weather=source.WeatherStateAtTime(clock);
    weather.lightning=0; // The cloud's local lightning and final exposure own flashes.
    const XMFLOAT3 sun=source.WeatherSunWorldDirection(clock);
    const XMFLOAT3 moon=source.WeatherMoonWorldDirection(clock);
    const float day=Clamp01(weather.day), night=Clamp01(weather.night);
    const float pressure=Clamp01(cb.atmosphereSkyParams3.w);
    // Self-shadow is integrated below: do not apply cloud-cover occlusion twice.
    // Cloud illumination follows the visible sun, rather than multiplying two
    // broad twilight fades. Retain finite warm light just above the horizon.
    // This slab approximation has no direct sunlight below the horizon.
    const float solarWindow=
        SmoothStep01(sun.y/.025f)*(.23f+.77f*SmoothStep01((sun.y-.025f)/.525f));
    const float solar=solarWindow*
        (1.0f-Clamp01(weather.storm)*.18f)*(1.0f-Clamp01(weather.rain)*.15f);
    const float moonSky=source.WeatherMoonPhaseIllumination(source.WeatherMoonPhase(clock))*
        night*SmoothStep01(moon.y/.15f);
    const float lunar=moonSky*.035f;
    // One trace only. Hysteresis avoids direction flicker near the crossover.
    if (!state.historyValid) state.selectedMoon=lunar>solar;
    else if (state.selectedMoon) { if (solar>lunar*1.25f+.0001f) state.selectedMoon=false; }
    else if (lunar>solar*1.25f+.0001f) state.selectedMoon=true;
    const XMFLOAT3 direction=state.selectedMoon ? moon : sun;
    // Artistic warm/cool separation belongs to cloud lighting, not a global
    // orange grade. Fade out at high sun, below the horizon and in storms.
    const float fireWindow=state.selectedMoon ? 0.0f :
        SmoothStep01((.34f-sun.y)/.26f)*SmoothStep01(sun.y/.035f)*
        (1.0f-Clamp01(weather.storm)*.75f);
    const XMFLOAT3 sunColor=LerpColor(source.WeatherSunColor(weather),
        EnvironmentPalette::Apply({1.0f,.40f,.10f},EnvironmentPalette::settings.sun),fireWindow);
    const XMFLOAT3 lightColor=state.selectedMoon ? XMFLOAT3{.68f,.78f,1.0f} : sunColor;
    result.direction={direction.x,direction.y,direction.z,state.selectedMoon ? 1.0f : 0.0f};
    result.direct={lightColor.x,lightColor.y,lightColor.z,state.selectedMoon ? lunar : solar*(1.0f+fireWindow*.35f)};

    // Hemispherical fill approximation, separate from fog whiteout and flashes.
    const float skyScale=(.36f+day*.18f)*(1.0f-pressure*.18f);
    const auto skyWeather=EnvironmentStyle::SkyWeather(weather);
    XMFLOAT3 dayFill=ScaleColor(LerpColor(skyWeather.skyColor,skyWeather.hazeColor,.16f),skyScale);
    if ((static_cast<int>(cb.cloudDiagnosticParams.w+.5f)&2048)!=0)
    {
        // A view from beneath a rain ceiling already has a dark sky color.
        // Use some undimmed incident daylight for the cloud's own diffuse
        // source, then let local depth/relief shade it once in the volume.
        // Bound the blend to wet ceilings with the Sun above the horizon;
        // night and the existing cloud-only sunset palette remain separate.
        const float ceiling=SmoothStep01((Clamp01(weather.cloudCover)-.62f)/.30f);
        const float daylightWindow=SmoothStep01(sun.y/.25f);
        const XMFLOAT3 incident=ScaleColor(LerpColor({.62f,.70f,.82f},lightColor,.24f),
            (.28f+day*.10f)*(1.0f-pressure*.12f));
        dayFill=LerpColor(dayFill,incident,ceiling*daylightWindow*.58f);
    }
    const XMFLOAT3 nightFill=ScaleColor(
        {.005f+moonSky*.025f,.007f+moonSky*.034f,.012f+moonSky*.047f},
        1.0f-pressure*.48f);
    const XMFLOAT3 top=LerpColor(LerpColor(dayFill,nightFill,SmoothStep01(night)),
        {.19f,.13f,.28f},fireWindow*.85f);
    const float bottomScale=.65f-night*.18f;
    const XMFLOAT3 bottom=LerpColor(ScaleColor(top,bottomScale),{.095f,.045f,.155f},fireWindow*.80f);
    result.ambientTop={top.x,top.y,top.z,state.heightVariation ? 1.0f : 0.0f};
    result.ambientBottom={bottom.x,bottom.y,bottom.z,fireWindow};
    return result;
}


inline float OriginalCloudLightingDistanceCpu(const OriginalCloudLightingConstantsCpu& a,const OriginalCloudLightingConstantsCpu& b)
{
    const auto delta=[](const XMFLOAT4& x,const XMFLOAT4& y) {
        return std::max({std::abs(x.x-y.x),std::abs(x.y-y.y),std::abs(x.z-y.z)});
    };
    const XMFLOAT4 lightA{a.direct.x*a.direct.w,a.direct.y*a.direct.w,a.direct.z*a.direct.w,0};
    const XMFLOAT4 lightB{b.direct.x*b.direct.w,b.direct.y*b.direct.w,b.direct.z*b.direct.w,0};
    return std::max({delta(lightA,lightB),delta(a.ambientTop,b.ambientTop),delta(a.ambientBottom,b.ambientBottom),
        std::abs(a.ambientBottom.w-b.ambientBottom.w)});
}


struct OriginalCloudLightingPreparedCpu
{
    OriginalCloudLightingConstantsCpu constants{};
    OriginalCloudLightingStateCpu nextState{};
    float change = 0, temporalWeightScale = 1;
    bool directionCut = false, cut = true;
};
// Build returns a staged lighting state. Binding/submitting GPU work, not CPU
// evaluation or resource allocation, decides when a native owner publishes it.
// The original DX11 Bind commits directly after its UpdateSubresource/PSSet b9.
template<class Constants, class Source>
inline OriginalCloudLightingPreparedCpu PrepareOriginalCloudLightingCpu(
    const Constants& cb, const OriginalCloudLightingStateCpu& previous, Source& source)
{
    using OriginalCloudLightingCpuDetail::Clamp01;
    OriginalCloudLightingPreparedCpu prepared{};
    prepared.nextState = previous;
    const auto now = ResolveOriginalCloudLightingCpu(cb, prepared.nextState, source);
    const auto& lastLighting = previous.last;
    const float change = OriginalCloudLightingDistanceCpu(now, lastLighting);
    const float alignment = now.direction.x*lastLighting.direction.x+
        now.direction.y*lastLighting.direction.y+now.direction.z*lastLighting.direction.z;
    const bool directionCut = std::max(now.direct.w,lastLighting.direct.w)>.001f &&
        (now.direction.w!=lastLighting.direction.w || alignment<.98f);
    const bool cut = !previous.historyValid || directionCut || change>.025f ||
        now.ambientTop.w!=lastLighting.ambientTop.w;
    prepared.constants = now;
    prepared.change = change;
    prepared.temporalWeightScale = 1.0f-Clamp01(change/.025f)*.65f;
    prepared.directionCut = directionCut;
    prepared.cut = cut;
    prepared.nextState.last = now;
    prepared.nextState.historyValid = true;
    if (cut) ++prepared.nextState.cuts;
    return prepared;
}
} // namespace PirateRender
