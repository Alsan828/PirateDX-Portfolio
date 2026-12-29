#pragma once

#include <array>
#include "pirate_environment_palette.h"

namespace EnvironmentStyle
{
enum Part { Cloud, Sky, Air, PartCount };
enum Look { Original, InkWash };

struct InkSettings
{
    std::array<float,PartCount> strength{{.85f,.85f,.72f}};
    float reserve=.52f;
    float wetEdge=.62f;
    float pigment=.58f;
};
inline constexpr InkSettings inkDefaults{};
inline InkSettings ink=inkDefaults;
inline bool followWater=true;
inline bool originalEnvironment=false;
inline int independentLook=Original;
inline std::array<int,PartCount> overrides{{-1,-1,-1}};
inline std::array<float,PartCount> active{};

inline float Unit(float value)
{
    return std::isfinite(value)?std::clamp(value,0.0f,1.0f):0.0f;
}

inline bool Prepare(bool inkWater, bool legacyCloud)
{
    const int suite=followWater?(inkWater?InkWash:Original):independentLook;
    std::array<float,PartCount> next{};
    for (int i=0;i<PartCount;++i)
        if (!originalEnvironment && (overrides[i]<0?suite:overrides[i])==InkWash)
            next[i]=Unit(ink.strength[i]);
    if (legacyCloud) next[Cloud]=0.0f;
    const bool changed=next!=active;
    active=next;
    return changed;
}

inline float CloudPigment() { return active[Cloud]*Unit(ink.pigment); }

template<class Weather>
inline Weather SkyWeather(Weather weather)
{
    if (active[Sky]==0.0f) return weather;
    using namespace EnvironmentPalette;
    const float daylight=1.0f-Unit(weather.night);
    const float overcast=Unit(weather.storm);
    Weather wash=weather;
    wash.skyColor=Blend({.84f,.81f,.74f},{.43f,.46f,.49f},overcast);
    wash.hazeColor=Blend({.55f,.57f,.60f},{.32f,.35f,.39f},overcast);
    wash=ApplyWeather(wash);
    const float amount=active[Sky]*daylight;
    weather.skyColor=Blend(weather.skyColor,wash.skyColor,amount);
    weather.hazeColor=Blend(weather.hazeColor,wash.hazeColor,amount);
    return weather;
}
}
