#pragma once
// Original DX11 BeginFrame observations. An unset observation means that the
// original short-circuit did not evaluate it, never a fabricated false.
// The shared decision below also accepts actual native operands. Neither this
// CPU record nor its original pixel-policy flag admits a native
// High draw, certifies a depth copy, shader read, predication or a fence.
#include <array>
#include <cstdint>
#include <initializer_list>
#include <optional>

namespace PirateRender
{
enum class OriginalWaterPixelReasonCpu55 : std::uint8_t
{
    Off, OutsideTown, OtherWaterExperiment, CameraAtOrBelowWater,
    DepthResource, CurrentOpaqueDepth
};
struct OriginalWaterPixelDepthDescriptionCpu55
{
    std::uint32_t width,height,mipLevels,arraySize,format;
    std::uint32_t sampleCount,sampleQuality,usage,bindFlags,cpuAccessFlags,miscFlags;
};
struct OriginalWaterPixelScopeObservationCpu55
{
    std::optional<bool> requested,townQualityApplies,seaViewRequested,seaViewScope;
    std::optional<bool> pauseMenuOpen,townVisualLab,townWorldLightLab,goldenwakeWalkLab;
    std::optional<bool> waterOcclusionEnabled,reflectionDeferRequested;
    std::optional<std::array<float,3>> rawPolicyCamera;
    std::optional<float> originalPlayerWaterSurfaceY;
    std::optional<bool> sourceDepthPresent,copyDepthPresent;
    std::optional<OriginalWaterPixelDepthDescriptionCpu55> sourceDescription,copyDescription;
    std::optional<bool> originalDx11PixelPolicyActive;
    std::optional<OriginalWaterPixelReasonCpu55> reason;
};

// Lazy operands preserve the original BeginFrame short-circuit and query
// order. Unknown native inputs stop the decision; they never mean disabled.
// Camera and depth callbacks supply their own actual backend sources.
template<class Read, class Camera, class Depth>
inline std::optional<OriginalWaterPixelReasonCpu55> ResolveOriginalWaterPixelPolicyCpu79a(
    Read read, Camera camera, Depth depth)
{
    using Inputs=OriginalWaterPixelScopeObservationCpu55;
    using Reason=OriginalWaterPixelReasonCpu55;
    const auto requested=read(&Inputs::requested);
    if(!requested)return std::nullopt;
    if(!*requested)return Reason::Off;
    const auto town=read(&Inputs::townQualityApplies);
    if(!town)return std::nullopt;
    if(!*town) {
        const auto seaRequested=read(&Inputs::seaViewRequested);
        if(!seaRequested)return std::nullopt;
        if(!*seaRequested)return Reason::OutsideTown;
        const auto seaScope=read(&Inputs::seaViewScope);
        if(!seaScope)return std::nullopt;
        if(!*seaScope)return Reason::OutsideTown;
    }
    for(const auto field:{&Inputs::pauseMenuOpen,&Inputs::townVisualLab,
        &Inputs::townWorldLightLab,&Inputs::goldenwakeWalkLab}) {
        const auto value=read(field);
        if(!value)return std::nullopt;
        if(*value)return Reason::OutsideTown;
    }
    for(const auto field:{&Inputs::waterOcclusionEnabled,&Inputs::reflectionDeferRequested}) {
        const auto value=read(field);
        if(!value)return std::nullopt;
        if(*value)return Reason::OtherWaterExperiment;
    }
    const auto above=camera();
    if(!above)return std::nullopt;
    if(!*above)return Reason::CameraAtOrBelowWater;
    const auto compatible=depth();
    if(!compatible)return std::nullopt;
    return *compatible?Reason::CurrentOpaqueDepth:Reason::DepthResource;
}
inline const char* OriginalWaterPixelReasonNameCpu79a(OriginalWaterPixelReasonCpu55 value)
{
    switch(value) {
    case OriginalWaterPixelReasonCpu55::Off:return "off";
    case OriginalWaterPixelReasonCpu55::OutsideTown:return "outside_town";
    case OriginalWaterPixelReasonCpu55::OtherWaterExperiment:return "other_water_experiment";
    case OriginalWaterPixelReasonCpu55::CameraAtOrBelowWater:return "camera_at_or_below_water";
    case OriginalWaterPixelReasonCpu55::DepthResource:return "depth_resource";
    case OriginalWaterPixelReasonCpu55::CurrentOpaqueDepth:return "current_opaque_depth";
    }
    return "unresolved";
}
struct OriginalWaterPixelControlsCpu79a
{
    OriginalWaterPixelScopeObservationCpu55 operands;
    bool seaViewSceneEligible=false;
};
} // namespace PirateRender
