#pragma once

#include "pirate_render_mesh_inputs.h"
#include "pirate_render_mesh_wind_weather_cpu.h"
#include "rendering/effects/pirate_rain_surface_state.h"

// Legacy scene adapter. Capture at each call unless a local static list owns
// a stable pass snapshot; never cache this globally across frames or views.
inline PirateRender::MeshFrameInputs CaptureMeshFrameInputs(
    const XMMATRIX& view, const XMMATRIX& projection)
{
    PirateRender::MeshFrameInputs frame{};
    auto& cb = frame.common;
    cb.view = XMMatrixTranspose(view);
    cb.projection = XMMatrixTranspose(projection);
    cb.lightViewProjection = XMMatrixTranspose(g_renderLightViewProjection);
    cb.cameraPositionTime = {g_renderCameraPosition.x, g_renderCameraPosition.y, g_renderCameraPosition.z, g_renderFogNoiseParams.z};
    cb.fogColor = g_renderFogColor;
    cb.fogParams = g_renderFogParams;
    cb.fogSunDirection = g_renderFogSunDirection;
    cb.fogSunColorIntensity = g_renderFogSunColorIntensity;
    cb.fogAmbientColor = g_renderFogAmbientColor;
    cb.fogNoiseParams = g_renderFogNoiseParams;
    cb.fogShadowParams = g_renderFogShadowParams;
    cb.fogPhysicalParams = g_renderFogPhysicalParams;
    cb.localLightPositionRadius = g_renderLocalLightPositionRadius;
    cb.localLightColorIntensity = g_renderLocalLightColorIntensity;
    cb.localLightParams = g_renderLocalLightParams;
    cb.sceneLightDirection = g_renderSceneLightDirection;
    cb.sceneLightColorIntensity = g_renderSceneLightColorIntensity;
    cb.sceneLightingParams = g_renderSceneLightingParams;
    cb.sceneMaterialParams = g_renderSceneMaterialParams;
    cb.sceneCloudShadowParams = g_renderSceneCloudShadowParams;
    const auto windWeather=PirateRender::ResolveMeshWindWeatherInputsCpu(g_game.windStrength,g_game.windGust,
        g_game.windTurbulence,kWeatherResolveParams.cloudMassDry,kWeatherResolveParams.cloudMassMoist,g_renderWaterClip);
    cb.sceneWindParams=windWeather.sceneWindParams;
    cb.weatherResolveParams=windWeather.weatherResolveParams;
    cb.rainSurfaceParams=PirateRainSurface::frameParams;
    cb.rainDetailParams=PirateRainSurface::DetailParams();
    cb.rainMotionParams=PirateRainSurface::MotionParams();
    frame.unlitCloudShadowParams = {0.0f, 0.0f, 1.0f / std::max(WeatherFieldWorldLimit() * 2.0f, 1.0f), 0.0f};
    return frame;
}
