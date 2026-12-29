#pragma once

#include <DirectXMath.h>
#include <algorithm>
#include <cmath>
#include "rendering/water/pirate_water_geometry_detail.h"

// Explicit, session-only visual overrides. Zero selects the authored ocean/fog
// rules. Cloud view and light density use the full three-tier sampling reference.
namespace RenderSampling
{
inline constexpr int kDefaultCloudViewPercent = 100;
inline constexpr int kDefaultCloudLightPercent = 100;
inline constexpr int kDefaultOceanReflectionSteps = 4;
inline constexpr int kDefaultOceanTessellationCap = 1;
inline constexpr float kDefaultOceanLodDistanceScale = 0.5f;

struct Settings
{
    int oceanReflectionSteps = kDefaultOceanReflectionSteps;
    int cloudViewPercent = kDefaultCloudViewPercent;
    int cloudLightPercent = kDefaultCloudLightPercent;
    int fogScatterSteps = 0;
    int oceanTessellationCap = kDefaultOceanTessellationCap;
    float oceanLodDistanceScale = kDefaultOceanLodDistanceScale;
    int wakeTessellationCap = 0;
    int giantTessellationCap = 0;
    int shipEdgeTessellationCap = 0;
    float cloudMaxDistance = 3000.0f;
    float cloudFadeStart = 2600.0f;
    float cloudNearMiddleSplit = 400.0f;
    float cloudMiddleFarSplit = 1400.0f;
    float cloudLodTransitionWidth = 100.0f;
    float cloudNoiseLodBias = 0.0f;
    float cirrusMaxDistance = 5000.0f;
    float cirrusFadeStart = 3400.0f;
};

inline Settings settings{};
// Dedicated storm viewer can lock the authored 1920 x 1080 internal scene.
// Other entries retain the adaptive voyage budget and the live checkbox.
inline bool adaptiveVoyageResolution=[]{
    wchar_t flag[4]{};
    return !(GetEnvironmentVariableW(L"PIRATEDX_SEALIGHT_NATIVE",flag,4)==1 && flag[0]==L'1');
}();
// Flying colossus: keep the low-cloud volume at 1/3 resolution below the high deck.
inline bool ravagerFlightThirdCloud=true;
// How the coarse cloud trace is handled, selectable in F1 for comparison:
// 0 original 1/3 upscale; 1 interleaved rebuild (each 3x3 block rotates its
// trace ray over nine frames into scene-resolution history); 2 keep the half
// setting below a 900-line scene; 3 both.
enum ThirdCloudMode { ThirdCloudOriginal, ThirdCloudInterleave, ThirdCloudHalfBelow900, ThirdCloudBoth };
inline int thirdCloudMode=ThirdCloudBoth;
// Reuse cloud history while the camera moves, within the curvature reprojection bound.
inline bool cloudHistoryWhileMoving=true;
inline bool ThirdCloudInterleaveEnabled() { return thirdCloudMode==ThirdCloudInterleave || thirdCloudMode==ThirdCloudBoth; }
inline bool HalfCloudBelow900Enabled() { return thirdCloudMode==ThirdCloudHalfBelow900 || thirdCloudMode==ThirdCloudBoth; }

inline float Bounded(float value, float fallback, float minimum, float maximum)
{
    return std::isfinite(value) ? std::clamp(value, minimum, maximum) : fallback;
}

inline DirectX::XMFLOAT4 WaterLodConstants()
{
    // Three exact five-bit fields in the reserved component. Zero follows
    // the quality tier. Keep z available for the naval reflection control.
    const int wake = std::clamp(settings.wakeTessellationCap, 0, 16);
    const int giant = std::clamp(settings.giantTessellationCap, 0, 16);
    const int ship = std::clamp(settings.shipEdgeTessellationCap, 0, 16);
    return {settings.oceanTessellationCap == 0 ? 0.0f : float(std::clamp(settings.oceanTessellationCap, 1, 16)),
            Bounded(settings.oceanLodDistanceScale, kDefaultOceanLodDistanceScale, 0.5f, 2.0f),
            0, float(unsigned(wake | (giant << 5) | (ship << 10)) | WaterGeometryDetail::Packed())};
}

inline DirectX::XMFLOAT4 CloudLodDistanceConstants()
{
    const float maximum = Bounded(settings.cloudMaxDistance, 3000.0f, 800.0f, 3000.0f);
    return {maximum, std::clamp(Bounded(settings.cloudFadeStart, 2600.0f, 0, 2900.0f), 0.0f, maximum - 100.0f),
            std::clamp(Bounded(settings.cloudMiddleFarSplit, 1400.0f, 200.0f, 3000.0f), 200.0f, maximum),
            Bounded(settings.cloudNoiseLodBias, 0, -1.0f, 2.0f)};
}

inline DirectX::XMFLOAT4 CloudDistanceLodConstants()
{
    const float middleFar = CloudLodDistanceConstants().z;
    const float nearMiddle =
        std::clamp(Bounded(settings.cloudNearMiddleSplit, 400.0f, 100.0f, 2900.0f), 100.0f, middleFar - 100.0f);
    const float maximumWidth = std::min({200.0f, nearMiddle, middleFar - nearMiddle});
    return {nearMiddle,
            std::clamp(Bounded(settings.cloudLodTransitionWidth, 100.0f, 20.0f, 200.0f), 20.0f, maximumWidth), 0, 0};
}

inline DirectX::XMFLOAT4 CloudHighDistanceConstants()
{
    const float maximum = Bounded(settings.cirrusMaxDistance, 5000.0f, 1000.0f, 5000.0f);
    return {maximum, std::clamp(Bounded(settings.cirrusFadeStart, 3400.0f, 0, 4900.0f), 0.0f, maximum - 100.0f), 0, 0};
}

inline void ResetOcean()
{
    WaterGeometryDetail::Reset();NearWaterOpt::Reset();
    settings.oceanReflectionSteps = kDefaultOceanReflectionSteps;
    settings.oceanTessellationCap = kDefaultOceanTessellationCap;
    settings.oceanLodDistanceScale = kDefaultOceanLodDistanceScale;
    settings.wakeTessellationCap = settings.giantTessellationCap = settings.shipEdgeTessellationCap = 0;
}

inline void ResetCloudSteps()
{
    settings.cloudViewPercent = kDefaultCloudViewPercent;
    settings.cloudLightPercent = kDefaultCloudLightPercent;
}

inline void ResetClouds()
{
    const Settings defaults{};
    ResetCloudSteps();
    settings.cloudMaxDistance = defaults.cloudMaxDistance;
    settings.cloudFadeStart = defaults.cloudFadeStart;
    settings.cloudNearMiddleSplit = defaults.cloudNearMiddleSplit;
    settings.cloudMiddleFarSplit = defaults.cloudMiddleFarSplit;
    settings.cloudLodTransitionWidth = defaults.cloudLodTransitionWidth;
    settings.cloudNoiseLodBias = defaults.cloudNoiseLodBias;
    settings.cirrusMaxDistance = defaults.cirrusMaxDistance;
    settings.cirrusFadeStart = defaults.cirrusFadeStart;
}

inline DirectX::XMFLOAT4 Constants()
{
    return {settings.oceanReflectionSteps == 0 ? 0.0f : float(std::clamp(settings.oceanReflectionSteps, 4, 64)),
            float(std::clamp(settings.cloudViewPercent, 50, 200)) * 0.01f,
            float(std::clamp(settings.cloudLightPercent, 50, 200)) * 0.01f,
            settings.fogScatterSteps == 0 ? 0.0f : float(std::clamp(settings.fogScatterSteps, 4, 64))};
}

inline int ScaledBudget(int original, int percent, int minimum, int maximum)
{
    return std::clamp((original * std::clamp(percent, 50, 200) + 50) / 100, minimum, maximum);
}

inline bool IsDefault()
{
    return WaterGeometryDetail::IsDefault() && NearWaterOpt::IsDefault() && settings.oceanReflectionSteps == kDefaultOceanReflectionSteps && settings.cloudViewPercent == kDefaultCloudViewPercent &&
           settings.cloudLightPercent == kDefaultCloudLightPercent && settings.fogScatterSteps == 0 &&
           settings.oceanTessellationCap == kDefaultOceanTessellationCap &&
           settings.oceanLodDistanceScale == kDefaultOceanLodDistanceScale &&
           settings.wakeTessellationCap == 0 && settings.giantTessellationCap == 0 &&
           settings.shipEdgeTessellationCap == 0 &&
           settings.cloudMaxDistance == 3000.0f && settings.cloudFadeStart == 2600.0f &&
           settings.cloudNearMiddleSplit == 400.0f && settings.cloudMiddleFarSplit == 1400.0f &&
           settings.cloudLodTransitionWidth == 100.0f && settings.cloudNoiseLodBias == 0.0f &&
           settings.cirrusMaxDistance == 5000.0f && settings.cirrusFadeStart == 3400.0f;
}

inline void Reset()
{
    WaterGeometryDetail::Reset();NearWaterOpt::Reset();
    settings = {};
}
} // namespace RenderSampling
