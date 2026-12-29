#pragma once
#include <DirectXMath.h>
#include <algorithm>
#include <array>
#include <cmath>
#include "pirate_environment_palette.h"

namespace MaritimeSky
{
using DirectX::XMFLOAT3;
struct Sample
{
    float sunElevationSine;
    XMFLOAT3 zenith, horizon;
};
// Sea-level single scattering through a spherical 100 km atmosphere.
// The lateral horizon excludes the separate forward solar glow in SkyCore.
// The offline integral uses 40 view segments and 24 sun segments.
inline constexpr std::array<Sample,18> scattering{{
    {-0.170f, {0.0000000f, 0.0000000f, 0.0000000f}, {0.0000000f, 0.0000000f, 0.0000000f}},
    {-0.120f, {0.0000017f, 0.0000009f, 0.0000019f}, {0.0000050f, 0.0000009f, 0.0000002f}},
    {-0.080f, {0.0000441f, 0.0000249f, 0.0000487f}, {0.0001661f, 0.0000283f, 0.0000062f}},
    {-0.050f, {0.0002397f, 0.0001480f, 0.0002511f}, {0.0012036f, 0.0002369f, 0.0000382f}},
    {-0.025f, {0.0006148f, 0.0004384f, 0.0006529f}, {0.0040978f, 0.0010134f, 0.0001250f}},
    {0.000f, {0.0011119f, 0.0009506f, 0.0012984f}, {0.0095744f, 0.0033375f, 0.0003685f}},
    {0.025f, {0.0014917f, 0.0015781f, 0.0021482f}, {0.0141102f, 0.0072451f, 0.0011342f}},
    {0.050f, {0.0017599f, 0.0021864f, 0.0031120f}, {0.0173565f, 0.0115984f, 0.0028653f}},
    {0.085f, {0.0020143f, 0.0029033f, 0.0044579f}, {0.0203951f, 0.0170914f, 0.0066207f}},
    {0.125f, {0.0022085f, 0.0035333f, 0.0058218f}, {0.0225999f, 0.0220593f, 0.0115202f}},
    {0.170f, {0.0023649f, 0.0040698f, 0.0071011f}, {0.0241840f, 0.0261800f, 0.0166584f}},
    {0.230f, {0.0025287f, 0.0046225f, 0.0084919f}, {0.0255259f, 0.0300611f, 0.0223295f}},
    {0.300f, {0.0026981f, 0.0051502f, 0.0098458f}, {0.0265053f, 0.0331234f, 0.0273996f}},
    {0.400f, {0.0029437f, 0.0058355f, 0.0115699f}, {0.0273665f, 0.0359747f, 0.0326024f}},
    {0.500f, {0.0032182f, 0.0065340f, 0.0132642f}, {0.0279101f, 0.0378508f, 0.0362690f}},
    {0.650f, {0.0037079f, 0.0077045f, 0.0160064f}, {0.0284329f, 0.0397039f, 0.0400762f}},
    {0.800f, {0.0043043f, 0.0090805f, 0.0191544f}, {0.0287733f, 0.0409286f, 0.0426885f}},
    {1.000f, {0.0052762f, 0.0112849f, 0.0241333f}, {0.0290827f, 0.0420413f, 0.0451189f}},
}};

inline XMFLOAT3 ToSceneRadiance(const XMFLOAT3& sample,float scale)
{
    // Fit the integrator's solar units to the existing scene-linear palette.
    const auto response=[scale](float v){const float x=v*scale;return x/(1.0f+x);};
    return {response(sample.x),response(sample.y),response(sample.z)};
}

template<class Weather>
inline Weather Apply(Weather weather,float sunY)
{
    // Retain the weather system's diffuse overcast, night and lightning.
    const float extinction=std::max({weather.rain,weather.storm,weather.fog*.85f,
                                     (weather.cloudCover-.56f)*1.85f,weather.lightning});
    const float daylight=std::clamp((sunY+.11f)/.14f,0.0f,1.0f);
    const float weight=(1.0f-std::clamp(extinction,0.0f,1.0f))*daylight*daylight*(3.0f-2.0f*daylight);
    if(weight<=0.0f || !std::isfinite(sunY)) return weather;
    const auto high=std::lower_bound(scattering.begin()+1,scattering.end()-1,sunY,
        [](const Sample& sample,float y){return sample.sunElevationSine<y;});
    const auto& low=*(high-1);
    const float f=std::clamp((sunY-low.sunElevationSine)/(high->sunElevationSine-low.sunElevationSine),0.0f,1.0f);
    const auto zenith=EnvironmentPalette::Blend(low.zenith,high->zenith,f);
    const auto horizon=EnvironmentPalette::Blend(low.horizon,high->horizon,f);
    // Apply the author's palette and ink settings downstream, as in other sky modes.
    // Retain the game's tropical noon chromaticity. At a low sun the diffuse
    // air column carries the side sky, independent of the forward amber lobe.
    const float highSun=std::clamp((sunY-.23f)/.48f,0.0f,1.0f);
    const float zenithWeight=.93f-.53f*highSun*highSun*(3.0f-2.0f*highSun);
    weather.skyColor=EnvironmentPalette::Blend(weather.skyColor,ToSceneRadiance(zenith,78.0f),weight*zenithWeight);
    weather.hazeColor=EnvironmentPalette::Blend(weather.hazeColor,ToSceneRadiance(horizon,52.0f),weight*.78f);
    return weather;
}
}
