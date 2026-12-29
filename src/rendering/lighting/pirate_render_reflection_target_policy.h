#pragma once

#include <cstdint>

// Pure reflection-target selection shared by the DX11 and native DX12 paths.
// The caller must supply actual hasMedium/hasLow availability after creating
// the corresponding color RTV, depth DSV, color SRV and depth SRV. This policy
// does not create GPU resources or change the ocean's High quality setting.
namespace PirateRenderReflectionTargetPolicy
{
constexpr unsigned High = 0;
constexpr unsigned Medium = 1;
constexpr unsigned Low = 2;

enum class ScopeReason : std::uint8_t
{
    Eligible,
    Original,
    IndependentLab,
    OutsideHomeportPerformance,
    CameraImpulse,
    NonfiniteCamera,
    CameraAtOrBelowWater,
};

enum class Reason : std::uint8_t
{
    Original,
    IndependentLab,
    OutsideHomeportPerformance,
    CameraImpulse,
    NonfiniteCamera,
    CameraAtOrBelowWater,
    ReflectionBudget540pProxy,
    TownReflection810p,
    TownReflection540p,
    TargetUnavailable,
};

struct Inputs
{
    unsigned original = High;
    unsigned requested = 0;
    bool reflectionBudgetRequested = false;
    bool worldMap = false;
    float baseCameraY = 0.0f; // Unmodified camera, before any impulse offset.
    bool hasMedium = false;
    bool hasLow = false;
    ScopeReason scopeReason = ScopeReason::Original;
};

struct Choice
{
    unsigned selected = High;
    unsigned original = High;
    bool effective = false;
    bool eligible = false;
    Reason reason = Reason::Original;
};

struct Extent
{
    unsigned width;
    unsigned height;
};

// Matches DX11 WaterReflectionWidth/HeightForTarget with kRenderWidth=1920
// and kRenderHeight=1080. Invalid indices use the DX11 High fallback.
constexpr Extent ExtentForTarget(unsigned target) noexcept
{
    return target == Low ? Extent{960, 540}
        : target == Medium ? Extent{1440, 810} : Extent{1920, 1080};
}

constexpr unsigned ClampTarget(unsigned target) noexcept
{
    return target > Low ? Low : target;
}

constexpr Reason AsReason(ScopeReason scopeReason) noexcept
{
    switch (scopeReason)
    {
    case ScopeReason::IndependentLab: return Reason::IndependentLab;
    case ScopeReason::OutsideHomeportPerformance: return Reason::OutsideHomeportPerformance;
    case ScopeReason::CameraImpulse: return Reason::CameraImpulse;
    case ScopeReason::NonfiniteCamera: return Reason::NonfiniteCamera;
    case ScopeReason::CameraAtOrBelowWater: return Reason::CameraAtOrBelowWater;
    case ScopeReason::Eligible:
    case ScopeReason::Original:
    default: return Reason::Original;
    }
}

constexpr Choice Select(const Inputs& input) noexcept
{
    const unsigned original = ClampTarget(input.original);
    const unsigned requested = ClampTarget(input.requested);
    Choice choice{};
    choice.selected = choice.original = original;
    choice.reason = requested ? AsReason(input.scopeReason) : Reason::Original;

    // DX11's reflection budget override runs before the scoped town choice.
    // It deliberately uses the base camera's y and may override any scope
    // reason, even when the town precision request is zero.
    if (input.reflectionBudgetRequested && input.worldMap &&
        input.baseCameraY > 0.1f && input.hasLow)
    {
        choice.selected = Low;
        choice.effective = choice.eligible = true;
        choice.reason = Reason::ReflectionBudget540pProxy;
    }
    else if (requested && input.scopeReason == ScopeReason::Eligible)
    {
        choice.eligible = true;
        const unsigned candidate = requested == 1 ? Medium : Low;
        if ((candidate == Medium && input.hasMedium) ||
            (candidate == Low && input.hasLow))
        {
            choice.selected = candidate;
            choice.effective = true;
            choice.reason = candidate == Medium ? Reason::TownReflection810p : Reason::TownReflection540p;
        }
        else choice.reason = Reason::TargetUnavailable;
    }
    return choice;
}

constexpr const char* ReasonString(Reason reason) noexcept
{
    switch (reason)
    {
    case Reason::Original: return "original";
    case Reason::IndependentLab: return "independent_lab";
    case Reason::OutsideHomeportPerformance: return "outside_homeport_performance";
    case Reason::CameraImpulse: return "camera_impulse";
    case Reason::NonfiniteCamera: return "nonfinite_camera";
    case Reason::CameraAtOrBelowWater: return "camera_at_or_below_water";
    case Reason::ReflectionBudget540pProxy: return "reflection_budget_540p_proxy";
    case Reason::TownReflection810p: return "town_reflection_810p";
    case Reason::TownReflection540p: return "town_reflection_540p";
    case Reason::TargetUnavailable: return "target_unavailable";
    default: return "original";
    }
}
} // namespace PirateRenderReflectionTargetPolicy
