#pragma once
#include "pirate_graphics_workbench.h"
#include <algorithm>
#include <cmath>

namespace PirateGraphics
{
enum class RenderGroup : std::uint8_t { Scene, OwnShip, OtherShip, Actors };
struct ShowcaseSettings
{
    bool ownShip=true, otherShips=true, actors=true, foliage=true, authoredBuildings=true;
    bool staticScene=true, dynamicScene=true, water=true, particles=true, glass=true;
    bool shadows=true, reflections=true, wakeMaps=true, shoreline=true, atmosphere=true;
    bool oceanCrestFoam=true, oceanResidualFoam=true, oceanCrestLace=true;
    bool crestAlignment=true, crestUnifiedAppearance=true;
    int crestDiagnostic=0;
    bool oceanCrestSpray=true, oceanSpindrift=true;
    float crestSprayDensity=1, crestSpraySize=1, crestSprayLifetime=1, crestSprayWind=1;
    float crestSpraySensitivity=.75f, crestSprayOpacity=1;
    // Optional composite-wave breaking driver; the original spray path remains the default.
    bool crestCompositeBreaking=false;
    float crestBreakingSlope=.10f, crestCompressionResponse=.75f, crestForwardRatio=.70f;
    bool fog=true, directLight=true, ambientLight=true, localLights=true, bakedLighting=true;
    bool clouds=true, wind=true, fire=true, viewmodel=true, hud=true;
    bool wireframe=false, waterWireframe=false, cullBackFaces=true, waterShading=true;
    int meshView=0, screenView=0, tessellation=0;
    float tessFactor=4, displacement=1, exposure=0, gamma=1, saturation=1;
    bool HasObjectFilter() const
    {
        return !ownShip||!otherShips||!actors||!foliage||!authoredBuildings||!particles||!glass;
    }
};
inline void ResetCrestBreaking(ShowcaseSettings& value)
{
    const ShowcaseSettings defaults{};
    value.crestCompositeBreaking=defaults.crestCompositeBreaking;
    value.crestBreakingSlope=defaults.crestBreakingSlope;
    value.crestCompressionResponse=defaults.crestCompressionResponse;
    value.crestForwardRatio=defaults.crestForwardRatio;
}
inline bool SanitizeCrestBreaking(ShowcaseSettings& value)
{
    const auto bounded=[](float input,float low,float high,float fallback) {
        return std::isfinite(input)?std::clamp(input,low,high):fallback;
    };
    const float slope=bounded(value.crestBreakingSlope,.02f,.60f,.10f);
    const float compression=bounded(value.crestCompressionResponse,0.f,1.f,.75f);
    const float forward=bounded(value.crestForwardRatio,0.f,1.f,.70f);
    const bool repaired=slope!=value.crestBreakingSlope||compression!=value.crestCompressionResponse||
        forward!=value.crestForwardRatio;
    value.crestBreakingSlope=slope;value.crestCompressionResponse=compression;value.crestForwardRatio=forward;
    return repaired;
}
struct CameraPose
{
    std::array<float,3> position{};
    float yaw=0,pitch=0,fov=75;
};
struct ShowcaseCamera
{
    bool enabled=false,initialized=false,look=false,seedReady=false,ownsRawMouse=false,sessionActive=false;
    CameraPose pose, seed;
    float speed=12, nearClip=.05f, farClip=1200;
    float rawX=0,rawY=0;
    std::array<CameraPose,4> bookmarks{};
    std::array<bool,4> bookmarkValid{};
};
inline ShowcaseSettings showcase;
inline bool navalReflectionBreakupEnabled=false;
inline constexpr bool kWarshipReflectionLodDefault=true;
inline bool warshipReflectionLodEnabled=kWarshipReflectionLodDefault;
inline std::uint64_t warshipReflectionLodSkippedIndices=0;
inline ShowcaseCamera flyCamera;
inline CameraPose parameterComparisonPose;
inline std::array<ShowcaseSettings,2> showcasePresets{};
inline std::array<bool,2> showcasePresetValid{};
inline std::uint64_t submittedObjects=0,filteredObjects=0,submittedIndices=0;
inline bool showcaseChanged=false;
inline bool returnGameplayInputRequested=false;
inline unsigned helmPhysicalKeys=0,helmGameKeys=0;
inline float helmThrottle=0,helmRudder=0,helmDt=0;
inline bool helmConsumedThisFrame=false;
inline const char* helmDriveBlock="not sampled";
// Process-local performance candidate; never persisted in personal settings.
inline bool foamZeroWorkEnabled=false;
inline constexpr unsigned FoamZeroWorkFlag=512u;
static_assert((FoamZeroWorkFlag & (3u|28u|32u|64u|(3u<<7)))==0u,"Water experiment flag overlaps existing options");
inline bool cloudSunZeroWorkEnabled=false;
inline constexpr unsigned CloudSunZeroWorkFlag=128u;
static_assert((CloudSunZeroWorkFlag & (4u|8u|16u|(3u<<5)|512u|(3u<<10)|4096u|8192u|16384u|32768u|65536u|131072u|262144u|524288u|1048576u|2097152u|4194304u))==0u,"Cloud experiment flag overlaps existing options");
// Reset for each render; set only after the actual D3D11 constant upload.
inline bool cloudSunZeroWorkUploadedObserved=false;
inline unsigned cloudSunZeroWorkUploadedFlags=0;
// Shared b0 flag packing for both backends; preserve unrelated hull flags.
inline unsigned NaturalSeaFoamDisableFlags(const ShowcaseSettings& settings)
{
    return (settings.oceanCrestFoam?0u:4u) |
        (settings.oceanResidualFoam?0u:8u) | (settings.oceanCrestLace?0u:16u);
}
// Keep the existing b0 layout and hull bits. Zero selects the production crest path.
inline constexpr unsigned NaturalSeaSurfaceFlagMask=28u|32u|64u|(3u<<7)|FoamZeroWorkFlag;
inline unsigned NaturalSeaSurfaceFlags(const ShowcaseSettings& settings)
{
    return NaturalSeaFoamDisableFlags(settings) |
        (settings.crestAlignment?0u:32u) | (settings.crestUnifiedAppearance?0u:64u) |
        ((unsigned(std::clamp(settings.crestDiagnostic,0,3))&3u)<<7) |
        (foamZeroWorkEnabled?FoamZeroWorkFlag:0u);
}
inline unsigned WithNaturalSeaFoamFlags(unsigned flags,const ShowcaseSettings& settings)
{
    return (flags & ~28u) | NaturalSeaFoamDisableFlags(settings);
}
inline void ResetShowcase()
{
    showcase={};
    if(!parameterComparisonHeld){flyCamera.enabled=false;flyCamera.initialized=false;}
    flyCamera.look=false;
    workbench.history={};showcaseChanged=true;
}
}
