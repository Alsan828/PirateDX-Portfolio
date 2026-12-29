#pragma once

// Include after the weather and scene-lighting CPU helpers. This contract owns
// the four original b0 scene-lighting vectors plus a separately published
// current-rain vector. Cloud-shadow parameters are resolved separately by
// ConfigureRenderVolumetricClouds at the active pass boundary.
#include "pirate_render_scene_lighting_source_cpu.h"
#include "rendering/atmosphere/pirate_fog_surface_lighting_cpu.h"

struct NativeSceneLightingFrameCpu
{
    XMFLOAT4 lightDirection{};
    XMFLOAT4 lightColorIntensity{};
    XMFLOAT4 lightingParams{};
    XMFLOAT4 materialParams{};
    XMFLOAT4 rainSurfaceParams{};
};

// Canonical ConfigureRenderSceneLighting calculation for BOTH backends,
// without writing render globals or touching a device. SampleWeatherFieldCpu reads
// the current CPU weather field, so the caller must use the same game frame,
// focus and clock as the DX11 main pass.
inline NativeSceneLightingFrameCpu ResolveNativeSceneLightingFrameCpu(
    const XMFLOAT3& focusPosition,
    float gameClock,
    const WeatherState& weather,
    const NativeSceneLightingFrameCpuOptions& options)
{
    NativeSceneLightingFrameCpu frame{};
    if (options.editorView || !options.sceneLightingEnabled)
    {
        // DisableRenderSceneLighting's four b0 vectors. Its separate cloud
        // shadow vector remains owned by the caller.
        frame.lightDirection = {0.0f, 1.0f, 0.0f, 0.0f};
        frame.lightColorIntensity = {1.0f, 1.0f, 1.0f, 0.0f};
        frame.lightingParams = {0.0f, 0.0f, 0.0f, 0.0f};
        frame.materialParams = {
            options.pbrMaterialsEnabled ? 1.0f : 0.0f,
            options.materialWearEnabled ? 1.0f : 0.0f,
            0.0f,
            options.heavyFogProfile ? 1.0f : 0.0f};
        return frame;
    }

    const WeatherFieldSample localField = SampleWeatherFieldCpu({focusPosition.x, focusPosition.z});
    const CloudState localCloud = ResolveCloudState(localField);
    const RainState localRain = ResolveRainState(localField, localCloud);
    frame.rainSurfaceParams = {Clamp01(localRain.precipitation), 0.0f, 0.0f, 0.0f};
    const LightingState localLighting = ResolveLightingState(localField, localCloud, localRain);
    const auto fogLighting = ResolveFogSurfaceLightingWeightsCpu(ResolveFogState(localField).nearSurfaceDensity);
    const float pressure = Clamp01(localCloud.cloudMass * 0.62f + localRain.visibilityLoss * 0.38f);
    const XMFLOAT3 sunDirection = WeatherSunWorldDirection(gameClock);
    const XMFLOAT3 moonDirection = WeatherMoonWorldDirection(gameClock);
    const float moonPhaseLight = WeatherMoonPhaseIllumination(WeatherMoonPhase(gameClock));
    const float sunVisible = WeatherDirectSunStrength(weather, sunDirection);
    const float moonVisible = WeatherMoonVisible(weather) * Clamp01(moonDirection.y * 2.5f + 0.08f) * (0.24f + moonPhaseLight * 0.76f);
    const bool useMoon = sunVisible < 0.05f && moonVisible > 0.01f;
    const XMFLOAT3 lightDirection = NormalizeDirection(useMoon ? moonDirection : sunDirection);
    const float lightElevationMask = useMoon
        ? SmoothStep01((lightDirection.y - 0.025f) / 0.16f)
        : SmoothStep01((lightDirection.y + 0.035f) / 0.155f);
    const XMFLOAT3 sunColor = WeatherSunColor(weather);
    const XMFLOAT3 moonColor = LerpColor(Color(0.46f, 0.54f, 0.72f), Color(0.72f, 0.78f, 0.92f), moonPhaseLight);
    const XMFLOAT3 lightColor = useMoon ? moonColor : sunColor;
    const float cloudTransmittance = localLighting.sunTransmittance;
    const float unattenuatedDirectIntensity = options.sceneLightingEnabled
        ? ((useMoon
                ? moonVisible * 0.34f
                : sunVisible * (0.38f + cloudTransmittance * 0.62f)) *
               (useMoon ? lightElevationMask : 1.0f) +
            weather.lightning * 0.65f)
        : 0.0f;
    // Preserve sun/moon selection and lightning. Fog reduces only the steady
    // directional source; cloud and sky lighting keep their existing recipe.
    const float lightningIntensity = options.sceneLightingEnabled ? weather.lightning * 0.65f : 0.0f;
    const float directIntensity = fogLighting.directTransmission == 1.0f
        ? unattenuatedDirectIntensity
        : (unattenuatedDirectIntensity - lightningIntensity) * fogLighting.directTransmission + lightningIntensity;
    const float nightDarkness = std::clamp(options.nightDarkness, 0.0f, 2.0f);
    const float ambientIntensity = options.sceneLightingEnabled
        ? std::max(
            0.018f,
            0.40f * weather.day * (1.0f - weather.twilight * 0.46f) +
                0.072f * weather.twilight +
                0.075f * moonVisible +
                0.060f * weather.lightning +
                0.038f * weather.fog +
                0.026f * localRain.precipitation -
                0.095f * pressure -
                0.055f * localLighting.ambientSuppression -
                weather.night * 0.045f * nightDarkness +
                fogLighting.daylightFill * weather.day)
        : 1.0f;
    const float unattenuatedShadowStrength = (options.sceneLightingEnabled && options.sceneShadowsEnabled)
        ? Clamp01((useMoon ? 0.46f : 0.88f) * lightElevationMask * (1.0f - localCloud.cloudMass * 0.38f - localField.convection * 0.23f - pressure * 0.29f) * (unattenuatedDirectIntensity > 0.025f ? 1.0f : 0.0f))
        : 0.0f;
    // CSM preparation, caster drawing and water's raw sun visibility all require
    // strength > .001. Fade artistic contrast without disabling real occlusion
    // (which would otherwise allow sun glints through the ship). Never raise an
    // originally disabled / weaker shadow above that gate.
    const float shadowStrength = unattenuatedShadowStrength > 0.001f
        ? std::max(unattenuatedShadowStrength * fogLighting.shadowContrast,
            std::min(unattenuatedShadowStrength, 0.002f))
        : unattenuatedShadowStrength;
    // Keep the DX11 penumbra arithmetic in the same order.
    const float shadowSoftness = Clamp01(
        0.10f +
        localCloud.cloudMass * 0.34f +
        pressure * 0.42f +
        weather.fog * 0.20f +
        weather.twilight * 0.12f +
        (useMoon ? 0.24f : 0.0f));
    const float nightAmount = Clamp01(weather.night * nightDarkness);

    // Projection and receiver depth span remain the CSM pass's responsibility.
    frame.lightDirection = {lightDirection.x, lightDirection.y, lightDirection.z, shadowSoftness};
    frame.lightColorIntensity = {lightColor.x, lightColor.y, lightColor.z, directIntensity};
    frame.lightingParams = {
        ambientIntensity,
        shadowStrength,
        nightAmount,
        options.sceneLightingEnabled ? 1.0f : 0.0f};
    frame.materialParams = {
        options.pbrMaterialsEnabled ? 1.0f : 0.0f,
        options.materialWearEnabled ? 1.0f : 0.0f,
        Clamp01(options.surfaceWetness),
        options.heavyFogProfile ? 1.0f : 0.0f};
    return frame;
}
