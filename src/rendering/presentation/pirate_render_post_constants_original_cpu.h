#pragma once

// Device-free extraction of the original Render post/atmosphere CPU producer.
// Nothing here certifies source completeness, GPU residency, or a submitted
// atmosphere frame. Native owners must supply the actual same-frame inputs.
#include <DirectXMath.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <tuple>
#include <type_traits>
#include <utility>
#include "rendering/atmosphere/pirate_render_cloud_lighting_original_cpu.h"
#include "rendering/atmosphere/pirate_cloud_altitude.h"
#include "rendering/atmosphere/pirate_environment_palette.h"
#include "rendering/atmosphere/pirate_environment_style.h"
#include "rendering/scene/pirate_render_sampling.h"
#include "rendering/scene/pirate_render_curved_frustum_cpu.h"

namespace PirateRender
{
using namespace DirectX;
inline constexpr int kOriginalPostTransientLightCount = 4;
inline constexpr int kOriginalPostLocalFogCount = 8;
inline constexpr int kOriginalPostCloudLightningCount = 4;
namespace OriginalPostCpuDetail
{
inline float Clamp01(float value) { return std::clamp(value, 0.0f, 1.0f); }
inline float SmoothStep01(float value)
{
    value = Clamp01(value);
    return value * value * (3.0f - 2.0f * value);
}
inline XMFLOAT2 Normalize2D(const XMFLOAT2& value, const XMFLOAT2& fallback)
{
    const float length = std::sqrt(value.x * value.x + value.y * value.y);
    if (length <= 0.0001f) return fallback;
    return {value.x / length, value.y / length};
}
} // namespace OriginalPostCpuDetail

struct OriginalAtmosphereSkyPaletteCpu
{
    XMFLOAT4 atmosphereSkyParams0, atmosphereSkyParams1, atmosphereSkyParams2, atmosphereSkyParams3;
    XMFLOAT4 nightSkyParams;
    XMFLOAT4 paletteHorizonTint, paletteSunsetTint, paletteNightTint, paletteSunTint;
};
template<class Constants, class Weather, class Field, class Cloud, class Rain, class Fog, class Source>
inline void AssignOriginalAtmosphereSkyPaletteCpu(Constants& postCb, const Weather& postWeather,
    const Field& postWeatherField, const Cloud& postCloudState, const Rain& postRainState,
    const Fog& postFogState, Source& source)
{
    using OriginalPostCpuDetail::Clamp01;
    postCb.paletteHorizonTint=EnvironmentPalette::AsConstant(EnvironmentPalette::settings.skyHorizon);
    postCb.paletteSunsetTint=EnvironmentPalette::AsConstant(EnvironmentPalette::settings.skySunset);
    postCb.paletteNightTint=EnvironmentPalette::AsConstant(EnvironmentPalette::settings.skyNight);
    postCb.paletteSunTint=EnvironmentPalette::AsConstant(EnvironmentPalette::settings.sun);
    // RGB retains the global palette. Unused W lanes carry style strengths
    // without changing either the post or water constant-buffer layout.
    postCb.paletteHorizonTint.w=EnvironmentStyle::active[EnvironmentStyle::Sky];
    postCb.paletteSunsetTint.w=EnvironmentStyle::active[EnvironmentStyle::Air];
    postCb.paletteNightTint.w=EnvironmentStyle::CloudPigment();
    const auto skyWeather=EnvironmentStyle::SkyWeather(postWeather);
    postCb.atmosphereSkyParams0 = {
        skyWeather.skyColor.x,
        skyWeather.skyColor.y,
        skyWeather.skyColor.z,
        postWeather.day};
    postCb.atmosphereSkyParams1 = {
        skyWeather.hazeColor.x,
        skyWeather.hazeColor.y,
        skyWeather.hazeColor.z,
        postWeather.twilight};
    postCb.atmosphereSkyParams2 = {
        postCloudState.cloudMass,
        Clamp01(postWeatherField.convection * 0.72f + postWeatherField.instability * 0.28f),
        postWeather.night,
        postWeather.lightning};
    postCb.atmosphereSkyParams3 = {
        postFogState.nearSurfaceDensity,
        postRainState.precipitation,
        postWeather.stars,
        Clamp01(postCloudState.cloudMass * 0.62f + postRainState.visibilityLoss * 0.38f)};
    const float nightSkyRotation = source.WeatherNightSkyRotation(postWeather, source.GameClockSeconds());
    postCb.nightSkyParams = {
        source.WeatherMilkyWayVisibility(postWeather, source.GameClockSeconds()),
        std::sin(nightSkyRotation),
        std::cos(nightSkyRotation),
        source.WeatherMoonPhaseIllumination(source.WeatherMoonPhase(source.GameClockSeconds())) * source.WeatherMoonVisible(postWeather)};
}

struct OriginalPostConstantsCpu
{
    XMMATRIX inverseProjection;
    XMMATRIX inverseView;
    XMMATRIX previousViewProjection;
    XMFLOAT4 cameraPositionTime;
    XMFLOAT4 temporalParams0; // enabled, history valid, history weight, reserved
    XMFLOAT4 previousCloudAdvectionParams; // previous low xy, previous high xy
    XMFLOAT4 fogColor;
    XMFLOAT4 fogParams;
    XMFLOAT4 volumeFogParams;
    XMFLOAT4 fogSunDirection;
    XMFLOAT4 fogSunColorIntensity;
    XMFLOAT4 fogAmbientColor;
    XMFLOAT4 fogNoiseParams;
    XMFLOAT4 fogShadowParams;
    XMFLOAT4 fogPhysicalParams;
    XMFLOAT4 localLightPositionRadius;
    XMFLOAT4 localLightColorIntensity;
    XMFLOAT4 localLightParams;
    XMFLOAT4 postFogParams;
    XMFLOAT4 volumetricLightParams;
    XMFLOAT4 volumetricCloudParams0;
    XMFLOAT4 volumetricCloudParams1;
    XMFLOAT4 sunsetQualityParams; // quality, unused y, town fog zero-skip experiment, debug buffer view
    XMFLOAT4 stylizedEdgeParams;
    XMFLOAT4 stylizedCurvatureParams;
    XMFLOAT4 stylizedTuningParams;
    XMFLOAT4 screenWaterParams;
    XMFLOAT4 screenRainParams;
    XMFLOAT4 weatherWindParams;
    XMFLOAT4 lowCloudWindParams; // integrated advection xy, direction xy
    XMFLOAT4 highCloudWindParams; // integrated advection xy, direction xy
    XMFLOAT4 lightningPositionIntensity; // world-space cloud emission center xyz, pulse w
    XMFLOAT4 atmosphereSkyParams0; // base sky rgb, daylight
    XMFLOAT4 atmosphereSkyParams1; // horizon rgb, twilight
    XMFLOAT4 atmosphereSkyParams2; // cloud, storm, night, lightning
    XMFLOAT4 atmosphereSkyParams3; // fog, rain, stars, overcast pressure
    XMFLOAT4 nightSkyParams; // Milky Way visibility, sky rotation sin/cos, moon illumination
    XMFLOAT4 weatherFrontParams; // direction xz, directional influence, local coverage
    XMFLOAT4 weatherFogCellParams; // projected distance, projected radius, density, visibility
    XMFLOAT4 weatherFieldDebugParams; // view, revision, change metric, CPU/GPU upload error
    XMFLOAT4 weatherFieldWorldParams; // world limit, span, inverse span, resolution
    XMFLOAT4 cloudRegimeDebugParams; // isolated generator view, convection skip, high-cloud enable/intensity
    XMFLOAT4 cloudDiagnosticParams; // view, field interpolation alpha, local visibility, shape diagnostic bits
    XMFLOAT4 weatherResolveParams0; // cloud dry/moist, deck moisture/coverage
    XMFLOAT4 weatherResolveParams1; // deck convection suppression, convection base/instability, cumulus base
    XMFLOAT4 weatherResolveParams2; // cumulus deck suppression/instability, condensate moisture range
    XMFLOAT4 weatherResolveParams3; // rain instability range, rain convection range
    XMFLOAT4 weatherResolveParams4; // stratiform moisture range, stratiform instability range
    XMFLOAT4 weatherResolveParams5; // fog moisture range, convection/instability suppression
    XMFLOAT4 weatherResolveParams6; // fog coverage range/suppression, deck moisture gate
    XMFLOAT4 transientEffectLightPositionRadius[kOriginalPostTransientLightCount];
    XMFLOAT4 transientEffectLightColorIntensity[kOriginalPostTransientLightCount];
    XMFLOAT4 localFogPositionRadius[kOriginalPostLocalFogCount];
    XMFLOAT4 localFogColorDensity[kOriginalPostLocalFogCount];
    XMFLOAT4 localFogShapeParams[kOriginalPostLocalFogCount];
    XMFLOAT4 localFogControl;
    // screen xy, projected radius, shockwave strength
    XMFLOAT4 explosionScreenParams0;
    // exposure kick, chromatic aberration, style, active
    XMFLOAT4 explosionScreenParams1;
    XMFLOAT4 cloudVolumeReconstructionParams; // xyz: dimensions; w: packed manual rain/fog controls
    XMFLOAT4 lightningAdditionalPositionIntensity[kOriginalPostCloudLightningCount - 1];
    XMFLOAT4 paletteHorizonTint, paletteSunsetTint, paletteNightTint, paletteSunTint;
    XMFLOAT4 renderStepControls;
    XMFLOAT4 cloudLodDistanceControls;
    XMFLOAT4 cloudHighDistanceControls;
    XMFLOAT4 cloudDistanceLodControls;
    XMFLOAT4 marineUniformField; // uploaded RGBA16F decoded to float
    XMFLOAT4 marineUniformCloud; // positive cloud mass validates the cached field and regimes
};
static_assert(sizeof(OriginalPostConstantsCpu) == 108 * 16, "Post b0 contains 108 registers");
static_assert(offsetof(OriginalPostConstantsCpu, marineUniformField) == 106 * 16, "Retain existing post registers for the R4 shaders");
static_assert(offsetof(OriginalPostConstantsCpu, cloudDistanceLodControls) == 105 * 16,
    "Append cloud distance LOD after the existing post constants");
static_assert(offsetof(OriginalPostConstantsCpu, volumeFogParams) == 17 * 16, "Original pass-tag register");
static_assert(offsetof(OriginalPostConstantsCpu, cloudVolumeReconstructionParams) == 94 * 16, "Original final register");
static_assert(offsetof(OriginalPostConstantsCpu, lightningAdditionalPositionIntensity) == 95 * 16, "Append cloud discharge registers");

// These are post-boundary values, not the smaller main-mesh fog packet.
// In original Render, fogParams has already been changed by DisableRenderDepthFog.
// The three volumetric fields, primary local light, transient lights and local
// fog all need their original current producers, even when their result is zero.
struct OriginalPostEnvironmentCpu
{
    XMFLOAT4 fogColor, fogParams, fogSunDirection, fogSunColorIntensity;
    XMFLOAT4 fogAmbientColor, fogNoiseParams, fogShadowParams, fogPhysicalParams;
    XMFLOAT4 localLightPositionRadius, localLightColorIntensity, localLightParams;
    XMFLOAT4 volumetricLightParams, volumetricCloudParams0, volumetricCloudParams1;
    std::array<XMFLOAT4, kOriginalPostTransientLightCount> transientEffectLightPositionRadius;
    std::array<XMFLOAT4, kOriginalPostTransientLightCount> transientEffectLightColorIntensity;
    std::array<XMFLOAT4, kOriginalPostLocalFogCount> localFogPositionRadius;
    std::array<XMFLOAT4, kOriginalPostLocalFogCount> localFogColorDensity;
    std::array<XMFLOAT4, kOriginalPostLocalFogCount> localFogShapeParams;
    XMFLOAT4 localFogControl;
};
struct OriginalPostHistoryCpu
{
    bool cloudHistoryValid = false; // actual completed atmosphere history, NOT target allocation
    bool cloudVolumeValid = false; // actual original coefficient history, NOT resource-readable
    XMFLOAT4X4 previousCloudViewProjection{};
    XMFLOAT3 previousCloudCameraPosition{};
    XMFLOAT3 previousCloudForward{0.0f, 0.0f, 1.0f};
    XMFLOAT2 previousCloudLowAdvection{}, previousCloudHighAdvection{};
    std::uint32_t previousCloudWeatherRevision = 0;
    float previousCloudLightning = 0;
    int previousCloudFlow = -1, previousCloudScene = -1, previousCloudMode = -1;
    std::uint64_t cloudTemporalFrameIndex = 0;
};
struct OriginalPostControlsCpu
{
    std::uint32_t sceneWidth, sceneHeight, windowWidth, windowHeight;
    int requestedCloudDivisor; // original High=2; explicit town profile may request 4
    bool temporalResourcesReady; // actual temporal shader/resources, not metadata
    bool editorView;
    int weatherFieldResolution;
    float pi;
    bool cloudSunZeroWorkEnabled=false;
    CurvedFrustumInputsCpu curvature{}; // same-frame display map, captured by the render host
};
struct OriginalPostTownFogPolicyCpu
{
    int selectedProfile = 0, reason = 0; // original TownFogProfile::Reason values
    bool diagnosticEnabled = false;
};
struct OriginalPostTownFogStateCpu
{
    int previousProfile = 0;
    bool previousDiagnosticEnabled = false;
    std::uint64_t profileHistoryCuts = 0, diagnosticHistoryCuts = 0;
};
struct OriginalPostTownFogFrameCpu
{
    OriginalPostTownFogStateCpu nextState{};
    int effective = 0, reason = 0, originalQuality = -1, originalSteps = 0, budgetSteps = 0;
    bool profileHistoryCut = false, diagnosticHistoryCut = false, heavy = false, distant = false;
};
template<class Constants>
inline OriginalPostTownFogFrameCpu ApplyOriginalPostTownFogCpu(
    Constants& cb, bool& historyValid, const OriginalPostTownFogStateCpu& state,
    const OriginalPostTownFogPolicyCpu& policy)
{
    using OriginalPostCpuDetail::Clamp01;
    OriginalPostTownFogFrameCpu record{};
    record.nextState = state;
    record.reason = policy.reason;
    int profile = policy.selectedProfile;
    const bool finite = std::isfinite(cb.sunsetQualityParams.x) && std::isfinite(cb.volumeFogParams.w) &&
        std::isfinite(cb.weatherFogCellParams.z) && std::isfinite(cb.weatherFogCellParams.w) &&
        std::isfinite(cb.weatherFogCellParams.z * cb.weatherFogCellParams.w);
    if (!finite && profile != 0) { profile = 0; record.reason = 9; }
    if (profile != state.previousProfile)
    {
        historyValid = false;
        record.profileHistoryCut = true;
        ++record.nextState.profileHistoryCuts;
        record.nextState.previousProfile = profile;
    }
    cb.sunsetQualityParams.y = static_cast<float>(profile);
    record.effective = profile;
    if (finite)
    {
        record.originalQuality = static_cast<int>(std::clamp(cb.sunsetQualityParams.x + 0.5f, 0.0f, 2.0f));
        record.heavy = Clamp01(cb.volumeFogParams.w) > 0.25f;
        record.distant = Clamp01(cb.weatherFogCellParams.z * cb.weatherFogCellParams.w) > 0.02f;
        const int quality = record.originalQuality;
        int steps = quality <= 0 ? 7 : (quality == 1 ? 10 : 16);
        if (record.heavy) steps = quality <= 0 ? 12 : (quality == 1 ? 15 : 16);
        if (record.distant) steps = std::max(steps, quality <= 0 ? 10 : (quality == 1 ? 13 : 16));
        record.originalSteps = steps;
        const int floor = std::max(record.heavy ? 12 : 7, record.distant ? 10 : 7);
        record.budgetSteps = profile == 1 ? std::min(steps, std::max(floor, (steps * 4 + 4) / 5)) : steps;
        if (cb.renderStepControls.w > 0.0f)
            record.budgetSteps = static_cast<int>(std::clamp(cb.renderStepControls.w, 4.0f, 64.0f));
    }
    // Diagnostic Bind still executes when profile Bind returns for nonfinite input.
    if (policy.diagnosticEnabled != state.previousDiagnosticEnabled)
    {
        historyValid = false;
        record.diagnosticHistoryCut = true;
        ++record.nextState.diagnosticHistoryCuts;
        record.nextState.previousDiagnosticEnabled = policy.diagnosticEnabled;
    }
    const unsigned bits = static_cast<unsigned>(cb.sunsetQualityParams.z) & ~4u;
    cb.sunsetQualityParams.z = static_cast<float>(bits | (policy.diagnosticEnabled ? 4u : 0u));
    return record;
}

template<class Constants, class Weather, class Rain>
struct OriginalPostFrameCpu
{
    Constants constants{};
    Weather postWeather;
    Rain postRainState;
    XMMATRIX currentViewProjection;
    XMFLOAT3 currentForward;
    float strongestLightning;
    bool cloudTemporalEnabled, temporalHistoryAccepted, historyValidAfterPolicies;
    bool cameraCut, sceneCut, weatherCut, lightningCut;
    OriginalPostTownFogFrameCpu townFog;
    // Candidate only: apply after actual successful atmosphere/history submission.
    // The GPU owner must set both valid flags from actual draws/retirement.
    OriginalPostHistoryCpu nextHistory;
};

// Cloud volume and water share the focus, render-space height and
// instantaneous radiance of every active stroke. Never transport a pulse
// through the whitewater history or estimate it from exposure.
template<class Game, class Source>
inline auto SceneCloudDischargesCpu(const Game& game, Source& source,
    const XMFLOAT3& eyePosition, const XMFLOAT3& postWeatherFocus,
    const XMFLOAT4& cloudLayer)
{
    using namespace OriginalPostCpuDetail;
    static_assert(std::tuple_size_v<decltype(game.lightningEvents)> == kOriginalPostCloudLightningCount,
        "CPU event pool and submitted cloud discharge slots must match");
    std::array<XMFLOAT4, kOriginalPostCloudLightningCount> discharges{};
    size_t dischargeCount = 0, strongestDischarge = 0;
    float strongestLightning = 0.0f;
    for (const auto& event : game.lightningEvents)
    {
        const float pulse = source.LightningPulseEnvelope(event);
        if (!event.active)
        {
            continue;
        }
        // Density samples actual world XZ. Anchor the wrapped event at the
        // weather focus; using the camera here would move/reseed the discharge
        // whenever an orbit camera moved around its ship/captain focus.
        const XMFLOAT3 scenePosition = source.LightningEventScenePosition(event, postWeatherFocus);
        const float dx = scenePosition.x - eyePosition.x;
        const float dz = scenePosition.z - eyePosition.z;
        const float trueDistance = std::sqrt(dx * dx + dz * dz);
        const float farFade = 1.0f - SmoothStep01((trueDistance - 2600.0f) / 1200.0f);
        const float apparentPulse = pulse * farFade;
        if (apparentPulse <= 0.0f)
        {
            continue;
        }
        // Emission occupies the actual cloud volume, not the old 390-unit sky
        // billboard projection. Place it inside the same support as view rays.
        const float layerDepth = std::max(cloudLayer.y,2.0f)*2.4f;
        const float heightFraction = .42f+float((event.seed>>16)&255u)/255.0f*.16f;
        discharges[dischargeCount] = {
            scenePosition.x,
            event.authoredCloud?scenePosition.y:cloudLayer.x+layerDepth*heightFraction,
            scenePosition.z,
            apparentPulse};
        if (apparentPulse > strongestLightning)
        {
            strongestLightning = apparentPulse;
            strongestDischarge = dischargeCount;
        }
        ++dischargeCount;
    }
    // Slot zero remains the strongest pulse for existing telemetry. Keep all
    // other live events, and clear unused slots each frame to avoid stale flashes.
    std::swap(discharges[0], discharges[strongestDischarge]);
    return discharges;
}

// Source methods are only the existing CPU weather/debug/gameplay functions.
// They are evaluated synchronously in original order; no Game or callback is retained.
// Source::TownFogPolicy must read the actual backend's original town activation,
// not an uninitialized DX11 renderer/town GPU owner.
template<class Constants = OriginalPostConstantsCpu, class Game, class Source>
inline auto BuildOriginalPostConstantsCpu(
    const Game& game, const OriginalPostHistoryCpu& previousHistory,
    const OriginalPostTownFogStateCpu& townFogState,
    const OriginalPostEnvironmentCpu& environment, const OriginalPostControlsCpu& controls,
    const XMMATRIX& view, const XMMATRIX& projection, const XMFLOAT3& eyePosition,
    float timeSeconds, Source& source)
{
    using namespace OriginalPostCpuDetail;
    using SceneKind = std::decay_t<decltype(game.scene)>;
    using PlayerMode = std::decay_t<decltype(game.mode)>;
    auto history = previousHistory;
    const bool editorView = controls.editorView;
    Constants postCb{};
    postCb.renderStepControls = RenderSampling::Constants();
    if(PiratePrologue::Active() && (PiratePrologue::Stage()==5 ||
        (PiratePrologue::Stage()==8 && PiratePrologue::Elapsed()<18.f))){
        auto& steps=postCb.renderStepControls;
        steps.y=std::min(steps.y,.72f);
        steps.z=std::min(steps.z,.60f);
        if(steps.w==0)steps.w=6.f;
    }
    postCb.cloudLodDistanceControls = RenderSampling::CloudLodDistanceConstants();
    postCb.cloudHighDistanceControls = RenderSampling::CloudHighDistanceConstants();
    postCb.cloudHighDistanceControls.z = game.debugCloudCirrocumulus && game.debugCloudCirrusRework ? 1.0f : 0.0f;
    postCb.cloudHighDistanceControls.w = game.debugCloudMetricAltitude ? PirateCloudAltitude::WorldUnitsPerMetre : 0.0f;
    postCb.cloudDistanceLodControls = RenderSampling::CloudDistanceLodConstants();
    postCb.cloudDistanceLodControls.z = game.debugCloudVisibilityOptimization ? 1.0f : 0.0f;
    const XMMATRIX currentViewProjection = view * projection;
    const XMMATRIX inverseView = XMMatrixInverse(nullptr, view);
    XMVECTOR currentForwardVector = XMVector3Normalize(XMVector3TransformNormal(
        XMVectorSet(0.0f, 0.0f, 1.0f, 0.0f),
        inverseView));
    XMFLOAT3 currentForward{};
    XMStoreFloat3(&currentForward, currentForwardVector);
    postCb.inverseProjection = XMMatrixTranspose(XMMatrixInverse(nullptr, projection));
    postCb.inverseView = XMMatrixTranspose(inverseView);
    postCb.previousViewProjection = XMMatrixTranspose(
        history.cloudHistoryValid
            ? XMLoadFloat4x4(&history.previousCloudViewProjection)
            : currentViewProjection);
    postCb.cameraPositionTime = {eyePosition.x, eyePosition.y, eyePosition.z, timeSeconds};
    postCb.temporalParams0 = {0.0f, 0.0f, 0.0f, 0.0f};
    postCb.previousCloudAdvectionParams = {
        history.previousCloudLowAdvection.x,
        history.previousCloudLowAdvection.y,
        history.previousCloudHighAdvection.x,
        history.previousCloudHighAdvection.y};
    postCb.fogColor = environment.fogColor;
    postCb.fogParams = environment.fogParams;
    postCb.fogSunDirection = environment.fogSunDirection;
    postCb.fogSunColorIntensity = environment.fogSunColorIntensity;
    postCb.fogAmbientColor = environment.fogAmbientColor;
    postCb.fogNoiseParams = environment.fogNoiseParams;
    postCb.fogNoiseParams.w = source.EditorSeaFogRouteC();
    postCb.fogShadowParams = environment.fogShadowParams;
    postCb.fogPhysicalParams = environment.fogPhysicalParams;
    postCb.localLightPositionRadius = environment.localLightPositionRadius;
    postCb.localLightColorIntensity = environment.localLightColorIntensity;
    postCb.localLightParams = environment.localLightParams;
    const auto postWeather = source.WeatherStateAtTime(source.GameClockSeconds());
    const XMFLOAT3 postWeatherFocus = source.WeatherSampleFocusPosition();
    const auto postWeatherField = source.SampleWeatherFieldCpu({postWeatherFocus.x, postWeatherFocus.z});
    const auto postCloudState = source.ResolveCloudState(postWeatherField);
    const auto postRainState = source.ResolveRainState(postWeatherField, postCloudState);
    const auto postFogState = source.ResolveFogState(postWeatherField);
    const bool heavyFogProfile = source.DebugHeavyFogProfile();
    const bool thinFogProfile = source.DebugThinFogProfile();
    const int sunsetFxQuality = source.DebugSunsetFxQuality();
    const float volumeStrength = (editorView) ? 0.0f : source.WeatherVolumeFogStrength(postWeather);
    const bool postOceanScaleView = game.scene == SceneKind::WorldMap && game.mode == PlayerMode::ShipSteering;
    postCb.volumeFogParams = {volumeStrength > 0.02f ? 1.0f : 0.0f, timeSeconds, volumeStrength, heavyFogProfile ? 1.0f : 0.0f};
    postCb.volumetricLightParams = environment.volumetricLightParams;
    postCb.volumetricCloudParams0 = environment.volumetricCloudParams0;
    postCb.volumetricCloudParams1 = environment.volumetricCloudParams1;
    AssignOriginalAtmosphereSkyPaletteCpu(postCb,postWeather,postWeatherField,
        postCloudState,postRainState,postFogState,source);
    postCb.weatherFrontParams = {0.0f, 1.0f, 0.0f, Clamp01(game.currentWeatherBlend.weight)};
    postCb.weatherFogCellParams = {260.0f, 90.0f, 0.0f, 0.0f};
    const auto& frontBlend = game.targetWeatherBlend;
    if (frontBlend.dominantIndex >= 0 && frontBlend.dominantIndex < game.weatherBlobCount)
    {
        const auto& frontBlob = game.weatherBlobs[static_cast<size_t>(frontBlend.dominantIndex)];
        const XMFLOAT3 weatherFocus = source.WeatherSampleFocusPosition();
        const XMFLOAT2 wrappedDelta = source.WeatherBlobWrappedDelta(frontBlob, {weatherFocus.x, weatherFocus.z});
        const XMFLOAT2 towardFront = Normalize2D({-wrappedDelta.x, -wrappedDelta.y}, frontBlob.windDirection);
        const float localCoverage = Clamp01(game.currentWeatherBlend.weight);
        const float directionalInfluence = Clamp01(
            frontBlend.dominantWeight *
            (0.42f + frontBlob.cloudDarkness * 0.58f) *
            (1.0f - SmoothStep01((localCoverage - 0.08f) / 0.72f)));
        postCb.weatherFrontParams = {
            towardFront.x,
            towardFront.y,
            directionalInfluence,
            localCoverage};
        const float physicalDistance = std::sqrt(wrappedDelta.x * wrappedDelta.x + wrappedDelta.y * wrappedDelta.y);
        using WeatherBlobType = std::decay_t<decltype(frontBlob.type)>;
        if (frontBlob.type == WeatherBlobType::FogBank)
        {
            const float fogProjectedDistance = std::min(physicalDistance, 280.0f);
            const float fogProjectionScale = fogProjectedDistance / std::max(physicalDistance, 0.001f);
            const float fogProjectedRadius = std::clamp(frontBlob.radius * fogProjectionScale, 42.0f, 168.0f);
            postCb.weatherFogCellParams = {
                fogProjectedDistance,
                fogProjectedRadius,
                Clamp01(frontBlob.fog * 0.82f + frontBlob.cloudDarkness * 0.20f),
                Clamp01(frontBlend.dominantWeight * (0.48f + frontBlob.fog * 0.52f))};
        }
    }
    const float weatherFieldLimit = source.WeatherFieldWorldLimit();
    postCb.weatherFieldDebugParams = {
        static_cast<float>(game.debugWeatherFieldView),
        static_cast<float>(game.weatherFieldRevision & 0xffffu),
        game.weatherFieldChangeMetric,
        game.weatherFieldProbe.cpuGpuMaxError};
    postCb.weatherFieldWorldParams = {
        weatherFieldLimit,
        weatherFieldLimit * 2.0f,
        1.0f / std::max(weatherFieldLimit * 2.0f, 1.0f),
        static_cast<float>(controls.weatherFieldResolution)};
    postCb.cloudRegimeDebugParams = {
        static_cast<float>(game.debugCloudMorphologyView),
        0.015f,
        1.0f,
        1.0f};
    postCb.cloudDiagnosticParams = {
        static_cast<float>(game.debugCloudDiagnosticView),
        source.WeatherFieldInterpolationWeight(),
        game.localEnvironment.visibility,
        static_cast<float>((game.debugCloudRawAtmosphere ? 4 : 0) |
            (game.debugCloudBeamReconstruction ? 8 : 0) |
            (game.debugCloudLayoutEmptySkip ? 16 : 0) |
            (std::clamp(game.debugCloudQuality, 0, 2) << 5) |
            (controls.cloudSunZeroWorkEnabled ? 128 : 0) |
            (game.debugCloudUnErodedBody ? 512 : 0) |
            (std::clamp(game.debugCloudDevelopment, 0, 3) << 10) |
            (game.debugCloudContinuousDistance ? 4096 : 0) |
            (game.debugCloudCutReconstructionCandidate ? 8192 : 0) |
            (game.debugCloudSingleNativeSample ? 16384 : 0) |
            (game.debugCloudEdgeAA ? 32768 : 0) |
            (game.debugCloudLobeDetail ? 65536 : 0) |
            (game.debugCloudCirrusRework ? 131072 : 0) |
            (game.debugCloudStormRework ? 262144 : 0) |
            (game.debugCloudStormTopTrim ? 1048576 : 0) | (game.debugCloudBankAltitude ? 2097152 : 0) |
            (game.debugCloudStormDepthLimit ? 4194304 : 0) | (game.debugCloudBankHeightSpread ? 524288 : 0))};
    const int manualWeather = postWeatherField.manualRain >= 0.0f && postWeatherField.manualFog >= 0.0f ?
        (1<<20) | (static_cast<int>(std::round(Clamp01(postWeatherField.manualRain)*1000.0f))) |
        (static_cast<int>(std::round(Clamp01(postWeatherField.manualFog)*1000.0f))<<10) : 0;
    postCb.cloudVolumeReconstructionParams = {static_cast<float>(controls.requestedCloudDivisor),0,0,static_cast<float>(manualWeather)};
    const auto& resolve = source.WeatherResolve();
    postCb.weatherResolveParams0 = {resolve.cloudMassDry, resolve.cloudMassMoist, resolve.deckMoisture, resolve.deckCoverage};
    postCb.weatherResolveParams1 = {resolve.deckConvectionSuppression, resolve.convectionBase, resolve.convectionInstability, resolve.cumulusBase};
    postCb.weatherResolveParams2 = {resolve.cumulusDeckSuppression, resolve.cumulusInstability, resolve.condensateMoistureLow, resolve.condensateMoistureHigh};
    postCb.weatherResolveParams3 = {resolve.rainInstabilityLow, resolve.rainInstabilityHigh, resolve.rainConvectionLow, resolve.rainConvectionHigh};
    postCb.weatherResolveParams4 = {resolve.stratiformMoistureLow, resolve.stratiformMoistureHigh, resolve.stratiformInstabilityLow, resolve.stratiformInstabilityHigh};
    postCb.weatherResolveParams5 = {resolve.fogMoistureLow, resolve.fogMoistureHigh, resolve.fogConvectionSuppression, resolve.fogInstabilitySuppression};
    postCb.weatherResolveParams6 = {
        resolve.fogCoverageLow,
        resolve.fogCoverageHigh,
        resolve.fogCoverageSuppression,
        resolve.deckMoistureGate};
    postCb.sunsetQualityParams = {
        static_cast<float>(sunsetFxQuality),
        0.0f,
        (source.TownFogZeroSkipEnabled() ? 1.0f : 0.0f) + (source.TownFogZeroLightSkipEnabled() ? 2.0f : 0.0f),
        0.0f};
    postCb.stylizedEdgeParams = {
        game.debugStylizedEdgesEnabled ? 1.0f : 0.0f,
        static_cast<float>(game.debugStylizedEdgeMode),
        1.0f / static_cast<float>(controls.sceneWidth),
        1.0f / static_cast<float>(controls.sceneHeight)};
    postCb.stylizedCurvatureParams = {
        game.debugStylizedConvexLightEnabled ? 1.0f : 0.0f,
        game.debugStylizedConcaveDarkEnabled ? 1.0f : 0.0f,
        game.debugStylizedConvexStrength,
        game.debugStylizedConcaveStrength};
    postCb.stylizedTuningParams = {
        game.debugStylizedDepthThreshold,
        game.debugStylizedNormalThreshold,
        game.debugStylizedEdgeStrength,
        static_cast<float>(game.debugStylizedVirtualGrid)};
    postCb.screenWaterParams = {
        Clamp01(game.screenWaterSplash),
        Clamp01(game.screenWaterWetness),
        std::clamp(game.screenWaterSide, -1.0f, 1.0f),
        game.screenWaterSeed};
    postCb.screenRainParams = {
        Clamp01(postRainState.precipitation * game.rainExposure),
        Clamp01(postRainState.lightningEligibility * game.rainExposure),
        Clamp01(source.LocalWeatherWind(postWeather)),
        0.0f};
    {
        const XMFLOAT2 windDirection = Normalize2D(game.windDirection, source.OceanWindDirection(source.GameClockSeconds()));
        // The rendered view may be a free/fixed camera rather than the stored
        // gameplay yaw. Project wind using the same view as the world rain.
        XMFLOAT3 cameraRight{};
        XMStoreFloat3(&cameraRight, XMVector3Normalize(inverseView.r[0]));
        postCb.screenRainParams.w = std::clamp(
            windDirection.x * cameraRight.x + windDirection.y * cameraRight.z,
            -1.0f,
            1.0f);
        postCb.weatherWindParams = {
            windDirection.x,
            windDirection.y,
            Clamp01(std::max(
                source.LocalWeatherWind(postWeather),
                game.windStrength)),
            Clamp01(game.windTurbulence)};
        const auto& cloudWind = game.atmosphericWind;
        postCb.lowCloudWindParams = {
            cloudWind.lowCloud.advection.x,
            cloudWind.lowCloud.advection.y,
            cloudWind.lowCloud.direction.x,
            cloudWind.lowCloud.direction.y};
        postCb.highCloudWindParams = {
            cloudWind.highCloud.advection.x,
            cloudWind.highCloud.advection.y,
            cloudWind.highCloud.direction.x,
            cloudWind.highCloud.direction.y};
    }
    const auto discharges=SceneCloudDischargesCpu(game,source,eyePosition,
        postWeatherFocus,postCb.volumetricCloudParams1);
    const float strongestLightning=discharges[0].w;
    postCb.lightningPositionIntensity = discharges[0];
    for (size_t i = 1; i < discharges.size(); ++i)
        postCb.lightningAdditionalPositionIntensity[i - 1] = discharges[i];
    const bool temporalResourcesReady = controls.temporalResourcesReady;
    const bool cloudTemporalEnabled =
        game.debugCloudTemporalEnabled && controls.requestedCloudDivisor > 1 && !game.debugCloudRawAtmosphere &&
        game.debugCloudDiagnosticView == 0 && temporalResourcesReady;
    const float cameraDx = eyePosition.x - history.previousCloudCameraPosition.x;
    const float cameraDy = eyePosition.y - history.previousCloudCameraPosition.y;
    const float cameraDz = eyePosition.z - history.previousCloudCameraPosition.z;
    const float cameraTranslation = std::sqrt(
        cameraDx * cameraDx + cameraDy * cameraDy + cameraDz * cameraDz);
    const float forwardDot = std::clamp(
        currentForward.x * history.previousCloudForward.x +
            currentForward.y * history.previousCloudForward.y +
            currentForward.z * history.previousCloudForward.z,
        -1.0f,
        1.0f);
    // Cloud curvature now depends only on the horizontal eye position.
    // Turning/rolling the camera no longer reshapes the volume and can use
    // ordinary reprojection. Moving its radial origin still changes the
    // integral differently at each depth, so discard that old history.
    bool curvedCloudOriginChanged = controls.curvature.enabled &&
        (eyePosition.x != history.previousCloudCameraPosition.x ||
         eyePosition.z != history.previousCloudCameraPosition.z);
    if (curvedCloudOriginChanged && RenderSampling::cloudHistoryWhileMoving && game.debugCloudMetricAltitude)
    {
        // The metric cloud shell has radius R. Moving its tangent origin by d
        // shifts a projected cloud point by at most 2*f*k*(d + d*d/8)/R pixels,
        // independent of range. The shaders reproject with the previous origin,
        // so keep history while that residual stays below 1/16 scene pixel.
        const float px = std::abs(controls.curvature.projectionX);
        const float py = std::abs(controls.curvature.projectionY);
        if (px > .1f && py > .1f)
        {
            const float horizontal = std::sqrt(cameraDx*cameraDx + cameraDz*cameraDz);
            const float focal = .5f * std::max(controls.sceneWidth*px, controls.sceneHeight*py);
            const float viewportFactor = 1.0f + 1.0f/(px*px) + 1.0f/(py*py);
            constexpr float radius = 6371000.0f * PirateCloudAltitude::WorldUnitsPerMetre;
            const float pixelError = 2.0f*focal*viewportFactor*(horizontal + horizontal*horizontal/8.0f)/radius;
            curvedCloudOriginChanged = !(pixelError < .0625f);
        }
    }
    const bool cameraCut = cameraTranslation > 18.0f || forwardDot < 0.64f || curvedCloudOriginChanged;
    const bool sceneCut =
        history.previousCloudFlow != static_cast<int>(game.flow) ||
        history.previousCloudScene != static_cast<int>(game.scene) ||
        history.previousCloudMode != static_cast<int>(game.mode);
    const bool weatherRevisionChanged =
        history.previousCloudWeatherRevision != game.weatherFieldRevision;
    const float temporalWeatherChange = weatherRevisionChanged
        ? Clamp01(game.weatherFieldChangeMetric)
        : 0.0f;
    const bool weatherCut = weatherRevisionChanged && temporalWeatherChange > 0.18f;
    const bool lightningCut =
        std::max(strongestLightning, history.previousCloudLightning) > 0.002f;
    const auto townFog = ApplyOriginalPostTownFogCpu(
        postCb, history.cloudHistoryValid, townFogState, source.TownFogPolicy());
    // CloudVolume prepares its own coefficient targets below.
    const bool temporalHistoryAccepted =
        cloudTemporalEnabled &&
        history.cloudVolumeValid && history.cloudHistoryValid &&
        !cameraCut && !sceneCut && !weatherCut && !lightningCut;
    // Cloud-only reprojection accumulates a new stratified phase each frame.
    postCb.temporalParams0 = {
        cloudTemporalEnabled ? 1.0f : 0.0f,
        temporalHistoryAccepted ? 1.0f : 0.0f,
        0.86f,
        cloudTemporalEnabled ? static_cast<float>(history.cloudTemporalFrameIndex % 1024) * 0.61803399f : 0.0f};
    for (int i = 0; i < kOriginalPostTransientLightCount; ++i)
    {
        postCb.transientEffectLightPositionRadius[static_cast<size_t>(i)] = environment.transientEffectLightPositionRadius[static_cast<size_t>(i)];
        postCb.transientEffectLightColorIntensity[static_cast<size_t>(i)] = environment.transientEffectLightColorIntensity[static_cast<size_t>(i)];
    }
    for (int i = 0; i < kOriginalPostLocalFogCount; ++i)
    {
        postCb.localFogPositionRadius[static_cast<size_t>(i)] = environment.localFogPositionRadius[static_cast<size_t>(i)];
        postCb.localFogColorDensity[static_cast<size_t>(i)] = environment.localFogColorDensity[static_cast<size_t>(i)];
        postCb.localFogShapeParams[static_cast<size_t>(i)] = environment.localFogShapeParams[static_cast<size_t>(i)];
    }
    postCb.localFogControl = environment.localFogControl;
    postCb.explosionScreenParams0 = {};
    postCb.explosionScreenParams1 = {};
    float bestShockScore = 0.0f;
    float strongestExposureKick = 0.0f;
    for (const auto& explosion : game.explosions)
    {
        if(!explosion.EmitsBlastLight())continue;
        const float cameraDistance = source.Length3D(source.Sub3D(explosion.position, eyePosition));
        const float distanceAttenuation = 1.0f / (1.0f + cameraDistance * 0.055f);
        float flashPeak = 1.0f;
        const auto timing = source.ExplosionTimingFor(explosion.style);
        float shockStrength = explosion.pressure;
        using ExplosionStyle = std::decay_t<decltype(explosion.style)>;
        switch (explosion.style)
        {
        case ExplosionStyle::Incendiary: flashPeak = 0.68f; shockStrength *= 0.55f; break;
        case ExplosionStyle::Electrical: flashPeak = 1.28f; shockStrength *= 0.78f; break;
        case ExplosionStyle::BlackPowder: flashPeak = 0.92f; break;
        case ExplosionStyle::GroundImpact: flashPeak = 0.42f; shockStrength *= 0.82f; break;
        case ExplosionStyle::RockImpact: flashPeak = 0.54f; shockStrength *= 0.90f; break;
        default: break;
        }
        const float shockT = (explosion.age - timing.shockDelay) / timing.shockDuration;
        if (explosion.age >= timing.flash && (shockT < 0.0f || shockT >= 1.0f)) continue;
        const XMFLOAT3 displayPosition = CurvedWorldRenderPointCpu(controls.curvature, explosion.position);
        const XMVECTOR renderWorldPosition = XMLoadFloat3(&displayPosition);
        const XMVECTOR projected = XMVector3Project(
            renderWorldPosition,
            0.0f, 0.0f,
            static_cast<float>(std::max<std::uint32_t>(controls.windowWidth, 1)),
            static_cast<float>(std::max<std::uint32_t>(controls.windowHeight, 1)),
            0.0f, 1.0f,
            projection, view, XMMatrixIdentity());
        XMFLOAT3 screen{};
        XMStoreFloat3(&screen, projected);
        XMFLOAT3 viewPosition{};
        XMStoreFloat3(&viewPosition, XMVector3TransformCoord(renderWorldPosition, view));
        if (viewPosition.z <= 0.05f || screen.z < 0.0f || screen.z > 1.0f) continue;
        const float screenX = screen.x / static_cast<float>(std::max<std::uint32_t>(controls.windowWidth, 1));
        const float screenY = screen.y / static_cast<float>(std::max<std::uint32_t>(controls.windowHeight, 1));
        const float visibility = Clamp01(1.0f - std::max(std::abs(screenX - 0.5f), std::abs(screenY - 0.5f)) * 1.6f);
        const float flashEnvelope = 1.0f - SmoothStep01(Clamp01(explosion.age / timing.flash));
        strongestExposureKick = std::max(strongestExposureKick,
            flashPeak * explosion.intensity * flashEnvelope * flashEnvelope * distanceAttenuation * distanceAttenuation * visibility);
        if (shockT < 0.0f || shockT >= 1.0f) continue;

        XMFLOAT4X4 projectionData{};
        XMStoreFloat4x4(&projectionData, projection);
        const float expansion = source.ExplosionShockExpansion(shockT, explosion.pressure);
        const float projectedRadius = std::clamp(
            explosion.radius * expansion * std::abs(projectionData._22) / (2.0f * viewPosition.z),
            0.012f,
            0.72f);
        const float envelope = std::sin(shockT * controls.pi) * (1.0f - shockT * 0.42f);
        const float score = shockStrength * envelope * distanceAttenuation;
        if (score <= bestShockScore) continue;
        bestShockScore = score;
        postCb.explosionScreenParams0 = {
            screen.x / static_cast<float>(std::max<std::uint32_t>(controls.windowWidth, 1)),
            screen.y / static_cast<float>(std::max<std::uint32_t>(controls.windowHeight, 1)),
            projectedRadius,
            score};
        postCb.explosionScreenParams1.z = static_cast<float>(explosion.style);
        postCb.explosionScreenParams1.w = 1.0f;
    }
    postCb.explosionScreenParams1.x = std::clamp(strongestExposureKick, 0.0f, 1.35f);
    postCb.explosionScreenParams1.y = bestShockScore * 0.72f;
    const float fogPresetWeight = source.DebugWeatherPresetWeight(5);
    const float presetFogDistance = 172.0f + (210.0f - 172.0f) * fogPresetWeight;
    const float presetFogDensity = 0.90f + (1.28f - 0.90f) * fogPresetWeight;
    postCb.postFogParams = {
        postOceanScaleView ? (heavyFogProfile ? 470.0f : (thinFogProfile ? 460.0f : 420.0f)) : (heavyFogProfile ? 210.0f : (thinFogProfile ? 280.0f : presetFogDistance)),
        (heavyFogProfile ? 1.42f : (thinFogProfile ? 0.48f : presetFogDensity)) * (postOceanScaleView ? (heavyFogProfile ? 0.72f : (thinFogProfile ? 0.46f : 0.62f)) : 1.0f),
        source.EditorSeaFogRouteA(),
        source.EditorSeaFogRouteB()};
    if (game.debugCloudVisibilityOptimization)
    {
        // RaymarchFog discards density <= .0001. Bound the two weather media
        // to .00004 each and stay above the support of every local source.
        const float wet = Clamp01(postCb.volumeFogParams.x) * Clamp01(postCb.volumeFogParams.z);
        const float heightScale = std::max({.18f, postCb.fogPhysicalParams.y,
            (1.55f+2.55f*wet)*std::max(postCb.postFogParams.w,.24f)});
        const float weatherGain = 5.0f * wet * std::max(postCb.postFogParams.y,.1f);
        float ceiling = postCb.fogPhysicalParams.z + 1.8f +
            heightScale * std::log(std::max(weatherGain/.00004f,1.0f));
        const float bank = Clamp01(postCb.weatherFogCellParams.z) * Clamp01(postCb.weatherFogCellParams.w);
        if (bank > .001f)
        {
            const float bankHeight = 17.5f + .10f*std::max(postCb.weatherFogCellParams.y,18.0f);
            ceiling = std::max(ceiling,.5f + bankHeight*std::log(std::max(2.0f*bank/.00004f,1.0f)));
        }
        const int count = std::clamp(static_cast<int>(postCb.localFogControl.x+.5f),0,8);
        for (int i=0; i<count; ++i)
        {
            const auto& emitter = postCb.localFogPositionRadius[i];
            ceiling = std::max(ceiling,emitter.y + std::max(emitter.w,.05f) *
                std::max(postCb.localFogShapeParams[i].y,.10f));
        }
        postCb.cloudDistanceLodControls.w = ceiling + 1.0f;
    }
    OriginalPostHistoryCpu nextHistory = history;
    // Invalidation may be published immediately; advancement cannot be.
    nextHistory.cloudHistoryValid = false;
    nextHistory.cloudVolumeValid = false;
    XMStoreFloat4x4(&nextHistory.previousCloudViewProjection, currentViewProjection);
    nextHistory.previousCloudCameraPosition = eyePosition;
    nextHistory.previousCloudForward = currentForward;
    nextHistory.previousCloudLowAdvection = game.atmosphericWind.lowCloud.advection;
    nextHistory.previousCloudHighAdvection = game.atmosphericWind.highCloud.advection;
    nextHistory.previousCloudWeatherRevision = game.weatherFieldRevision;
    nextHistory.previousCloudLightning = strongestLightning;
    nextHistory.previousCloudFlow = static_cast<int>(game.flow);
    nextHistory.previousCloudScene = static_cast<int>(game.scene);
    nextHistory.previousCloudMode = static_cast<int>(game.mode);
    ++nextHistory.cloudTemporalFrameIndex;
    return OriginalPostFrameCpu<Constants, std::decay_t<decltype(postWeather)>, std::decay_t<decltype(postRainState)>>{
        postCb, postWeather, postRainState, currentViewProjection, currentForward, strongestLightning,
        cloudTemporalEnabled, temporalHistoryAccepted, history.cloudHistoryValid,
        cameraCut, sceneCut, weatherCut, lightningCut, townFog, nextHistory};
}

template<class Game, class Weather, class Source>
inline XMFLOAT4 BuildOriginalVolumetricLightCpu(const Game& game, const Weather& weather, Source& source)
{
    using namespace OriginalPostCpuDetail;
    const auto& local = game.localEnvironment;
    const float localCloudCover = local.initialized ? local.cloud.cloudMass : weather.cloudCover;
    const float localRain = local.initialized ? local.rain.precipitation : weather.rain;
    const float localFog = local.initialized ? local.fog.nearSurfaceDensity : weather.fog;
    const float localStorm = local.initialized
        ? Clamp01(local.field.convection * local.field.instability)
        : weather.storm;
    const bool heavyFogProfile = source.DebugHeavyFogProfile();
    const bool thinFogProfile = source.DebugThinFogProfile();
    const int sunsetFxQuality = source.DebugSunsetFxQuality();
    const float pressure = game.localEnvironment.initialized
        ? game.localEnvironment.lighting.ambientSuppression
        : source.WeatherOvercastPressure(weather);
    const float qualityIntensity =
        sunsetFxQuality <= 0 ? 0.72f :
        sunsetFxQuality == 1 ? 0.92f :
        1.0f;
    const XMFLOAT3 sunDirection = source.WeatherSunWorldDirection(source.GameClockSeconds());
    const float sunWindow = source.WeatherDirectSunStrength(weather, sunDirection);
    // Crepuscular shafts need both direct sun and actual breaks in the cloud
    // sheet.  Driving them directly from cloud cover made a saturated deck
    // produce stronger shafts than broken cloud, exposing the coarse fog-light
    // mask as oval contours and screen-sized wedges.
    const float cloudBreaks = Clamp01(
        localCloudCover * (0.72f + (1.0f - localStorm) * 0.28f));
    const float brokenCloudWindow =
        SmoothStep01((localCloudCover - 0.24f) / 0.24f) *
        (1.0f - SmoothStep01((localCloudCover - 0.72f) / 0.22f));
    const float shaftSunWindow = sunWindow * brokenCloudWindow;
    const float cloudOcclusion = Clamp01(0.24f + cloudBreaks * 0.96f + localFog * 0.18f + localRain * 0.10f);
    const float twilightBoost = 1.0f + weather.twilight * 0.38f;
    const float profileBoost = heavyFogProfile ? 1.55f : (thinFogProfile ? 0.56f : 0.92f);
    const float enabled = game.debugVolumetricLightEnabled ? 1.0f : 0.0f;
    const float intensity = enabled * shaftSunWindow * cloudBreaks * twilightBoost * profileBoost * qualityIntensity *
        (1.0f - localStorm * 0.30f) * (1.0f - pressure * 0.72f);
    return {
        enabled,
        intensity,
        cloudOcclusion,
        heavyFogProfile ? 1.0f : 0.0f};
}

struct OriginalVolumetricCloudParametersCpu
{
    XMFLOAT4 clouds0{}, clouds1{}, sceneShadow{};
};
template<class Game, class Weather, class Source>
inline OriginalVolumetricCloudParametersCpu BuildOriginalVolumetricCloudsCpu(const Game& game, const Weather& weather, Source& source)
{
    using namespace OriginalPostCpuDetail;
    const auto& local = game.localEnvironment;
    const float localCloudCover = local.initialized ? local.cloud.cloudMass : weather.cloudCover;
    const float localRain = local.initialized ? local.rain.precipitation : weather.rain;
    const float localStorm = local.initialized
        ? Clamp01(local.field.convection * local.field.instability)
        : weather.storm;
    const float localWind = local.initialized ? local.surfaceWind : weather.wind;
    const bool heavyFogProfile = source.DebugHeavyFogProfile();
    const int cloudQuality = std::clamp(game.debugCloudQuality, 0, 2);
    const float pressure = local.initialized
        ? local.lighting.ambientSuppression
        : source.WeatherOvercastPressure(weather);
    const float qualityDensity =
        cloudQuality <= 0 ? 0.74f :
        cloudQuality == 1 ? 0.92f :
        1.0f;
    const float enabled = game.debugVolumetricCloudsEnabled ? 1.0f : 0.0f;
    const float overcastDeck = SmoothStep01((localCloudCover - 0.62f) / 0.32f);
    const float cloudType = Clamp01(
        localStorm * 0.78f + localRain * 0.34f + pressure * 0.28f + overcastDeck * 0.28f);
    // Coverage chooses how many cloud systems exist.  It must not also fill the
    // complete layer, otherwise every overcast transition turns into a flat lid.
    const float coverageSignal = Clamp01(
        localCloudCover * (heavyFogProfile ? 1.04f : 0.92f) +
        pressure * 0.10f + localStorm * 0.04f);
    // A coverage value of one collapses every vertical family into a single
    // ceiling. Preserve synoptic seams even in the storm preset; density and
    // extinction still make the remaining cloud bodies fully overcast locally.
    const float coverage = std::min(coverageSignal, heavyFogProfile ? 0.96f : 0.93f);
    const float density = enabled * Clamp01(
        0.14f + coverage * 0.68f + localRain * 0.22f + localStorm * 0.26f +
        pressure * 0.14f + overcastDeck * 0.16f) * qualityDensity;
    // Maritime clouds need a stable condensation level and substantially more
    // room above it than the old shallow noise slab. Weather cells vary the
    // cloud tops in the shader; the base remains comparatively level over sea.
    const float baseHeight = 48.0f + weather.day * 8.0f - pressure * 10.0f -
        localStorm * 7.0f - localRain * 4.0f - overcastDeck * 12.0f;
    // One trial controls both this storm-only base expansion and shader crown
    // growth. Coverage/overcast depth, density, wind and storm lighting remain.
    const float stormThickness = game.debugCloudStormDepthLimit ? 0.0f : localStorm * 42.0f;
    const float thickness = 36.0f + coverage * 28.0f + pressure * 28.0f +
        stormThickness + overcastDeck * 18.0f + (heavyFogProfile ? 8.0f : 0.0f);
    const float windStrength = std::max(localWind, game.windStrength);
    const float windSpeed = 0.018f + windStrength * 0.056f + localStorm * 0.040f + game.windGust * 0.010f;
    const float heavyProfile = Clamp01((heavyFogProfile ? 0.60f : 0.0f) + pressure * 0.64f +
        localStorm * 0.32f + localRain * 0.18f + overcastDeck * 0.38f);
    // The field sample now provides the actual local shadow amount. Keep this
    // as a daylight master gain so a distant cell can cast a shadow even while
    // the camera is still in globally clear conditions.
    const float shadowStrength = enabled * 0.88f * (1.0f - weather.night * 0.72f);
    const XMFLOAT2 windDir = game.windDirection;

    OriginalVolumetricCloudParametersCpu result;
    result.clouds0 = {enabled, coverage, density, cloudType};
    result.clouds1 = {game.debugCloudMetricAltitude ? PirateCloudAltitude::LowBaseWorld(baseHeight) : baseHeight,
                      thickness, windSpeed, heavyProfile};
    result.sceneShadow = {
        windDir.x,
        windDir.y,
        1.0f / std::max(source.WeatherFieldWorldLimit() * 2.0f, 1.0f),
        shadowStrength};
    return result;
}


struct OriginalPostPreparedCpu
{
    OriginalPostConstantsCpu constants{};
    OriginalPostHistoryCpu nextHistory{};
    OriginalPostTownFogFrameCpu townFog{};
    OriginalCloudLightingPreparedCpu lighting{};
    bool cloudTemporalEnabled = false, temporalHistoryAccepted = false;
    bool historyValidAfterPolicies = false;
    bool cameraCut = false, sceneCut = false, weatherCut = false, lightningCut = false;
};
// CPU capture only. This intentionally has no Ready/full-weather certificate.
// A native draw owner must apply lighting stability exactly where original
// PrepareLayer uses BindLighting, then upload the final b0/b9 and commit only
// the state corresponding to an actual GPU atmosphere/history submission.
template<class Weather, class Rain>
inline OriginalPostPreparedCpu StageOriginalPostPreparedCpu(
    const OriginalPostFrameCpu<OriginalPostConstantsCpu, Weather, Rain>& post,
    const OriginalCloudLightingPreparedCpu& lighting)
{
    OriginalPostPreparedCpu result;
    result.constants = post.constants;
    result.nextHistory = post.nextHistory;
    result.townFog = post.townFog;
    result.lighting = lighting;
    result.cloudTemporalEnabled = post.cloudTemporalEnabled;
    result.temporalHistoryAccepted = post.temporalHistoryAccepted;
    result.historyValidAfterPolicies = post.historyValidAfterPolicies;
    result.cameraCut = post.cameraCut;
    result.sceneCut = post.sceneCut;
    result.weatherCut = post.weatherCut;
    result.lightningCut = post.lightningCut;
    return result;
}


// This state is initialized once by the original render owner. Original
// WorldMap/editor branches do NOT invoke UpdateTransientEffectLightingAndFog;
// they retain this state. Recompute only at the original eligible boundary.
struct OriginalPostTransientFogStateCpu
{
    std::array<XMFLOAT4, kOriginalPostTransientLightCount> transientEffectLightPositionRadius{};
    std::array<XMFLOAT4, kOriginalPostTransientLightCount> transientEffectLightColorIntensity{};
    std::array<XMFLOAT4, kOriginalPostLocalFogCount> localFogPositionRadius{};
    std::array<XMFLOAT4, kOriginalPostLocalFogCount> localFogColorDensity{};
    std::array<XMFLOAT4, kOriginalPostLocalFogCount> localFogShapeParams{};
    XMFLOAT4 localFogControl{};
};

// Submission-time equality of the complete original CPU inputs/products.
// Compare bool/integer state fieldwise; byte equality is reserved for the
// original tightly packed float registers, never structure padding.
inline bool SameOriginalPostHistoryCpu81b(const OriginalPostHistoryCpu& a,
    const OriginalPostHistoryCpu& b) noexcept
{
    return a.cloudHistoryValid==b.cloudHistoryValid && a.cloudVolumeValid==b.cloudVolumeValid &&
        std::memcmp(&a.previousCloudViewProjection,&b.previousCloudViewProjection,sizeof(a.previousCloudViewProjection))==0 &&
        std::memcmp(&a.previousCloudCameraPosition,&b.previousCloudCameraPosition,sizeof(a.previousCloudCameraPosition))==0 &&
        std::memcmp(&a.previousCloudForward,&b.previousCloudForward,sizeof(a.previousCloudForward))==0 &&
        std::memcmp(&a.previousCloudLowAdvection,&b.previousCloudLowAdvection,sizeof(a.previousCloudLowAdvection))==0 &&
        std::memcmp(&a.previousCloudHighAdvection,&b.previousCloudHighAdvection,sizeof(a.previousCloudHighAdvection))==0 &&
        a.previousCloudWeatherRevision==b.previousCloudWeatherRevision && a.previousCloudLightning==b.previousCloudLightning &&
        a.previousCloudFlow==b.previousCloudFlow && a.previousCloudScene==b.previousCloudScene &&
        a.previousCloudMode==b.previousCloudMode && a.cloudTemporalFrameIndex==b.cloudTemporalFrameIndex;
}
inline bool SameOriginalPostTownFogStateCpu81b(const OriginalPostTownFogStateCpu& a,
    const OriginalPostTownFogStateCpu& b) noexcept
{
    return a.previousProfile==b.previousProfile && a.previousDiagnosticEnabled==b.previousDiagnosticEnabled &&
        a.profileHistoryCuts==b.profileHistoryCuts && a.diagnosticHistoryCuts==b.diagnosticHistoryCuts;
}
inline bool SameOriginalCloudLightingStateCpu81b(const OriginalCloudLightingStateCpu& a,
    const OriginalCloudLightingStateCpu& b) noexcept
{
    return std::memcmp(&a.last,&b.last,sizeof(a.last))==0 && a.historyValid==b.historyValid &&
        a.selectedMoon==b.selectedMoon && a.cuts==b.cuts && a.heightVariation==b.heightVariation;
}
inline bool SameOriginalPostControlsCpu81b(const OriginalPostControlsCpu& a,
    const OriginalPostControlsCpu& b) noexcept
{
    return a.sceneWidth==b.sceneWidth && a.sceneHeight==b.sceneHeight && a.windowWidth==b.windowWidth &&
        a.windowHeight==b.windowHeight && a.requestedCloudDivisor==b.requestedCloudDivisor &&
        a.temporalResourcesReady==b.temporalResourcesReady && a.editorView==b.editorView &&
        a.weatherFieldResolution==b.weatherFieldResolution && a.pi==b.pi &&
        a.cloudSunZeroWorkEnabled==b.cloudSunZeroWorkEnabled &&
        a.curvature.enabled==b.curvature.enabled &&
        a.curvature.eye.x==b.curvature.eye.x && a.curvature.eye.y==b.curvature.eye.y && a.curvature.eye.z==b.curvature.eye.z &&
        a.curvature.right.x==b.curvature.right.x && a.curvature.right.y==b.curvature.right.y && a.curvature.right.z==b.curvature.right.z &&
        a.curvature.up.x==b.curvature.up.x && a.curvature.up.y==b.curvature.up.y && a.curvature.up.z==b.curvature.up.z &&
        a.curvature.forward.x==b.curvature.forward.x && a.curvature.forward.y==b.curvature.forward.y && a.curvature.forward.z==b.curvature.forward.z &&
        a.curvature.projectionY==b.curvature.projectionY && a.curvature.projectionX==b.curvature.projectionX;
}
inline bool SameOriginalPostTownFogPolicyCpu81b(const OriginalPostTownFogPolicyCpu& a,
    const OriginalPostTownFogPolicyCpu& b) noexcept
{
    return a.selectedProfile==b.selectedProfile && a.reason==b.reason && a.diagnosticEnabled==b.diagnosticEnabled;
}
inline bool SameOriginalPostTransientFogStateCpu81b(const OriginalPostTransientFogStateCpu& a,
    const OriginalPostTransientFogStateCpu& b) noexcept
{
    static_assert(sizeof(OriginalPostTransientFogStateCpu)==
        (2*kOriginalPostTransientLightCount+3*kOriginalPostLocalFogCount+1)*sizeof(XMFLOAT4));
    return std::memcmp(&a,&b,sizeof(a))==0;
}
inline bool SameOriginalPostPreparedCpu81b(const OriginalPostPreparedCpu& a,
    const OriginalPostPreparedCpu& b) noexcept
{
    const auto& x=a.townFog;const auto& y=b.townFog;
    const auto& l=a.lighting;const auto& r=b.lighting;
    return std::memcmp(&a.constants,&b.constants,sizeof(a.constants))==0 &&
        SameOriginalPostHistoryCpu81b(a.nextHistory,b.nextHistory) &&
        SameOriginalPostTownFogStateCpu81b(x.nextState,y.nextState) &&
        x.effective==y.effective && x.reason==y.reason && x.originalQuality==y.originalQuality &&
        x.originalSteps==y.originalSteps && x.budgetSteps==y.budgetSteps &&
        x.profileHistoryCut==y.profileHistoryCut && x.diagnosticHistoryCut==y.diagnosticHistoryCut &&
        x.heavy==y.heavy && x.distant==y.distant &&
        std::memcmp(&l.constants,&r.constants,sizeof(l.constants))==0 &&
        SameOriginalCloudLightingStateCpu81b(l.nextState,r.nextState) &&
        l.change==r.change && l.temporalWeightScale==r.temporalWeightScale &&
        l.directionCut==r.directionCut && l.cut==r.cut &&
        a.cloudTemporalEnabled==b.cloudTemporalEnabled && a.temporalHistoryAccepted==b.temporalHistoryAccepted &&
        a.historyValidAfterPolicies==b.historyValidAfterPolicies && a.cameraCut==b.cameraCut &&
        a.sceneCut==b.sceneCut && a.weatherCut==b.weatherCut && a.lightningCut==b.lightningCut;
}
template<class Game, class Source>
inline OriginalPostTransientFogStateCpu BuildOriginalTransientEffectLightingAndFogCpu(
    const Game& game, float timeSeconds, float pi, Source& source)
{
    using namespace OriginalPostCpuDetail;
    OriginalPostTransientFogStateCpu result{};
    for (int i = 0; i < kOriginalPostTransientLightCount; ++i)
    {
        result.transientEffectLightPositionRadius[static_cast<size_t>(i)] = {};
        result.transientEffectLightColorIntensity[static_cast<size_t>(i)] = {};
    }
    int lightCount = 0;
    for (int i = 0; i < kOriginalPostLocalFogCount; ++i)
    {
        result.localFogPositionRadius[static_cast<size_t>(i)] = {};
        result.localFogColorDensity[static_cast<size_t>(i)] = {};
        result.localFogShapeParams[static_cast<size_t>(i)] = {};
    }
    int localFogCount = 0;
    for (auto it = game.explosions.rbegin(); it != game.explosions.rend() && lightCount < kOriginalPostTransientLightCount; ++it)
    {
        const auto& explosion = *it;
        if(!explosion.EmitsBlastLight())continue;
        using ExplosionStyle = std::decay_t<decltype(explosion.style)>;
        using ExplosionSurfaceKind = std::decay_t<decltype(explosion.surface)>;
        const auto timing = source.ExplosionTimingFor(explosion.style);
        const bool electrical = explosion.style == ExplosionStyle::Electrical;
        if (explosion.age > (electrical ? 0.30f : timing.fireDelay + timing.fireDuration + timing.flash)) continue;
        const float flash = electrical ? source.ExplosionDischargePulse(explosion.age) : 1.0f - SmoothStep01(Clamp01(explosion.age / timing.flash));
        const float fireT = Clamp01((explosion.age - timing.fireDelay) / std::max(timing.fireDuration, 0.001f));
        const float fireGlow = std::sin(fireT * pi) * (1.0f - fireT) * explosion.heat;
        XMFLOAT3 color = explosion.style == ExplosionStyle::Electrical ? XMFLOAT3(0.46f, 0.74f, 1.0f) :
            XMFLOAT3(1.0f, 0.34f + flash * 0.58f, 0.055f + flash * 0.73f);
        const float flashEnergy = (6.0f + explosion.pressure * 12.0f) * flash * flash;
        const float intensity = explosion.intensity * (flashEnergy + fireGlow * 6.0f);

        if (intensity <= 0.015f)
        {
            continue;
        }
        result.transientEffectLightPositionRadius[static_cast<size_t>(lightCount)] = {
            explosion.position.x,
            explosion.position.y + explosion.radius * 0.32f,
            explosion.position.z,
            explosion.radius * 3.4f};
        result.transientEffectLightColorIntensity[static_cast<size_t>(lightCount)] = {color.x, color.y, color.z, intensity};
        ++lightCount;
    }
    for (auto it=game.navalCannonDischarges.rbegin();
        it!=game.navalCannonDischarges.rend() && lightCount<kOriginalPostTransientLightCount;++it)
    {
        const float age=timeSeconds-it->started;
        if (age<0 || age>0.12f) continue;
        const float flash=1.0f-SmoothStep01(age/0.12f);
        result.transientEffectLightPositionRadius[static_cast<size_t>(lightCount)]={it->muzzle.x,it->muzzle.y,it->muzzle.z,3.2f};
        result.transientEffectLightColorIntensity[static_cast<size_t>(lightCount)]={1.0f,0.66f,0.26f,8.0f*flash*flash};
        ++lightCount;
    }
    for (auto it = game.explosions.rbegin(); it != game.explosions.rend() && localFogCount < kOriginalPostLocalFogCount; ++it)
    {
        const auto& explosion = *it;
        if(explosion.waterOnly)continue;
        using ExplosionStyle = std::decay_t<decltype(explosion.style)>;
        using ExplosionSurfaceKind = std::decay_t<decltype(explosion.surface)>;
        if (explosion.surface == ExplosionSurfaceKind::Water)
        {
            const float mistAge = explosion.age - 0.18f;
            const float mistT = Clamp01(mistAge / (explosion.style == ExplosionStyle::Electrical ? 3.6f : 5.4f));
            const float density = SmoothStep01(Clamp01(mistAge / 0.55f)) * (1.0f - SmoothStep01(mistT)) * 0.24f;
            if (density <= 0.01f) continue;
            result.localFogPositionRadius[static_cast<size_t>(localFogCount)] = {
                explosion.position.x + game.windDirection.x * mistAge * game.windStrength * 0.65f,
                explosion.position.y + explosion.radius * 0.40f + mistAge * 0.20f,
                explosion.position.z + game.windDirection.y * mistAge * game.windStrength * 0.65f,
                explosion.radius * (0.60f + mistT * 0.65f)};
            result.localFogColorDensity[static_cast<size_t>(localFogCount)] = {0.68f, 0.82f, 0.86f, density};
            result.localFogShapeParams[static_cast<size_t>(localFogCount)] = {1.30f, 0.62f, 0.22f, 2.0f};
            ++localFogCount;
            continue;
        }
        const auto timing = source.ExplosionTimingFor(explosion.style);
        const float smokeAge = explosion.age - timing.smokeDelay;
        const float smokeT = Clamp01(smokeAge / timing.smokeDuration);
        if (smokeAge <= 0.0f || smokeT >= 1.0f) continue;
        const bool metal = explosion.surface == ExplosionSurfaceKind::Metal;
        const bool mud = explosion.surface == ExplosionSurfaceKind::Mud;
        const bool wood = explosion.surface == ExplosionSurfaceKind::Wood;
        const bool electrical = explosion.style == ExplosionStyle::Electrical;
        const bool incendiary = explosion.style == ExplosionStyle::Incendiary;
        const float styleDensity = electrical ? 0.34f :
            (explosion.style == ExplosionStyle::BlackPowder ? 1.22f : (incendiary ? 0.86f : 1.0f));
        const float density = SmoothStep01(Clamp01(smokeAge / 0.35f)) * (1.0f - SmoothStep01(smokeT)) * (metal ? 0.13f : (mud ? 0.30f : 0.26f)) * styleDensity;
        if (density <= 0.01f) continue;
        const XMFLOAT3 color = electrical ? XMFLOAT3(0.28f, 0.42f, 0.62f) :
            (incendiary ? XMFLOAT3(0.22f, 0.15f, 0.11f) :
            (metal ? XMFLOAT3(0.29f, 0.30f, 0.31f) :
            (mud ? XMFLOAT3(0.24f, 0.17f, 0.12f) : (wood ? XMFLOAT3(0.38f, 0.31f, 0.24f) : XMFLOAT3(0.30f, 0.28f, 0.26f)))));
        const float drift = (smokeAge - (1.0f - std::exp(-smokeAge * 0.8f)) / 0.8f) * Clamp01(game.windStrength) * 1.5f;
        result.localFogPositionRadius[static_cast<size_t>(localFogCount)] = {
            explosion.position.x + game.windDirection.x * drift,
            explosion.position.y + explosion.radius * 0.24f + smokeAge * 0.46f,
            explosion.position.z + game.windDirection.y * drift, explosion.radius * (0.48f + smokeT * 0.72f)};
        result.localFogColorDensity[static_cast<size_t>(localFogCount)] = {color.x, color.y, color.z, density};
        result.localFogShapeParams[static_cast<size_t>(localFogCount)] = {1.0f + smokeT * 0.35f, mud ? 0.52f : 1.18f, explosion.yaw + smokeAge * 0.12f, 0.0f};
        ++localFogCount;
    }
    for (auto it = game.burningAreas.rbegin(); it != game.burningAreas.rend() && localFogCount < kOriginalPostLocalFogCount; ++it)
    {
        const auto& fire = *it;
        const float life = 1.0f - Clamp01(fire.age / fire.duration);
        result.localFogPositionRadius[static_cast<size_t>(localFogCount)] = {fire.position.x, fire.position.y + 0.90f + fire.age * 0.08f, fire.position.z, fire.radius * (0.62f + fire.age * 0.035f)};
        result.localFogColorDensity[static_cast<size_t>(localFogCount)] = {0.24f, 0.20f, 0.17f, life * 0.46f};
        result.localFogShapeParams[static_cast<size_t>(localFogCount)] = {0.78f, 1.48f, timeSeconds * 0.08f, 1.0f};
        ++localFogCount;
    }
    result.localFogControl = {static_cast<float>(localFogCount), timeSeconds, 1.0f, 0.0f};
    return result;
}

} // namespace PirateRender
