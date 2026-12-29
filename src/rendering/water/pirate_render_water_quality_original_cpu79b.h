#pragma once
#include <cmath>
#include <optional>
#include <stdexcept>
#include "rendering/scene/pirate_render_world_water_raw_policy_source_cpu.h"

namespace PirateRender
{
enum class OriginalWaterQualityScopeReasonCpu79b
{
    CaptureConflict, IndependentLab, OutsideHomeportLandPerformance,
    CameraImpulse, NonfiniteCamera, CameraAtOrBelowWater, Eligible
};

// Exact ScopeReason order, with lazy performance/camera operands. A missing
// native town owner remains unknown, never an authenticated scope failure.
template<class Performance, class Impulse, class Camera>
inline std::optional<OriginalWaterQualityScopeReasonCpu79b> ResolveOriginalWaterQualityScopeCpu79b(
    bool captureConflict, bool independentLab, Performance performance, Impulse impulse, Camera camera)
{
    using Reason=OriginalWaterQualityScopeReasonCpu79b;
    if(captureConflict)return Reason::CaptureConflict;
    if(independentLab)return Reason::IndependentLab;
    const std::optional<bool> scope=performance();
    if(!scope)return std::nullopt;
    if(!*scope)return Reason::OutsideHomeportLandPerformance;
    if(impulse())return Reason::CameraImpulse;
    return camera();
}
inline const char* OriginalWaterQualityScopeReasonNameCpu79b(OriginalWaterQualityScopeReasonCpu79b reason)
{
    switch(reason) {
    case OriginalWaterQualityScopeReasonCpu79b::CaptureConflict:return "capture_conflict";
    case OriginalWaterQualityScopeReasonCpu79b::IndependentLab:return "independent_lab";
    case OriginalWaterQualityScopeReasonCpu79b::OutsideHomeportLandPerformance:return "outside_homeport_land_performance";
    case OriginalWaterQualityScopeReasonCpu79b::CameraImpulse:return "camera_impulse";
    case OriginalWaterQualityScopeReasonCpu79b::NonfiniteCamera:return "nonfinite_camera";
    case OriginalWaterQualityScopeReasonCpu79b::CameraAtOrBelowWater:return "camera_at_or_below_water";
    case OriginalWaterQualityScopeReasonCpu79b::Eligible:return nullptr;
    }
    throw std::runtime_error("Unknown original water quality scope reason.");
}
struct OriginalWaterQualityControlsCpu79b
{
    int requested=-1,original=0; // Exact clamped original user settings, High=0.
    bool captureConflict=false,independentLab=false,cameraImpulse=false;
    std::optional<bool> performanceScope;
};
struct OriginalWaterQualityDecisionCpu79b
{
    std::optional<OriginalWaterQualityScopeReasonCpu79b> scope;
    std::optional<int> selectedQuality;
};
inline OriginalWaterQualityDecisionCpu79b ResolveOriginalWaterQualityCpu79b(
    const OriginalWaterQualityControlsCpu79b& controls,
    const std::shared_ptr<const WorldWaterRawPolicySourceCpu56>& raw)
{
    if(controls.requested < -1 || controls.requested > 2 || controls.original < 0 || controls.original > 2)
        throw std::runtime_error("Original water quality controls are not the actual clamped 0/1/2 settings.");
    using Reason=OriginalWaterQualityScopeReasonCpu79b;
    OriginalWaterQualityDecisionCpu79b result;
    result.scope=ResolveOriginalWaterQualityScopeCpu79b(controls.captureConflict,controls.independentLab,
        [&]{return controls.performanceScope;},[&]{return controls.cameraImpulse;},
        [&]()->std::optional<Reason> {
            if(!raw)return std::nullopt;
            if(!raw->rawCameraFinite)return Reason::NonfiniteCamera;
            if(!raw->playerWaterSurfaceY || !raw->rawCameraAboveWater)return std::nullopt;
            return std::isfinite(*raw->playerWaterSurfaceY) && *raw->rawCameraAboveWater
                ?Reason::Eligible:Reason::CameraAtOrBelowWater;
        });
    if(result.scope)result.selectedQuality=*result.scope==Reason::Eligible && controls.requested>=0
        ?controls.requested:controls.original;
    else if(controls.requested<0)result.selectedQuality=controls.original;
    // An explicit ORIGINAL setting determines the numeric quality even while
    // eligibility is unresolved. It does NOT resolve scope or admit a draw.
    return result;
}
} // namespace PirateRender
