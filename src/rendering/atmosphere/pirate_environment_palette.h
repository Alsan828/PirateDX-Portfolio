#pragma once

#include <DirectXMath.h>
#include <algorithm>
#include <cmath>

// Session-only linear-RGB color multipliers. White retains the authored
// weather palette, including its daylight, storm and night transitions.
namespace EnvironmentPalette
{
using DirectX::XMFLOAT3;
using DirectX::XMFLOAT4;
struct Settings
{
    XMFLOAT3 skyDay{1,1,1};
    XMFLOAT3 skyHorizon{1,1,1};
    XMFLOAT3 skySunset{1,1,1};
    XMFLOAT3 skyNight{1,1,1};
    XMFLOAT3 fog{1,1,1};
    XMFLOAT3 sun{1,1,1};
    XMFLOAT3 seaGlint{1,1,1};
};
inline const Settings defaults{};
inline Settings settings=defaults;

inline float Bounded(float value)
{
    return std::isfinite(value)?std::clamp(value,0.0f,1.0f):1.0f;
}
inline XMFLOAT3 ResolveTint(const XMFLOAT3& tint)
{
    return {Bounded(tint.x),Bounded(tint.y),Bounded(tint.z)};
}
inline bool IsWhite(const XMFLOAT3& tint)
{
    return tint.x==1.0f&&tint.y==1.0f&&tint.z==1.0f;
}
inline XMFLOAT3 Apply(const XMFLOAT3& color,const XMFLOAT3& tint)
{
    const auto resolved=ResolveTint(tint);
    if(IsWhite(resolved))return color;
    return {color.x*resolved.x,color.y*resolved.y,color.z*resolved.z};
}
inline XMFLOAT3 Blend(const XMFLOAT3& a,const XMFLOAT3& b,float amount)
{
    const float weight=std::isfinite(amount)?std::clamp(amount,0.0f,1.0f):0.0f;
    return {a.x+(b.x-a.x)*weight,a.y+(b.y-a.y)*weight,a.z+(b.z-a.z)*weight};
}
template<class Weather>
inline Weather ApplyWeather(Weather weather)
{
    const auto day=ResolveTint(settings.skyDay);
    const auto horizon=ResolveTint(settings.skyHorizon);
    const auto sunset=ResolveTint(settings.skySunset);
    const auto night=ResolveTint(settings.skyNight);
    if(IsWhite(day)&&IsWhite(horizon)&&IsWhite(sunset)&&IsWhite(night))return weather;
    const XMFLOAT3 white{1,1,1};
    const auto twilightTint=Blend(white,sunset,weather.twilight);
    const auto broadSkyTint=Apply(Blend(day,night,weather.night),twilightTint);
    const auto horizonTint=Apply(Apply(horizon,Blend(white,night,weather.night)),twilightTint);
    weather.skyColor=Apply(weather.skyColor,broadSkyTint);
    weather.hazeColor=Apply(weather.hazeColor,horizonTint);
    return weather;
}
inline XMFLOAT4 AsConstant(const XMFLOAT3& tint)
{
    const auto resolved=ResolveTint(tint);
    return {resolved.x,resolved.y,resolved.z,0.0f};
}
inline void ResetSky()
{
    settings.skyDay=defaults.skyDay;
    settings.skyHorizon=defaults.skyHorizon;
    settings.skySunset=defaults.skySunset;
    settings.skyNight=defaults.skyNight;
}
inline void Reset() { settings=defaults; }
}
