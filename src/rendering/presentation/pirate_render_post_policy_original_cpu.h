#pragma once

// Device-free original town quality, fog and cloud-divisor policy. A backend
// supplies its OWN actual lighting-loaded result. nullopt means that required
// native source/residency evidence is unresolved; it never means original-off.
// These selectors certify neither a GPU source nor a complete weather frame.
#include <cstddef>
#include <cstdint>
#include <optional>

namespace PirateRender
{
enum class OriginalTownFogProfileReasonCpu : int
{
    Original = 0, Balanced = 1, NotTownTest = 2, NotPlaying = 3,
    NotWorldMap = 4, NotIslandWalk = 5, InvalidTown = 6, TownHigh = 7,
    VisualLab = 8, NonfiniteFog = 9
};

struct OriginalTownPostPolicyInputsCpu
{
    bool profileRequested = false, diagnosticRequested = false;
    bool townTestActive = false, playing = false, worldMap = false, islandWalk = false;
    int activeIslandIndex = -1, landedIslandIndex = -1;
    std::size_t islandCount = 0;
    bool activeIslandGoldenwake = false;
    // Original GWALK reader publication, not a fabricated town activation.
    bool goldenwakeWorldLoaded = false;
    // DX11: its actual loaded flag. Native: only an independently authenticated
    // completed original GWALK/GWLIT owner, or authenticated original absence.
    std::optional<bool> worldLightingLoaded;
    bool worldLightingActive = false;
    std::uint32_t worldSeed = 0, worldLightingWorldSeed = 0;
    int worldLightingIslandIndex = -1;
    bool independentShadowLab = false;
    int requestedShadowQuality = 0; // actual original requested value, 0..2
    bool townVisualLab = false, townWorldLightLab = false, goldenwakeWalkLab = false;
    bool pauseMenuOpen = false, depthPrepassRequested = false;
    int materialDiagnostic = 0, cloudDiagnosticView = 0;
    bool cloudDivisorTestOverrideActive = false;
    unsigned cloudDivisorTestOverrideValue = 2; // actual validated 1/2/4 choice
    int townCloudPrecision = -1;
};

// Exact TownQualityAppliesToCurrentGoldenwakeWithReadiness order. Ineligible
// scene exits resolve before lighting readiness, so menu-only renders can cut
// history even when a native lighting upload has not completed.
inline std::optional<bool> ResolveOriginalTownQualityAppliesCpu(
    const OriginalTownPostPolicyInputsCpu& input)
{
    if (input.independentShadowLab || !input.goldenwakeWorldLoaded ||
        !input.playing || !input.worldMap || !input.islandWalk ||
        input.activeIslandIndex < 0 || input.activeIslandIndex != input.landedIslandIndex ||
        static_cast<std::size_t>(input.activeIslandIndex) >= input.islandCount ||
        !input.activeIslandGoldenwake) return false;
    if (!input.worldLightingLoaded.has_value()) return std::nullopt;
    return *input.worldLightingLoaded && input.worldLightingActive &&
        input.worldLightingWorldSeed == input.worldSeed &&
        input.worldLightingIslandIndex == input.activeIslandIndex;
}

inline std::optional<int> ResolveOriginalTownShadowQualityCpu(
    const OriginalTownPostPolicyInputsCpu& input)
{
    const auto applies = ResolveOriginalTownQualityAppliesCpu(input);
    if (!applies.has_value()) return std::nullopt;
    return *applies ? input.requestedShadowQuality : 0;
}

inline std::optional<bool> ResolveOriginalTownPerformanceFeatureScopeCpu(
    const OriginalTownPostPolicyInputsCpu& input)
{
    const auto applies = ResolveOriginalTownQualityAppliesCpu(input);
    if (!applies.has_value()) return std::nullopt;
    if (!*applies) return false;
    const auto quality = ResolveOriginalTownShadowQualityCpu(input);
    if (!quality.has_value()) return std::nullopt;
    return *quality == 2 && !input.pauseMenuOpen && !input.townVisualLab &&
        !input.townWorldLightLab && !input.goldenwakeWalkLab && !input.depthPrepassRequested &&
        input.materialDiagnostic == 0 && input.cloudDiagnosticView == 0;
}

// Caller has already applied the original strict environment/test override.
// Outside its actual Performance scope High stays divisor 2. Explicit town
// Performance choices keep the original 1/2/4 order and do not alter High.
inline unsigned ResolveOriginalCloudVolumeDivisorAfterScopeCpu(
    bool performanceScope, int requestedShadowQuality, int townCloudPrecision)
{
    if (!performanceScope) return 2;
    if (requestedShadowQuality != 2 || townCloudPrecision == 0) return 1;
    return townCloudPrecision == 3 ? 4 : 2;
}

inline std::optional<unsigned> ResolveOriginalCloudVolumeDivisorCpu(
    const OriginalTownPostPolicyInputsCpu& input)
{
    if (input.cloudDivisorTestOverrideActive) return input.cloudDivisorTestOverrideValue;
    const auto scope = ResolveOriginalTownPerformanceFeatureScopeCpu(input);
    if (!scope.has_value()) return std::nullopt;
    return ResolveOriginalCloudVolumeDivisorAfterScopeCpu(
        *scope, input.requestedShadowQuality, input.townCloudPrecision);
}

struct OriginalTownFogProfileSelectionCpu
{
    int selectedProfile = 0;
    OriginalTownFogProfileReasonCpu reason = OriginalTownFogProfileReasonCpu::Original;
};

inline std::optional<OriginalTownFogProfileSelectionCpu> SelectOriginalTownFogProfileCpu(
    const OriginalTownPostPolicyInputsCpu& input)
{
    using Reason = OriginalTownFogProfileReasonCpu;
    OriginalTownFogProfileSelectionCpu result;
    if (!input.profileRequested) return result;
    if (!input.townTestActive) { result.reason = Reason::NotTownTest; return result; }
    if (!input.playing) { result.reason = Reason::NotPlaying; return result; }
    if (!input.worldMap) { result.reason = Reason::NotWorldMap; return result; }
    if (!input.islandWalk) { result.reason = Reason::NotIslandWalk; return result; }
    if (input.activeIslandIndex < 0 ||
        static_cast<std::size_t>(input.activeIslandIndex) >= input.islandCount ||
        input.activeIslandIndex != input.landedIslandIndex || !input.activeIslandGoldenwake)
    { result.reason = Reason::InvalidTown; return result; }
    if (!input.worldLightingLoaded.has_value()) return std::nullopt;
    if (!*input.worldLightingLoaded || !input.worldLightingActive ||
        input.worldLightingWorldSeed != input.worldSeed ||
        input.worldLightingIslandIndex != input.activeIslandIndex)
    { result.reason = Reason::InvalidTown; return result; }
    const auto quality = ResolveOriginalTownShadowQualityCpu(input);
    if (!quality.has_value()) return std::nullopt;
    if (*quality != 1) { result.reason = Reason::TownHigh; return result; }
    if (input.townVisualLab || input.townWorldLightLab || input.goldenwakeWalkLab)
    { result.reason = Reason::VisualLab; return result; }
    result.reason = Reason::Balanced;
    result.selectedProfile = 1;
    return result;
}

inline std::optional<bool> OriginalTownFogDiagnosticEnabledCpu(
    const OriginalTownPostPolicyInputsCpu& input)
{
    if (!input.diagnosticRequested || !input.townTestActive || !input.playing ||
        !input.worldMap || !input.islandWalk || !input.goldenwakeWorldLoaded ||
        input.townVisualLab || input.townWorldLightLab || input.goldenwakeWalkLab ||
        input.cloudDiagnosticView != 0) return false;
    if (input.activeIslandIndex < 0 ||
        static_cast<std::size_t>(input.activeIslandIndex) >= input.islandCount ||
        input.activeIslandIndex != input.landedIslandIndex || !input.activeIslandGoldenwake) return false;
    if (!input.worldLightingLoaded.has_value()) return std::nullopt;
    return *input.worldLightingLoaded && input.worldLightingActive &&
        input.worldLightingWorldSeed == input.worldSeed &&
        input.worldLightingIslandIndex == input.activeIslandIndex;
}

struct OriginalTownPostPolicyResolutionCpu
{
    std::optional<int> shadowQuality;
    std::optional<OriginalTownFogProfileSelectionCpu> fogProfile;
    std::optional<bool> fogDiagnostic;
    std::optional<unsigned> cloudDivisor;
    bool Resolved() const noexcept
    {
        return shadowQuality.has_value() && fogProfile.has_value() &&
            fogDiagnostic.has_value() && cloudDivisor.has_value();
    }
};

inline OriginalTownPostPolicyResolutionCpu ResolveOriginalTownPostPoliciesCpu(
    const OriginalTownPostPolicyInputsCpu& input)
{
    // Original Render: TownShadowAudit then Profile::BeginFrame, then
    // Diagnostic::BeginFrame. Divisor is resolved separately for allocation.
    OriginalTownPostPolicyResolutionCpu result;
    result.shadowQuality = ResolveOriginalTownShadowQualityCpu(input);
    result.fogProfile = SelectOriginalTownFogProfileCpu(input);
    result.fogDiagnostic = OriginalTownFogDiagnosticEnabledCpu(input);
    result.cloudDivisor = ResolveOriginalCloudVolumeDivisorCpu(input);
    return result;
}

struct OriginalTownPostPolicyObservationStateCpu
{
    int previousShadowQuality = 0;
    std::uint64_t shadowQualityHistoryCuts = 0;
};

// FogState is OriginalPostTownFogStateCpu. Keeping it as an input/output value
// lets the existing exact post Bind/finiteness stage reuse the SAME prior
// Profile/Diagnostic state without adding another native history copy.
template<class FogState>
struct OriginalTownPostPolicyObservationCpu
{
    OriginalTownPostPolicyResolutionCpu resolution;
    OriginalTownPostPolicyObservationStateCpu nextState;
    FogState nextFogState;
    bool shadowQualityHistoryCut = false, profileHistoryCut = false, diagnosticHistoryCut = false;
    bool unresolvedSource = false, invalidateHistory = false;
};

template<class FogState>
inline OriginalTownPostPolicyObservationCpu<FogState> ObserveOriginalTownPostPoliciesCpu(
    const OriginalTownPostPolicyInputsCpu& input,
    const OriginalTownPostPolicyObservationStateCpu& state, const FogState& fogState)
{
    OriginalTownPostPolicyObservationCpu<FogState> result{};
    result.resolution = ResolveOriginalTownPostPoliciesCpu(input);
    result.nextState = state;
    result.nextFogState = fogState;
    if (result.resolution.shadowQuality.has_value() &&
        *result.resolution.shadowQuality != state.previousShadowQuality)
    {
        result.shadowQualityHistoryCut = true;
        result.nextState.previousShadowQuality = *result.resolution.shadowQuality;
        ++result.nextState.shadowQualityHistoryCuts;
    }
    if (result.resolution.fogProfile.has_value() &&
        result.resolution.fogProfile->selectedProfile != fogState.previousProfile)
    {
        result.profileHistoryCut = true;
        result.nextFogState.previousProfile = result.resolution.fogProfile->selectedProfile;
        ++result.nextFogState.profileHistoryCuts;
    }
    if (result.resolution.fogDiagnostic.has_value() &&
        *result.resolution.fogDiagnostic != fogState.previousDiagnosticEnabled)
    {
        result.diagnosticHistoryCut = true;
        result.nextFogState.previousDiagnosticEnabled = *result.resolution.fogDiagnostic;
        ++result.nextFogState.diagnosticHistoryCuts;
    }
    result.unresolvedSource = !result.resolution.Resolved();
    result.invalidateHistory = result.shadowQualityHistoryCut || result.profileHistoryCut ||
        result.diagnosticHistoryCut || result.unresolvedSource;
    // Publish these CPU observations even on menu/no-draw exits. Invalidate
    // cloudHistoryValid when requested, but advance NO GPU ping-pong index,
    // camera/weather history, valid bit or temporal frame counter here. The
    // actual successful atmosphere/tag-3 submission still owns advancement.
    return result;
}
} // namespace PirateRender
