#include "rendering/ui/pirate_voyage_palette.h"
#include "gameplay/world/pirate_harvest_sources.h"
#include "rendering/atmosphere/pirate_environment_palette.h"
#include "rendering/atmosphere/pirate_environment_style.h"
#include "rendering/atmosphere/pirate_maritime_sky.h"
#include "rendering/water/pirate_water_style_tuning.h"
#include "rendering/effects/pirate_rain_surface_state.h"
#include "rendering/presentation/pirate_render_post_constants_original_cpu.h"
#include "rendering/ui/pirate_render_inventory_chart_original_cpu.h"
#include "rendering/ui/pirate_render_inventory_chart_mesh_original_cpu.h"
#include "gameplay/world/pirate_exploration_content.h"
#include "rendering/scene/pirate_render_island_terrain_original_cpu.h"
#include "rendering/scene/pirate_render_island_static_object_original_cpu.h"
#include "rendering/scene/pirate_render_island_shipwreck_original_cpu.h"
#include "rendering/scene/pirate_render_island_home_port_market_original_cpu.h"
#include "rendering/scene/pirate_render_island_life_preview_kind_cpu.h"
#include "rendering/scene/pirate_render_island_preview_visibility_cpu.h"
#include "rendering/scene/pirate_render_island_shoreline_source_cpu.h"
#include "rendering/scene/pirate_render_world_rebuild_stage_cpu.h"
#include "rendering/scene/pirate_render_worldmap_water_objects_original_cpu.h"
#include "rendering/scene/pirate_render_worldmap_merchant_ship_original_cpu.h"
#include "rendering/scene/pirate_render_worldmap_death_drop_original_cpu.h"
#include "rendering/scene/pirate_render_worldmap_shop_door_original_cpu.h"
#include "rendering/scene/pirate_render_worldmap_breakable_barrel_original_cpu.h"
#include "rendering/scene/pirate_render_player_lantern_original_cpu.h"
#include "rendering/scene/pirate_render_worldmap_foot_actor_selection_cpu.h"
#include "rendering/scene/pirate_render_worldmap_foot_actor_body_cpu.h"
#include "rendering/scene/pirate_render_worldmap_projectile_cpu.h"
#include "rendering/scene/pirate_render_worldmap_world_ship_selection_cpu.h"
#include "rendering/water/pirate_render_legacy_ship_water_cpu.h"
#include "rendering/water/pirate_render_surface_water_original_cpu.h"
#include "rendering/effects/pirate_render_explosion_water_original_cpu.h"
#include "rendering/scene/pirate_render_worldmap_hit_effect_original_cpu.h"
#include "rendering/effects/pirate_render_explosion_mesh_original_cpu.h"
#include "rendering/effects/pirate_render_explosion_atmosphere_original_cpu.h"
#include "rendering/scene/pirate_render_combat_projectile_original_cpu.h"
#include "rendering/lighting/pirate_render_local_light_original_cpu.h"
#include "rendering/effects/pirate_render_fire_volume_cpu.h"
#include "rendering/scene/pirate_render_original_mesh_object_inputs_cpu.h"
#include "rendering/scene/pirate_render_fixed_ship_original_object_cpu.h"
#include "rendering/lighting/pirate_render_world_reflection_sky_cpu.h"
#include <limits>

void SetWindowTitle(HWND originalWindow)
{
    SetWindowTextW(originalWindow, L"PirateDX");
}

void SetWindowTitle()
{
    SetWindowTitle(g_renderer.hwnd);
}
XMMATRIX ObjectWorld(const Object& object)
{
    return PirateRender::OriginalObjectWorldCpu41(object.position,object.rotation,object.scale,
        object.useWorldOverride,object.worldOverride);
}

void SetObjectWorldOverride(Object& object, const XMMATRIX& world)
{
    XMStoreFloat4x4(&object.worldOverride, world);
    object.useWorldOverride = true;
    XMFLOAT3 worldOrigin{};
    XMStoreFloat3(&worldOrigin, XMVector3TransformCoord(XMVectorZero(), world));
    object.position = worldOrigin;
}

#include "rendering/scene/pirate_render_curved_frustum_cpu.h"

struct RenderFrustum
{
    std::array<XMFLOAT4, 6> planes{};
    PirateRender::CurvedFrustumInputsCpu curvature{};
};

XMFLOAT4 NormalizeFrustumPlane(const XMFLOAT4& plane)
{
    const float length = std::sqrt(plane.x * plane.x + plane.y * plane.y + plane.z * plane.z);
    if (length <= 0.00001f)
    {
        return plane;
    }

    const float invLength = 1.0f / length;
    return {plane.x * invLength, plane.y * invLength, plane.z * invLength, plane.w * invLength};
}

RenderFrustum BuildRenderFrustum(const XMMATRIX& view, const XMMATRIX& projection)
{
    const XMMATRIX matrix = view * projection;
    XMFLOAT4X4 m{};
    XMStoreFloat4x4(&m, matrix);

    RenderFrustum frustum;
    frustum.planes[0] = NormalizeFrustumPlane({m._14 + m._11, m._24 + m._21, m._34 + m._31, m._44 + m._41});
    frustum.planes[1] = NormalizeFrustumPlane({m._14 - m._11, m._24 - m._21, m._34 - m._31, m._44 - m._41});
    frustum.planes[2] = NormalizeFrustumPlane({m._14 + m._12, m._24 + m._22, m._34 + m._32, m._44 + m._42});
    frustum.planes[3] = NormalizeFrustumPlane({m._14 - m._12, m._24 - m._22, m._34 - m._32, m._44 - m._42});
    frustum.planes[4] = NormalizeFrustumPlane({m._13, m._23, m._33, m._43});
    frustum.planes[5] = NormalizeFrustumPlane({m._14 - m._13, m._24 - m._23, m._34 - m._33, m._44 - m._43});
    XMFLOAT4X4 p{};
    XMStoreFloat4x4(&p, projection);
    // Light-space shadow frusta stay on the physical-world path. Color and
    // reflection perspectives share the main camera's visual deformation.
    if (g_game.scene == SceneKind::WorldMap && std::abs(p._34)>0.0001f && std::abs(p._44)<0.0001f)
        frustum.curvature = PirateRender::curvedFrustumInputs;
    return frustum;
}

bool IsSphereVisibleInFrustum(const RenderFrustum& frustum, const XMFLOAT3& center, float radius)
{
    radius = std::max(0.0f, radius);
    const auto intersects = [&frustum](const XMFLOAT3& position, float extent) {
        for (const XMFLOAT4& plane : frustum.planes)
        {
            const float distance = plane.x * position.x + plane.y * position.y + plane.z * position.z + plane.w;
            if (distance < -extent) return false;
        }
        return true;
    };
    if (intersects(center, radius)) return true;
    if (!frustum.curvature.enabled) return false;
    XMFLOAT3 curvedCenter{};
    float curvedRadius = 0.0f;
    // Invalid bounds fail open instead of dropping visible geometry.
    if (!PirateRender::ConservativeCurvedSphereCpu(frustum.curvature, center, radius, curvedCenter, curvedRadius))
        return true;
    return intersects(curvedCenter, curvedRadius);
}

float ObjectBoundsScale(const Object& object)
{
    return PirateRender::OriginalObjectBoundsScaleCpu41(object.scale);
}

XMFLOAT3 ObjectScaledLocalBoundsCenter(const Object& object, const XMFLOAT3& localCenter)
{
    return PirateRender::OriginalObjectScaledLocalBoundsCenterCpu41(object.scale,object.rotation,localCenter);
}

bool ObjectWorldBoundsSphere(const Object& object, XMFLOAT3& outCenter, float& outRadius)
{
    return PirateRender::OriginalObjectWorldBoundsSphereCpu41(
        PirateRender::CaptureOriginalObjectMaterializationCpu41(object),object.mesh.localBoundsCenter,
        object.mesh.localBoundsRadius,bool(object.mesh.vertexBuffer && object.mesh.indexBuffer),outCenter,outRadius);
}

bool IsObjectVisibleInFrustum(const Object& object, const RenderFrustum& frustum, float radiusPadding = 0.0f)
{
    XMFLOAT3 center{};
    float radius = 0.0f;
    if (!ObjectWorldBoundsSphere(object, center, radius))
    {
        return false;
    }

    return IsSphereVisibleInFrustum(frustum, center, radius + std::max(0.0f, radiusPadding));
}

float ObjectLocalBottomOffsetY(const Object& object)
{
    return object.mesh.localBoundsMinY * object.scale.y;
}

void PlaceObjectBottomOnGround(Object& object, float groundY, float sink = 0.035f)
{
    object.position.y = groundY - ObjectLocalBottomOffsetY(object) - std::max(0.0f, sink);
}

float TreeFootprintRadius(const Object& tree)
{
    return 0.34f * std::max(std::abs(tree.scale.x), std::abs(tree.scale.z));
}

float SampleSceneGroundForTree(const XMFLOAT3& position, float footprintRadius)
{
    const float sampleRadius = std::max(0.05f, footprintRadius);
    float groundY = SceneVisualGroundY(position);
    const XMFLOAT3 samples[] = {
        {position.x + sampleRadius, position.y, position.z},
        {position.x - sampleRadius, position.y, position.z},
        {position.x, position.y, position.z + sampleRadius},
        {position.x, position.y, position.z - sampleRadius}};
    for (const XMFLOAT3& sample : samples)
    {
        groundY = std::min(groundY, SceneVisualGroundY(sample));
    }
    return groundY;
}

float SampleIslandGroundForTree(const Island& island, float worldX, float worldZ, float footprintRadius)
{
    const float sampleRadius = std::max(0.10f, footprintRadius);
    float groundY = IslandWorldHeightAt(island, worldX, worldZ);
    const XMFLOAT2 samples[] = {
        {worldX + sampleRadius, worldZ},
        {worldX - sampleRadius, worldZ},
        {worldX, worldZ + sampleRadius},
        {worldX, worldZ - sampleRadius}};
    for (const XMFLOAT2& sample : samples)
    {
        groundY = std::min(groundY, IslandWorldHeightAt(island, sample.x, sample.y));
    }
    return groundY;
}

float SampleEditorIslandGroundForTree(const Island& island, float localX, float localZ, const XMFLOAT3& groundScale, float footprintRadius)
{
    const float localSampleX = std::max(0.10f, footprintRadius / std::max(std::abs(groundScale.x), 0.001f));
    const float localSampleZ = std::max(0.10f, footprintRadius / std::max(std::abs(groundScale.z), 0.001f));
    float groundY = IslandLocalHeightAt(island, localX, localZ) * groundScale.y;
    const XMFLOAT2 samples[] = {
        {localX + localSampleX, localZ},
        {localX - localSampleX, localZ},
        {localX, localZ + localSampleZ},
        {localX, localZ - localSampleZ}};
    for (const XMFLOAT2& sample : samples)
    {
        groundY = std::min(groundY, IslandLocalHeightAt(island, sample.x, sample.y) * groundScale.y);
    }
    return groundY;
}

namespace PirateRender { struct MeshFrameInputs; }
void DrawObject(const Object& object, const XMMATRIX& view, const XMMATRIX& projection,
    const XMMATRIX* preparedObjectWorld = nullptr,
    const PirateRender::MeshFrameInputs* capturedFrame = nullptr);
// Defined after the water-query implementation; ordinary calls draw directly.
void DrawReflectionCandidateIndexed(UINT indexCount, bool background);
void DrawReflectionPacketRun(const std::function<void()>& draw, size_t drawCount);
void DrawUnlitObject(const Object& object, const XMMATRIX& view, const XMMATRIX& projection);

void DrawVisibleObject(const Object& object, const XMMATRIX& view, const XMMATRIX& projection, const RenderFrustum& frustum, float radiusPadding = 0.0f)
{
    if (IsObjectVisibleInFrustum(object, frustum, radiusPadding))
    {
        DrawObject(object, view, projection);
    }
}

void DrawVisibleUnlitObject(const Object& object, const XMMATRIX& view, const XMMATRIX& projection, const RenderFrustum& frustum, float radiusPadding = 0.0f)
{
    if (IsObjectVisibleInFrustum(object, frustum, radiusPadding))
    {
        DrawUnlitObject(object, view, projection);
    }
}

XMFLOAT3 ScaleColor(const XMFLOAT3& color, float scale)
{
    return {color.x * scale, color.y * scale, color.z * scale};
}

XMFLOAT3 AddColor(const XMFLOAT3& a, const XMFLOAT3& b)
{
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}

XMFLOAT3 SaturateColor(const XMFLOAT3& color)
{
    return {Clamp01(color.x), Clamp01(color.y), Clamp01(color.z)};
}

XMFLOAT3 WeatherSunWorldDirection(float timeSeconds);
float WeatherSunVisible(const WeatherState& weather);
float WeatherDirectSunStrength(const WeatherState& weather, const XMFLOAT3& sunDirection);
float WeatherMoonVisible(const WeatherState& weather);
float WeatherMoonPhase(float timeSeconds);
float WeatherMoonPhaseIllumination(float phase);
XMFLOAT3 WeatherMoonWorldDirection(float timeSeconds);
XMFLOAT3 WeatherSunColor(const WeatherState& weather);
XMFLOAT3 WeatherRotateCelestialDirection(const XMFLOAT3& direction, float angle);
XMFLOAT3 WeatherRotateDirectionAroundAxis(const XMFLOAT3& direction, const XMFLOAT3& axis, float angle);
float WeatherOvercastPressure(const WeatherState& weather);
float WeatherVolumeFogStrength(const WeatherState& weather);
WeatherState WeatherStateAtTime(float timeSeconds);

void SetRenderDepthFog(float strength, const XMFLOAT3& color, float start, float end)
{
    const float fogStart = std::max(0.0f, start);
    const float fogEnd = std::max(fogStart + 1.0f, end);
    const float fogStrength = Clamp01(strength);
    g_renderFogColor = {color.x, color.y, color.z, 1.0f};
    // Strength already reaches zero continuously. Keeping a second boolean
    // threshold here made fog switch on as the ship crossed a weather-cell
    // boundary, which read as a camera-centred visibility mask.
    g_renderFogParams = {fogStart, fogEnd, fogStrength, 1.0f};
}

void DisableRenderDepthFog()
{
    g_renderFogParams = {0.0f, 1.0f, 0.0f, 0.0f};
}

void SetRenderFogLighting(
    const XMFLOAT3& sunDirection,
    const XMFLOAT3& sunColor,
    float sunIntensity,
    const XMFLOAT3& ambientColor,
    float ambientIntensity,
    float noiseCoarse,
    float noiseFine,
    float shadowStrength,
    float shadowScale,
    float extinction,
    float heightFalloff,
    float baseHeight,
    float anisotropy,
    float timeSeconds)
{
    g_renderFogSunDirection = {sunDirection.x, sunDirection.y, sunDirection.z, 0.0f};
    g_renderFogSunColorIntensity = {sunColor.x, sunColor.y, sunColor.z, std::max(0.0f, sunIntensity)};
    g_renderFogAmbientColor = {ambientColor.x, ambientColor.y, ambientColor.z, std::max(0.0f, ambientIntensity)};
    g_renderFogNoiseParams = {std::max(0.001f, noiseCoarse), std::max(0.001f, noiseFine), timeSeconds, 0.0f};
    g_renderFogShadowParams = {Clamp01(shadowStrength), std::max(0.001f, shadowScale), 0.0f, 0.0f};
    g_renderFogPhysicalParams = {
        std::max(0.00001f, extinction),
        std::max(0.10f, heightFalloff),
        baseHeight,
        std::clamp(anisotropy, -0.35f, 0.86f)};
}

float LocalWeatherWind(const WeatherState& fallback);

struct OriginalVolumetricGameFunctionsCpu
{
    auto DebugHeavyFogProfile() const { return ::DebugHeavyFogProfile(); }
    auto DebugThinFogProfile() const { return ::DebugThinFogProfile(); }
    auto DebugSunsetFxQuality() const { return ::DebugSunsetFxQuality(); }
    auto WeatherOvercastPressure(const WeatherState& w) const { return ::WeatherOvercastPressure(w); }
    auto WeatherSunWorldDirection(float t) const { return ::WeatherSunWorldDirection(t); }
    auto GameClockSeconds() const { return ::GameClockSeconds(); }
    auto WeatherDirectSunStrength(const WeatherState& w, const XMFLOAT3& d) const { return ::WeatherDirectSunStrength(w, d); }
    auto WeatherFieldWorldLimit() const { return ::WeatherFieldWorldLimit(); }
};

void ConfigureRenderVolumetricLight(const WeatherState& weather)
{
    OriginalVolumetricGameFunctionsCpu source;
    g_renderVolumetricLightParams = PirateRender::BuildOriginalVolumetricLightCpu(g_game,weather,source);
}

void ConfigureRenderVolumetricClouds(const WeatherState& weather)
{
    OriginalVolumetricGameFunctionsCpu source;
    const auto result = PirateRender::BuildOriginalVolumetricCloudsCpu(g_game,weather,source);
    g_renderVolumetricCloudParams0 = result.clouds0;
    g_renderVolumetricCloudParams1 = result.clouds1;
    g_renderSceneCloudShadowParams = result.sceneShadow;
}

void ConfigureWeatherFogLighting(const WeatherState& weather, float gameClockSeconds, float timeSeconds, float localFogStrength)
{
    const float debugFogPresetWeight = DebugWeatherPresetWeight(5);
    const bool heavyFogProfile = DebugHeavyFogProfile();
    const bool thinFogProfile = DebugThinFogProfile();
    const float denseFogProfileWeight = heavyFogProfile ? 1.0f : (thinFogProfile ? 0.0f : debugFogPresetWeight);
    const float resolvedCloudCover = g_game.localEnvironment.initialized
        ? g_game.localEnvironment.cloud.cloudMass
        : weather.cloudCover;
    const float resolvedFog = g_game.localEnvironment.initialized
        ? g_game.localEnvironment.fog.nearSurfaceDensity
        : weather.fog;
    const float resolvedWind = LocalWeatherWind(weather);
    const float pressure = g_game.localEnvironment.initialized
        ? g_game.localEnvironment.lighting.ambientSuppression
        : WeatherOvercastPressure(weather);
    const XMFLOAT3 sunDirection = WeatherSunWorldDirection(gameClockSeconds);
    const XMFLOAT3 sunColor = WeatherSunColor(weather);
    const float sunVisible = WeatherDirectSunStrength(weather, sunDirection);
    const float moonVisible = WeatherMoonVisible(weather) * (0.18f + WeatherMoonPhaseIllumination(WeatherMoonPhase(gameClockSeconds)) * 0.34f);
    const XMFLOAT3 nightTint = LerpColor(Color(0.045f, 0.060f, 0.105f), Color(0.10f, 0.14f, 0.23f), moonVisible);
    const auto skyWeather=EnvironmentStyle::SkyWeather(weather);
    XMFLOAT3 ambient = LerpColor(nightTint, skyWeather.skyColor, Clamp01(weather.day * 0.82f + weather.twilight * 0.34f));
    ambient = LerpColor(ambient, skyWeather.hazeColor, Clamp01(resolvedCloudCover * 0.28f + localFogStrength * 0.16f));
    ambient = LerpColor(ambient, Color(0.34f, 0.40f, 0.46f), pressure * 0.32f);
    const XMFLOAT3 daylightScatter = SaturateColor(AddColor(
        ScaleColor(weather.hazeColor, 0.62f + resolvedCloudCover * 0.24f + pressure * 0.18f),
        ScaleColor(sunColor, sunVisible * (0.20f + weather.twilight * 0.20f))));
    const XMFLOAT3 nightScatter = LerpColor(
        Color(0.012f, 0.020f, 0.040f),
        Color(0.036f, 0.055f, 0.095f),
        moonVisible);
    XMFLOAT3 timeOfDayScatterColor = LerpColor(
        daylightScatter,
        nightScatter,
        SmoothStep01((weather.night - 0.12f) / 0.72f));
    // Mild fog still inherits the current sky, but once the authoritative fog
    // field approaches saturation the medium itself becomes the dominant
    // light source. This prevents sunset, night and storm tints from colouring
    // a maximum-density fog bank orange, blue or charcoal instead of producing
    // the expected maritime whiteout.
    const float denseFogSignal = Clamp01(std::max(resolvedFog, localFogStrength));
    const float whiteoutWeight = SmoothStep01((denseFogSignal - 0.70f) / 0.26f);
    XMFLOAT3 denseFogWhite = Color(0.96f, 0.97f, 0.98f);
    const float inkAir=EnvironmentStyle::active[EnvironmentStyle::Air];
    if (inkAir>0.0f)
    {
        const float night=SmoothStep01(weather.night);
        const XMFLOAT3 wash=LerpColor(Color(.47f,.49f,.51f),Color(.039f,.047f,.064f),night);
        const XMFLOAT3 denseWash=LerpColor(Color(.76f,.76f,.73f),Color(.115f,.131f,.155f),night);
        timeOfDayScatterColor=LerpColor(timeOfDayScatterColor,wash,inkAir*.62f);
        ambient=LerpColor(ambient,wash,inkAir*.32f);
        denseFogWhite=LerpColor(denseFogWhite,denseWash,inkAir);
    }
    const XMFLOAT3 scatterColor = EnvironmentPalette::Apply(
        LerpColor(timeOfDayScatterColor, denseFogWhite, whiteoutWeight),EnvironmentPalette::settings.fog);
    const XMFLOAT3 fogAmbient = EnvironmentPalette::Apply(
        LerpColor(ambient, denseFogWhite, whiteoutWeight * 0.94f),EnvironmentPalette::settings.fog);
    const float standardFogMotion = thinFogProfile
        ? 0.020f + resolvedWind * 0.014f
        : 0.024f + resolvedWind * 0.020f + pressure * 0.008f;
    const float denseFogMotion = 0.036f + resolvedWind * 0.018f;
    const float standardFogDensity =
        (thinFogProfile ? 0.00042f : 0.00085f) +
        localFogStrength * (thinFogProfile ? 0.0028f : 0.0060f) +
        pressure * (thinFogProfile ? 0.0006f : 0.0016f);
    const float denseFogDensity = 0.00125f + localFogStrength * 0.0082f + pressure * 0.0016f;
    const float standardFogDistance = thinFogProfile
        ? 8.2f + resolvedFog * 10.0f
        : 4.4f + resolvedFog * 9.2f + weather.night * 2.4f + pressure * 2.4f;
    const float denseFogDistance = 5.8f + resolvedFog * 5.4f;
    const float fogMotion = standardFogMotion + (denseFogMotion - standardFogMotion) * denseFogProfileWeight;
    const float fogDensity = standardFogDensity + (denseFogDensity - standardFogDensity) * denseFogProfileWeight;
    const float fogDistance = standardFogDistance + (denseFogDistance - standardFogDistance) * denseFogProfileWeight;
    const float fogHeightBias = (thinFogProfile ? -0.06f : -0.10f) +
        (-0.18f - (thinFogProfile ? -0.06f : -0.10f)) * denseFogProfileWeight;
    const float standardFogScatter = thinFogProfile
        ? 0.44f
        : 0.50f + weather.twilight * 0.18f + Clamp01(1.0f - weather.sunHeight) * 0.08f;
    const float fogScatter = standardFogScatter + (0.68f - standardFogScatter) * denseFogProfileWeight;
    const float directionalFogLight =
        (sunVisible * (heavyFogProfile ? 1.18f : (thinFogProfile ? 0.82f : 1.0f)) + moonVisible * 0.16f) *
            (1.0f - whiteoutWeight * 0.92f) +
        weather.lightning * 0.55f;
    const float baseFogShadow = Clamp01(
        (heavyFogProfile ? 0.26f : (thinFogProfile ? 0.10f : 0.18f)) +
        resolvedCloudCover * (thinFogProfile ? 0.18f : 0.36f) +
        pressure * (thinFogProfile ? 0.10f : 0.24f) +
        localFogStrength * (heavyFogProfile ? 0.30f : (thinFogProfile ? 0.10f : 0.18f)));
    const float fogShadow = baseFogShadow * (1.0f - whiteoutWeight * 0.90f);
    g_renderFogColor = {scatterColor.x, scatterColor.y, scatterColor.z, 1.0f};
    SetRenderFogLighting(
        sunDirection,
        sunColor,
        directionalFogLight,
        fogAmbient,
        (heavyFogProfile ? 0.25f : (thinFogProfile ? 0.13f : 0.17f)) +
            weather.day * (0.36f - pressure * 0.11f) * (1.0f - weather.twilight * 0.38f) +
            weather.twilight * 0.085f +
            moonVisible * 0.15f +
            weather.lightning * 0.22f,
        (heavyFogProfile ? 0.019f : (thinFogProfile ? 0.034f : 0.026f)) + resolvedWind * (heavyFogProfile ? 0.008f : 0.010f),
        heavyFogProfile ? 0.078f : (thinFogProfile ? 0.110f : 0.092f),
        fogShadow,
        fogMotion,
        fogDensity,
        fogDistance,
        fogHeightBias,
        fogScatter,
        timeSeconds);
    ConfigureRenderVolumetricLight(weather);
    ConfigureRenderVolumetricClouds(weather);
}

std::array<XMFLOAT4,3> CaptureOriginalDisabledRenderLocalLightCpu()
{
    return {XMFLOAT4{0.0f,0.0f,0.0f,0.0f},XMFLOAT4{1.0f,0.58f,0.20f,0.0f},
        XMFLOAT4{0.0f,0.0f,0.0f,Clamp01(g_game.surfacePuddleAmount)}};
}
void DisableRenderLocalLight()
{
    const auto values=CaptureOriginalDisabledRenderLocalLightCpu();
    g_renderLocalLightPositionRadius = values[0];
    g_renderLocalLightColorIntensity = values[1];
    g_renderLocalLightParams = values[2];
}

float SailVisualPowerCurve(float windDot)
{
    windDot = std::clamp(windDot, -1.0f, 1.0f);
    if (windDot <= -0.20f)
    {
        return 0.04f;
    }
    if (windDot <= 0.0f)
    {
        const float t = (windDot + 0.20f) / 0.20f;
        return 0.04f + t * 0.36f;
    }
    if (windDot <= 0.70f)
    {
        const float t = windDot / 0.70f;
        return 0.40f + t * 0.46f;
    }

    const float t = (windDot - 0.70f) / 0.30f;
    return 0.86f + t * 0.14f;
}

float CurrentSailVisualFill()
{
    const WeatherState weather = WeatherStateAtTime(GameClockSeconds());
    const XMFLOAT3 forward = ShipForward(g_game.shipYaw);
    const XMFLOAT2 windDirection = g_game.windDirection;
    const float windLength = std::sqrt(windDirection.x * windDirection.x + windDirection.y * windDirection.y);
    const XMFLOAT2 wind = windLength > 0.001f
        ? XMFLOAT2{windDirection.x / windLength, windDirection.y / windLength}
        : XMFLOAT2{0.0f, 1.0f};
    const float windDot = forward.x * wind.x + forward.z * wind.y;
    const float angleFill = SailVisualPowerCurve(windDot);
    const float localWind = g_game.localEnvironment.initialized
        ? g_game.localEnvironment.sailForce
        : weather.wind;
    const float windEnergy = Clamp01(std::max(localWind, g_game.windStrength) * 0.72f + g_game.windGust * 0.22f + 0.20f);
    const float visualFill = Clamp01(angleFill * (0.52f + windEnergy * 0.48f));
    return Clamp01(std::max(g_game.shipSailPower01, visualFill));
}

void ConfigureSailVisualObject(Object& object, bool sailObject)
{
    object.windResponsive = sailObject;
    object.sailFill = sailObject ? CurrentSailVisualFill() : 0.0f;
    object.sailOpen = sailObject ? Clamp01(object.sailOpen) : 1.0f;
}

float ObjectSailVisualFill(const Object& object)
{
    return Clamp01(object.windResponsive ? CurrentSailVisualFill() * Clamp01(object.sailOpen) : object.sailFill);
}

void DisableRenderSceneLighting()
{
    PirateRainSurface::frameParams = {};
    g_renderSceneLightDirection = {0.0f, 1.0f, 0.0f, 0.0f};
    g_renderSceneLightColorIntensity = {1.0f, 1.0f, 1.0f, 0.0f};
    g_renderSceneLightingParams = {0.0f, 0.0f, 0.0f, 0.0f};
    g_renderSceneMaterialParams = {
        g_game.debugPbrMaterialsEnabled ? 1.0f : 0.0f,
        g_game.debugMaterialWearEnabled ? 1.0f : 0.0f,
        0.0f,
        DebugHeavyFogProfile() ? 1.0f : 0.0f};
    g_renderSceneCloudShadowParams = {
        0.0f,
        0.0f,
        1.0f / std::max(WeatherFieldWorldLimit() * 2.0f, 1.0f),
        0.0f};
}

XMFLOAT3 NormalizeDirection(const XMFLOAT3& value)
{
    XMVECTOR v = XMLoadFloat3(&value);
    v = XMVector3Normalize(v);
    XMFLOAT3 normalized{};
    XMStoreFloat3(&normalized, v);
    return normalized;
}

inline bool TownSeaViewGoldenwakeOptimizationSceneEligible79a()
{
    static const bool requested = TownEnvironmentFlag(L"PIRATEDX_TOWN_SEA_VIEW_OPTIMIZATION", true);
    static const bool prepass = TownEnvironmentFlag(L"PIRATEDX_TOWN_DEPTH_PREPASS", false);
    if (!requested || prepass || g_townGameplayTestActive || g_game.pauseMenuOpen ||
        g_townVisualLab.enabled || g_townWorldLightLab.enabled || g_goldenwakeWalkLab.enabled ||
        g_townMaterialDiagnostic != 0 || g_game.debugCloudDiagnosticView != 0 ||
        g_game.flow != GameFlow::Playing || g_game.scene != SceneKind::WorldMap ||
        g_game.mode == PlayerMode::IslandWalk || !g_goldenwakeWorld.loaded)
        return false;
    return true;
}

inline bool TownSeaViewGoldenwakeOptimizationScope()
{
    if(!TownSeaViewGoldenwakeOptimizationSceneEligible79a())return false;

    // Sailing deliberately clears activeWorldIslandIndex because the player
    // does not own island interactions while aboard. Rendering is driven by
    // streamed instances, so use that same source of truth for this scope.
    for (const auto& instance : g_worldIslandInstances)
    {
        const int island = instance.islandIndex;
        if (instance.streamed && instance.assetsBuilt && !instance.objects.empty() &&
            island >= 0 && static_cast<size_t>(island) < g_game.islands.size() &&
            IsRebuiltGoldenwake(g_game.islands[static_cast<size_t>(island)]))
            return true;
    }
    return false;
}

inline bool TownPerformanceFeatureScope()
{
    static const bool prepass = TownEnvironmentFlag(L"PIRATEDX_TOWN_DEPTH_PREPASS", false);
    auto input = CaptureOriginalTownPostScenePolicyInputsCpu(
        g_townWorldLighting.loaded, g_townShadowIndependentLab);
    input.pauseMenuOpen = g_game.pauseMenuOpen;input.townVisualLab = g_townVisualLab.enabled;
    input.townWorldLightLab = g_townWorldLightLab.enabled;input.goldenwakeWalkLab = g_goldenwakeWalkLab.enabled;
    input.depthPrepassRequested = prepass;input.materialDiagnostic = g_townMaterialDiagnostic;
    input.cloudDiagnosticView = g_game.debugCloudDiagnosticView;
    return *PirateRender::ResolveOriginalTownPerformanceFeatureScopeCpu(input);
}

// CPU visual work has no dependency on the local-light shadow quality.
// This is a renderer scope, never a replacement for the temporary-session
// flag used by saves, origin selection, narrative, or diagnostic movement.
inline bool TownGameplayRenderSession()
{
    return (g_directGameplaySession || (TownReleaseDefaults::applied && !g_townGameplayTestActive)) &&
        g_game.flow==GameFlow::Playing && g_game.scene==SceneKind::WorldMap && !g_game.actionTestArena;
}

// Renderer-only eligibility for the menu's no-save town test. Keep separate
// from TownGameplayRenderSession: HLOD and other visual choices use that scope.
inline bool TownLosslessTestRenderScope()
{
    static const bool diagnosticProcess = [] {
        for (const auto* flag : {L"PIRATEDX_TOWN_DEPTH_PREPASS", L"PIRATEDX_TOWN_SHADOW_XY_CAPTURE",
            L"PIRATEDX_TOWN_SHADOW_POSITION_CAPTURE", L"PIRATEDX_TOWN_REFLECTION_DEFER_CAPTURE",
            L"PIRATEDX_TOWN_PIPELINE_STATISTICS", L"PIRATEDX_TOWN_TARGET_PIPELINE_STATISTICS"})
            if (TownEnvironmentFlag(flag, false)) return true;
        return GetEnvironmentVariableW(L"PIRATEDX_TOWN_PIXEL_COST_PROBE", nullptr, 0) > 1;
    }();
    return !diagnosticProcess && TownReleaseDefaults::applied && g_townGameplayTestActive &&
        !g_townFormalPerformanceValidation && g_game.worldSeed == 0x47574B40u &&
        g_game.flow == GameFlow::Playing && g_game.scene == SceneKind::WorldMap &&
        g_game.mode == PlayerMode::IslandWalk && !g_game.actionTestArena &&
        TownQualityAppliesToCurrentGoldenwake() && !g_game.pauseMenuOpen &&
        !g_townVisualLab.enabled && !g_townWorldLightLab.enabled && !g_goldenwakeWalkLab.enabled &&
        g_townMaterialDiagnostic == 0 && g_game.debugCloudDiagnosticView == 0;
}

// Keep the direct-entry extension explicit while checking live draw/ground
// results, without enabling the other Performance-tier visual compromises.
inline bool TownDirectCpuVisualScope()
{
    static const bool requested=TownEnvironmentFlag(L"PIRATEDX_TOWN_DIRECT_CPU_VISUALS",false);
    return requested && (TownGameplayRenderSession() || TownLosslessTestRenderScope()) && g_game.flow==GameFlow::Playing &&
        g_game.mode==PlayerMode::IslandWalk && g_game.scene==SceneKind::WorldMap &&
        TownQualityAppliesToCurrentGoldenwake() && !g_game.pauseMenuOpen &&
        !g_townVisualLab.enabled && !g_townWorldLightLab.enabled && !g_goldenwakeWalkLab.enabled;
}

// Exact static geometry paths do not depend on the local-light shadow tier.
// Keep a separate switch while validating the ordinary walking entry.
inline bool TownLandGeometryOptimizationScope()
{
    static const bool requested = TownEnvironmentFlag(L"PIRATEDX_TOWN_LAND_GEOMETRY", false);
    static const bool prepass = TownEnvironmentFlag(L"PIRATEDX_TOWN_DEPTH_PREPASS", false);
    return requested && !prepass && TownQualityAppliesToCurrentGoldenwake() &&
        !g_game.pauseMenuOpen && !g_townVisualLab.enabled && !g_townWorldLightLab.enabled &&
        !g_goldenwakeWalkLab.enabled && g_townMaterialDiagnostic == 0 &&
        g_game.debugCloudDiagnosticView == 0;
}

#include "rendering/town/lighting/pirate_town_shadow_snap.h"
#include "rendering/town/lighting/pirate_town_shadow_receiver.h"
#include "rendering/lighting/pirate_shadow_csm.h"
#include "rendering/lighting/pirate_shadow_csm_shader.h"
#include "rendering/lighting/pirate_render_scene_lighting_frame_cpu.h"

void ConfigureRenderSceneLighting(float timeSeconds, const XMFLOAT3& focusPosition, bool editorView)
{
    (void)timeSeconds;
    TownShadowSnap::record = {};
    if (editorView || !g_game.debugSceneLightingEnabled)
    {
        TownShadowSnap::Observe(false);
        DisableRenderSceneLighting();
        return;
    }

    const float gameClock = GameClockSeconds();
    const WeatherState weather = WeatherStateAtTime(gameClock);
    const auto frame=ResolveNativeSceneLightingFrameCpu(focusPosition,gameClock,weather,
        {editorView,g_game.debugSceneLightingEnabled,g_game.debugSceneShadowsEnabled,
         g_game.debugPbrMaterialsEnabled,g_game.debugMaterialWearEnabled,DebugHeavyFogProfile(),
         g_game.debugNightDarkness,g_game.surfaceWetness});
    // Keep the original globals/publication order and separate cloud stage.
    // Projection and receiver depth span remain owned by actual ShadowCSM.
    g_renderSceneLightDirection=frame.lightDirection;
    g_renderSceneLightColorIntensity=frame.lightColorIntensity;
    g_renderSceneLightingParams=frame.lightingParams;
    g_renderSceneMaterialParams=frame.materialParams;
    PirateRainSurface::frameParams=frame.rainSurfaceParams;
    ConfigureRenderVolumetricClouds(weather);
}

bool BuildBladeFireVolume(
    const XMFLOAT3& root,
    const XMFLOAT3& tip,
    bool firstPerson,
    float seedOffset,
    FireVolume& fire)
{
    static_assert(static_cast<std::uint32_t>(FireVolumeShape::Blade)==1);
    return PirateRender::BuildOriginalBladeFireVolumeCpu(root,tip,firstPerson,seedOffset,fire);
}

XMFLOAT3 FireVolumeLightPosition(const FireVolume& fire)
{
    return PirateRender::OriginalFireVolumeLightPositionCpu(fire);
}

PirateRender::OriginalLocalLightCpu ResolveRenderLocalLightOriginalCpu(
    float timeSeconds,const XMFLOAT3& mainCameraPosition)
{
    PirateRender::OriginalLocalLightCpu frame;
    std::uint64_t sourceHash=14695981039346656037ull;
    const auto add=[&sourceHash](const auto& value){PirateRender::OriginalLocalLightHashCpu(sourceHash,value);};
    const auto point=[&add](const XMFLOAT3& value){add(value.x);add(value.y);add(value.z);};
    add(timeSeconds);point(mainCameraPosition);add(g_game.surfacePuddleAmount);
    add(g_game.flow);add(g_game.scene);
    const auto finish=[&](){
        add(frame.branch);add(frame.footUnitSourceCount);
        for(auto count:frame.fireCandidateCounts)add(count);
        frame.sourceSignature=sourceHash?sourceHash:1;
        return frame;
    };
    // Briefly prioritize the discharge in the existing local-light slot. This
    // reaches actual weapon/world materials, including the late viewmodel pass.
    // The envelope is the one used to draw the arcs in this same frame.
    const bool arcLightActive = g_game.flow == GameFlow::Playing && g_game.playerLightningEnchantTimer > 0.0f &&
        !PlayerFireEnchantActive() && IsPlayerHoldingMeleeWeapon() && g_game.playerRenderedBladeValid &&
        g_game.weaponArcLightFrameTime == timeSeconds && g_game.weaponArcLightPulse >= 0.015f;
    add(arcLightActive);
    if (arcLightActive)
    {
        const XMFLOAT3& position = g_game.weaponArcLightPosition;
        point(position);add(g_game.weaponArcLightPulse);add(g_game.weaponArcLightFrameTime);
        frame.branch=PirateRender::OriginalLocalLightBranchCpu::WeaponArc;
        frame.values=PirateRender::ResolveOriginalWeaponArcLightCpu(
            position,g_game.weaponArcLightPulse,g_game.surfacePuddleAmount);
        return finish();
    }
    const WeatherState weather = WeatherStateAtTime(GameClockSeconds());
    FireVolume nearestFireLight;
    bool hasFireLight = false;
    float nearestFireDistanceSq = 18.0f * 18.0f;
    const auto considerFireLight = [&](const FireVolume& fire,PirateRender::OriginalLocalFireGroupCpu group)
    {
        add(group);++frame.fireCandidateCounts[static_cast<std::size_t>(group)];
        const XMFLOAT3 lightPosition = FireVolumeLightPosition(fire);
        point(lightPosition);add(fire.shape);add(fire.seed);add(fire.intensity);
        const float dx = lightPosition.x - mainCameraPosition.x;
        const float dy = lightPosition.y - mainCameraPosition.y;
        const float dz = lightPosition.z - mainCameraPosition.z;
        const float distanceSq = dx * dx + dy * dy + dz * dz;
        if (distanceSq < nearestFireDistanceSq)
        {
            nearestFireDistanceSq = distanceSq;
            nearestFireLight = fire;
            hasFireLight = true;
        }
    };

    if (g_game.flow == GameFlow::Playing)
    {
        for (const FireVolume& fire : g_fireVolumes)
        {
            considerFireLight(fire,PirateRender::OriginalLocalFireGroupCpu::Global);
        }

        if (PlayerFireEnchantActive() &&
            IsPlayerHoldingMeleeWeapon() &&
            g_game.playerRenderedBladeValid)
        {
            FireVolume fire;
            if (BuildBladeFireVolume(
                    g_game.playerRenderedBladeRoot,
                    g_game.bladeFireVisualTips[0],
                    g_game.playerRenderedBladeFirstPerson,
                    0.0f,
                    fire))
            {
                considerFireLight(fire,PirateRender::OriginalLocalFireGroupCpu::Captain);
            }
        }

        for (const FootUnit& unit : g_game.footUnits)
        {
            ++frame.footUnitSourceCount;
            add(unit.alive);add(unit.team);add(unit.meleeRenderedBlade.valid);add(unit.crewIndex);
            if (!unit.alive || unit.team != UnitTeam::Ally ||
                !unit.meleeRenderedBlade.valid ||
                unit.crewIndex < 0 || unit.crewIndex >= ActiveCrewCount() ||
                !EquipmentWeaponHasAffix(
                    g_game.crewEquipment[static_cast<size_t>(unit.crewIndex)],
                    ItemKind::Melee,
                    WeaponAffix::Fire))
            {
                continue;
            }
            FireVolume fire;
            if (BuildBladeFireVolume(
                    unit.meleeRenderedBlade.root,
                    g_game.bladeFireVisualTips[static_cast<size_t>(unit.crewIndex) + 1],
                    false,
                    9.0f + static_cast<float>(unit.crewIndex) * 1.913f,
                    fire))
            {
                considerFireLight(fire,PirateRender::OriginalLocalFireGroupCpu::Crew);
            }
        }
        if (g_game.scene == SceneKind::ShipDeck && g_game.shipArea == ShipArea::Deck)
        {
            for (const DeckHazard& hazard : g_game.deckHazards)
            {
                if (hazard.kind != DeckHazardKind::Fire)
                {
                    continue;
                }
                const float life = 1.0f - Clamp01(hazard.age / std::max(hazard.duration, 0.001f));
                if (life <= 0.0f)
                {
                    continue;
                }
                FireVolume fire;
                fire.position = {hazard.position.x, DeckGroundY() + 0.04f, hazard.position.z};
                fire.height = hazard.radius * 1.28f;
                fire.intensity = hazard.intensity * (0.42f + life * 0.58f);
                fire.seed = std::fmod(std::abs(hazard.position.x * 12.9898f + hazard.position.z * 78.233f), 97.0f);
                considerFireLight(fire,PirateRender::OriginalLocalFireGroupCpu::Deck);
            }
        }

        const int campfireIndex = IslandCatalogIndexById("F5");
        if (g_game.scene != SceneKind::WorldMap &&
            g_game.scene != SceneKind::ActionArena &&
            campfireIndex >= 0 &&
            g_islandCatalogMeshes[static_cast<size_t>(campfireIndex)].vertexBuffer)
        {
            const RenderMesh& campfireMesh = g_islandCatalogMeshes[static_cast<size_t>(campfireIndex)];
            for (const Object& object : g_staticObjects)
            {
                if (!IsRenderMesh(object.mesh, campfireMesh))
                {
                    continue;
                }
                FireVolume fire;
                const float verticalScale = std::max(0.10f, std::abs(object.scale.y));
                fire.position = {object.position.x, object.position.y + verticalScale * 0.20f, object.position.z};
                fire.height = verticalScale * 1.50f;
                fire.intensity = 0.92f;
                fire.seed = std::fmod(std::abs(object.position.x * 12.9898f + object.position.z * 78.233f), 97.0f);
                considerFireLight(fire,PirateRender::OriginalLocalFireGroupCpu::Static);
            }
        }
    }

    if (hasFireLight)
    {
        const FireVolume& fire = nearestFireLight;
        // Fire illumination deliberately reacts more slowly than the high
        // frequency field.  Fast intensity noise makes the entire room flash
        // and reads as an effect instead of a physical light source.
        const bool bladeLight = fire.shape == FireVolumeShape::Blade;
        const XMFLOAT3 position = FireVolumeLightPosition(fire);
        frame.branch=PirateRender::OriginalLocalLightBranchCpu::Fire;
        frame.values=PirateRender::ResolveOriginalFireLightCpu(
            position,fire.seed,fire.intensity,bladeLight,timeSeconds,g_game.surfacePuddleAmount);
        return finish();
    }

    const bool lanternActive = g_game.flow == GameFlow::Playing &&   !g_game.inventoryOpen && !g_game.shopOpen && PlayerHasLantern();
    XMFLOAT3 position = PlayerLanternWorldPosition(timeSeconds);
    add(lanternActive);point(position);
    add(weather.night);add(weather.twilight);add(weather.storm);add(weather.rain);add(weather.fog);
    frame.values=PirateRender::ResolveOriginalLanternLightCpu(timeSeconds,position,lanternActive,
        g_game.surfacePuddleAmount,weather.night,weather.twilight,weather.storm,weather.rain,weather.fog);
    return finish();
}

// The committed Leviathan model is included later in this translation unit.
// Collect through this CPU bridge on every configure, including the restore
// after the weather background; the ordinary light resolver stays unchanged.
namespace PirateColossusTest::CrownGlow
{
inline bool TryLocalLight(PirateRender::OriginalLocalLightValuesCpu& values);
}
void ConfigureRenderLocalLight(float timeSeconds)
{
    if(!PirateGraphics::showcase.localLights){DisableRenderLocalLight();return;}
    PirateRender::OriginalLocalLightValuesCpu crown;
    if(PirateColossusTest::CrownGlow::TryLocalLight(crown))
    {
        g_renderLocalLightPositionRadius=crown.positionRadius;
        g_renderLocalLightColorIntensity=crown.colorIntensity;
        g_renderLocalLightParams=crown.params;
        return;
    }
    const auto frame=ResolveRenderLocalLightOriginalCpu(timeSeconds,g_renderCameraPosition);
    g_renderLocalLightPositionRadius=frame.values.positionRadius;
    g_renderLocalLightColorIntensity=frame.values.colorIntensity;
    g_renderLocalLightParams=frame.values.params;
}

#include "rendering/mesh/pirate_render_mesh_dx11.h"
#include "rendering/mesh/pirate_render_mesh_capture.h"

PirateRender::MeshDrawPacket BuildLegacyMeshDrawPacket(
    uint32_t indexCount,
    const XMMATRIX& world,
    const XMMATRIX& view,
    const XMMATRIX& projection,
    bool sceneLit,
    float sailFill,
    float sailOpen,
    XMFLOAT4 strokeParams)
{
    const auto frame = CaptureMeshFrameInputs(view, projection);
    PirateRender::MeshObjectInputs input{};
    input.world = world;
    input.sailFill = Clamp01(sailFill);
    input.sailAnimParams = {Clamp01(sailOpen), 0.0f, 0.0f, 0.0f};
    input.grassInteractionParams = strokeParams;
    return PirateRender::BuildMeshDrawPacket(frame, input, indexCount, sceneLit);
}

void DrawMeshWithWorld(
    const RenderMesh& mesh,
    const XMMATRIX& world,
    const XMMATRIX& view,
    const XMMATRIX& projection,
    bool sceneLit = true,
    float sailFill = 0.0f,
    float sailOpen = 1.0f,
    XMFLOAT4 strokeParams = {0.0f, 1.0f, 0.018f, 0.0f})
{
    TownLadderDeferredUpdate::BeforeDraw(mesh);
    auto packet = BuildLegacyMeshDrawPacket(
        mesh.indexCount, world, view, projection, sceneLit, sailFill, sailOpen, strokeParams);
    if (mesh.renderMeshLease)
    {
        packet.mesh = PirateRenderDX11::RetainMesh(mesh);
        if (packet.mesh.IsValid())
        {
            SubmitHandleMeshPacketDX11(packet);
            return;
        }
    }
    SubmitLegacyMeshPacketDX11(mesh, packet);
}

void UploadAuthoredSceneConstants(const ConstantBuffer& cb, bool townBuilding)
{
    // Diagnostic observes the real upload/hit input even outside a retained draw run.
    if(TownPixelCostProbe::requested)TownPixelCostProbe::ObserveSceneInput(cb,townBuilding);
    auto& state = g_townAuthoredBinding;
    if (townBuilding && g_townPerfEnabled) ++g_townPerf.sceneConstantQueries;
    if(townBuilding)TownSubmissionObservation::Add(TownSubmissionObservation::Counter::SceneQueries);
    // This run owns all writes to g_renderer.constants until it is flushed.
    // Compare the complete current payload, including fog, weather and time.
    if (state.scoped && state.sceneConstantsValid &&
        std::memcmp(&state.sceneConstants, &cb, sizeof(cb)) == 0)
    {
        if (townBuilding && g_townPerfEnabled) ++g_townPerf.sceneConstantHits;
        if(townBuilding)TownSubmissionObservation::Add(TownSubmissionObservation::Counter::SceneHits);
        return;
    }
    g_renderer.context->UpdateSubresource(g_renderer.constants.Get(), 0, nullptr, &cb, 0, 0);
    if (townBuilding && g_townPerfEnabled) ++g_townPerf.sceneConstantUpdates;
    if(townBuilding)TownSubmissionObservation::Add(TownSubmissionObservation::Counter::SceneUpdates);
    if (state.scoped)
    {
        state.sceneConstants = cb;
        state.sceneConstantsValid = true;
    }
}

bool CanUseTownEarlyDepth(const Object& object);

PirateRender::MeshObjectInputs BuildOriginalWaterMeshObjectInputsCpu(const Object& object,
    const XMMATRIX& world,float sailFill,float materialSelector=0.0f)
{
    PirateRender::WaterParticleShaderFieldsCpu fields;
    fields.softWaterParticle=object.softWaterParticle;
    fields.age=object.softParticleAge;fields.kind=object.softParticleKind;
    fields.strength=object.softParticleStrength;fields.layer=object.softParticleLayer;fields.lodFade=object.softParticleLodFade;
    fields.effectOpacity=object.effectOpacity;fields.effectAge=object.effectAge;fields.effectSeed=object.effectSeed;
    fields.sailFill=sailFill;fields.windStrokeStart=object.windStrokeStart;fields.windStrokeEnd=object.windStrokeEnd;
    fields.distantAtmosphereDistance=object.distantAtmosphereDistance;fields.distantAtmosphereClass=object.distantAtmosphereClass;
    return PirateRender::BuildOriginalWaterParticleObjectInputsCpu(world,fields,g_game.debugSprayHighlight,
        g_game.debugSprayColorGain,g_game.debugSprayAlphaGain,materialSelector);
}
PirateRender::WaterParticleObjectInputsCpu CaptureOriginalWaterMeshObjectInputsCpu(const Object& object)
{
    // The selected raw water producers have no authored early-depth selector,
    // foliage displacement, generic alpha or late-viewmodel route. Capture
    // their actual Object fields, not reconstructed soft/default ribbon slots.
    if((!object.softWaterParticle && !object.waterSpray) || object.mesh.authoredSurface ||
        object.foliageSurface || object.windResponsive || object.alphaBlended || object.additiveBlended ||
        object.explosionTransparent || object.firstPersonViewmodel || object.renderAfterWeather || object.stylizedEffectKind>0.5f)
        throw std::runtime_error("Original water mesh input capture received a different Object pass route.");
    PirateRender::WaterParticleObjectInputsCpu input{true,
        BuildOriginalWaterMeshObjectInputsCpu(object,ObjectWorld(object),ObjectSailVisualFill(object))};
    PirateRender::WaterParticleObjectInputsSignatureCpu(input);
    return input;
}

PirateRender::MeshObjectInputs CaptureOriginalMeshObjectInputsCpu(const Object& object,
    const XMMATRIX& objectWorld,const XMMATRIX& view,const XMMATRIX& projection)
{
    const auto fields=PirateRender::CaptureOriginalMeshObjectShaderFieldsCpu(object);
    float groundVisibility=0.0f;
    if (PirateRender::OriginalMeshUsesGenericGroundVisibilityCpu(fields))
    {
        groundVisibility = TownGroundVisibilityLevel();
        AuditTownGroundVisibility();
    }
    XMFLOAT3 displacement{};
    if (object.foliageSurface)
    {
        for (const ExplosionEffect& explosion : g_game.explosions)
            displacement=PirateRender::AccumulateOriginalFoliageDisplacementCpu(displacement,object.position,
                explosion.position,explosion.age,explosion.radius,explosion.pressure,
                [&]{return ExplosionTimingFor(explosion.style).shockDelay;});
    }
    float materialSelector=0.0f;
    if (g_townEarlyDepthMainScope && !g_authoredMaterial.reflectionPass &&
        g_renderWaterClip.x == 0.0f && object.mesh.authoredSurface &&
        object.mesh.authoredSurface->townBuilding)
    {
        const auto& source = *object.mesh.authoredSurface;
        materialSelector = TownShipLampFilter::Select(CanUseTownEarlyDepth(object) &&
            std::isfinite(object.distantAtmosphereClass),
            source.localBoundsMinimum, source.localBoundsMaximum, objectWorld, view, projection,
            g_renderCameraPosition, Clamp01(object.distantAtmosphereClass) >= 0.0001f);
    }
    auto input=PirateRender::BuildOriginalMeshObjectInputsCpu(objectWorld,fields,displacement,
        groundVisibility,ObjectSailVisualFill(object),materialSelector);
    if (object.softWaterParticle || object.waterSpray)
    {
        const auto waterInput = BuildOriginalWaterMeshObjectInputsCpu(object, objectWorld, input.sailFill, input.materialSelector);
        // Leave the already-resolved world, foliage displacement, material
        // selector and sail fill untouched, including generic DrawObject routes.
        input.sailAnimParams = waterInput.sailAnimParams;
        input.grassInteractionParams = waterInput.grassInteractionParams;
    }
    return input;
}

XMMATRIX PrepareMeshObjectDraw(const Object& object, const XMMATRIX& view, const XMMATRIX& projection,
    bool bindMesh = true, const XMMATRIX* preparedObjectWorld = nullptr, ConstantBuffer* capturedConstants = nullptr,
    const PirateRender::MeshFrameInputs* capturedFrame = nullptr)
{
    TownLadderDeferredUpdate::BeforeDraw(object.mesh);
    // A contiguous MeshDrawRun may already own these exact buffer bindings.
    // Constants and object-specific effects are still prepared on every draw.
    if (bindMesh)
    {
        const UINT stride = sizeof(Vertex);
        const UINT offset = 0;
        ID3D11Buffer* vb = object.mesh.vertexBuffer.Get();
        g_renderer.context->IASetVertexBuffers(0, 1, &vb, &stride, &offset);
        const auto indexBinding = ResolveMeshIndexBinding(object.mesh);
        g_renderer.context->IASetIndexBuffer(indexBinding.buffer, indexBinding.format, 0);
    }

    PirateRender::MeshFrameInputs localFrame;
    if (!capturedFrame) localFrame = CaptureMeshFrameInputs(view, projection);
    const auto& frame = capturedFrame ? *capturedFrame : localFrame;
    const XMMATRIX objectWorld = preparedObjectWorld ? *preparedObjectWorld : ObjectWorld(object);
    const auto input=CaptureOriginalMeshObjectInputsCpu(object,objectWorld,view,projection);
    auto cb = PirateRender::BuildMeshDrawPacket(frame, input, object.mesh.indexCount).constants;
    // The dedicated water-particle pixel shaders do not use the mesh PBR
    // material block. Supply the pigment tint through the same scalar/batch row.
    if ((object.softWaterParticle || object.waterSpray) && !object.mesh.authoredSurface &&
        !object.alphaBlended && !object.additiveBlended && !object.cannonSmokeTrail &&
        object.stylizedEffectKind <= 0.5f && WaterStyleTuning::IsInkWash(g_game.debugWaterRenderLook))
    {
        const auto& style=WaterStyleTuning::ForLook(g_game.debugWaterRenderLook);
        const auto& ink=style.palette[1];
        const auto& paper=style.palette[3];
        cb.sceneMaterialParams={ink.x*.88f+paper.x*.12f,ink.y*.88f+paper.y*.12f,
            ink.z*.88f+paper.z*.12f,style.inkWash.strength};
    }
    if(capturedConstants)*capturedConstants=cb;
    else UploadAuthoredSceneConstants(cb, object.mesh.authoredSurface && object.mesh.authoredSurface->townBuilding);
    return objectWorld;
}

bool CanRetainTownAuthoredState(const Object& object)
{
    return object.mesh.authoredSurface && object.mesh.authoredSurface->townBuilding &&
        !object.mesh.authoredSurface->thinGlass && !object.additiveBlended &&
        !object.alphaBlended && !object.softWaterParticle && !object.waterSpray &&
        !object.explosionTransparent && object.stylizedEffectKind <= 0.5f;
}

bool CanUseTownEarlyDepth(const Object& object)
{
    const auto& source = object.mesh.authoredSurface;
    return g_townEarlyDepthMainScope && CanRetainTownAuthoredState(object) &&
        source->townStaticZeroFlags && source->baseAlpha == 1.0f && source->surface.w == 0.0f &&
        source->physicalLighting && !source->shipBreachCutout && !object.collisionOnly &&
        !object.useWorldOverride && !object.windResponsive && !object.foliageSurface &&
        !object.firstPersonViewmodel && !object.renderAfterWeather &&
        object.stylizedEffectKind == 0.0f && object.sailOpen == 1.0f;
}

bool CanUseTownReflectionEarlyDepth(const Object& object, const XMMATRIX& world)
{
    const auto& source = object.mesh.authoredSurface;
    if (!g_townEarlyDepthReflectionScope || !g_authoredMaterial.reflectionPass ||
        g_renderWaterClip.x != 0.0f ||
        !CanRetainTownAuthoredState(object) || !source->townStaticZeroFlags ||
        source->baseAlpha != 1.0f || source->surface.w != 0.0f || !source->physicalLighting ||
        source->shipBreachCutout || object.collisionOnly || object.useWorldOverride ||
        object.windResponsive || object.foliageSurface || object.firstPersonViewmodel ||
        object.renderAfterWeather || object.stylizedEffectKind != 0.0f || object.sailOpen != 1.0f)
        return false;

    const auto& lo = source->localBoundsMinimum;
    const auto& hi = source->localBoundsMaximum;
    const auto finite = [](const XMFLOAT3& p) {
        return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z);
    };
    if (!finite(lo) || !finite(hi) || lo.x > hi.x || lo.y > hi.y || lo.z > hi.z) return false;
    // These are the loaded mesh bounds, including the final batch. Use the same
    // physical ObjectWorld as the draw: reflecting the camera does not reflect
    // PS worldPosition. Eight corners also cover rotation and negative scale.
    for (unsigned corner = 0; corner < 8; ++corner)
    {
        const XMFLOAT3 local{corner & 1 ? hi.x : lo.x, corner & 2 ? hi.y : lo.y, corner & 4 ? hi.z : lo.z};
        XMFLOAT3 point{};
        XMStoreFloat3(&point, XMVector3TransformCoord(XMLoadFloat3(&local), world));
        if (!finite(point) || !(point.y > 0.05f)) return false;
    }
    return true;
}

#include "rendering/town/geometry/pirate_town_static_vertex.h"

void DrawPreparedMeshObject(const Object& object, const XMMATRIX* preparedWorld = nullptr)
{
    if (!PirateGraphicsDX11::AllowObject(object)) { ++PirateGraphics::filteredObjects; return; }
    TownShadowReceiver::DrawScope receiverScope(object);
    if (object.mesh.authoredSurface && object.mesh.authoredSurface->townBuilding)
        TownPerformanceDraw(g_authoredMaterial.reflectionPass ? 1u : 0u, object.mesh.indexCount);
    if (object.mesh.authoredSurface)
    {
        const XMMATRIX world = preparedWorld ? *preparedWorld : ObjectWorld(object);
        const bool staticEligible = TownStaticVertex::Eligible(object);
        const bool compact = TownCompactVertex::Select(object, staticEligible);
        BindAuthoredMaterial(*object.mesh.authoredSurface, world,
            CanUseTownEarlyDepth(object) || CanUseTownReflectionEarlyDepth(object, world),
            staticEligible, receiverScope.Active(), compact, object.mesh.vertexBuffer.Get());
        if(!g_townAuthoredCaptureOnly)ShipStormRig::Bind(object.mesh,false,g_authoredMaterial.reflectionPass);
    }
    RecordTownEarlyDepthDraw(g_authoredMaterial.reflectionPass ? 1u : 0u);
    TownStaticVertex::RecordDraw(object);
    TownCompactVertex::RecordDraw(object.mesh, g_townAuthoredBinding.bound &&
        g_authoredMaterial.townCompactVs && g_townAuthoredBinding.vertexShader == g_authoredMaterial.townCompactVs.Get());
    TownShadowReceiver::RecordDraw(receiverScope.Active());
    GoldenwakeIndexBindingAudit::Record(object.mesh, g_authoredMaterial.reflectionPass ? 1u : 0u);
    {
        PirateGraphicsDX11::DrawScope showcaseScope(object);
        DrawReflectionCandidateIndexed(object.mesh.indexCount, false);
    }
    if(TownPixelCostProbe::requested && object.mesh.authoredSurface)
        TownPixelCostProbe::Draw(*object.mesh.authoredSurface,object.mesh.indexCount,false,TownPixelCostProbe::directSceneInput,
            g_townAuthoredBinding.constants,g_townAuthoredBinding.pixelShader,g_townAuthoredBinding.vertexShader,
            {g_townAuthoredBinding.compactColor?object.mesh.authoredSurface->townCompact->vertices.Get():object.mesh.vertexBuffer.Get(),
                object.mesh.authoredSurface->normalTangentBuffer.Get(),object.mesh.indexBuffer.Get(),g_townAuthoredBinding.compactColor},
            object.mesh.indexFormat,TownPixelCostProbe::directSceneInputValid);
    if (object.mesh.townLodIndexBuffer && object.mesh.indexBuffer.Get() == object.mesh.townLodIndexBuffer.Get())
    {
        const size_t pass = g_authoredMaterial.reflectionPass ? 1u : 0u;
        ++TownModelLod::submitted[pass];
        TownModelLod::submittedIndices[pass] += object.mesh.indexCount;
    }
    if (object.mesh.authoredSurface) EndAuthoredMaterial();
}

void DrawObject(const Object& object, const XMMATRIX& view, const XMMATRIX& projection,
    const XMMATRIX* preparedObjectWorld, const PirateRender::MeshFrameInputs* capturedFrame)
{

    ShadowCSM::Bind();
    const XMMATRIX preparedWorld = PrepareMeshObjectDraw(
        object, view, projection, true, preparedObjectWorld, nullptr, capturedFrame);
    ID3D11ShaderResourceView* resources[] = {
        g_renderer.shadowDepthSrv.Get(),
        nullptr,
        g_renderer.weatherFieldSrv.Get()};
    g_renderer.context->PSSetShaderResources(0, static_cast<UINT>(std::size(resources)), resources);
    ID3D11SamplerState* samplers[] = {
        g_renderer.shadowSampler.Get(),
        g_renderer.linearSampler.Get(),
        g_renderer.weatherFieldSampler.Get()};
    g_renderer.context->PSSetSamplers(0, static_cast<UINT>(std::size(samplers)), samplers);
    const bool cannonSmokeObject = object.stylizedEffectKind > 2.5f && object.stylizedEffectKind < 3.5f;
    const bool volumeCannonSmoke = cannonSmokeObject && !g_authoredMaterial.reflectionPass;
    ComPtr<ID3D11DepthStencilState> previousSmokeDepthState;
    UINT previousSmokeStencilRef = 0;
    if (object.additiveBlended || object.cannonSmokeTrail)
    {
        g_renderer.context->PSSetShader(g_renderer.weaponTrailPs.Get(), nullptr, 0);
        g_renderer.context->OMSetBlendState(object.cannonSmokeTrail ?
            g_renderer.alphaBlendState.Get() : g_renderer.additiveBlendState.Get(), nullptr, 0xffffffff);
        g_renderer.context->OMSetDepthStencilState(g_renderer.fogDepthState.Get(), 0);
    }
    else if (cannonSmokeObject)
    {
        if (volumeCannonSmoke)
        {
            g_renderer.context->OMGetDepthStencilState(&previousSmokeDepthState, &previousSmokeStencilRef);
            g_renderer.context->OMSetDepthStencilState(g_renderer.hudDepthState.Get(), 0);
        }
        g_renderer.context->PSSetShader(volumeCannonSmoke ? g_renderer.cannonSmokePs.Get() :
            g_renderer.cannonSmokeReflectionPs.Get(), nullptr, 0);
        g_renderer.context->OMSetBlendState(g_renderer.alphaBlendState.Get(), nullptr, 0xffffffff);
    }
    else if (object.stylizedEffectKind > 0.5f || object.alphaBlended)
    {
        g_renderer.context->OMSetBlendState(g_renderer.alphaBlendState.Get(), nullptr, 0xffffffff);
    }
    else if (object.softWaterParticle)
    {
        g_renderer.context->PSSetShader(g_renderer.softWaterParticlePs.Get(), nullptr, 0);
        ID3D11ShaderResourceView* atlasSrv = g_renderer.sprayAtlasSrv.Get();
        g_renderer.context->PSSetShaderResources(1, 1, &atlasSrv);
        ID3D11ShaderResourceView* softDepthSrv = g_renderer.waterDepthSrv.Get();
        g_renderer.context->PSSetShaderResources(2, 1, &softDepthSrv);
        ID3D11SamplerState* atlasSampler = g_renderer.linearSampler.Get();
        g_renderer.context->PSSetSamplers(1, 1, &atlasSampler);
        ID3D11SamplerState* depthSampler = g_renderer.pointSampler.Get();
        g_renderer.context->PSSetSamplers(2, 1, &depthSampler);
        g_renderer.context->OMSetBlendState(g_renderer.alphaBlendState.Get(), nullptr, 0xffffffff);
    }
    else if (object.waterSpray)
    {
        g_renderer.context->PSSetShader(g_renderer.shipSprayPs.Get(), nullptr, 0);
        ID3D11ShaderResourceView* ribbonDepthSrv = g_renderer.waterDepthSrv.Get();
        g_renderer.context->PSSetShaderResources(2, 1, &ribbonDepthSrv);
        ID3D11SamplerState* ribbonDepthSampler = g_renderer.pointSampler.Get();
        g_renderer.context->PSSetSamplers(2, 1, &ribbonDepthSampler);
        g_renderer.context->OMSetBlendState(g_renderer.alphaBlendState.Get(), nullptr, 0xffffffff);
    }
    DrawPreparedMeshObject(object,&preparedWorld);
    if (object.additiveBlended || object.cannonSmokeTrail)
    {
        g_renderer.context->PSSetShader(g_renderer.meshPs.Get(), nullptr, 0);
        g_renderer.context->OMSetBlendState(nullptr, nullptr, 0xffffffff);
        g_renderer.context->OMSetDepthStencilState(g_renderer.depthState.Get(), 0);
    }
    else if (object.stylizedEffectKind > 0.5f || object.alphaBlended)
    {
        if (cannonSmokeObject)
        {
            g_renderer.context->PSSetShader(g_renderer.meshPs.Get(), nullptr, 0);
            if (volumeCannonSmoke)
                g_renderer.context->OMSetDepthStencilState(previousSmokeDepthState.Get(), previousSmokeStencilRef);
        }
        g_renderer.context->OMSetBlendState(nullptr, nullptr, 0xffffffff);
    }
    else if (object.softWaterParticle)
    {
        ID3D11ShaderResourceView* nullParticleSrvs[2] = {nullptr, nullptr};
        g_renderer.context->PSSetShaderResources(1, 2, nullParticleSrvs);
        g_renderer.context->PSSetShader(g_renderer.meshPs.Get(), nullptr, 0);
        g_renderer.context->OMSetBlendState(nullptr, nullptr, 0xffffffff);
    }
    else if (object.waterSpray)
    {
        ID3D11ShaderResourceView* nullRibbonDepth = nullptr;
        g_renderer.context->PSSetShaderResources(2, 1, &nullRibbonDepth);
        g_renderer.context->PSSetShader(g_renderer.meshPs.Get(), nullptr, 0);
        g_renderer.context->OMSetBlendState(nullptr, nullptr, 0xffffffff);
    }
}

void DrawUnlitObject(const Object& object, const XMMATRIX& view, const XMMATRIX& projection)
{
    DrawMeshWithWorld(
        object.mesh,
        ObjectWorld(object),
        view,
        projection,
        false,
        ObjectSailVisualFill(object),
        Clamp01(object.sailOpen),
        {Clamp01(object.windStrokeStart), Clamp01(object.windStrokeEnd), 0.018f, 0.0f});
}

inline bool TownShadowPositionReuse::Scope()
{
    return TownPerformanceFeatureScope();
}

inline bool TownLadderDeferredUpdate::Scope()
{
    static const bool diagnostic = [] {
        for (const auto* flag : {L"PIRATEDX_TOWN_SHADOW_POSITION_CAPTURE", L"PIRATEDX_TOWN_SHADOW_XY_CAPTURE",
            L"PIRATEDX_TOWN_REFLECTION_DEFER_CAPTURE",
            L"PIRATEDX_TOWN_PIPELINE_STATISTICS", L"PIRATEDX_TOWN_DEPTH_PREPASS"})
            if (TownEnvironmentFlag(flag, false)) return true;
        return false;
    }();
    return !diagnostic && ((g_townGameplayTestActive && g_game.worldSeed == 0x47574B40u &&
        TownShadowQuality()==2) || TownDirectCpuVisualScope()) &&
        g_game.flow == GameFlow::Playing && !g_game.pauseMenuOpen &&
        g_game.scene == SceneKind::WorldMap && TownQualityAppliesToCurrentGoldenwake() &&
        !g_townVisualLab.enabled && !g_townWorldLightLab.enabled &&
        !g_goldenwakeWalkLab.enabled && g_townMaterialDiagnostic == 0 && g_game.debugCloudDiagnosticView == 0;
}

void DrawShadowMeshWithWorld(const RenderMesh& mesh, const XMMATRIX& world, float sailOpen = 1.0f, const ConstantBuffer* preparedConstants = nullptr)
{
    if (mesh.authoredSurface && (mesh.authoredSurface->emission.w > 0.5f || mesh.authoredSurface->thinGlass)) return;
    if (!g_renderer.shadowVs || !mesh.vertexBuffer || !mesh.indexBuffer)
    {
        return;
    }

    TownLadderDeferredUpdate::BeforeDraw(mesh);
    const UINT stride = sizeof(Vertex);
    const UINT offset = 0;
    ID3D11Buffer* vb = mesh.vertexBuffer.Get();
    g_renderer.context->IASetVertexBuffers(0, 1, &vb, &stride, &offset);
    const bool positionReuse = TownShadowPositionReuse::Eligible(mesh);
    const auto indexBinding = ResolveMeshIndexBinding(mesh);
    g_renderer.context->IASetIndexBuffer(positionReuse ? mesh.authoredSurface->shadowPositionIndexBuffer.Get() : indexBinding.buffer,
        positionReuse ? mesh.authoredSurface->shadowPositionIndexFormat : indexBinding.format, 0);

    ConstantBuffer cb = preparedConstants ? *preparedConstants :
        BuildLegacyMeshDrawPacket(mesh.indexCount,world,XMMatrixIdentity(),XMMatrixIdentity(),true,0.f,sailOpen,{}).constants;
    cb.world = XMMatrixTranspose(world);
    cb.lightViewProjection = XMMatrixTranspose(g_renderLightViewProjection);
    UploadAuthoredSceneConstants(cb, mesh.authoredSurface && mesh.authoredSurface->townBuilding);
    // Hull breaches use geometric clip planes even when material alpha cutoff is zero.
    const bool cutout = mesh.authoredSurface &&
        (mesh.authoredSurface->surface.w > 0.0f || mesh.authoredSurface->shipBreachCutout || mesh.authoredSurface->stormRig);
    if (cutout)
    {
        BindAuthoredMaterialPass(*mesh.authoredSurface, world, true);
        if(!g_townAuthoredCaptureOnly)ShipStormRig::Bind(mesh,true,false);
    }
    if (mesh.authoredSurface && mesh.authoredSurface->townBuilding) TownPerformanceDraw(2, mesh.indexCount);
    if (positionReuse) TownShadowPositionReuse::RecordDraw(mesh);
    TownShadowPositionReuse::RecordSubmission(mesh, world, positionReuse);
    GoldenwakeIndexBindingAudit::Record(mesh, 2u);
    RecordTownEarlyDepthDraw(2u);
    TownSubmissionObservation::Draw(mesh.indexCount);
    TownSubmissionObservation::Add(cutout?TownSubmissionObservation::Counter::CutoutDraws:TownSubmissionObservation::Counter::SolidDraws);
    g_renderer.context->DrawIndexed(mesh.indexCount, 0, 0);
    if (cutout)
    {
        EndAuthoredMaterial();
        if (!g_townAuthoredBinding.scoped)
        {
            g_renderer.context->VSSetShader(g_renderer.shadowVs.Get(), nullptr, 0);
            g_renderer.context->PSSetShader(nullptr, nullptr, 0);
        }
    }
}

bool CanRetainTownSolidShadowState(const Object& object)
{
    const auto& source = object.mesh.authoredSurface;
    return CanRetainTownAuthoredState(object) && source->townStaticZeroFlags &&
        source->surface.w == 0.0f && source->baseAlpha == 1.0f &&
        !source->shipBreachCutout && !source->stormRig &&
        !object.useWorldOverride && !object.windResponsive && !object.foliageSurface &&
        !object.firstPersonViewmodel && !object.renderAfterWeather &&
        object.stylizedEffectKind == 0.0f && object.sailOpen == 1.0f;
}

void DrawShadowObject(const Object& object, const PirateRender::MeshFrameInputs* capturedFrame = nullptr)
{
    if(!PirateGraphicsDX11::AllowObject(object))return;
    ConstantBuffer constants{};
    const XMMATRIX world=PrepareMeshObjectDraw(object,XMMatrixIdentity(),XMMatrixIdentity(),false,nullptr,&constants,capturedFrame);
    DrawShadowMeshWithWorld(object.mesh,world,object.sailOpen,&constants);
}

void RebuildSceneTerrainDebugMesh()
{
    if (g_sceneTerrainDebugVersion == g_sceneCollisionVersion)
    {
        return;
    }

    CpuMesh mesh;
    constexpr float lift = 0.026f;
    for (const SceneTerrainTriangle& triangle : g_sceneTerrainTriangles)
    {
        const bool walkable = triangle.normalY >= kWorldIslandWalkableNormalY;
        const XMFLOAT3 color = walkable
            ? Color(1.0f, 0.86f, 0.10f)
            : Color(0.95f, 0.16f, 0.08f);
        AddTriangle(
            mesh,
            {triangle.a.x, triangle.a.y + lift, triangle.a.z},
            {triangle.b.x, triangle.b.y + lift, triangle.b.z},
            {triangle.c.x, triangle.c.y + lift, triangle.c.z},
            color,
            walkable ? 0.34f : 0.46f);
    }

    g_sceneTerrainDebugMesh = CreateRenderMesh(mesh);
    g_sceneTerrainDebugVersion = g_sceneCollisionVersion;
}

void DrawSceneCollidersDebug(const XMMATRIX& view, const XMMATRIX& projection)
{
    if (!g_game.debugCollision)
    {
        return;
    }

    if (!g_sceneTerrainTriangles.empty())
    {
        RebuildSceneTerrainDebugMesh();
        Object terrain;
        terrain.mesh = g_sceneTerrainDebugMesh;
        g_renderer.context->OMSetBlendState(g_renderer.alphaBlendState.Get(), nullptr, 0xffffffff);
        DrawUnlitObject(terrain, view, projection);
        g_renderer.context->OMSetBlendState(nullptr, nullptr, 0xffffffff);
    }

    for (size_t colliderIndex = 0; colliderIndex < SceneColliderCount(); ++colliderIndex)
    {
        const SceneCollider& collider = SceneColliderAt(colliderIndex);
        Object outline;
        outline.mesh = g_colliderDebugMesh;
        outline.position = collider.position;
        outline.rotation = {collider.pitch, collider.yaw, collider.roll};
        const float halfX = collider.box ? collider.halfX : collider.radius;
        const float halfZ = collider.box ? collider.halfZ : collider.radius;
        const float halfY = collider.heightLimited ? collider.halfY : 0.55f;
        outline.scale = {
            std::max(halfX * 2.0f, 0.02f),
            std::max(halfY * 2.0f, 0.02f),
            std::max(halfZ * 2.0f, 0.02f)};
        DrawUnlitObject(outline, view, projection);
    }

    if (IsWalkMode())
    {
        Object actorOutline;
        actorOutline.mesh = g_capsuleDebugMesh;
        // Draw the actual physics capsule, not the separately adjusted visual
        // model root.  Using CaptainVisualBasePosition here hid grounding bugs:
        // the cyan capsule looked correct even when captainPosition (the value
        // passed to collision resolution) was below the moving deck.
        const XMFLOAT3 actorPos = CaptainWorldPosition();
        actorOutline.position = {
            actorPos.x,
            actorPos.y + kCollisionActorHeight * 0.5f,
            actorPos.z};
        actorOutline.scale = {
            kCaptainCollisionRadius * 2.0f,
            kCollisionActorHeight,
            kCaptainCollisionRadius * 2.0f};
        DrawUnlitObject(actorOutline, view, projection);
    }
}

void DrawPlayerActionDebug(const XMMATRIX& view, const XMMATRIX& projection)
{
    if (!g_game.actionTestArena || !g_game.actionDebugVisible || !IsWalkMode())
    {
        return;
    }

    const bool armed = g_game.playerMeleeActive && g_game.playerMeleeArmed &&
        IsValidItemIndex(g_game.playerMeleeItemIndex) &&
        Item(g_game.playerMeleeItemIndex).kind == ItemKind::Melee;
    const ItemDef& melee = armed ? Item(g_game.playerMeleeItemIndex) : kItems[0];
    const WeaponActionStep& step = PlayerWeaponActionStep(g_game.playerWeaponAction, melee, armed, g_game.playerMeleeComboIndex);
    const XMFLOAT3 origin = CaptainWorldPosition();
    const WeaponFamily family = MeleeWeaponFamily(melee, armed);
    const float activeStart = PlayerMeleeStartupSeconds(step);
    const float activeProgress = Clamp01(
        (g_game.playerMeleeTimer - activeStart) /
        std::max(PlayerMeleeActiveSeconds(step), 0.001f));
    const float easedProgress = SmoothStep01(activeProgress);
    const float comboSide = g_game.playerMeleeComboIndex % 2 == 1 ? -1.0f : 1.0f;
    const bool thrust = step.shape == WeaponHitShape::Thrust;
    const float angle = thrust
        ? 0.0f
        : comboSide * step.arcRadians * (0.52f - 1.04f * easedProgress);
    const float tipRadius = thrust
        ? step.range * (0.45f + activeProgress * 0.55f)
        : step.range;
    const float bladeRootRadius = family == WeaponFamily::Unarmed
        ? std::max(0.32f, step.range * 0.72f)
        : (family == WeaponFamily::Long ? 0.62f : 0.50f);
    const float rootRadius = std::min(
        bladeRootRadius,
        std::max(0.20f, tipRadius - 0.12f));
    const float bladeYaw = g_game.captainYaw + angle;
    float rootHeight = family == WeaponFamily::Long ? 0.72f : 0.76f;
    float tipHeight = family == WeaponFamily::Unarmed ? 0.88f : 0.84f;
    if (family == WeaponFamily::Heavy)
    {
        rootHeight = 0.88f;
        tipHeight = 1.52f - easedProgress * 1.02f;
    }
    else if (family == WeaponFamily::Long)
    {
        tipHeight = 0.80f + std::sin(activeProgress * kPi) * 0.06f;
    }
    else if (family == WeaponFamily::Cutlass && g_game.playerMeleeComboIndex >= 2)
    {
        tipHeight = 1.10f - easedProgress * 0.42f;
    }
    const XMFLOAT3 bladeRoot{
        origin.x + std::sin(bladeYaw) * rootRadius,
        origin.y + rootHeight,
        origin.z + std::cos(bladeYaw) * rootRadius};
    const XMFLOAT3 bladeTip{
        origin.x + std::sin(bladeYaw) * tipRadius,
        origin.y + tipHeight,
        origin.z + std::cos(bladeYaw) * tipRadius};
    float bladeThickness = 0.16f;
    switch (family)
    {
    case WeaponFamily::LightBlade: bladeThickness = 0.055f; break;
    case WeaponFamily::Cutlass: bladeThickness = 0.070f; break;
    case WeaponFamily::Heavy: bladeThickness = 0.110f; break;
    case WeaponFamily::Long: bladeThickness = 0.080f; break;
    case WeaponFamily::Unarmed: bladeThickness = 0.160f; break;
    }
    const float markerSize = bladeThickness * 2.0f;
    constexpr int bladeMarkers = 9;
    for (int markerIndex = 0; markerIndex < bladeMarkers; ++markerIndex)
    {
        const float t = static_cast<float>(markerIndex) /
            static_cast<float>(bladeMarkers - 1);
        Object marker;
        marker.mesh = g_capsuleDebugMesh;
        marker.position = {
            bladeRoot.x + (bladeTip.x - bladeRoot.x) * t,
            bladeRoot.y + (bladeTip.y - bladeRoot.y) * t,
            bladeRoot.z + (bladeTip.z - bladeRoot.z) * t};
        marker.scale = {markerSize, markerSize, markerSize};
        DrawUnlitObject(marker, view, projection);
    }

    Object actorOutline;
    actorOutline.mesh = g_capsuleDebugMesh;
    actorOutline.position = {origin.x, origin.y + kCollisionActorHeight * 0.5f, origin.z};
    actorOutline.rotation = {0.0f, g_game.captainYaw, 0.0f};
    actorOutline.scale = {kCaptainCollisionRadius * 2.0f, kCollisionActorHeight, kCaptainCollisionRadius * 2.0f};
    DrawUnlitObject(actorOutline, view, projection);

    for (const FootUnit& unit : g_game.footUnits)
    {
        if (!unit.alive || unit.team != UnitTeam::Enemy)
        {
            continue;
        }
        float radius = 0.38f;
        if (unit.kind == FootUnitKind::Troll)
        {
            radius = 0.72f;
        }
        else if (IsMonsterKind(unit.kind))
        {
            radius = MonsterProfile(unit.kind).collisionRadius;
        }
        else if (unit.kind == FootUnitKind::PirateBrute)
        {
            radius = 0.46f;
        }
        Object targetOutline;
        targetOutline.mesh = g_capsuleDebugMesh;
        targetOutline.position = {
            unit.position.x,
            unit.position.y + kCollisionActorHeight * 0.5f,
            unit.position.z};
        targetOutline.scale = {radius * 2.0f, kCollisionActorHeight, radius * 2.0f};
        DrawUnlitObject(targetOutline, view, projection);
    }

    const FootUnit* contactUnit = nullptr;
    for (const FootUnit& unit : g_game.footUnits)
    {
        if (unit.alive && unit.team == UnitTeam::Enemy &&
            unit.specialTarget == -2 && unit.meleeLogicCurrent.valid)
        {
            contactUnit = &unit;
            break;
        }
    }
    if (!contactUnit)
    {
        float nearestDistance = 999999.0f;
        for (const FootUnit& unit : g_game.footUnits)
        {
            if (!unit.alive || unit.team != UnitTeam::Enemy ||
                !unit.meleeRenderedBlade.valid)
            {
                continue;
            }
            const float distance = Length2D(unit.position, CaptainWorldPosition());
            if (distance < nearestDistance)
            {
                nearestDistance = distance;
                contactUnit = &unit;
            }
        }
    }
    if (!contactUnit)
    {
        return;
    }

    if (contactUnit->specialState >= 10 && contactUnit->specialState <= 12 &&
        !IsMonsterKind(contactUnit->kind))
    {
        const HumanoidMeleeActionDefinition& definition =
            HumanoidMeleeActionDefinitionFor(
                contactUnit->meleeActionFamily,
                contactUnit->attackVariant);
        const XMFLOAT3 attackForward{
            std::sin(contactUnit->meleeActionYaw),
            0.0f,
            std::cos(contactUnit->meleeActionYaw)};
        const XMFLOAT3 corridorCenter{
            contactUnit->position.x + attackForward.x * definition.preferredRange,
            contactUnit->position.y + kCollisionActorHeight * 0.5f,
            contactUnit->position.z + attackForward.z * definition.preferredRange};

        // Compact target corridor and forward ruler replace unbounded trail
        // history and expose whether the blade reaches its promised range.
        Object corridor;
        corridor.mesh = g_meleeDebugContactMesh;
        corridor.position = corridorCenter;
        corridor.scale = {0.76f, kCollisionActorHeight, 0.76f};
        DrawUnlitObject(corridor, view, projection);

        constexpr int rulerMarkers = 8;
        for (int markerIndex = 1; markerIndex <= rulerMarkers; ++markerIndex)
        {
            const float distance = definition.preferredRange *
                static_cast<float>(markerIndex) /
                static_cast<float>(rulerMarkers);
            Object marker;
            marker.mesh = g_meleeDebugContactMesh;
            marker.position = {
                contactUnit->position.x + attackForward.x * distance,
                contactUnit->position.y + 0.08f,
                contactUnit->position.z + attackForward.z * distance};
            marker.scale = {0.035f, 0.035f, 0.035f};
            DrawUnlitObject(marker, view, projection);
        }
    }

    const auto drawSegmentMarkers = [&](const MeleeWeaponSegment& segment, const RenderMesh& mesh)
    {
        if (!segment.valid)
        {
            return;
        }
        constexpr int markerCount = 11;
        for (int markerIndex = 0; markerIndex < markerCount; ++markerIndex)
        {
            const float t = static_cast<float>(markerIndex) /
                static_cast<float>(markerCount - 1);
            Object marker;
            marker.mesh = mesh;
            marker.position = MeleeLerp(segment.root, segment.tip, t);
            const float size = std::max(0.025f, segment.radius * 1.45f);
            marker.scale = {size, size, size};
            DrawUnlitObject(marker, view, projection);
        }
    };
    drawSegmentMarkers(contactUnit->meleeLogicPrevious, g_meleeDebugEnemyPreviousMesh);
    drawSegmentMarkers(contactUnit->meleeLogicCurrent, g_meleeDebugEnemyCurrentMesh);
    drawSegmentMarkers(contactUnit->meleePlayerGuardPrevious, g_meleeDebugPlayerPreviousMesh);
    drawSegmentMarkers(contactUnit->meleePlayerGuardCurrent, g_meleeDebugPlayerCurrentMesh);
    drawSegmentMarkers(contactUnit->meleeRenderedBlade, g_meleeDebugRenderedMesh);
    if (g_game.playerRenderedBladeValid && g_game.playerRenderedBladeFirstPerson)
    {
        MeleeWeaponSegment renderedPlayerBlade;
        renderedPlayerBlade.root = g_game.playerRenderedBladeRoot;
        renderedPlayerBlade.tip = g_game.playerRenderedBladeTip;
        renderedPlayerBlade.radius = 0.042f;
        renderedPlayerBlade.valid = true;
        drawSegmentMarkers(renderedPlayerBlade, g_meleeDebugPlayerRenderedMesh);
    }

    if (contactUnit->meleeClashDebug.contact)
    {
        Object contactMarker;
        contactMarker.mesh = g_meleeDebugContactMesh;
        contactMarker.position = contactUnit->meleeClashDebug.contactPoint;
        contactMarker.scale = {0.075f, 0.075f, 0.075f};
        DrawUnlitObject(contactMarker, view, projection);

        MeleeWeaponSegment normalLine;
        normalLine.root = contactUnit->meleeClashDebug.contactPoint;
        normalLine.tip = MeleeAdd(
            normalLine.root,
            MeleeScale(contactUnit->meleeClashDebug.contactNormal, 0.28f));
        normalLine.radius = 0.015f;
        normalLine.valid = true;
        drawSegmentMarkers(normalLine, g_meleeDebugContactMesh);
    }
}

void LogMessage(const wchar_t* message)
{
    message = LocalizedMessageText(message);
    wcsncpy_s(g_game.message, message, _TRUNCATE);
    g_game.messageTimer = 3.0f;
    OutputDebugStringW(message);
    OutputDebugStringW(L"\n");
}

WeatherState WeatherStateAtTime(float timeSeconds);

float SeaWaveIntensityDefaultCpu(float timeSeconds);
float SeaWaveIntensity(float timeSeconds)
{
    return SeaWaveIntensityDefaultCpu(timeSeconds);
}

float LocalWeatherWindDefaultCpu(const WeatherState& fallback);
float LocalWeatherWind(const WeatherState& fallback)
{
    return LocalWeatherWindDefaultCpu(fallback);
}

void SetDebugWindSimulationPaused(bool paused)
{
    if (paused == g_game.debugWindSimulationPaused)
    {
        return;
    }
    if (paused)
    {
        const WeatherState weather = WeatherStateAtTime(GameClockSeconds());
        g_game.debugWindFrozenSurfaceWind = g_game.localEnvironment.initialized
            ? g_game.localEnvironment.surfaceWind
            : weather.wind;
        g_game.debugWindFrozenSurfaceWindValid = true;
    }
    else
    {
        g_game.debugWindFrozenSurfaceWindValid = false;
    }
    g_game.debugWindSimulationPaused = paused;
}

float LocalWeatherRainDefaultCpu(const WeatherState& fallback);
float LocalWeatherRain(const WeatherState& fallback)
{
    return LocalWeatherRainDefaultCpu(fallback);
}

float LocalWeatherStormDefaultCpu(const WeatherState& fallback);
float LocalWeatherStorm(const WeatherState& fallback)
{
    return LocalWeatherStormDefaultCpu(fallback);
}

float LocalWeatherFogDefaultCpu(const WeatherState& fallback);
float LocalWeatherFog(const WeatherState& fallback)
{
    return LocalWeatherFogDefaultCpu(fallback);
}

float LocalWeatherPressureDefaultCpu(const WeatherState& fallback);
float LocalWeatherPressure(const WeatherState& fallback)
{
    return LocalWeatherPressureDefaultCpu(fallback);
}

struct OceanWaveComponent
{
    float dirX;
    float dirZ;
    float wavelength;
    float amplitude;
    float phase;
    float steepness;
};

struct OceanSample
{
    float height = 0.0f;
    float slopeX = 0.0f;
    float slopeZ = 0.0f;
    float crest = 0.0f;
};

struct OceanGerstnerWave
{
    float dirX;
    float dirZ;
    float wavelength;
    float amplitude;
    float speed;
    float steepness;
    float phase;
};

struct FftOceanCell
{
    float height = 0.0f;
    float slopeX = 0.0f;
    float slopeZ = 0.0f;
};

constexpr std::array<OceanWaveComponent, 12> kOceanSpectrum{{
    // Discrete swell and local wind sea. Mirror OceanSpectrumBandShader.
    {0.86f, 0.50f, 41.7f, 0.066f, 3.81f, 0.62f},
    {0.62f, 0.78f, 33.4f, 0.09f, 1.31f, 0.65f},
    {-0.22f, 0.98f, 26.3f, 0.073f, 5.13f, 0.59f},
    {0.98f, -0.18f, 19.6f, 0.043f, 2.54f, 0.52f},
    {-0.76f, 0.65f, 12.7f, 0.04f, 4.66f, 0.51f},
    {0.37f, -0.93f, 9.15f, 0.059f, 0.32f, 0.53f},
    {0.91f, 0.41f, 7.42f, 0.049f, 2.84f, 0.49f},
    {-0.55f, 0.84f, 5.77f, 0.033f, 5.68f, 0.43f},
    {0.18f, 0.98f, 4.67f, 0.023f, 1.23f, 0.38f},
    {-0.96f, -0.29f, 3.63f, 0.015f, 4.4f, 0.33f},
    {0.70f, -0.71f, 2.86f, 0.011f, 2.51f, 0.3f},
    {-0.12f, -0.99f, 2.19f, 0.008f, 0.17f, 0.25f},
}};

constexpr std::array<OceanGerstnerWave, kOceanGerstnerWaveCount> kOceanGerstnerWaves{{
    // Choppy displacement carriers, two per family. Angular offsets are
    // resolved once in carrier space, independent of instantaneous weather.
    {0.84f, 0.54f, 44.3f, 0.157f, 1.0f, 0.27f, 1.80f},
    {0.42f, 0.91f, 31.0f, 0.278f, 1.0f, 0.30f, 2.15f},
    {-0.20f, 0.98f, 23.2f, 0.199f, 1.0f, 0.38f, 4.30f},
    {0.96f, -0.28f, 10.8f, 0.106f, 1.0f, 0.41f, 5.65f},
}};

float OceanWindAngle(float gameClockSeconds)
{
    return 0.72f +
        std::sin(gameClockSeconds * 0.000043f + 0.65f) * 0.62f +
        std::sin(gameClockSeconds * 0.000137f + 2.10f) * 0.28f;
}

float OceanCarrierAngleDefaultCpu();
float OceanCarrierAngle()
{
    return OceanCarrierAngleDefaultCpu();
}

XMFLOAT2 OceanCarrierDirectionDefaultCpu();
XMFLOAT2 OceanCarrierDirection()
{
    return OceanCarrierDirectionDefaultCpu();
}

XMFLOAT2 OceanWindDirection(float gameClockSeconds)
{
    const float windAngle = OceanWindAngle(gameClockSeconds);
    XMFLOAT2 wind{std::sin(windAngle), std::cos(windAngle)};
    const float automaticWeight = DebugWeatherPresetWeight(0);
    if (automaticWeight > 0.001f)
    {
        const WeatherBlend blend = CurrentWeatherBlobBlend();
        const float follow = Clamp01(blend.wind * 0.62f + blend.storm * 0.18f) * automaticWeight;
        wind = Normalize2D(Lerp2D(wind, blend.windDirection, follow), wind);
    }
    return wind;
}

float OceanDirectionalityDefaultCpu(const WeatherState& weather);
float OceanDirectionality(const WeatherState& weather)
{
    return OceanDirectionalityDefaultCpu(weather);
}

XMFLOAT2 ResolveOceanWaveDirectionDefaultCpu(float baseDirX, float baseDirZ, float wavelength, int index, const WeatherState& weather, float gameClockSeconds, float& directionalGain);
XMFLOAT2 ResolveOceanWaveDirection(float baseDirX, float baseDirZ, float wavelength, int index, const WeatherState& weather, float gameClockSeconds, float& directionalGain)
{
    return ResolveOceanWaveDirectionDefaultCpu(baseDirX, baseDirZ, wavelength, index, weather, gameClockSeconds, directionalGain);
}

XMFLOAT2 OceanCurrentAt(float gameClockSeconds)
{
    const WeatherState weather = WeatherStateAtTime(gameClockSeconds);
    const float windAngle = OceanWindAngle(gameClockSeconds);
    const float crossSwell = std::sin(gameClockSeconds * 0.000071f + 1.40f) * 0.34f;
    const float currentAngle = windAngle + 0.46f + crossSwell;
    const float strength = (0.12f + LocalWeatherWind(weather) * 0.22f +
        LocalWeatherStorm(weather) * 0.16f) * (1.0f - LocalWeatherRain(weather) * 0.08f);
    return {
        std::sin(currentAngle) * strength,
        std::cos(currentAngle) * strength};
}

StormOceanParams ResolveStormOceanParamsDefaultCpu(float timeSeconds);
StormOceanParams ResolveStormOceanParams(float timeSeconds)
{
    return ResolveStormOceanParamsDefaultCpu(timeSeconds);
}

OceanSample StormSwellSampleAtDefaultCpu(float x, float z, float timeSeconds);
OceanSample StormSwellSampleAt(float x, float z, float timeSeconds)
{
    return StormSwellSampleAtDefaultCpu(x, z, timeSeconds);
}

float OceanWaveSetAtDefaultCpu(float x, float z, float timeSeconds);
float OceanWaveSetAt(float x, float z, float timeSeconds)
{
    return OceanWaveSetAtDefaultCpu(x, z, timeSeconds);
}

OceanGerstnerWave ResolvedOceanGerstnerWaveDefaultCpu(int index, float timeSeconds);
OceanGerstnerWave ResolvedOceanGerstnerWave(int index, float timeSeconds)
{
    return ResolvedOceanGerstnerWaveDefaultCpu(index, timeSeconds);
}

constexpr int kFftOceanSize = 64;
constexpr int kFftOceanCellCount = kFftOceanSize * kFftOceanSize;
constexpr float kFftOceanPatchSize = 128.0f;
#include "gameplay/environment/pirate_ocean_fft_history_original_cpu.h"

float GaussianFromHash(uint32_t seed)
{
    return GaussianFromHashOriginalCpu(seed);
}

void InitializeFftOcean(float gameClockSeconds)
{
    InitializeFftOceanOriginalCpu(FftOceanDefaultSourcesOriginalCpu{}, gameClockSeconds);
}

void Fft1D(std::complex<float>* data, int stride, bool inverse)
{
    Fft1DOriginalCpu(data, stride, inverse);
}

void UpdateFftOcean(float timeSeconds)
{
    UpdateFftOceanOriginalCpu(FftOceanDefaultSourcesOriginalCpu{}, timeSeconds);
}

FftOceanCell FftOceanSampleAt(float x, float z, float timeSeconds)
{
    return FftOceanSampleAtOriginalCpu(FftOceanDefaultSourcesOriginalCpu{}, x, z, timeSeconds);
}

float OceanGerstnerAmplitudeScaleDefaultCpu(float timeSeconds);
float OceanGerstnerAmplitudeScale(float timeSeconds)
{
    return OceanGerstnerAmplitudeScaleDefaultCpu(timeSeconds);
}

OceanSample OceanGerstnerSampleAtDefaultCpu(float x, float z, float timeSeconds);
OceanSample OceanGerstnerSampleAt(float x, float z, float timeSeconds)
{
    return OceanGerstnerSampleAtDefaultCpu(x, z, timeSeconds);
}

#include "gameplay/environment/pirate_captain_water_surface_original_cpu.h"
OceanSample OceanSpectrumSampleAtDefaultCpu(float x, float z, float timeSeconds);
OceanSample OceanSpectrumSampleAt(float x, float z, float timeSeconds)
{
    return OceanSpectrumSampleAtDefaultCpu(x, z, timeSeconds);
}

float ShipSeascapeHash(float x, float z)
{
    const float value = std::sin(x * 127.1f + z * 311.7f) * 43758.5453123f;
    return value - std::floor(value);
}

float ShipSeascapeNoise(float x, float z)
{
    const float ix = std::floor(x);
    const float iz = std::floor(z);
    const float fx = x - ix;
    const float fz = z - iz;
    const float ux = fx * fx * (3.0f - 2.0f * fx);
    const float uz = fz * fz * (3.0f - 2.0f * fz);
    const float a = ShipSeascapeHash(ix, iz);
    const float b = ShipSeascapeHash(ix + 1.0f, iz);
    const float c = ShipSeascapeHash(ix, iz + 1.0f);
    const float d = ShipSeascapeHash(ix + 1.0f, iz + 1.0f);
    const float lower = a + (b - a) * ux;
    const float upper = c + (d - c) * ux;
    return (lower + (upper - lower) * uz) * 2.0f - 1.0f;
}

float ShipSeascapeOctave(float x, float z, float choppy)
{
    const float warp = ShipSeascapeNoise(x, z);
    x += warp;
    z += warp;
    float waveX = 1.0f - std::abs(std::sin(x));
    float waveZ = 1.0f - std::abs(std::sin(z));
    const float swellX = std::abs(std::cos(x));
    const float swellZ = std::abs(std::cos(z));
    waveX += (swellX - waveX) * waveX;
    waveZ += (swellZ - waveZ) * waveZ;
    return std::pow(Clamp01(1.0f - std::pow(Clamp01(waveX * waveZ), 0.65f)), choppy);
}

#include "gameplay/ships/pirate_ship_seascape_wave_original_cpu.h"

float ShipSeascapeWaveSetAt(float x, float z, float timeSeconds, float effectiveWind, float directionality, float storm)
{
    return ShipSeascapeWaveSetAtOriginalCpu(ShipSeascapeDefaultSourcesOriginalCpu{},x,z,timeSeconds,effectiveWind,directionality,storm);
}

float ShipSeascapeWaveHeightAt(float x, float z, float timeSeconds)
{
    return ShipSeascapeWaveHeightAtOriginalCpu(ShipSeascapeDefaultSourcesOriginalCpu{},x,z,timeSeconds);
}

inline XMFLOAT3 ExplosionOceanWaveSampleAt(float x, float z, float timeSeconds);

#include "gameplay/ships/pirate_ship_physics_wave_original_cpu.h"
#include "gameplay/environment/pirate_ocean_query.h"
// Defined after the real wake history by pirate_explosion_water_query.h.
namespace ExplosionWaterQuery {
inline OceanQuery::Surface Sample(float x,float z,float time);
inline float Height(float x,float z,float time);
}
OceanSample ShipPhysicsWaveSampleAt(float x, float z, float timeSeconds)
{
    if(OceanQuery::Active()){
        const auto sample=ExplosionWaterQuery::Sample(x,z,timeSeconds);
        return {sample.height,sample.gradientX,sample.gradientZ,sample.crest};
    }
    return ShipPhysicsWaveSampleAtOriginalCpu(ShipPhysicsDefaultSourcesOriginalCpu{},x,z,timeSeconds);
}

float SeaWaveHeightAtDefaultCpu(float x, float z, float timeSeconds);
float SeaWaveHeightAt(float x, float z, float timeSeconds)
{
    return SeaWaveHeightAtDefaultCpu(x, z, timeSeconds);
}

float SeaWaveCrestAt(float x, float z, float timeSeconds)
{
    return OceanSpectrumSampleAt(x, z, timeSeconds).crest;
}

float ShipPhysicsWaveHeightAt(float x, float z, float timeSeconds)
{
    if(NavalSalvoProbe::enabled)++NavalSalvoProbe::current.heights;
    if(OceanQuery::Active())return ExplosionWaterQuery::Height(x,z,timeSeconds);
    return ShipPhysicsWaveSampleAt(x, z, timeSeconds).height;
}

bool EndDepartedTownAssetPreviewCpu()
{
    // Leaving the island ends the temporary inspection; returning never revives it.
    if (PirateRender::ResolveTownNoticePhaseCpu(g_townPreview.worldInstance,g_townPreview.enabled,
        IsWorldIslandWalk(),g_game.worldSeed==g_townPreview.worldSeed,
        g_game.activeWorldIslandIndex==g_townPreview.islandIndex)==PirateRender::TownNoticePhaseCpu::TemporaryExit)
    {
        g_townPreview.enabled = false;
        g_townLighting.active = false;
        DeactivateTownWorldLighting();
        return true;
    }
    return false;
}

void AddTownAssetPreview()
{
    // The permanent tavern is already in the streamed island object list.
    if (g_townPreview.worldInstance) { AddGoldenwakeWorldNotices(); return; }
    if (!g_townPreview.enabled || EndDepartedTownAssetPreviewCpu()) return;
    const XMMATRIX world = XMMatrixScaling(kTownPreviewScale, kTownPreviewScale, kTownPreviewScale) *
        XMMatrixRotationY(g_townPreview.yaw) * XMMatrixTranslation(
        g_townPreview.position.x, g_townPreview.position.y, g_townPreview.position.z);
    const auto slot=[](std::size_t,const RenderMesh& mesh){return TownNoticePartIndex(mesh);};
    const auto facts=[](const RenderMesh& mesh) {
        return PirateRender::TownNoticeMeshFactsCpu46{bool(mesh.authoredSurface),
            mesh.authoredSurface && mesh.authoredSurface->thinGlass};
    };
    const auto emit=[](std::size_t,const RenderMesh& mesh,int,const PirateRender::OriginalObjectMaterializationCpu41& full) {
        Object object;object.mesh=mesh;
        g_dynamicObjects.push_back(PirateRender::MaterializeOriginalObjectCpu41(std::move(object),full));
    };
    PirateRender::EmitTownNoticePartOriginalObjectsCpu46(g_townPreview.meshes,CaptureTownNoticeMotionCpu(),
        world,false,slot,facts,emit);
    // Original temporary preview updates ink AFTER its entire model prefix.
    UpdateTownNoticeMeshes();
    PirateRender::EmitTownNoticePartOriginalObjectsCpu46(g_townNotices.meshes,CaptureTownNoticeMotionCpu(),
        world,false,[](std::size_t i,const RenderMesh&){return int(i);},facts,emit);
}

float ShipPhysicsWaveCrestAt(float x, float z, float timeSeconds)
{
    return ShipPhysicsWaveSampleAt(x, z, timeSeconds).crest;
}

void AddOuterSeaObject(const XMFLOAT3& seaOrigin, float yOffset = -0.24f)
{
    Object outerSea;
    outerSea.mesh = g_outerSeaMesh;
    outerSea.position = {seaOrigin.x, yOffset, seaOrigin.z};
    g_waterObjects.push_back(outerSea);
}

void AddIslandShorelineDecals(const WorldIslandInstance& instance)
{
    if (instance.shorelineObject.mesh.vertexBuffer && instance.shorelineObject.mesh.indexBuffer)
    {
        g_shorelineDecalObjects.push_back(instance.shorelineObject);
    }
}

void AddAnimatedCharacterLimbs(
    const RenderMesh& armMesh,
    const RenderMesh& legMesh,
    const XMFLOAT3& root,
    float yaw,
    const XMFLOAT3& scale,
    float moveAnim,
    float meleeAnim,
    float rangedAnim,
    bool hasMeleeWeapon,
    bool hasRangedWeapon,
    bool meleeCrit,
    int meleeComboIndex = 0,
    WeaponFamily meleeFamily = WeaponFamily::Cutlass,
    float meleeAnimDuration = 0.34f,
    float meleeProgressOverride = -1.0f,
    int meleeItemIndex = -1,
    int rangedItemIndex = -1,
    bool guarding = false,
    float guardBlend = 0.0f,
    float guardImpact = 0.0f,
    float parryRecoil = 0.0f,
    bool rangedAiming = false,
    float rangedAimBlend = 0.0f,
    float rangedRecoil = 0.0f,
    float rangedReloadProgress = -1.0f,
    PlayerWeaponAction weaponAction = PlayerWeaponAction::Normal,
    WeaponTrail* weaponTrail = nullptr);

float PlayerRangedReloadProgress();

CpuMesh MakeEditorPrimitiveMesh(const std::vector<EditorPrimitive>& primitives)
{
    CpuMesh mesh;
    for (EditorPrimitive primitive : primitives)
    {
        SanitizeEditorPrimitive(primitive);
        AddEditorPrimitiveToMesh(mesh, primitive);
    }
    return mesh;
}

std::shared_ptr<const PirateRender::SceneHumanPartGeometryCpu>& OriginalWeatherRainGeometryStorage80y()
{
    static std::shared_ptr<const PirateRender::SceneHumanPartGeometryCpu> source;return source;
}
std::shared_ptr<const PirateRender::SceneHumanPartGeometryCpu>& OriginalWindVisualGeometryStorage81a()
{
    static std::shared_ptr<const PirateRender::SceneHumanPartGeometryCpu> source;return source;
}
std::shared_ptr<const PirateRender::SceneHumanPartGeometryCpu>& OriginalWeatherRainRippleGeometryStorage80z()
{
    static std::shared_ptr<const PirateRender::SceneHumanPartGeometryCpu> source;return source;
}
#include "rendering/scene/pirate_shared_weather_original85et_cpu.h"
struct OriginalSharedWeatherDx11Backend85etCpu
{
    using Result=RenderMesh;
    Result CreatePreparedRenderMesh(PirateRender::PreparedRenderMeshCpu<CpuMesh>&& prepared)const
    {return ::CreateRenderMesh(std::move(prepared.mesh));}
    Result CreateRenderMesh(CpuMesh&& mesh)const{return ::CreateRenderMesh(std::move(mesh));}
    Result CreateRenderMesh(const CpuMesh& mesh)const{return ::CreateRenderMesh(mesh);}
    void PublishRain(Result&& mesh)const{g_weatherRainMesh=std::move(mesh);}
    void PublishRainRipple(PirateRender::PreparedRenderMeshCpu<CpuMesh>&& prepared)const
    {g_weatherRainRippleMesh=::CreateRenderMesh(std::move(prepared.mesh));}
    void PublishWind(size_t kind,PirateRender::PreparedRenderMeshCpu<CpuMesh>&& prepared)const
    {g_windVisualStrokeMeshes[kind]=::CreateRenderMesh(std::move(prepared.mesh));}
};
RenderMesh CreateEditorAwareRenderMesh(EditorTarget target, const CpuMesh& fallback)
{
    OriginalSharedWeatherDx11Backend85etCpu backend;
    return PirateSharedWeatherOriginal85etCpu::CreateEditorAwareRenderMesh(backend,target,fallback);
}

std::array<int, 4> SceneHumanAppearanceKeyCpu(const CharacterAppearance& appearance)
{
    return {appearance.hat, appearance.beard, appearance.shirt, appearance.pants};
}

std::shared_ptr<const PirateRender::SceneHumanVisualGeometryCpu>
BuildSceneHumanVisualGeometryCpu(const CharacterAppearance& appearance)
{
    auto source = std::make_shared<PirateRender::SceneHumanVisualGeometryCpu>();
    source->appearance = SceneHumanAppearanceKeyCpu(appearance);
    for (std::size_t partIndex = 0; partIndex < source->parts.size(); ++partIndex)
        source->parts[partIndex] = PirateRender::CaptureSceneHumanPartGeometryCpu(
            PirateRender::PrepareRenderMeshCpu(
                MakeCubeRigCharacterPartMesh(static_cast<int>(partIndex), appearance)));
    return source;
}

#include "rendering/scene/pirate_shared_scene_part2_original85ev_cpu.h"
struct OriginalSharedPart2Dx11Backend85evCpu
{
    using Result=RenderMesh;
    using HumanResult=HumanVisualMeshes;
    Result CreatePreparedRenderMesh(PirateRender::PreparedRenderMeshCpu<CpuMesh>&& p)const{return ::CreateRenderMesh(std::move(p.mesh));}
    Result CreateRenderMesh(CpuMesh&& m)const{return ::CreateRenderMesh(std::move(m));}
    Result CreateRenderMesh(const CpuMesh& m)const{return ::CreateRenderMesh(m);}
    Result CreateFreshRenderMesh(PirateRender::FreshPreparedRenderMeshUploadCpu<CpuMesh> m)const{return ::CreateFreshRenderMesh(std::move(m));}
    Result CreateDynamicRenderMesh(const CpuMesh& m)const{return ::CreateDynamicRenderMesh(m);}
    void Publish(PirateSharedScenePart2Original85evCpu::Target t,std::size_t i,std::size_t j,Result&& m)const
    {
        using Target=PirateSharedScenePart2Original85evCpu::Target;
        switch(t) {
        case Target::TavernTable:g_tavernTableMesh=std::move(m);return;
        case Target::MusicStage:g_musicStageMesh=std::move(m);return;
        case Target::FirearmShot:g_firearmShotMesh=std::move(m);return;
        case Target::PlayerShot:g_playerShotMesh=std::move(m);return;
        case Target::EnemyShot:g_enemyShotMesh=std::move(m);return;
        case Target::HitEffect:g_hitEffectMesh=std::move(m);return;
        case Target::ShipFoam:g_shipFoamMesh=std::move(m);return;
        case Target::ShipRipple:g_shipRippleMesh=std::move(m);return;
        case Target::ShipSpraySheet:g_shipSpraySheetMesh=std::move(m);return;
        case Target::ShipImpactStream:g_shipImpactStreamMesh=std::move(m);return;
        case Target::ShipSprayStream:g_shipSprayStreamMesh=std::move(m);return;
        case Target::ShipSprayDroplet:g_shipSprayDropletMesh=std::move(m);return;
        case Target::ShipSprayMist:g_shipSprayMistMesh=std::move(m);return;
        case Target::DeckFire:g_deckFireMesh=std::move(m);return;
        case Target::DeckSmoke:g_deckSmokeMesh=std::move(m);return;
        case Target::MerchantCharacter:g_merchantCharacterMesh=std::move(m);return;
        case Target::Captain:g_captainMesh=std::move(m);return;
        case Target::CaptainArm:g_captainArmMesh=std::move(m);return;
        case Target::EnemyCrew:g_enemyCrewMesh=std::move(m);return;
        case Target::Troll:g_trollMesh=std::move(m);return;
        case Target::TrollArm:g_trollArmMesh=std::move(m);return;
        case Target::TrollLeg:g_trollLegMesh=std::move(m);return;
        case Target::TrollBerserkEye:g_trollBerserkEyeMesh=std::move(m);return;
        case Target::TrollShockwave:g_trollShockwaveMesh=std::move(m);return;
        case Target::TrollSweepTrail:g_trollSweepTrailMesh=std::move(m);return;
        case Target::AnchorBlade:g_anchorBladeMesh=std::move(m);return;
        case Target::MonsterSpell:g_monsterSpellMesh=std::move(m);return;
        case Target::MonsterTidePool:g_monsterTidePoolMesh=std::move(m);return;
        case Target::FirstPersonHeavyTrail:g_firstPersonHeavyTrailMesh=std::move(m);return;
        case Target::FirstPersonThrustTrail:g_firstPersonThrustTrailMesh=std::move(m);return;
        case Target::FirstPersonGuardFlash:g_firstPersonGuardFlashMesh=std::move(m);return;
        case Target::TrainingDummy:g_trainingDummyMesh=std::move(m);return;
        case Target::ShipImpactWater:g_shipImpactWaterMeshes[i]=std::move(m);return;
        case Target::ShipSideRibbon:g_shipSideRibbonMeshes[i]=std::move(m);return;
        case Target::MonsterCubeRig:g_monsterCubeRigMeshes[i][j]=std::move(m);return;
        case Target::MonsterPreview:g_monsterPreviewMeshes[i]=std::move(m);return;
        case Target::WeaponTrail:g_weaponTrailMeshes[i]=std::move(m);return;
        default:throw std::runtime_error("Invalid original Part2 DX11 publication target.");
        }
    }
    void PublishHuman(PirateSharedScenePart2Original85evCpu::Target t,HumanResult&& m)const
    {
        using Target=PirateSharedScenePart2Original85evCpu::Target;
        switch(t) {
        case Target::MerchantCubeRig:g_merchantCubeRigMeshes=std::move(m);return;
        case Target::CaptainCubeRig:g_captainCubeRigMeshes=std::move(m);return;
        case Target::EnemyCubeRig:g_enemyCubeRigMeshes=std::move(m);return;
        default:throw std::runtime_error("Invalid original Part2 DX11 human publication target.");
        }
    }
};
namespace PirateSharedScenePart2Original85evCpu
{
template<class Backend>
typename Backend::HumanResult CreateHumanVisualMeshes(Backend& backend,const CharacterAppearance& appearance,
    std::shared_ptr<const PirateRender::SceneHumanVisualGeometryCpu>* originalSource = nullptr)
{
    typename Backend::HumanResult meshes{};
    auto source = originalSource
        ? std::make_shared<PirateRender::SceneHumanVisualGeometryCpu>() : nullptr;
    if (source) source->appearance = SceneHumanAppearanceKeyCpu(appearance);
    for (size_t partIndex = 0; partIndex < meshes.size(); ++partIndex)
    {
        auto cpu = MakeCubeRigCharacterPartMesh(static_cast<int>(partIndex), appearance);
        if (source && partIndex < source->parts.size())
        {
            auto prepared = PirateRender::PrepareRenderMeshCpu(std::move(cpu));
            source->parts[partIndex] = PirateRender::CaptureSceneHumanPartGeometryCpu(prepared);
            meshes[partIndex] = backend.CreatePreparedRenderMesh(std::move(prepared));
        }
        else meshes[partIndex] = backend.CreateRenderMesh(std::move(cpu));
    }
    if (originalSource) *originalSource = std::move(source);
    return meshes;
}
}
HumanVisualMeshes CreateHumanVisualMeshes(const CharacterAppearance& appearance,
    std::shared_ptr<const PirateRender::SceneHumanVisualGeometryCpu>* originalSource = nullptr)
{
    OriginalSharedPart2Dx11Backend85evCpu backend;
    return PirateSharedScenePart2Original85evCpu::CreateHumanVisualMeshes(backend,appearance,originalSource);
}

PirateRender::PreparedRenderMeshCpu<CpuMesh> PrepareStaticHumanVisualMeshOriginalCpu(const CharacterAppearance& appearance)
{
    // Original complete sixteen-node rest-pose body, not the live posed rig.
    return PirateRender::PrepareRenderMeshCpu(MakeStaticCubeRigCharacterMesh(appearance));
}
namespace PirateSharedScenePart2Original85evCpu
{
template<class Backend>
typename Backend::Result CreateStaticHumanVisualMesh(Backend& backend,const CharacterAppearance& appearance)
{
    auto prepared=PrepareStaticHumanVisualMeshOriginalCpu(appearance);
    return backend.CreatePreparedRenderMesh(std::move(prepared));
}
}
RenderMesh CreateStaticHumanVisualMesh(const CharacterAppearance& appearance)
{
    OriginalSharedPart2Dx11Backend85evCpu backend;
    return PirateSharedScenePart2Original85evCpu::CreateStaticHumanVisualMesh(backend,appearance);
}

// The shared stage-6 preview mesh recipes, before either backend uploads them.
CpuMesh MakeWorldIslandPreviewMeshCpu(PirateRender::WorldIslandPreviewMeshKindCpu kind)
{
    using Kind = PirateRender::WorldIslandPreviewMeshKindCpu;
    switch (kind)
    {
    case Kind::Food: return MakeFoodPickupMesh();
    case Kind::TradeGood: return MakeTradeGoodPickupMesh();
    case Kind::Merchant: return MakeStaticCubeRigCharacterMesh({3, 2, 4, 2});
    case Kind::TideMutant: return MakeStaticMonsterCubeRigMesh(FootUnitKind::TideMutant);
    case Kind::TideTouchedIslander: return MakeStaticMonsterCubeRigMesh(FootUnitKind::TideTouchedIslander);
    case Kind::Crab: return MakeCrabMesh();
    case Kind::Seabird: return MakeSeabirdMesh();
    case Kind::BilgeCrawler: return MakeStaticMonsterCubeRigMesh(FootUnitKind::BilgeCrawler);
    case Kind::DrownedDeckhand: return MakeStaticMonsterCubeRigMesh(FootUnitKind::DrownedDeckhand);
    case Kind::SeaWitch: return MakeStaticMonsterCubeRigMesh(FootUnitKind::SeaWitch);
    case Kind::AnchorOgre: return MakeStaticMonsterCubeRigMesh(FootUnitKind::AnchorOgre);
    case Kind::Primitive: return MakeStaticCubeRigCharacterMesh({3, 3, 2, 1});
    case Kind::EnemyCrew: return MakeStaticCubeRigCharacterMesh({1, 1, 1, 0});
    }
    throw std::invalid_argument("Unknown world island preview mesh kind.");
}

const RenderMesh* HumanBakedAnimationFrame(
    size_t profileIndex,
    HumanBakedClip clip,
    float sampleTimeSeconds)
{
    if (profileIndex >= g_humanModelAnimationMeshes.size()) return nullptr;
    const size_t clipIndex = static_cast<size_t>(clip);
    std::vector<RenderMesh>& frames =
        g_humanModelAnimationMeshes[profileIndex][clipIndex];
    const HumanBakedClipSpec& spec = HumanBakedAnimationSpec(clip);
    if (frames.empty())
    {
        frames.reserve(spec.frameCount);
        for (size_t frameIndex = 0; frameIndex < spec.frameCount; ++frameIndex)
        {
            CpuMesh cpu;
            if (!LoadHumanBakedAnimationFrameCpu(profileIndex, clip, frameIndex, cpu))
            {
                frames.clear();
                return nullptr;
            }
            frames.push_back(CreateRenderMesh(cpu));
        }
    }
    if (frames.empty()) return nullptr;

    float progress = sampleTimeSeconds / std::max(0.001f, spec.duration);
    if (spec.loop)
    {
        progress -= std::floor(progress);
        if (progress < 0.0f) progress += 1.0f;
    }
    else
    {
        progress = Clamp01(progress);
    }
    const float framePosition = spec.loop
        ? progress * static_cast<float>(frames.size())
        : progress * static_cast<float>(frames.size() - 1);
    const size_t frameIndex = std::min(
        static_cast<size_t>(framePosition),
        frames.size() - 1);
    return &frames[frameIndex];
}

template<class Placement>
void ApplyEditorRouteMotionCpu(Placement& object, EditorTarget target, float timeSeconds, float seed)
{
    const EditorTweak& tweak = ConstEditorTweakFor(target);
    const float amplitude = std::max(0.0f, tweak.route.x - 1.0f);
    const float lift = tweak.route.y - 1.0f;
    const float speed = 0.45f + tweak.route.z * 0.75f;
    if (amplitude > 0.001f || std::abs(lift) > 0.001f)
    {
        const float phase = timeSeconds * speed + seed;
        object.position.x += std::sin(phase) * amplitude * 0.34f;
        object.position.y += std::cos(phase * 1.27f) * lift * 0.26f;
        object.position.z += std::cos(phase * 0.83f) * amplitude * 0.34f;
    }
    object.rotation.y += timeSeconds * (tweak.route.z - 1.0f) * 1.25f;
}

void ApplyEditorRouteMotion(Object& object, EditorTarget target, float timeSeconds, float seed)
{
    ApplyEditorRouteMotionCpu(object,target,timeSeconds,seed);
}

float TownPathPatchLocalGroundY(const Island& island, const XMFLOAT3& localCenter, float halfX, float halfZ, float yaw)
{
    const XMFLOAT3 right{std::cos(yaw), 0.0f, -std::sin(yaw)};
    const XMFLOAT3 forward{std::sin(yaw), 0.0f, std::cos(yaw)};
    const float sampleX[] = {-halfX, 0.0f, halfX};
    const float sampleZ[] = {-halfZ, -halfZ * 0.5f, 0.0f, halfZ * 0.5f, halfZ};

    float groundY = IslandLocalHeightAt(island, localCenter.x, localCenter.z);
    for (float x : sampleX)
    {
        for (float z : sampleZ)
        {
            const float localX = localCenter.x + right.x * x + forward.x * z;
            const float localZ = localCenter.z + right.z * x + forward.z * z;
            groundY = std::max(groundY, IslandLocalHeightAt(island, localX, localZ));
        }
    }
    return groundY;
}

float TownPathPatchLayerLift(int layer)
{
    return static_cast<float>(std::max(0, layer)) * 0.018f;
}

void AssignIslandResources(Island& island)
{
    // Island rewards now come from authored encounters and breakable barrels;
    // do not scatter trade goods, supplies, or cargo pickups across terrain.
    island.resources = {};
    island.resourceCount = 0;
}

IslandEcosystem ChooseIslandEcosystemForWorldIsland(const Island& island, int islandIndex, uint32_t worldSeed)
{
    // Authored anchors keep the opening readable and give the shipwreck and
    // boss islands a stable natural identity. Remaining islands rotate through
    // every ecosystem with a seed-derived offset, so a new world always
    // exposes the full ecology set without changing an island after creation.
    if (island.gridX == 0 && island.gridZ == -1)
    {
        return IslandEcosystem::PalmJungle;
    }
    if (island.gridX == kFirstContractIslandGridX && island.gridZ == kFirstContractIslandGridZ)
    {
        return IslandEcosystem::TropicalMeadow;
    }
    if (IsShipwreckSliceIsland(island))
    {
        return IslandEcosystem::StormCoast;
    }
    if (island.boss)
    {
        return IslandEcosystem::RockyHighland;
    }

    constexpr std::array<IslandEcosystem, 6> ecosystems{{
        IslandEcosystem::TropicalMeadow,
        IslandEcosystem::PalmJungle,
        IslandEcosystem::DryScrub,
        IslandEcosystem::MangroveWetland,
        IslandEcosystem::RockyHighland,
        IslandEcosystem::StormCoast}};
    const int offset = static_cast<int>((worldSeed >> 8) % ecosystems.size());
    const int index = (std::max(islandIndex, 0) + offset) % static_cast<int>(ecosystems.size());
    return ecosystems[static_cast<size_t>(index)];
}

void EnsureBirthModelShowcaseIslands()
{
    if (!kEnableBirthModelShowcaseIslands)
    {
        return;
    }

    const std::array<XMFLOAT3, 3> positions{{
        {-165.0f, 0.0f, 20.0f},
        {145.0f, 0.0f, -80.0f},
        {-100.0f, 0.0f, -130.0f},
    }};
    const std::array<IslandEcosystem, 3> ecosystems{{
        IslandEcosystem::RockyHighland,
        IslandEcosystem::PalmJungle,
        IslandEcosystem::TropicalMeadow,
    }};
    for (size_t i = 0; i < kBirthModelShowcaseIslandCells.size(); ++i)
    {
        const auto& cell = kBirthModelShowcaseIslandCells[i];
        if (IslandIndexAtGrid(cell.first, cell.second) >= 0)
        {
            continue;
        }
        Island island;
        island.gridX = cell.first;
        island.gridZ = cell.second;
        island.position = positions[i];
        island.radius = 32.0f + static_cast<float>(i) * 2.0f;
        island.tier = 1;
        island.seed = 0xB17A5000u + static_cast<uint32_t>(i) * 0x91E10DA5u;
        island.charted = true;
        island.visited = false;
        island.kind = IslandKind::Wild;
        island.sizeKind = IslandSizeKind::Small;
        island.flavor = WildIslandFlavor::Wildlife;
        island.ecosystem = ecosystems[i];
        island.prefabKind = IslandPrefabFor(island);
        island.resourceCount = 0;
        g_game.islands.push_back(island);
    }
}

XMFLOAT3 NoisyIslandWorldPosition(int gridX, int gridZ, float islandRadius, uint32_t islandSeed)
{
    const XMFLOAT3 gridCenter = GridToWorldPosition(gridX, gridZ);

    // Keep the island assigned to its original gameplay cell while breaking
    // the visible rows produced by placing every island at the cell center.
    // Large islands receive a smaller offset so their shoreline still leaves
    // a useful strip of open water before the next cell boundary.
    constexpr float kIslandCellEdgeSeaMargin = 18.0f;
    const float availableOffset =
        kWorldGridStep * 0.5f - islandRadius - kIslandCellEdgeSeaMargin;
    const float maxOffset = std::max(
        24.0f,
        std::min(kWorldGridStep * 0.27f, availableOffset));

    uint32_t positionSeed = islandSeed ^
        (static_cast<uint32_t>(gridX) * 0x9E3779B9u) ^
        (static_cast<uint32_t>(gridZ) * 0x85EBCA6Bu) ^
        0xC2B2AE35u;
    const float angle = RandomRange(positionSeed, 0.0f, XM_2PI);
    const float distance = maxOffset * RandomRange(positionSeed, 0.38f, 1.0f);
    return {
        gridCenter.x + std::cos(angle) * distance,
        gridCenter.y,
        gridCenter.z + std::sin(angle) * distance};
}

void GenerateWorld(uint32_t requestedWorldSeed = 0u)
{
    PirateColossusHealth::EndSession();
    EndNavalColossusForms();
    g_ownShipHullKind = g_navalTestActive && g_navalTestRunConfig.playerShipKind ?
        ShipHullKind::Warship : ShipHullKind::Adventurer;
    RequireOriginalWaterHistoryBorrowReleasedCpu();
    CancelCabinMenuForTransition();
    ResetPolygonArenaBodyPoses();
    g_arenaCharacterPoseBlend = {};
    const uint32_t worldSeed = requestedWorldSeed != 0u
        ? requestedWorldSeed
        : FreshRuntimeSeed();
    const GameSettingsSnapshot settings = CaptureGameSettings();
    ResetRebuiltShipWake();
    // Preserve the same braced GameState and rvalue assignment, but construct
    // the large temporary directly on the heap rather than the loading stack.
    // Its owner dies at this statement; no default fields or reset order change.
    g_game = std::move(*std::unique_ptr<GameState>(new GameState{}));
    PirateHarvest::Reset();
    ClearFormalNavalSession();
    ApplyGameSettings(settings);
    g_game.worldSeed = worldSeed;
    g_game.weatherSeed = PiratePrologue::Active() ? 2109u : ((Tidebreak::enabled || PiratePerformanceSuite::Active()) ? worldSeed : FreshRuntimeSeed());
    g_game.playerEquipment = {0, -1, 43, -1};
    g_game.inventory.fill(-1);
    g_game.inventoryCharges.fill(0);
    g_game.inventoryAffixes.fill(0u);
    g_game.inventoryChestId.fill(0);
    g_game.inventory[0] = kLanternItemIndex;
    g_game.inventory[1] = 43;
    g_game.inventory[2] = 44;
    g_game.inventory[3] = 45;
    g_game.inventory[4] = 46;

    InitializeDefaultHeldItemSlots();
    g_game.playerStats = CharacterStats{};
    g_game.playerMaxHealth = PlayerMaxHealth();
    g_game.playerHealth = g_game.playerMaxHealth;
    g_game.mapRevealRadius = kWorldRevealRadius;
    g_game.mapDetailRadius = kWorldRevealRadius;
    InitializeWeatherBlobs();
    const auto homeWeather = SampleWeatherFieldCpu({0.0f, 0.0f});
    WriteRuntimeDiagnostic("weather-field", "worldSeed=" + std::to_string(worldSeed) +
        " weatherSeed=" + std::to_string(g_game.weatherSeed) +
        " homeCoverage=" + std::to_string(homeWeather.coverage) +
        " homeRain=" + std::to_string(ResolveRainState(homeWeather, ResolveCloudState(homeWeather)).precipitation));
    for (size_t i = 0; i < g_game.crewEquipment.size(); ++i)
    {
        g_game.crewEquipment[i] = Equipment{};
        g_game.crewMembers[i].job = CrewJob::Sailor;
        g_game.crewMembers[i].workPriority = i == 0 ? CrewWorkPriority::Cannon : (i == 1 ? CrewWorkPriority::Cooking : CrewWorkPriority::Auto);
        g_game.crewMembers[i].health = 35;
        g_game.crewMembers[i].maxHealth = 35;
        g_game.crewMembers[i].hunger = 0.92f;
        g_game.crewMembers[i].morale = 0.76f;
        g_game.deckCrewPositions[i] = {static_cast<float>(i % 2 == 0 ? -1.5f : 1.5f), DeckGroundY(), -2.6f + static_cast<float>(i / 2) * 1.0f};
        g_game.deckCrewAreas[i] = ShipArea::Deck;
    }
    ConfigureFixedPlayerShip(g_game.ship);
    g_game.ship.hull = g_game.ship.maxHull;
    g_game.ship.cannons = 0;
    g_game.fixedShipSailOpen = g_game.fixedShipSailTarget = 1.0f;
    g_game.shipAnchorDeployed = true;
    g_game.shipAnchorDrop = 1.0f;
    ClampShipDerivedStats();
    g_game.shipPosition = {0.0f, 0.0f, 0.0f};
    StopShipMotion();
    g_game.cannonCooldown = 0.0f;
    g_game.scene = SceneKind::WorldMap;
    g_game.mode = PlayerMode::DeckWalk;
    g_game.captainLocal = ShipHelmLocalPosition();
    g_game.captainPosition = ShipVisualLocalToWorld(g_game.captainLocal, g_game.shipPosition, g_game.shipYaw);
    g_game.captainYaw = g_game.shipYaw;
    g_game.landedIslandIndex = -1;
    g_game.playerThirdPersonCameraValid = false;
    g_game.camera.position = {0.0f, 11.0f, -22.0f};
    g_game.camera.yaw = 0.0f;
    g_game.camera.pitch = -0.25f;

    g_game.mapShipX = 0;
    g_game.mapShipZ = 0;
    g_game.mapSelectedX = 0;
    g_game.mapSelectedZ = 0;
    SyncWorldMapViewToShip();
    g_game.mapHasSelection = false;

    uint32_t seed = g_game.worldSeed;
    const std::array<const wchar_t*, 4> captainNames{
        L"Captain Redwake",
        L"Madame Blacktide",
        L"Old Iron Keel",
        L"Admiral Boneflag"};

    const std::array<std::pair<int, int>, 13> islandCells{{
        {0, -1},
        {kFirstContractIslandGridX, kFirstContractIslandGridZ},
        {kShipwreckSliceIslandGridX, kShipwreckSliceIslandGridZ}, {-3, 1}, {3, -2}, {-2, -3},
        {5, 2}, {-5, -1}, {1, 5}, {-1, -5},
        {5, -4}, {-5, 4}, {2, -6},
    }};

    for (int i = 0; i < static_cast<int>(islandCells.size()); ++i)
    {
        const int gridX = islandCells[static_cast<size_t>(i)].first;
        const int gridZ = islandCells[static_cast<size_t>(i)].second;
        Island island;
        island.gridX = gridX;
        island.gridZ = gridZ;
        island.tier = TierFromGrid(gridX, gridZ);
        island.seed = seed ^ (0x9E3779B9u + static_cast<uint32_t>(i) * 0x85EBCA6Bu);
        const bool firstContractIsland = gridX == kFirstContractIslandGridX &&
            gridZ == kFirstContractIslandGridZ;
        const bool shipwreckSliceIsland = gridX == kShipwreckSliceIslandGridX &&
            gridZ == kShipwreckSliceIslandGridZ;
        island.kind = i == 0 ? IslandKind::Town : (Random01(seed) < 0.36f ? IslandKind::Town : IslandKind::Wild);
        // Keep one dependable second port for courier contracts and reserve
        // the authored combat destinations for their notice-board encounters.
        if ((gridX == 3 && gridZ == -2) ||
            (gridX == 2 && gridZ == -6))
        {
            island.kind = IslandKind::Town;
        }
        if ((gridX == 5 && gridZ == 2) ||
            (gridX == -2 && gridZ == -3) ||
            (gridX == 1 && gridZ == 5))
        {
            island.kind = IslandKind::Wild;
        }
        if (firstContractIsland)
        {
            island.kind = IslandKind::Wild;
            island.tier = 1;
            island.banditCamp = true;
        }
        if (shipwreckSliceIsland)
        {
            island.kind = IslandKind::Wild;
            island.tier = 2;
        }
        island.boss = gridX == 5 && gridZ == 2;
        const float sizeRoll = island.boss ? 1.0f : Random01(seed);
        island.sizeKind = (island.boss || sizeRoll > 0.78f)
            ? IslandSizeKind::Large
            : (sizeRoll > 0.34f ? IslandSizeKind::Medium : IslandSizeKind::Small);
        if (i == 0)
        {
            island.sizeKind = IslandSizeKind::Medium;
            island.radius = 66.0f;
        }
        if (firstContractIsland)
        {
            island.sizeKind = IslandSizeKind::Small;
        }
        if (shipwreckSliceIsland)
        {
            island.sizeKind = IslandSizeKind::Medium;
        }
        switch (island.sizeKind)
        {
        case IslandSizeKind::Small:
            island.radius = RandomRange(seed, 28.0f, 42.0f);
            break;
        case IslandSizeKind::Large:
            island.radius = RandomRange(seed, 78.0f, 118.0f);
            break;
        case IslandSizeKind::Medium:
        default:
            island.radius = RandomRange(seed, 48.0f, 72.0f);
            break;
        }
        if (i == 0)
        {
            island.radius = 66.0f;
        }
        if (shipwreckSliceIsland)
        {
            island.radius = 64.0f;
        }
        if (island.boss)
        {
            island.kind = IslandKind::Wild;
            island.tier = 4;
        }
        island.position = NoisyIslandWorldPosition(
            gridX,
            gridZ,
            island.radius,
            island.seed);
        island.ecosystem = ChooseIslandEcosystemForWorldIsland(island, i, g_game.worldSeed);
        if (island.kind == IslandKind::Wild)
        {
            if (island.banditCamp)
            {
                island.flavor = WildIslandFlavor::EnemyCamp;
            }
            else if (shipwreckSliceIsland)
            {
                island.flavor = WildIslandFlavor::EnemyCamp;
            }
            else if (island.boss)
            {
                island.flavor = (seed & 1u) != 0u ? WildIslandFlavor::Haunted : WildIslandFlavor::EnemyCamp;
            }
            else
            {
                const float flavorRoll = Random01(seed);
                island.flavor = island.tier >= 2 && flavorRoll >= 0.86f
                    ? WildIslandFlavor::Haunted
                    : (flavorRoll < 0.42f
                        ? WildIslandFlavor::EnemyCamp
                        : (flavorRoll < 0.72f ? WildIslandFlavor::Wildlife : WildIslandFlavor::Tribe));
            }
        }
        island.charted = GridDistanceSq(0, 0, gridX, gridZ) <= g_game.mapRevealRadius * g_game.mapRevealRadius;
        if (island.banditCamp)
        {
            island.charted = true;
        }
        island.visited = false;
        if (island.kind == IslandKind::Town)
        {
            const float townSizeRoll = Random01(seed);
            island.townSize = i == 0
                ? TownSize::Medium
                : (island.tier <= 1 ? TownSize::Small : (townSizeRoll < 0.55f ? TownSize::Medium : TownSize::Large));
            AssignTownShops(island, seed);
        }
        island.prefabKind = IslandPrefabFor(island);
        AssignIslandResources(island);
        g_game.islands.push_back(island);
    }
    for (int questIndex = 0; questIndex < kSideQuestCount; ++questIndex)
    {
        const SideQuestDefinition& definition =
            kSideQuestDefinitions[static_cast<size_t>(questIndex)];
        SideQuestRuntime& runtime =
            g_game.questBoard.sideQuests[static_cast<size_t>(questIndex)];
        runtime.targetGridX = definition.targetGridX;
        runtime.targetGridZ = definition.targetGridZ;
        runtime.stars = definition.stars;
    }
    std::vector<int> courierTownIndices;
    for (int islandIndex = 0; islandIndex < static_cast<int>(g_game.islands.size()); ++islandIndex)
    {
        const Island& island = g_game.islands[static_cast<size_t>(islandIndex)];
        if (island.kind == IslandKind::Town &&
            (island.gridX != kGoldenSliceHomePortGridX ||
             island.gridZ != kGoldenSliceHomePortGridZ))
        {
            courierTownIndices.push_back(islandIndex);
        }
    }
    if (!courierTownIndices.empty())
    {
        const size_t standardChoice =
            static_cast<size_t>(g_game.worldSeed) % courierTownIndices.size();
        const Island& standardTown =
            g_game.islands[static_cast<size_t>(courierTownIndices[standardChoice])];
        SideQuestRuntime& standardCourier = g_game.questBoard.sideQuests[
            static_cast<size_t>(SideQuestId::TownCourier)];
        standardCourier.targetGridX = standardTown.gridX;
        standardCourier.targetGridZ = standardTown.gridZ;
        const float standardDistance = std::sqrt(static_cast<float>(
            GridDistanceSq(
                kGoldenSliceHomePortGridX,
                kGoldenSliceHomePortGridZ,
                standardTown.gridX,
                standardTown.gridZ)));
        standardCourier.stars = std::clamp(
            static_cast<int>(std::ceil(standardDistance / 1.8f)),
            1,
            3);

        int priorityTownIndex = courierTownIndices.front();
        int farthestDistanceSq = -1;
        for (int candidateIndex : courierTownIndices)
        {
            const Island& candidate = g_game.islands[static_cast<size_t>(candidateIndex)];
            const int distanceSq = GridDistanceSq(
                kGoldenSliceHomePortGridX,
                kGoldenSliceHomePortGridZ,
                candidate.gridX,
                candidate.gridZ);
            const bool distinct = candidateIndex != courierTownIndices[standardChoice];
            if ((distinct || courierTownIndices.size() == 1) && distanceSq > farthestDistanceSq)
            {
                farthestDistanceSq = distanceSq;
                priorityTownIndex = candidateIndex;
            }
        }
        const Island& priorityTown =
            g_game.islands[static_cast<size_t>(priorityTownIndex)];
        SideQuestRuntime& priorityCourier = g_game.questBoard.sideQuests[
            static_cast<size_t>(SideQuestId::PriorityCourier)];
        priorityCourier.targetGridX = priorityTown.gridX;
        priorityCourier.targetGridZ = priorityTown.gridZ;
        const float priorityDistance = std::sqrt(static_cast<float>(
            GridDistanceSq(
                kGoldenSliceHomePortGridX,
                kGoldenSliceHomePortGridZ,
                priorityTown.gridX,
                priorityTown.gridZ)));
        priorityCourier.stars = std::clamp(
            std::max(4, static_cast<int>(std::ceil(priorityDistance / 1.6f))),
            4,
            5);
    }
    EnsureBirthModelShowcaseIslands();

    // Ship Battle 2.0 keeps hostile ships out of the persistent world. Named
    // captains are progression records and ordinary pirates are instantiated
    // only by the distance-based encounter director.
    const std::array<int, 4> captainInfamy{{0, 35, 70, 105}};
    for (int i = 0; i < 4; ++i)
    {
        NamedCaptainProgress& captain = g_game.namedCaptains[static_cast<size_t>(i)];
        captain.tier = i + 1;
        captain.requiredInfamy = captainInfamy[static_cast<size_t>(i)];
    }
    g_game.captains.clear();
    g_game.pirateGrids.clear();
    g_game.seaEncounter.rngState = g_game.worldSeed ^ 0xB5297A4Du;
    g_game.seaEncounter.nextEncounterDistance = 1500.0f + Random01(g_game.seaEncounter.rngState) * 800.0f;
    g_game.seaEncounter.protectionDistance = 600.0f;

    g_game.shipYaw = 0.0f;
    g_game.camera.yaw = 0.0f;
    g_game.captainYaw = 0.0f;
    g_game.captainPosition = ShipVisualLocalToWorld(g_game.captainLocal, g_game.shipPosition, g_game.shipYaw);
    if (PiratePrologue::Active()) PiratePrologue::SetupIsland();
    PirateHarvest::InitializeGeneratedWorld();
}

void ClearBuiltSceneObjects()
{
    g_staticObjects.clear();
    g_shipDeckObjects.clear();
    g_dynamicObjects.clear(); g_playerShadowObjects.clear();
    g_waterObjects.clear();
    g_shorelineDecalObjects.clear();
    g_fireVolumes.clear();
}

bool g_sharedSceneAssetsReady = false;
ShipHullClass g_sharedSceneAssetsHullClass = ShipHullClass::Brig;

const char* ExternalWeaponMeshPath(size_t itemIndex)
{
    // Every equippable melee/ranged item resolves to an authored low-poly
    // asset. Procedural meshes below are now failure-only safety fallbacks.
    switch (itemIndex)
    {
    case 0: return "assets/models/weapons/pmesh/stick.pmesh";
    case 1: return "assets/models/weapons/pmesh/cutlass.pmesh";
    case 2: return "assets/models/weapons/pmesh/pistol.pmesh";
    case 4: return "assets/models/weapons/pmesh/boarding_axe.pmesh";
    case 5: return "assets/models/weapons/pmesh/musket.pmesh";
    case 10: return "assets/models/weapons/pmesh/saber.pmesh";
    case 11: return "assets/models/weapons/pmesh/carbine.pmesh";
    case 13: return "assets/models/weapons/pmesh/kings_blade.pmesh";
    case 14: return "assets/models/weapons/pmesh/dragon_gun.pmesh";
    case 38: return "assets/models/weapons/pmesh/dagger.pmesh";
    case 39: return "assets/models/weapons/pmesh/boarding_pike.pmesh";
    case 40: return "assets/models/weapons/pmesh/dueling_dagger.pmesh";
    case 41: return "assets/models/weapons/pmesh/whaler_harpoon.pmesh";
    case 43: return "assets/models/weapons/pmesh/loader_claw.pmesh";
    case 44: return "assets/models/weapons/pmesh/skyhook_web.pmesh";
    case 45: return "assets/models/weapons/pmesh/pathfinder_hook.pmesh";
    case 46: return "assets/models/weapons/pmesh/pilot_grapple.pmesh";
    case 60: return "assets/models/weapons/pmesh/hunting_bow.pmesh";
    default: return nullptr;
    }
}

PirateRender::PreparedRenderMeshCpu<CpuMesh> MakeWorldHumanMarkerSourceCpu(int kind)
{
    if (kind == -1) return PirateRender::PrepareRenderMeshCpu(MakeCoinMarkerMesh());
    if (kind == -2)
    {
        CpuMesh mesh;
        constexpr const char* path = "assets/models/markers/loot_tier_1/wayfinder.pmesh";
        if (!LoadPmeshCpu(path, mesh))
            throw std::runtime_error(std::string("Required marker asset missing or invalid: ") + path);
        return PirateRender::PrepareRenderMeshCpu(std::move(mesh));
    }
    constexpr std::array<std::pair<ShopKind, const char*>, kMerchantShopMarkerCount> paths{{
        {ShopKind::Melee, "assets/models/markers/merchant_shops/melee/merchant.pmesh"},
        {ShopKind::Ranged, "assets/models/markers/merchant_shops/ranged/merchant.pmesh"},
        {ShopKind::Tavern, "assets/models/markers/merchant_shops/tavern/merchant.pmesh"},
        {ShopKind::General, "assets/models/markers/merchant_shops/general/merchant.pmesh"},
        {ShopKind::Shipyard, "assets/models/markers/merchant_shops/shipyard/merchant.pmesh"},
        {ShopKind::Food, "assets/models/markers/merchant_shops/food/merchant.pmesh"},
        {ShopKind::Trinket, "assets/models/markers/merchant_shops/trinket/merchant.pmesh"},
        {ShopKind::Bookstore, "assets/models/markers/merchant_shops/bookstore/merchant.pmesh"}
    }};
    static_assert(kMerchantShopMarkerCount == 8, "Add a goods marker for each new shop kind");
    for (const auto& entry : paths)
        if (kind == static_cast<int>(entry.first))
        {
            CpuMesh mesh;
            if (!LoadPmeshCpu(entry.second, mesh))
                throw std::runtime_error(std::string("Required marker asset missing or invalid: ") + entry.second);
            return PirateRender::PrepareRenderMeshCpu(std::move(mesh));
        }
    throw std::runtime_error("World human marker has no selected shop kind.");
}

const std::shared_ptr<const PirateRender::SceneHumanPartGeometryCpu>&
ResolveWorldHumanMarkerGeometryCpu(int kind)
{
    if (kind < -2 || kind >= static_cast<int>(kMerchantShopMarkerCount))
        throw std::runtime_error("World human marker selected kind is invalid.");
    auto& selected = kind == -2 ? g_landingMarkerGeometryCpu : kind == -1 ? g_coinMarkerGeometryCpu :
        g_merchantShopMarkerGeometryCpu[static_cast<std::size_t>(kind)];
    if (!selected)
    {
        if (g_renderer.device)
            throw std::runtime_error("World human marker has no captured DX11 upload source.");
        selected = PirateRender::CaptureSceneHumanPartGeometryCpu<1024u * 1024u>(
            MakeWorldHumanMarkerSourceCpu(kind));
    }
    return selected;
}

// Shared selected CPU source for the item display cache. Preserve external
// PMESH priority and the exact procedural failure fallback; an absent source
// remains absent for non-weapons instead of inventing a substitute mesh.
std::optional<PirateRender::PreparedRenderMeshCpu<CpuMesh>>
MakeSceneItemDisplaySourceCpu(size_t itemIndex)
{
    if (itemIndex >= kItems.size()) return std::nullopt;
    CpuMesh mesh;
    const char* externalPath = ExternalWeaponMeshPath(itemIndex);
    if (externalPath && LoadPmeshCpu(externalPath, mesh))
        return PirateRender::PrepareRenderMeshCpu(std::move(mesh));
    const ItemDef& item = kItems[itemIndex];
    if (item.kind == ItemKind::Melee)
        return PirateRender::PrepareRenderMeshCpu(MakeMeleeWeaponMesh(item));
    if (item.kind == ItemKind::Ranged)
        return PirateRender::PrepareRenderMeshCpu(MakeRangedWeaponMesh(item));
    return std::nullopt;
}

std::string SceneItemIconPathCpu(size_t itemIndex)
{
    if (itemIndex>=kItems.size()) throw std::runtime_error("Invalid original item icon index.");
    char path[128]{};
    std::snprintf(path,sizeof(path),"assets/ui/item_icons/pmesh/item_%02zu.pmesh",itemIndex);
    return path;
}

RenderMesh CreateExplosionOriginalRenderMeshCpu(PirateRender::ExplosionMeshKindCpu kind,CpuMesh mesh)
{
    auto prepared=PirateRender::PrepareRenderMeshCpu(std::move(mesh));
    PirateRender::ExplosionMeshGeometryStorageCpu().at(static_cast<size_t>(kind))=
        PirateRender::CaptureSceneHumanPartGeometryCpu<PirateRender::kExplosionMeshPartBytesCpu>(prepared);
    return CreateRenderMesh(std::move(prepared.mesh));
}

namespace PirateSharedScenePart2Original85evCpu
{
template<class Backend>
typename Backend::Result CreateWorldHitEffectRenderMeshCpu(Backend& backend,PirateRender::WorldHitEffectMeshCpu kind,CpuMesh mesh)
{
    auto prepared=PirateRender::PrepareRenderMeshCpu(std::move(mesh));
    PirateRender::WorldHitEffectGeometryStorageCpu().at(static_cast<size_t>(kind))=
        PirateRender::CaptureSceneHumanPartGeometryCpu<PirateRender::kWorldHitEffectMeshBytesCpu>(prepared);
    return backend.CreatePreparedRenderMesh(std::move(prepared));
}
}
RenderMesh CreateWorldHitEffectRenderMeshCpu(PirateRender::WorldHitEffectMeshCpu kind,CpuMesh mesh)
{
    OriginalSharedPart2Dx11Backend85evCpu backend;
    return PirateSharedScenePart2Original85evCpu::CreateWorldHitEffectRenderMeshCpu(backend,kind,std::move(mesh));
}

struct FirstPersonViewmodelOriginalStorageCpu
{
    std::array<std::shared_ptr<const PirateRender::SceneHumanPartGeometryCpu>,
        static_cast<size_t>(PirateRender::FirstPersonViewmodelMeshKindCpu::Count)> parts{};
    int sleeveShirt = -1;
    std::array<int,4> armAppearance{};
    bool armAppearanceObserved=false;
};
std::shared_ptr<const PirateRender::WorldFootActorCueGeometryCpu>
ResolveFootActorCueGeometryCpu(PirateRender::WorldFootActorCueKindCpu kind);
FirstPersonViewmodelOriginalStorageCpu& FirstPersonViewmodelOriginalsCpu()
{
    static FirstPersonViewmodelOriginalStorageCpu storage;
    return storage;
}
namespace PirateSharedScenePart2Original85evCpu
{
template<class Backend>
typename Backend::Result CreateFirstPersonOriginalRenderMeshCpu(Backend& backend,
    PirateRender::FirstPersonViewmodelMeshKindCpu kind, CpuMesh mesh)
{
    auto& storage=FirstPersonViewmodelOriginalsCpu();
    const auto index=static_cast<size_t>(kind);
    if (index>=storage.parts.size()) throw std::runtime_error("Invalid first-person original upload kind.");
    auto prepared=PirateRender::PrepareRenderMeshCpu(std::move(mesh));
    storage.parts[index]=PirateRender::CaptureSceneHumanPartGeometryCpu(prepared);
    if(kind==PirateRender::FirstPersonViewmodelMeshKindCpu::ParryFlash)
        PirateRender::WorldHitEffectGeometryStorageCpu().at(
            static_cast<size_t>(PirateRender::WorldHitEffectMeshCpu::ParryFlash))=storage.parts[index];
    if (kind==PirateRender::FirstPersonViewmodelMeshKindCpu::CaptainArm) {
        storage.armAppearance=SceneHumanAppearanceKeyCpu(g_game.appearance);
        storage.armAppearanceObserved=true;
    }
    return backend.CreatePreparedRenderMesh(std::move(prepared));
}
}
RenderMesh CreateFirstPersonOriginalRenderMeshCpu(
    PirateRender::FirstPersonViewmodelMeshKindCpu kind, CpuMesh mesh)
{
    OriginalSharedPart2Dx11Backend85evCpu backend;
    return PirateSharedScenePart2Original85evCpu::CreateFirstPersonOriginalRenderMeshCpu(backend,kind,std::move(mesh));
}
CpuMesh MakeFirstPersonStaticOriginalMeshCpu(
    PirateRender::FirstPersonViewmodelMeshKindCpu kind, const CharacterAppearance& appearance)
{
    using Kind=PirateRender::FirstPersonViewmodelMeshKindCpu;
    CpuMesh mesh;
    switch (kind) {
    case Kind::CaptainArm: mesh=MakeFirstPersonCaptainArmMesh(appearance);break;
    case Kind::Sleeve: return MakeCaptainViewSleeve(appearance);
    case Kind::LeftFist: case Kind::RightFist: return MakeCaptainViewHand(kind==Kind::LeftFist,true,false);
    case Kind::LeftGrip: case Kind::RightGrip: return MakeCaptainViewHand(kind==Kind::LeftGrip,false,false);
    case Kind::LeftPalm: case Kind::RightPalm: return MakeCaptainViewHand(kind==Kind::LeftPalm,false,true);
    case Kind::Bow: mesh=MakeFirstPersonBowMesh();break;
    case Kind::BowString: mesh=MakeBowStringMesh();break;
    case Kind::Arrow: mesh=MakeFirstPersonArrowMesh();break;
    case Kind::ThrustTrail: mesh=MakeFirstPersonThrustTrailMesh();break;
    case Kind::GuardFlash: mesh=MakeFirstPersonGuardFlashMesh();break;
    case Kind::ParryFlash: mesh=MakeParryFlashMesh();break;
    default: throw std::runtime_error("Missing first-person original recipe.");
    }
    return mesh;
}

const RenderMesh& CaptainViewPieceDx11(PirateRender::FirstPersonViewmodelMeshKindCpu kind)
{
    using Kind = PirateRender::FirstPersonViewmodelMeshKindCpu;
    static std::array<RenderMesh, static_cast<size_t>(Kind::Count)-static_cast<size_t>(Kind::Sleeve)> pieces;
    static ID3D11Device* device = nullptr;
    static int shirt = -1;
    if (device != g_renderer.device.Get())
    {
        pieces = {};
        device = g_renderer.device.Get();
    }
    auto& piece = pieces.at(static_cast<size_t>(kind)-static_cast<size_t>(Kind::Sleeve));
    if (!piece.vertexBuffer || (kind==Kind::Sleeve && shirt!=g_game.appearance.shirt))
    {
        piece = CreateFirstPersonOriginalRenderMeshCpu(kind, MakeFirstPersonStaticOriginalMeshCpu(kind,g_game.appearance));
        if (kind==Kind::Sleeve)
            FirstPersonViewmodelOriginalsCpu().sleeveShirt = shirt = g_game.appearance.shirt;
    }
    return piece;
}

std::shared_ptr<const PirateRender::SceneHumanPartGeometryCpu>
ResolveFirstPersonStaticOriginalCpu(PirateRender::FirstPersonViewmodelMeshKindCpu kind)
{
    using Kind=PirateRender::FirstPersonViewmodelMeshKindCpu;
    if (kind==Kind::HitSpark)
        return ResolveFootActorCueGeometryCpu(PirateRender::WorldFootActorCueKindCpu::HitSpark)->mesh;
    auto& storage=FirstPersonViewmodelOriginalsCpu();
    const auto index=static_cast<size_t>(kind);
    if (index>=storage.parts.size()) throw std::runtime_error("Invalid first-person original source kind.");
    const auto appearance=SceneHumanAppearanceKeyCpu(g_game.appearance);
    auto& source=storage.parts[index];
    if (kind>=Kind::Sleeve)
    {
        if (g_renderer.device) CaptainViewPieceDx11(kind);
        else if (!source || (kind==Kind::Sleeve && storage.sleeveShirt!=g_game.appearance.shirt))
        {
            source=PirateRender::CaptureSceneHumanPartGeometryCpu(PirateRender::PrepareRenderMeshCpu(
                MakeFirstPersonStaticOriginalMeshCpu(kind,g_game.appearance)));
            if (kind==Kind::Sleeve) storage.sleeveShirt=g_game.appearance.shirt;
        }
        return source;
    }
    const bool changedArm=kind==Kind::CaptainArm &&
        (!storage.armAppearanceObserved || storage.armAppearance!=appearance);
    if (!source || changedArm)
    {
        if (g_renderer.device || g_renderer.context)
            throw std::runtime_error("DX11 first-person upload has no matching retained original.");
        CpuMesh mesh=MakeFirstPersonStaticOriginalMeshCpu(kind,g_game.appearance);
        source=PirateRender::CaptureSceneHumanPartGeometryCpu(
            PirateRender::PrepareRenderMeshCpu(std::move(mesh)));
        if (kind==Kind::CaptainArm) {storage.armAppearance=appearance;storage.armAppearanceObserved=true;}
    }
    return source;
}

std::string SceneInventoryChartMapIconPathCpu(size_t iconIndex)
{
    constexpr const char* mapIconNames[10]{
        "town", "camp", "wildlife", "tribe", "haunted",
        "boss", "treasure", "player", "pirate", "landmark"};
    if(iconIndex>=std::size(mapIconNames))throw std::runtime_error("Original Chart icon ordinal is invalid.");
    char path[128]{};
    std::snprintf(path,sizeof(path),"assets/ui/map_icons/pmesh/%s.pmesh",mapIconNames[iconIndex]);
    return path;
}
std::optional<PirateRender::PreparedRenderMeshCpu<CpuMesh>>
MakeSceneInventoryChartMapIconSourceCpu(size_t iconIndex)
{
    CpuMesh mesh;
    if(!LoadPmeshCpu(SceneInventoryChartMapIconPathCpu(iconIndex).c_str(),mesh))return std::nullopt;
    return PirateRender::PrepareRenderMeshCpu(std::move(mesh));
}
RenderMesh CreateSceneInventoryChartMapIconRenderMeshCpu(size_t iconIndex)
{
    auto prepared=MakeSceneInventoryChartMapIconSourceCpu(iconIndex);
    if(!prepared) {
        PirateRender::ObserveInventoryChartMeshAbsenceCpu(iconIndex);
        return {};
    }
    PirateRender::RetainInventoryChartMeshOriginalCpu(iconIndex,*prepared);
    return CreateRenderMesh(std::move(prepared->mesh));
}
std::shared_ptr<const PirateRender::SceneHumanPartGeometryCpu>
ResolveSceneInventoryChartMapIconOriginalCpu(size_t iconIndex)
{
    if(iconIndex>=PirateRender::kInventoryChartMapIconCountCpu)
        throw std::runtime_error("Original Chart icon selected ordinal is invalid.");
    auto& storage=PirateRender::InventoryChartMeshOriginalsCpu();
    if(!storage.observed[iconIndex]) {
        if(g_renderer.device||g_renderer.context)
            throw std::runtime_error("DX11 Chart upload did not retain its actual CPU factory.");
        auto prepared=MakeSceneInventoryChartMapIconSourceCpu(iconIndex);
        if(prepared)PirateRender::RetainInventoryChartMeshOriginalCpu(iconIndex,*prepared);
        else PirateRender::ObserveInventoryChartMeshAbsenceCpu(iconIndex);
    }
    if(g_renderer.device&&!storage.fallback[iconIndex]&&
        bool(storage.mesh[iconIndex])!=(g_hudMapIconMeshes.at(iconIndex).indexCount>0))
        throw std::runtime_error("Original Chart icon availability differs from its DX11 upload.");
    return storage.mesh[iconIndex];
}
RenderMesh CreateSceneInventoryChartLegendRenderMeshCpu(size_t ordinal,CpuMesh mesh)
{
    if(ordinal!=PirateRender::kInventoryChartRainLegendCpu&&ordinal!=PirateRender::kInventoryChartCloudLegendCpu)
        throw std::runtime_error("Original Chart legend selected ordinal is invalid.");
    auto prepared=PirateRender::PrepareRenderMeshCpu(std::move(mesh));
    PirateRender::RetainInventoryChartMeshOriginalCpu(ordinal,prepared);
    return CreateRenderMesh(std::move(prepared.mesh));
}
std::shared_ptr<const PirateRender::SceneHumanPartGeometryCpu>
ResolveSceneInventoryChartLegendOriginalCpu(size_t ordinal)
{
    if(ordinal!=PirateRender::kInventoryChartRainLegendCpu&&ordinal!=PirateRender::kInventoryChartCloudLegendCpu)
        throw std::runtime_error("Original Chart legend selected ordinal is invalid.");
    auto& storage=PirateRender::InventoryChartMeshOriginalsCpu();
    if(!storage.observed[ordinal]) {
        if(g_renderer.device||g_renderer.context)
            throw std::runtime_error("DX11 Chart legend has no retained actual upload source.");
        const auto add=[](CpuMesh& mesh,const XMFLOAT3& a,const XMFLOAT3& b,const XMFLOAT3& c,const XMFLOAT3& d,const XMFLOAT3& color){AddQuad(mesh,a,b,c,d,color);};
        auto cpu=PirateRender::ProduceOriginalWeatherChartLegendMeshesCpu<CpuMesh>(add);
        for(size_t i=0;i<cpu.size();++i)
            PirateRender::RetainInventoryChartMeshOriginalCpu(PirateRender::kInventoryChartRainLegendCpu+i,
                PirateRender::PrepareRenderMeshCpu(std::move(cpu[i])));
    }
    return storage.mesh[ordinal];
}

namespace SaltwakeItems { inline bool Billboard(size_t item,CpuMesh& mesh); }
std::optional<PirateRender::PreparedRenderMeshCpu<CpuMesh>>
MakeSceneItemIconSourceCpu(size_t itemIndex)
{
    CpuMesh mesh;
    if (!SaltwakeItems::Billboard(itemIndex,mesh) &&
        !LoadPmeshCpu(SceneItemIconPathCpu(itemIndex).c_str(),mesh)) return std::nullopt;
    return PirateRender::PrepareRenderMeshCpu(std::move(mesh));
}

RenderMesh CreateSceneItemIconRenderMeshCpu(size_t itemIndex)
{
    auto& original=g_itemIconGeometryOriginalCpu.at(itemIndex);
    original.reset();g_itemIconSourceObservedCpu.at(itemIndex)=true;
    auto prepared=MakeSceneItemIconSourceCpu(itemIndex);
    if (!prepared) return {};
    original=PirateRender::CaptureSceneHumanPartGeometryCpu(*prepared);
    return CreateRenderMesh(std::move(prepared->mesh));
}

std::shared_ptr<const PirateRender::SceneHumanPartGeometryCpu> ResolveSceneItemIconOriginalCpu(size_t itemIndex)
{
    auto& original=g_itemIconGeometryOriginalCpu.at(itemIndex);
    auto& observed=g_itemIconSourceObservedCpu.at(itemIndex);
    if (!observed) {
        if (g_renderer.device || g_renderer.context)
            throw std::runtime_error("DX11 item icon upload did not retain its CPU original/absence.");
        auto prepared=MakeSceneItemIconSourceCpu(itemIndex);
        if (prepared)
            original=PirateRender::CaptureSceneHumanPartGeometryCpu(*prepared);
        observed=true; // Real reader failure stays absent, not a fallback triangle.
    }
    if (g_renderer.device && bool(original)!=(g_itemIconMeshes.at(itemIndex).indexCount>0))
        throw std::runtime_error("DX11 icon availability differs from its original upload.");
    return original;
}

std::array<std::shared_ptr<const PirateRender::SceneHumanPartGeometryCpu>,kItemCount> g_itemInventoryIconGeometryOriginalCpu{};
std::array<bool,kItemCount> g_itemInventoryIconSourceObservedCpu{};
std::string SceneInventoryItemIconPathCpu(size_t itemIndex)
{
    char inventoryIconPath[160]{};
    std::snprintf(inventoryIconPath,sizeof(inventoryIconPath),
        "assets/ui/item_icons/inventory_pmesh/item_%02zu.pmesh",itemIndex);
    return inventoryIconPath;
}
RenderMesh CreateSceneInventoryItemIconRenderMeshCpu(size_t itemIndex)
{
    auto& original=g_itemInventoryIconGeometryOriginalCpu.at(itemIndex);
    original.reset();g_itemInventoryIconSourceObservedCpu.at(itemIndex)=true;
    CpuMesh mesh;
    if (!LoadPmeshCpu(SceneInventoryItemIconPathCpu(itemIndex).c_str(),mesh)) return {};
    auto prepared=PirateRender::PrepareRenderMeshCpu(std::move(mesh));
    original=PirateRender::CaptureSceneHumanPartGeometryCpu<512u*1024u>(prepared);
    return CreateRenderMesh(std::move(prepared.mesh));
}

std::shared_ptr<const PirateRender::SceneHumanPartGeometryCpu> ResolveSceneInventoryItemIconOriginalCpu(size_t itemIndex)
{
    auto& original=g_itemInventoryIconGeometryOriginalCpu.at(itemIndex);
    auto& observed=g_itemInventoryIconSourceObservedCpu.at(itemIndex);
    if (!observed) {
        if (g_renderer.device || g_renderer.context)
            throw std::runtime_error("DX11 inventory item icon upload did not retain its CPU original/absence.");
        CpuMesh mesh;
        if (LoadPmeshCpu(SceneInventoryItemIconPathCpu(itemIndex).c_str(),mesh))
            original=PirateRender::CaptureSceneHumanPartGeometryCpu<512u*1024u>(PirateRender::PrepareRenderMeshCpu(std::move(mesh)));
        observed=true; // Real reader failure stays absent, not a fallback triangle.
    }
    if (g_renderer.device && bool(original)!=(g_itemInventoryIconMeshes.at(itemIndex).indexCount>0))
        throw std::runtime_error("DX11 inventory icon availability differs from its original upload.");
    return original;
}

namespace PirateSharedScenePart2Original85evCpu
{
template<class Backend>
typename Backend::Result CreateFootActorPrimitiveRenderMeshCpu(Backend& backend,
    PirateRender::WorldFootActorPrimitiveKindCpu kind, CpuMesh mesh)
{
    const auto index = static_cast<std::size_t>(kind);
    if (index >= g_footActorPrimitiveGeometryCpu.size())
        throw std::runtime_error("FootActor primitive upload kind is invalid.");
    auto prepared = PirateRender::PrepareRenderMeshCpu(std::move(mesh));
    g_footActorPrimitiveGeometryCpu[index] = PirateRender::CaptureWorldFootActorPrimitiveGeometryCpu(kind, prepared);
    if(kind==PirateRender::WorldFootActorPrimitiveKindCpu::TrollHeldRock)
        PirateRender::ExplosionMeshGeometryStorageCpu().at(
            static_cast<size_t>(PirateRender::ExplosionMeshKindCpu::StoneDebris))=g_footActorPrimitiveGeometryCpu[index]->mesh;
    return backend.CreatePreparedRenderMesh(std::move(prepared));
}
}
RenderMesh CreateFootActorPrimitiveRenderMeshCpu(
    PirateRender::WorldFootActorPrimitiveKindCpu kind, CpuMesh mesh)
{
    OriginalSharedPart2Dx11Backend85evCpu backend;
    return PirateSharedScenePart2Original85evCpu::CreateFootActorPrimitiveRenderMeshCpu(backend,kind,std::move(mesh));
}

std::shared_ptr<const PirateRender::SceneHumanPartGeometryCpu> ResolveFootActorAnchorGeometryCpu()
{
    if(!g_anchorBladeGeometryCpu)
    {
        if(g_renderer.device)
            throw std::runtime_error("FootActor anchor has no retained DX11 producer.");
        g_anchorBladeGeometryCpu=PirateRender::CaptureSceneHumanPartGeometryCpu<1024u*1024u>(
            PirateRender::PrepareRenderMeshCpu(MakeAnchorBladeMesh()));
    }
    return g_anchorBladeGeometryCpu; // Exact original default source/cache and refusal.
}

#include "rendering/scene/pirate_foot_actor_primitive_mesh_original_cpu.h"

std::shared_ptr<const PirateRender::WorldFootActorPrimitiveGeometryCpu>
ResolveFootActorPrimitiveGeometryCpu(PirateRender::WorldFootActorPrimitiveKindCpu kind)
{
    using Kind = PirateRender::WorldFootActorPrimitiveKindCpu;
    const auto index = static_cast<std::size_t>(kind);
    if (index >= g_footActorPrimitiveGeometryCpu.size())
        throw std::runtime_error("FootActor selected primitive kind is invalid.");
    auto& source = g_footActorPrimitiveGeometryCpu[index];
    if (!source)
    {
        if (g_renderer.device)
            throw std::runtime_error("FootActor primitive has no retained DX11 upload source.");
        CpuMesh mesh=MakeFootActorPrimitiveOriginalMeshCpu(kind);
        source = PirateRender::CaptureWorldFootActorPrimitiveGeometryCpu(kind,
            PirateRender::PrepareRenderMeshCpu(std::move(mesh)));
    }
    return source;
}

std::shared_ptr<const PirateRender::SceneHumanPartGeometryCpu>
ResolveWorldHitEffectGeometryCpu(PirateRender::WorldHitEffectMeshCpu kind)
{
    using Kind=PirateRender::WorldHitEffectMeshCpu;
    auto& source=PirateRender::WorldHitEffectGeometryStorageCpu().at(static_cast<size_t>(kind));
    // These three are the very same immutable sources already retained for
    // viewmodels/deck cues, not a second Parry or shockwave recipe.
    if(kind==Kind::ParryFlash)source=ResolveFirstPersonStaticOriginalCpu(
        PirateRender::FirstPersonViewmodelMeshKindCpu::ParryFlash);
    if(kind==Kind::ParryRing)source=ResolveFootActorCueGeometryCpu(
        PirateRender::WorldFootActorCueKindCpu::NavalWindMageRing)->mesh;
    if(kind==Kind::TrollShockwave)source=ResolveFootActorCueGeometryCpu(
        PirateRender::WorldFootActorCueKindCpu::TrollShockwave)->mesh;
    if(!source) {
        if(g_renderer.device || g_renderer.context)
            throw std::runtime_error("World HitEffect lost its retained actual DX11 mesh producer.");
        CpuMesh mesh;
        switch(kind) {
        case Kind::MeleeSlash:mesh=MakeMeleeSlashMesh();break;
        case Kind::CombatImpactCore:mesh=MakeCombatImpactCoreMesh();break;
        case Kind::CombatImpactShard:mesh=MakeCombatImpactShardMesh();break;
        case Kind::CombatSmokePuff:mesh=MakeCombatSmokePuffMesh();break;
        case Kind::CombatGuardArc:mesh=MakeCombatGuardArcMesh();break;
        case Kind::TrollDustRing:mesh=MakeTrollDustRingMesh();break;
        case Kind::TrollSweepImpact:mesh=MakeTrollSweepImpactMesh();break;
        case Kind::TrollDebris:mesh=MakeTrollDebrisMesh();break;
        case Kind::FirstPersonHeavyTrail:mesh=MakeFirstPersonHeavyTrailMesh();break;
        default:throw std::runtime_error("World HitEffect has no actual selected original recipe.");
        }
        source=PirateRender::CaptureSceneHumanPartGeometryCpu<PirateRender::kWorldHitEffectMeshBytesCpu>(
            PirateRender::PrepareRenderMeshCpu(std::move(mesh)));
    }
    return source;
}

std::shared_ptr<const PirateRender::SceneHumanPartGeometryCpu>
ResolveExplosionMeshGeometryCpu(PirateRender::ExplosionMeshKindCpu kind)
{
    using Kind=PirateRender::ExplosionMeshKindCpu;
    auto& source=PirateRender::ExplosionMeshGeometryStorageCpu().at(static_cast<size_t>(kind));
    if(kind==Kind::StoneDebris)source=ResolveFootActorPrimitiveGeometryCpu(
        PirateRender::WorldFootActorPrimitiveKindCpu::TrollHeldRock)->mesh;
    if(kind==Kind::Shockwave)source=ResolveFootActorCueGeometryCpu(
        PirateRender::WorldFootActorCueKindCpu::TrollShockwave)->mesh;
    if(!source) {
        if(g_renderer.device || g_renderer.context)
            throw std::runtime_error("Explosion mesh lost its retained actual DX11 producer.");
        CpuMesh mesh;
        switch(kind) {
        case Kind::StoneTrace:mesh=MakeExplosionResidueMesh(Color(0.095f,0.083f,0.072f),0.4f);break;
        case Kind::MudTrace:mesh=MakeExplosionResidueMesh(Color(0.19f,0.12f,0.07f),1.7f);break;
        case Kind::GrassTrace:mesh=MakeExplosionResidueMesh(Color(0.14f,0.115f,0.065f),2.8f);break;
        case Kind::Flash:mesh=MakeExplosionFlashMesh();break;
        case Kind::ElectricRing:mesh=MakeExplosionElectricRingMesh();break;
        case Kind::MudDebris:mesh=MakeExplosionDebrisMesh(Color(0.25f,0.12f,0.055f),0);break;
        case Kind::GrassDebris:mesh=MakeExplosionDebrisMesh(Color(0.28f,0.48f,0.10f),2);break;
        case Kind::WoodDebris:mesh=MakeExplosionDebrisMesh(Color(0.58f,0.30f,0.09f),3);break;
        case Kind::MetalDebris:mesh=MakeExplosionDebrisMesh(Color(0.62f,0.68f,0.72f),4);break;
        case Kind::SparkTrail:mesh=MakeExplosionSparkTrailMesh();break;
        case Kind::Dust:mesh=MakeExplosionSmokeMesh(Color(0.40f,0.32f,0.23f));break;
        case Kind::SmokeOuter:mesh=MakeExplosionSmokeMesh(Color(0.43f,0.42f,0.39f));break;
        case Kind::SmokeCore:mesh=MakeExplosionSmokeMesh(Color(0.12f,0.105f,0.095f));break;
        default:throw std::runtime_error("Explosion mesh selected an unknown original recipe.");
        }
        source=PirateRender::CaptureSceneHumanPartGeometryCpu<PirateRender::kExplosionMeshPartBytesCpu>(
            PirateRender::PrepareRenderMeshCpu(std::move(mesh)));
    }
    return source;
}

namespace PirateSharedScenePart2Original85evCpu
{
template<class Backend>
typename Backend::Result CreateCombatProjectileOriginalRenderMeshCpu(Backend& backend,PirateRender::CombatProjectileMeshCpu kind,CpuMesh mesh)
{
    auto prepared=PirateRender::PrepareRenderMeshCpu(std::move(mesh));
    PirateRender::CombatProjectileGeometryStorageCpu().at(static_cast<size_t>(kind))=
        PirateRender::CaptureSceneHumanPartGeometryCpu<PirateRender::kCombatProjectilePartBytesCpu>(prepared);
    return backend.CreatePreparedRenderMesh(std::move(prepared));
}
}
RenderMesh CreateCombatProjectileOriginalRenderMeshCpu(PirateRender::CombatProjectileMeshCpu kind,CpuMesh mesh)
{
    OriginalSharedPart2Dx11Backend85evCpu backend;
    return PirateSharedScenePart2Original85evCpu::CreateCombatProjectileOriginalRenderMeshCpu(backend,kind,std::move(mesh));
}

PirateRender::CombatProjectileMeshCpu CombatThrowableMeshKindForItemCpu(int itemIndex)
{
    return static_cast<PirateRender::CombatProjectileMeshCpu>(
        static_cast<size_t>(PirateRender::CombatProjectileMeshCpu::FireBottle)+
        static_cast<size_t>(ThrowableGeometryKindForItemCpu(itemIndex)));
}

std::shared_ptr<const PirateRender::SceneHumanPartGeometryCpu>
ResolveCombatProjectileGeometryCpu(PirateRender::CombatProjectileMeshCpu kind)
{
    using Kind=PirateRender::CombatProjectileMeshCpu;
    auto& source=PirateRender::CombatProjectileGeometryStorageCpu().at(static_cast<size_t>(kind));
    if(kind==Kind::Stone)source=ResolveExplosionMeshGeometryCpu(PirateRender::ExplosionMeshKindCpu::StoneDebris);
    if(kind==Kind::ImpactCore)source=ResolveWorldHitEffectGeometryCpu(PirateRender::WorldHitEffectMeshCpu::CombatImpactCore);
    if(kind==Kind::ElectricRing)source=ResolveExplosionMeshGeometryCpu(PirateRender::ExplosionMeshKindCpu::ElectricRing);
    if(kind>=Kind::FireBottle && kind<=Kind::PowderFlask)
        source=ResolveThrowableOriginalGeometryCpu(static_cast<PirateRender::WorldThrowableGeometryKindCpu>(
            static_cast<size_t>(kind)-static_cast<size_t>(Kind::FireBottle)));
    if(!source) {
        if(g_renderer.device || g_renderer.context)
            throw std::runtime_error("Combat projectile lost its retained actual DX11 mesh producer.");
        CpuMesh mesh;
        switch(kind) {
        case Kind::TrollTrail:mesh=MakeTrollSweepTrailMesh();break;
        case Kind::MonsterSpell:mesh=MakeMonsterSpellMesh();break;
        case Kind::MonsterPool:mesh=MakeMonsterTidePoolMesh();break;
        default:throw std::runtime_error("Combat projectile has no original selected mesh recipe.");
        }
        source=PirateRender::CaptureSceneHumanPartGeometryCpu<PirateRender::kCombatProjectilePartBytesCpu>(
            PirateRender::PrepareRenderMeshCpu(std::move(mesh)));
    }
    return source;
}

namespace PirateSharedScenePart2Original85evCpu
{
template<class Backend>
typename Backend::Result CreateFootActorCueRenderMeshCpu(Backend& backend,PirateRender::WorldFootActorCueKindCpu kind, CpuMesh mesh)
{
    const auto index = static_cast<std::size_t>(kind);
    if (index >= g_footActorCueGeometryCpu.size())
        throw std::runtime_error("FootActor cue upload kind is invalid.");
    auto prepared = PirateRender::PrepareRenderMeshCpu(std::move(mesh));
    g_footActorCueGeometryCpu[index] = PirateRender::CaptureWorldFootActorCueGeometryCpu(kind,prepared);
    if(kind==PirateRender::WorldFootActorCueKindCpu::NavalWindMageRing)
        PirateRender::WorldHitEffectGeometryStorageCpu().at(
            static_cast<size_t>(PirateRender::WorldHitEffectMeshCpu::ParryRing))=g_footActorCueGeometryCpu[index]->mesh;
    if(kind==PirateRender::WorldFootActorCueKindCpu::TrollShockwave)
        PirateRender::ExplosionMeshGeometryStorageCpu().at(
            static_cast<size_t>(PirateRender::ExplosionMeshKindCpu::Shockwave))=g_footActorCueGeometryCpu[index]->mesh;
    if(kind==PirateRender::WorldFootActorCueKindCpu::TrollShockwave)
        PirateRender::WorldHitEffectGeometryStorageCpu().at(
            static_cast<size_t>(PirateRender::WorldHitEffectMeshCpu::TrollShockwave))=g_footActorCueGeometryCpu[index]->mesh;
    return backend.CreatePreparedRenderMesh(std::move(prepared));
}
}
RenderMesh CreateFootActorCueRenderMeshCpu(PirateRender::WorldFootActorCueKindCpu kind, CpuMesh mesh)
{
    OriginalSharedPart2Dx11Backend85evCpu backend;
    return PirateSharedScenePart2Original85evCpu::CreateFootActorCueRenderMeshCpu(backend,kind,std::move(mesh));
}

CpuMesh MakeFootShotOriginalMeshCpu(PirateRender::WorldFootShotMeshCpu kind,const EditorModel& model)
{
    using Kind=PirateRender::WorldFootShotMeshCpu;
    if(kind>=Kind::Count) throw std::runtime_error("FootShot original recipe kind is invalid.");
    if(kind==Kind::Firearm) return MakeFirearmShotMesh();
    return model.overridden ? MakeEditorPrimitiveMesh(model.primitives) : MakeProjectileMesh(
        kind==Kind::EnemyArrow ? Color(0.82f,0.12f,0.06f) : Color(0.05f,0.045f,0.04f));
}
CpuMesh MakeFootShotEmberOriginalMeshCpu(const EditorModel& model)
{
    return model.overridden ? MakeEditorPrimitiveMesh(model.primitives) :
        MakeProjectileMesh(Color(1.0f,0.74f,0.18f));
}

CpuMesh MakeFootActorCueOriginalMeshCpu(PirateRender::WorldFootActorCueKindCpu kind,
    const EditorModel& hitSparkEditor)
{
    using Kind=PirateRender::WorldFootActorCueKindCpu;
    switch(kind)
    {
    case Kind::BerserkEye: return MakeBoxMesh({0.16f,0.045f,0.035f},Color(1.0f,0.04f,0.02f));
    case Kind::Parry: return MakeParryCueMesh();
    case Kind::NavalWindMageRing: return MakeParryRingMesh();
    case Kind::WarningHalo: return MakeAttackWarningHaloMesh();
    case Kind::WarningSlash: return MakeAttackWarningSlashMesh();
    case Kind::WarningCore: return MakeParryAttackCueMesh();
    case Kind::Unblockable: return MakeUnblockableWarningMesh();
    case Kind::WarningSpark: return MakeAttackWarningSparkMesh();
    case Kind::HitSpark: return MakeFootShotEmberOriginalMeshCpu(hitSparkEditor);
    case Kind::TrollDanger: return MakeTrollDangerVolumeMesh();
    case Kind::TrollShockwave: return MakeTrollShockwaveMesh();
    case Kind::SoftLock: return MakeMeleeSoftLockMesh();
    default: throw std::runtime_error("FootActor selected cue recipe is unknown.");
    }
}

std::shared_ptr<const PirateRender::WorldFootActorCueGeometryCpu>
ResolveFootActorCueGeometryCpu(PirateRender::WorldFootActorCueKindCpu kind)
{
    using Kind = PirateRender::WorldFootActorCueKindCpu;
    const auto index = static_cast<std::size_t>(kind);
    if (index >= g_footActorCueGeometryCpu.size())
        throw std::runtime_error("FootActor selected cue kind is invalid.");
    auto& source = g_footActorCueGeometryCpu[index];
    if (!source)
    {
        if (g_renderer.device)
            throw std::runtime_error("FootActor cue has no retained DX11 upload source.");
        CpuMesh mesh=MakeFootActorCueOriginalMeshCpu(kind,ConstEditorModelFor(EditorTarget::HitSpark));
        source = PirateRender::CaptureWorldFootActorCueGeometryCpu(kind,
            PirateRender::PrepareRenderMeshCpu(std::move(mesh)));
    }
    return source;
}

PirateRender::PlayerLanternOriginalGeometryCpu<CpuMesh>
MakeSceneLanternOriginalGeometryCpu(CpuMesh fallback)
{
    const EditorModel& editorModel = ConstEditorModelFor(EditorTarget::Lantern);
    return PirateRender::BuildPlayerLanternOriginalGeometryCpu(
        std::move(fallback), editorModel.overridden, editorModel.primitives,
        [](const auto& primitives)
        {
            return PirateRender::BuildPlayerLanternEditorOverrideMeshCpu<CpuMesh>(
                primitives,
                [](EditorPrimitive& primitive) { SanitizeEditorPrimitive(primitive); },
                [](CpuMesh& mesh, const EditorPrimitive& primitive)
                {
                    AddEditorPrimitiveToMesh(mesh, primitive);
                });
        });
}

PirateRender::PreparedRenderMeshCpu<CpuMesh> MakeWorldLootTierMarkerSourceCpu(int tier)
{
    constexpr std::array<const char*, 4> paths{{
        "assets/models/markers/loot_tier_1/wayfinder.pmesh",
        "assets/models/markers/loot_tier_2/wayfinder.pmesh",
        "assets/models/markers/wayfinder/wayfinder.pmesh",
        "assets/models/markers/loot_tier_4/wayfinder.pmesh"
    }};
    if (tier < 1 || tier > 4) throw std::runtime_error("Loot marker source tier is invalid.");
    CpuMesh mesh;
    const char* path = paths[static_cast<std::size_t>(tier - 1)];
    if (!LoadPmeshCpu(path, mesh))
        throw std::runtime_error(std::string("Required marker asset missing or invalid: ") + path);
    return PirateRender::PrepareRenderMeshCpu(std::move(mesh));
}

PirateRender::PreparedRenderMeshCpu<CpuMesh> MakeWorldPickupLootEditorOriginalSourceCpu(
    const EditorModel& model,CpuMesh fallback)
{
    return PirateRender::PrepareRenderMeshCpu(model.overridden
        ? MakeEditorPrimitiveMesh(model.primitives) : std::move(fallback));
}
PirateRender::PreparedRenderMeshCpu<CpuMesh> MakeWorldPickupLootEditorSourceCpu(
    EditorTarget target,CpuMesh fallback)
{
    const auto& model=ConstEditorModelFor(target);
    return MakeWorldPickupLootEditorOriginalSourceCpu(model,std::move(fallback));
}

namespace PirateSharedScenePart2Original85evCpu
{
template<class Backend>
typename Backend::Result CreateFootShotRenderMeshCpu(Backend& backend,PirateRender::WorldFootShotMeshCpu kind, CpuMesh mesh)
{
    const auto index = static_cast<std::size_t>(kind);
    if (index >= g_footShotGeometryCpu.size()) throw std::runtime_error("FootShot upload kind is invalid.");
    auto prepared = PirateRender::PrepareRenderMeshCpu(std::move(mesh));
    g_footShotGeometryCpu[index] = PirateRender::CaptureWorldFootShotGeometryCpu(kind,prepared);
    if (kind == PirateRender::WorldFootShotMeshCpu::Firearm)
    {
        auto projectile = std::make_shared<PirateRender::WorldProjectileGeometryCpu>();
        projectile->mesh = g_footShotGeometryCpu[index]->mesh;
        PirateRender::WorldProjectileGeometryStorageCpu()[static_cast<std::size_t>(
            PirateRender::WorldProjectileMeshCpu::Firearm)] = std::move(projectile);
    }
    return backend.CreatePreparedRenderMesh(std::move(prepared));
}
}
RenderMesh CreateFootShotRenderMeshCpu(PirateRender::WorldFootShotMeshCpu kind, CpuMesh mesh)
{
    OriginalSharedPart2Dx11Backend85evCpu backend;
    return PirateSharedScenePart2Original85evCpu::CreateFootShotRenderMeshCpu(backend,kind,std::move(mesh));
}
namespace PirateSharedScenePart2Original85evCpu
{
template<class Backend>
typename Backend::Result CreateFootShotEditorRenderMeshCpu(Backend& backend,PirateRender::WorldFootShotMeshCpu kind, CpuMesh fallback)
{
    g_editorDefaultPrimitives[static_cast<std::size_t>(EditorTarget::Projectile)] = fallback.editablePrimitives;
    const auto& model = ConstEditorModelFor(EditorTarget::Projectile);
    return CreateFootShotRenderMeshCpu(backend,kind,model.overridden ? MakeEditorPrimitiveMesh(model.primitives) : std::move(fallback));
}
}
RenderMesh CreateFootShotEditorRenderMeshCpu(PirateRender::WorldFootShotMeshCpu kind, CpuMesh fallback)
{
    OriginalSharedPart2Dx11Backend85evCpu backend;
    return PirateSharedScenePart2Original85evCpu::CreateFootShotEditorRenderMeshCpu(backend,kind,std::move(fallback));
}
std::shared_ptr<const PirateRender::WorldFootShotGeometryCpu>
ResolveFootShotGeometryCpu(PirateRender::WorldFootShotMeshCpu kind)
{
    using Kind = PirateRender::WorldFootShotMeshCpu;
    const auto index = static_cast<std::size_t>(kind);
    if (index >= g_footShotGeometryCpu.size()) throw std::runtime_error("FootShot selected kind is invalid.");
    auto& source = g_footShotGeometryCpu[index];
    if (!source)
    {
        if (g_renderer.device) throw std::runtime_error("FootShot has no retained DX11 upload source.");
        CpuMesh mesh=MakeFootShotOriginalMeshCpu(kind,ConstEditorModelFor(EditorTarget::Projectile));
        source = PirateRender::CaptureWorldFootShotGeometryCpu(kind,
            PirateRender::PrepareRenderMeshCpu(std::move(mesh)));
    }
    return source;
}

PirateRender::WorldProjectileMeshCpu WorldProjectileNavalKindCpu(CannonAmmoKind kind)
{
    using Kind = PirateRender::WorldProjectileMeshCpu;
    return kind == CannonAmmoKind::Chain ? Kind::NavalChain :
        (kind == CannonAmmoKind::Grape ? Kind::NavalGrape : Kind::NavalRound);
}
namespace PirateSharedScenePart2Original85evCpu
{
template<class Backend>
typename Backend::Result CreateLegacyShipWaterRenderMeshCpu(Backend& backend,PirateRender::LegacyShipWaterMeshCpu kind,CpuMesh mesh)
{
    auto prepared=PirateRender::PrepareRenderMeshCpu(std::move(mesh));
    if(prepared.fallbackTriangleAdded || kind>PirateRender::LegacyShipWaterMeshCpu::Mist)
        throw std::runtime_error("Legacy ship water static mesh has no original producer.");
    PirateRender::LegacyShipWaterStaticGeometryCpu().at(static_cast<size_t>(kind))=
        PirateRender::CaptureSceneHumanPartGeometryCpu(prepared);
    return backend.CreatePreparedRenderMesh(std::move(prepared));
}
}
RenderMesh CreateLegacyShipWaterRenderMeshCpu(PirateRender::LegacyShipWaterMeshCpu kind,CpuMesh mesh)
{
    OriginalSharedPart2Dx11Backend85evCpu backend;
    return PirateSharedScenePart2Original85evCpu::CreateLegacyShipWaterRenderMeshCpu(backend,kind,std::move(mesh));
}
std::shared_ptr<const PirateRender::SceneHumanPartGeometryCpu>
ResolveLegacyShipWaterGeometryCpu(PirateRender::LegacyShipWaterMeshCpu kind)
{
    using Kind=PirateRender::LegacyShipWaterMeshCpu;
    auto& source=PirateRender::LegacyShipWaterStaticGeometryCpu().at(static_cast<size_t>(kind));
    if(!source) {
        if(g_renderer.device)throw std::runtime_error("Legacy water card has no retained original DX11 upload source.");
        CpuMesh mesh;
        switch(kind) {
        case Kind::Sheet:mesh=MakeShipSpraySheetMesh();break;
        case Kind::Stream:mesh=MakeShipSprayStreamMesh();break;
        case Kind::Droplet:mesh=MakeShipSprayDropletMesh();break;
        case Kind::Mist:mesh=MakeShipSprayMistMesh();break;
        default:throw std::runtime_error("Legacy water card producer is invalid.");
        }
        source=PirateRender::CaptureSceneHumanPartGeometryCpu(PirateRender::PrepareRenderMeshCpu(std::move(mesh)));
    }
    return source;
}
namespace PirateSharedScenePart2Original85evCpu
{
template<class Backend>
typename Backend::Result CreateSurfaceWaterImpactStreamRenderMeshCpu(Backend& backend,CpuMesh mesh)
{
    auto prepared=PirateRender::PrepareRenderMeshCpu(std::move(mesh));
    if(prepared.fallbackTriangleAdded)throw std::runtime_error("Impact stream has no original upload geometry.");
    PirateRender::SurfaceWaterImpactStreamGeometryCpu()=PirateRender::CaptureSceneHumanPartGeometryCpu(prepared);
    return backend.CreatePreparedRenderMesh(std::move(prepared));
}
}
RenderMesh CreateSurfaceWaterImpactStreamRenderMeshCpu(CpuMesh mesh)
{
    OriginalSharedPart2Dx11Backend85evCpu backend;
    return PirateSharedScenePart2Original85evCpu::CreateSurfaceWaterImpactStreamRenderMeshCpu(backend,std::move(mesh));
}
std::shared_ptr<const PirateRender::SceneHumanPartGeometryCpu> ResolveSurfaceWaterImpactStreamGeometryCpu()
{
    auto& source=PirateRender::SurfaceWaterImpactStreamGeometryCpu();
    if(!source) {
        if(g_renderer.device)throw std::runtime_error("Impact stream has no retained actual DX11 upload source.");
        source=PirateRender::CaptureSceneHumanPartGeometryCpu(
            PirateRender::PrepareRenderMeshCpu(MakeShipImpactWaterMesh(3)));
    }
    return source;
}
namespace PirateSharedScenePart2Original85evCpu
{
template<class Backend>
typename Backend::Result CreateWorldShipBowWaterRenderMeshCpu(Backend& backend,std::size_t variant,CpuMesh mesh)
{
    auto prepared=PirateRender::PrepareRenderMeshCpu(std::move(mesh));
    PirateRender::StoreWorldShipBowWaterGeometryCpu(variant,prepared);
    return backend.CreatePreparedRenderMesh(std::move(prepared));
}
}
RenderMesh CreateWorldShipBowWaterRenderMeshCpu(std::size_t variant,CpuMesh mesh)
{
    OriginalSharedPart2Dx11Backend85evCpu backend;
    return PirateSharedScenePart2Original85evCpu::CreateWorldShipBowWaterRenderMeshCpu(backend,variant,std::move(mesh));
}
std::shared_ptr<const PirateRender::WorldShipBowWaterGeometryCpu>
ResolveWorldShipBowWaterGeometryCpu(std::size_t variant)
{
    auto& source=PirateRender::WorldShipBowWaterGeometryStorageCpu().at(variant);
    if(!source) {
        if(g_renderer.device)throw std::runtime_error("WorldShip bow water has no retained actual DX11 upload source.");
        PirateRender::StoreWorldShipBowWaterGeometryCpu(variant,
            PirateRender::PrepareRenderMeshCpu(MakeShipImpactWaterMesh(static_cast<int>(variant))));
    }
    return source;
}
RenderMesh CreateWorldShipSimpleRenderMeshCpu(PirateRender::WorldShipSimpleMeshCpu kind,CpuMesh mesh)
{
    auto prepared=PirateRender::PrepareRenderMeshCpu(std::move(mesh));
    PirateRender::StoreWorldShipSimpleGeometryCpu(kind,prepared);
    return CreateRenderMesh(std::move(prepared.mesh));
}
std::shared_ptr<const PirateRender::WorldShipSimpleGeometryCpu>
ResolveWorldShipSimpleGeometryCpu(PirateRender::WorldShipSimpleMeshCpu kind)
{
    using Kind=PirateRender::WorldShipSimpleMeshCpu;
    auto& source=PirateRender::WorldShipSimpleGeometryStorageCpu().at(std::size_t(kind));
    if(!source) {
        if(g_renderer.device)throw std::runtime_error("WorldShip simple mesh has no retained DX11 upload source.");
        if(kind==Kind::MerchantHull || kind==Kind::MerchantFlag) {
            auto& original=PirateRender::WorldMapMerchantShipOriginalGeometryStorageCpu<CpuMesh>();
            if(!original)original=PirateRender::BuildWorldMapMerchantShipOriginalGeometryCpu(
                MakeShipMesh(false),MakeShipFactionFlagMesh(ShipEncounterFaction::Merchant));
            PirateRender::StoreWorldShipSimpleGeometryCpu(Kind::MerchantHull,original->hull);
            PirateRender::StoreWorldShipSimpleGeometryCpu(Kind::MerchantFlag,original->factionFlag);
        } else if(kind==Kind::LegacyCaptain)
            PirateRender::StoreWorldShipSimpleGeometryCpu(kind,
                MakeWorldPickupLootEditorSourceCpu(EditorTarget::EnemyShip,MakeShipMesh(true)));
        else {
            CpuMesh mesh=kind==Kind::LegacyDistant ? MakeDistantEnemyShipMesh() :
                (kind==Kind::PirateFlag ? MakeShipFactionFlagMesh(ShipEncounterFaction::Pirate) : MakeDistantShipContactMesh());
            PirateRender::StoreWorldShipSimpleGeometryCpu(kind,PirateRender::PrepareRenderMeshCpu(std::move(mesh)));
        }
    }
    return source;
}
#include "rendering/scene/pirate_shared_scene_direct_mesh_original85ex_cpu.h"
RenderMesh CreateWorldProjectileRenderMeshCpu(PirateRender::WorldProjectileMeshCpu kind, CpuMesh mesh)
{
    struct Backend
    {
        using Result=RenderMesh;
        Result CreateRenderMesh(CpuMesh&& mesh,bool packet=false){return ::CreateRenderMesh(std::move(mesh),packet);}
    } backend;
    return PirateSharedSceneDirectMeshOriginal85exCpu::CreateWorldProjectileRenderMeshCpu(backend,kind,std::move(mesh));
}
std::shared_ptr<const PirateRender::WorldProjectileGeometryCpu>
ResolveWorldProjectileGeometryCpu(PirateRender::WorldProjectileMeshCpu kind)
{
    using Kind = PirateRender::WorldProjectileMeshCpu;
    auto& source = PirateRender::WorldProjectileGeometryStorageCpu().at(static_cast<std::size_t>(kind));
    if (!source)
    {
        if (g_renderer.device) throw std::runtime_error("Projectile has no retained DX11 upload source.");
        if (kind == Kind::Firearm)
        {
            auto selected = std::make_shared<PirateRender::WorldProjectileGeometryCpu>();
            selected->mesh = ResolveFootShotGeometryCpu(PirateRender::WorldFootShotMeshCpu::Firearm)->mesh;
            source = std::move(selected);
        }
        else
            source = PirateRender::CaptureWorldProjectileGeometryCpu(kind,
                PirateRender::PrepareRenderMeshCpu(MakeNavalShotMesh(
                    kind == Kind::NavalChain ? CannonAmmoKind::Chain :
                    (kind == Kind::NavalGrape ? CannonAmmoKind::Grape : CannonAmmoKind::Round))));
    }
    return source;
}

RenderMesh CreateWorldPickupLootRenderMesh(PirateRender::WorldPickupLootGeometryKeyCpu key,
    CpuMesh mesh)
{
    struct Backend
    {
        using Result=RenderMesh;
        Result CreateRenderMesh(CpuMesh&& mesh,bool packet=false){return ::CreateRenderMesh(std::move(mesh),packet);}
    } backend;
    return PirateSharedSceneDirectMeshOriginal85exCpu::CreateWorldPickupLootRenderMesh(backend,key,std::move(mesh));
}

RenderMesh CreateWorldPickupLootEditorRenderMesh(
    PirateRender::WorldPickupLootGeometryKeyCpu key, EditorTarget target, CpuMesh fallback)
{
    g_editorDefaultPrimitives[static_cast<std::size_t>(target)] = fallback.editablePrimitives;
    auto source = MakeWorldPickupLootEditorSourceCpu(target, std::move(fallback));
    PirateRender::StoreWorldPickupLootGeometryCpu(key, source);
    return CreateRenderMesh(std::move(source.mesh));
}

std::shared_ptr<const PirateRender::WorldPickupLootGeometryCpu>
ResolveWorldPickupLootGeometryCpu(const PirateRender::WorldPickupLootPlacementCpu& placement)
{
    using namespace PirateRender;
    using Kind = WorldPickupLootMeshCpu;
    static_assert(kItemCount == 80, "Update pickup/loot geometry key and payload budgets for catalog growth");
    WorldPickupLootGeometryKeyCpu key{placement.selectedMesh,
        placement.selectedMesh == Kind::LootTierMarker ? placement.tier : -1};
    auto& storage = WorldPickupLootGeometryStorageCpu();
    if (placement.selectedMesh == Kind::ItemDisplay)
    {
        if (!IsValidItemIndex(placement.itemIndex)) key = {Kind::ItemPickup, -1};
        else
        {
            key.second = placement.itemIndex;
            if (!g_renderer.device && storage.find(key) == storage.end())
            {
                const auto source = MakeSceneItemDisplaySourceCpu(static_cast<std::size_t>(placement.itemIndex));
                if (source) StoreWorldPickupLootGeometryCpu(key, *source);
            }
            // Same catalog-buffer precedence and real missing-buffer fallback
            // as ItemDisplayMesh. Never reload a DX11 producer from disk.
            const bool catalogAvailable = g_renderer.device
                ? g_itemDisplayMeshes[static_cast<std::size_t>(placement.itemIndex)].indexCount > 0
                : storage.find(key) != storage.end();
            if (!catalogAvailable)
            {
                if (placement.itemIndex == kLanternItemIndex) key = {Kind::Lantern, -1};
                else if (Item(placement.itemIndex).kind == ItemKind::Melee) key.second = -2;
                else if (Item(placement.itemIndex).kind == ItemKind::Ranged) key.second = -3;
                else key = {Kind::ItemPickup, -1};
            }
        }
    }
    auto found = storage.find(key);
    if (found != storage.end()) return found->second;
    if (g_renderer.device)
        throw std::runtime_error("Pickup/loot DX11 producer has no retained original geometry.");
    PreparedRenderMeshCpu<CpuMesh> prepared;
    switch (key.first)
    {
    case Kind::QuestMarker:
    case Kind::LootChest:
    {
        auto& source = WorldMapDeathDropOriginalGeometryStorageCpu<CpuMesh>();
        if (!source) source = BuildWorldMapDeathDropOriginalGeometryCpu(
            MakeLootChestMesh(), MakeMarkerMesh(Color(0.95f, 0.95f, 0.18f)));
        prepared = key.first == Kind::QuestMarker ? source->marker : source->chest;
        break;
    }
    case Kind::CoinMarker: prepared = MakeWorldHumanMarkerSourceCpu(-1); break;
    case Kind::TradeGood: prepared = PrepareRenderMeshCpu(MakeWorldIslandPreviewMeshCpu(
        WorldIslandPreviewMeshKindCpu::TradeGood)); break;
    case Kind::Food: prepared = PrepareRenderMeshCpu(MakeWorldIslandPreviewMeshCpu(
        WorldIslandPreviewMeshKindCpu::Food)); break;
    case Kind::Lantern:
    {
        auto& source = PlayerLanternOriginalGeometryStorageCpu<CpuMesh>();
        if (!source) source = MakeSceneLanternOriginalGeometryCpu(MakeLanternMesh());
        prepared = source->mesh; break;
    }
    case Kind::ItemPickup: prepared = PrepareRenderMeshCpu(MakeItemPickupMesh()); break;
    case Kind::LootTierMarker: prepared = MakeWorldLootTierMarkerSourceCpu(key.second); break;
    case Kind::ItemDisplay:
        if (key.second == -2) prepared = MakeWorldPickupLootEditorSourceCpu(
            EditorTarget::MeleeWeapon, MakeMeleeDisplayMesh());
        else if (key.second == -3) prepared = MakeWorldPickupLootEditorSourceCpu(
            EditorTarget::RangedWeapon, MakeRangedDisplayMesh());
        else throw std::runtime_error("Pickup catalog original source is absent.");
        break;
    }
    StoreWorldPickupLootGeometryCpu(key, prepared);
    return storage.at(key);
}

std::shared_ptr<const PirateRender::WorldPickupLootGeometryCpu>
ResolveCaptainItemUseDisplayFallbackCpu(int itemIndex)
{
    if (!IsValidItemIndex(itemIndex)) throw std::runtime_error("Captain item-use fallback has an invalid index.");
    using namespace PirateRender;
    // ItemDisplayMesh's absent grapple catalog returns its icon, NOT the
    // pickup mesh. The caller has already observed that exact icon as absent.
    if (Item(itemIndex).kind==ItemKind::Grapple) {
        const WorldPickupLootGeometryKeyCpu key{WorldPickupLootMeshCpu::ItemDisplay,itemIndex};
        auto& storage=WorldPickupLootGeometryStorageCpu();
        if (!g_renderer.device && storage.find(key)==storage.end()) {
            const auto original=MakeSceneItemDisplaySourceCpu(static_cast<size_t>(itemIndex));
            if (original) StoreWorldPickupLootGeometryCpu(key,*original);
        }
        const bool catalogAvailable=g_renderer.device ? g_itemDisplayMeshes.at(static_cast<size_t>(itemIndex)).indexCount>0
            : storage.find(key)!=storage.end();
        if (!catalogAvailable) return {}; // Same empty RenderMesh, no substituted draw.
    }
    WorldPickupLootPlacementCpu placement;
    placement.selectedMesh=WorldPickupLootMeshCpu::ItemDisplay;placement.itemIndex=itemIndex;
    return ResolveWorldPickupLootGeometryCpu(placement);
}

std::shared_ptr<const PirateRender::WorldPickupLootGeometryCpu>
ResolveFootActorLegacyWeaponGeometryCpu(PirateRender::WorldMapFootActorWeaponKindCpu kind,
    int itemIndex, bool& catalogRoleValid)
{
    using namespace PirateRender;
    const bool melee = kind == WorldMapFootActorWeaponKindCpu::MeleeItem;
    if (!melee && kind != WorldMapFootActorWeaponKindCpu::RangedItem)
        throw std::runtime_error("Legacy FootActor display role is invalid.");
    catalogRoleValid = IsValidItemIndex(itemIndex) && Item(itemIndex).kind == (melee ? ItemKind::Melee : ItemKind::Ranged);
    if (catalogRoleValid)
    {
        WorldPickupLootPlacementCpu display;
        display.selectedMesh = WorldPickupLootMeshCpu::ItemDisplay; display.itemIndex = itemIndex;
        return ResolveWorldPickupLootGeometryCpu(display);
    }
    // Melee/RangedDisplayMeshForItem returns the actual generic weapon, not
    // ItemDisplayMesh's pickup fallback, for an invalid/wrong-role item.
    const WorldPickupLootGeometryKeyCpu key{WorldPickupLootMeshCpu::ItemDisplay,melee ? -2 : -3};
    auto& storage = WorldPickupLootGeometryStorageCpu();
    auto source = storage.find(key);
    if (source == storage.end())
    {
        if (g_renderer.device) throw std::runtime_error("Legacy generic weapon has no retained DX11 producer.");
        StoreWorldPickupLootGeometryCpu(key,melee
            ? MakeWorldPickupLootEditorSourceCpu(EditorTarget::MeleeWeapon,MakeMeleeDisplayMesh())
            : MakeWorldPickupLootEditorSourceCpu(EditorTarget::RangedWeapon,MakeRangedDisplayMesh()));
        source = storage.find(key);
    }
    return source->second;
}

// The source for the shared shop layout's prop keys, including local bounds,
// collision boxes and editor-selected lantern geometry. This does not create
// any Object or upload a buffer. ItemDisplayMesh's non-weapon/icon fallback
// chain is outside this shop-only source and deliberately not certified.
PirateRender::PreparedRenderMeshCpu<CpuMesh> MakeSceneShopInteriorPropSourceCpu(
    PirateRender::ShopInteriorPropKindCpu kind, int itemIndex = -1)
{
    switch (kind)
    {
    case PirateRender::ShopInteriorPropKindCpu::WeaponRack:
        return PirateRender::PrepareRenderMeshCpu(MakeWeaponRackMesh());
    case PirateRender::ShopInteriorPropKindCpu::TavernTable:
        return PirateRender::PrepareRenderMeshCpu(MakeTavernTableMesh());
    case PirateRender::ShopInteriorPropKindCpu::MusicStage:
        return PirateRender::PrepareRenderMeshCpu(MakeMusicStageMesh());
    case PirateRender::ShopInteriorPropKindCpu::Lantern:
        return MakeSceneLanternOriginalGeometryCpu(MakeLanternMesh()).mesh;
    case PirateRender::ShopInteriorPropKindCpu::ItemDisplay:
    {
        if (!IsValidItemIndex(itemIndex) ||
            (Item(itemIndex).kind != ItemKind::Melee &&
             Item(itemIndex).kind != ItemKind::Ranged))
            throw std::runtime_error("Shop display source is not a catalog weapon.");
        auto source = MakeSceneItemDisplaySourceCpu(static_cast<size_t>(itemIndex));
        if (!source) throw std::runtime_error("Shop display source is absent.");
        return std::move(*source);
    }
    }
    throw std::runtime_error("Shop interior has an unknown CPU source kind.");
}

PirateRender::WorldMapShopDoorOriginalGeometryCpu<CpuMesh>
MakeSceneShopDoorOriginalGeometryCpu()
{
    return PirateRender::BuildWorldMapShopDoorOriginalGeometryCpu(
        MakeBoxMesh({0.78f, 0.82f, 0.06f}, Color(0.07f, 0.045f, 0.025f)));
}

PirateRender::WorldMapBreakableBarrelOriginalGeometryCpu<CpuMesh>
MakeSceneBreakableBarrelOriginalGeometryCpu(CpuMesh fallback)
{
    const EditorModel& model = ConstEditorModelFor(EditorTarget::FoodBarrel);
    return PirateRender::BuildWorldMapBreakableBarrelOriginalGeometryCpu(
        std::move(fallback), model.overridden, model.primitives,
        [](const auto& primitives) { return MakeEditorPrimitiveMesh(primitives); });
}

const PirateRender::WorldMapShopDoorOriginalGeometryCpu<CpuMesh>&
ResolveSceneShopDoorGeometryCpu()
{
    auto& source = PirateRender::WorldMapShopDoorOriginalGeometryStorageCpu<CpuMesh>();
    if (!source)
    {
        if (g_renderer.device)
            throw std::runtime_error("Shop door DX11 upload has no retained CPU original.");
        source = MakeSceneShopDoorOriginalGeometryCpu();
    }
    return *source;
}

const PirateRender::WorldMapBreakableBarrelOriginalGeometryCpu<CpuMesh>&
ResolveSceneBreakableBarrelGeometryCpu()
{
    auto& source = PirateRender::WorldMapBreakableBarrelOriginalGeometryStorageCpu<CpuMesh>();
    if (!source)
    {
        if (g_renderer.device)
            throw std::runtime_error("Breakable barrel DX11 upload has no retained CPU original.");
        source = MakeSceneBreakableBarrelOriginalGeometryCpu(MakeFoodBarrelMesh());
    }
    return *source;
}

void BuildMenuSceneAssets()
{
    // Keep the first visible screen deliberately small. The full procedural
    // art set is prepared only when gameplay or the editor is requested.
    g_hudDarkMesh = CreatePacketRenderMesh(MakeHudQuadMesh(PirateVoyageInk::Dark));
    g_hudGoldMesh = CreatePacketRenderMesh(MakeHudQuadMesh(PirateVoyageInk::Gold));
    g_hudCrewMesh = CreatePacketRenderMesh(MakeHudQuadMesh(PirateVoyageInk::Crew));
    g_hudHungerMesh = CreatePacketRenderMesh(MakeHudQuadMesh(PirateVoyageInk::Hunger));
    g_hudHullMesh = CreatePacketRenderMesh(MakeHudQuadMesh(PirateVoyageInk::Hull));
    g_hudReloadMesh = CreatePacketRenderMesh(MakeHudQuadMesh(PirateVoyageInk::Reload));
    g_hudEnemyMesh = CreatePacketRenderMesh(MakeHudQuadMesh(PirateVoyageInk::Enemy));
    g_hudKeyActiveMesh = CreatePacketRenderMesh(MakeHudQuadMesh(PirateVoyageInk::KeyActive));
    g_hudStaminaMesh = CreatePacketRenderMesh(MakeHudQuadMesh(Color(0.420f, 0.790f, 0.800f)));
    g_hudMoraleMesh = CreatePacketRenderMesh(MakeHudQuadMesh(PirateVoyageInk::Morale));
    g_hudPanelMesh = CreatePacketRenderMesh(MakeHudQuadMesh(PirateVoyageInk::Panel));
    g_hudPanelRaisedMesh = CreatePacketRenderMesh(MakeHudQuadMesh(PirateVoyageInk::PanelRaised));
    g_hudGridCellMesh = CreatePacketRenderMesh(MakeHudQuadMesh(Color(0.175f, 0.210f, 0.245f)));
    g_hudGridDisabledMesh = CreatePacketRenderMesh(MakeHudQuadMesh(Color(0.032f, 0.044f, 0.062f)));
    g_hudBrassDimMesh = CreatePacketRenderMesh(MakeHudQuadMesh(PirateVoyageInk::BrassDim));
    g_hudRarityCommonMesh = CreatePacketRenderMesh(MakeHudQuadMesh(Color(0.58f, 0.62f, 0.62f)));
    g_hudRarityUncommonMesh = CreatePacketRenderMesh(MakeHudQuadMesh(Color(0.22f, 0.72f, 0.38f)));
    g_hudRarityRareMesh = CreatePacketRenderMesh(MakeHudQuadMesh(Color(0.20f, 0.48f, 0.94f)));
    g_hudRarityEpicMesh = CreatePacketRenderMesh(MakeHudQuadMesh(Color(0.68f, 0.32f, 0.92f)));
    g_hudFogDimMesh = CreatePacketRenderMesh(MakeHudQuadMesh(Color(0.07f, 0.08f, 0.11f)));
    g_hudFadeMesh = CreatePacketRenderMesh(MakeHudQuadMesh(Color(0.0f, 0.0f, 0.0f)));
    g_hudChartSeaMesh = CreatePacketRenderMesh(MakeHudQuadMesh(Color(0.075f, 0.25f, 0.30f)));
    g_hudChartSeaDeepMesh = CreatePacketRenderMesh(MakeHudQuadMesh(Color(0.018f, 0.055f, 0.082f)));
    g_hudChartGridMesh = CreatePacketRenderMesh(MakeHudQuadMesh(Color(0.16f, 0.50f, 0.54f)));
    g_hudChartInkMesh = CreatePacketRenderMesh(MakeHudQuadMesh(Color(0.82f, 0.93f, 0.90f)));
    g_hudChartFoamMesh = CreatePacketRenderMesh(MakeHudQuadMesh(Color(0.22f, 0.86f, 0.88f)));
    {
        OriginalMenuMusicGeometry85vCpu geometry;
        g_menuMusicDiscMesh = CreateRenderMesh(
            PirateRender::BuildOriginalMenuMusicDisc85vCpu<CpuMesh>(geometry));
    }
    g_captainCubeRigMeshes = CreateHumanVisualMeshes(g_game.appearance, &g_captainRigidBodyGeometryCpu);
}

#include "rendering/scene/pirate_shared_scene_part1_original85eu_cpu.inl"
void RebuildSharedSceneAssetsPart1()
{
    PirateRender::OriginalSharedPart1Dx11Backend85eu backend;
    PirateRender::RebuildSharedSceneAssetsPart1Original85euCpu(backend);
}

const RenderMesh& SharedShopBuildingMesh(ShopKind kind)
{
    const int index = std::clamp(static_cast<int>(kind), 0, static_cast<int>(g_shopBuildingMeshes.size()) - 1);
    return g_shopBuildingMeshes[static_cast<size_t>(index)];
}

namespace PirateSharedScenePart2Original85evCpu
{
template<class Backend>
void BuildCaptainVisual(Backend& backend)
{
    using Target=PirateSharedScenePart2Original85evCpu::Target;
    backend.Publish(Target::Captain,0,0,CreateStaticHumanVisualMesh(backend,g_game.appearance));
    backend.Publish(Target::CaptainArm,0,0,CreateFirstPersonOriginalRenderMeshCpu(backend,PirateRender::FirstPersonViewmodelMeshKindCpu::CaptainArm,MakeFirstPersonCaptainArmMesh(g_game.appearance)));
    backend.PublishHuman(Target::CaptainCubeRig,CreateHumanVisualMeshes(backend,g_game.appearance, &g_captainRigidBodyGeometryCpu));
}
template<class Backend>
void RebuildSharedSceneAssetsPart2(Backend& backend)
{
    using Target=PirateSharedScenePart2Original85evCpu::Target;
    if (PirateTownContent::Enabled()) {
    auto tableSource = MakeSceneShopInteriorPropSourceCpu(
        PirateRender::ShopInteriorPropKindCpu::TavernTable);
    auto tableUpload = PirateRender::RetainShopInteriorFreshUploadCpu(
        PirateRender::ShopInteriorPropKindCpu::TavernTable, -1, std::move(tableSource));
    backend.Publish(Target::TavernTable,0,0,backend.CreateFreshRenderMesh(std::move(tableUpload)));
    auto stageSource = MakeSceneShopInteriorPropSourceCpu(
        PirateRender::ShopInteriorPropKindCpu::MusicStage);
    auto stageUpload = PirateRender::RetainShopInteriorFreshUploadCpu(
        PirateRender::ShopInteriorPropKindCpu::MusicStage, -1, std::move(stageSource));
    backend.Publish(Target::MusicStage,0,0,backend.CreateFreshRenderMesh(std::move(stageUpload)));
    } else {
        backend.Publish(Target::TavernTable,0,0,typename Backend::Result{});
        backend.Publish(Target::MusicStage,0,0,typename Backend::Result{});
    }
    backend.Publish(Target::FirearmShot,0,0,CreateFootShotRenderMeshCpu(backend,PirateRender::WorldFootShotMeshCpu::Firearm,MakeFirearmShotMesh()));
    backend.Publish(Target::PlayerShot,0,0,CreateFootShotEditorRenderMeshCpu(backend,PirateRender::WorldFootShotMeshCpu::PlayerArrow,MakeProjectileMesh(Color(0.05f, 0.045f, 0.04f))));
    backend.Publish(Target::EnemyShot,0,0,CreateFootShotEditorRenderMeshCpu(backend,PirateRender::WorldFootShotMeshCpu::EnemyArrow,MakeProjectileMesh(Color(0.82f, 0.12f, 0.06f))));
    backend.Publish(Target::HitEffect,0,0,PirateSharedWeatherOriginal85etCpu::CreateEditorAwareRenderMesh(backend,EditorTarget::HitSpark, MakeProjectileMesh(Color(1.0f, 0.74f, 0.18f))));
    backend.Publish(Target::ShipFoam,0,0,backend.CreateRenderMesh(MakeShipFoamMesh()));
    backend.Publish(Target::ShipRipple,0,0,backend.CreateRenderMesh(MakeShipRippleMesh()));
    backend.Publish(Target::ShipSpraySheet,0,0,CreateLegacyShipWaterRenderMeshCpu(backend,PirateRender::LegacyShipWaterMeshCpu::Sheet,MakeShipSpraySheetMesh()));
    for (int variant = 0; variant < 3; ++variant)
        backend.Publish(Target::ShipImpactWater,static_cast<std::size_t>(variant),0,CreateWorldShipBowWaterRenderMeshCpu(backend,
            static_cast<std::size_t>(variant),MakeShipImpactWaterMesh(variant)));
    backend.Publish(Target::ShipImpactStream,0,0,CreateSurfaceWaterImpactStreamRenderMeshCpu(backend,MakeShipImpactWaterMesh(3)));
    backend.Publish(Target::ShipSprayStream,0,0,CreateLegacyShipWaterRenderMeshCpu(backend,PirateRender::LegacyShipWaterMeshCpu::Stream,MakeShipSprayStreamMesh()));
    backend.Publish(Target::ShipSprayDroplet,0,0,CreateLegacyShipWaterRenderMeshCpu(backend,PirateRender::LegacyShipWaterMeshCpu::Droplet,MakeShipSprayDropletMesh()));
    backend.Publish(Target::ShipSprayMist,0,0,CreateLegacyShipWaterRenderMeshCpu(backend,PirateRender::LegacyShipWaterMeshCpu::Mist,MakeShipSprayMistMesh()));
    const CpuMesh emptySideRibbon = MakeEmptyShipSideRibbonMesh();
    backend.Publish(Target::ShipSideRibbon,0,0,backend.CreateDynamicRenderMesh(emptySideRibbon));
    backend.Publish(Target::ShipSideRibbon,1,0,backend.CreateDynamicRenderMesh(emptySideRibbon));
    const CpuMesh emptyWeaponTrail = MakeEmptyWeaponTrailMesh();
    for (size_t trailIndex = 0; trailIndex < g_weaponTrailMeshes.size(); ++trailIndex)
    {
        backend.Publish(Target::WeaponTrail,trailIndex,0,backend.CreateDynamicRenderMesh(emptyWeaponTrail));
    }
    backend.Publish(Target::DeckFire,0,0,PirateSharedWeatherOriginal85etCpu::CreateEditorAwareRenderMesh(backend,EditorTarget::Fire, MakeDeckFireMesh()));
    backend.Publish(Target::DeckSmoke,0,0,PirateSharedWeatherOriginal85etCpu::CreateEditorAwareRenderMesh(backend,EditorTarget::Smoke, MakeDeckSmokeMesh()));
    backend.Publish(Target::MerchantCharacter,0,0,backend.CreateRenderMesh(MakeWorldIslandPreviewMeshCpu(
        PirateRender::WorldIslandPreviewMeshKindCpu::Merchant)));
    const CharacterAppearance merchantAppearance{3, 2, 4, 2};
    backend.PublishHuman(Target::MerchantCubeRig,CreateHumanVisualMeshes(backend,merchantAppearance, &g_merchantSceneHumanGeometryCpu));
    BuildCaptainVisual(backend);
    constexpr CharacterAppearance enemyCubeRigAppearance{1, 1, 1, 0};
    backend.PublishHuman(Target::EnemyCubeRig,CreateHumanVisualMeshes(backend,enemyCubeRigAppearance, &g_enemyFootActorBodyGeometryCpu));
    for (size_t monster = 0; monster < g_monsterCubeRigMeshes.size(); ++monster)
    {
        const FootUnitKind kind = static_cast<FootUnitKind>(
            static_cast<int>(FootUnitKind::DrownedDeckhand) + static_cast<int>(monster));
        auto original = std::make_shared<PirateRender::SceneHumanVisualGeometryCpu>();
        for (size_t part = 0; part < g_monsterCubeRigMeshes[monster].size(); ++part)
        {
            auto prepared = PirateRender::PrepareRenderMeshCpu(
                MakeMonsterCubeRigPartMesh(kind, static_cast<int>(part)));
            original->parts[part] = PirateRender::CaptureSceneHumanPartGeometryCpu(prepared);
            backend.Publish(Target::MonsterCubeRig,monster,part,backend.CreateRenderMesh(std::move(prepared.mesh)));
        }
        g_monsterFootActorBodyGeometryCpu[monster] = std::move(original);
        backend.Publish(Target::MonsterPreview,monster,0,backend.CreateRenderMesh(MakeStaticMonsterCubeRigMesh(kind)));
    }
    backend.Publish(Target::EnemyCrew,0,0,backend.CreateRenderMesh(MakeWorldIslandPreviewMeshCpu(
        PirateRender::WorldIslandPreviewMeshKindCpu::EnemyCrew)));
    backend.Publish(Target::Troll,0,0,CreateFootActorPrimitiveRenderMeshCpu(backend,PirateRender::WorldFootActorPrimitiveKindCpu::TrollBody,
        MakeTrollCoreMesh(Color(0.42f, 0.33f, 0.22f))));
    backend.Publish(Target::TrollArm,0,0,CreateFootActorPrimitiveRenderMeshCpu(backend,PirateRender::WorldFootActorPrimitiveKindCpu::TrollArm,
        MakeBoxMesh({0.125f, 0.31f, 0.092f}, Color(0.42f, 0.33f, 0.22f))));
    backend.Publish(Target::TrollLeg,0,0,CreateFootActorPrimitiveRenderMeshCpu(backend,PirateRender::WorldFootActorPrimitiveKindCpu::TrollLeg,
        MakeBoxMesh({0.105f, 0.28f, 0.100f}, Color(0.22f, 0.17f, 0.12f))));
    backend.Publish(Target::TrollBerserkEye,0,0,CreateFootActorCueRenderMeshCpu(backend,PirateRender::WorldFootActorCueKindCpu::BerserkEye,MakeBoxMesh({0.16f, 0.045f, 0.035f}, Color(1.0f, 0.04f, 0.02f))));
    backend.Publish(Target::TrollShockwave,0,0,CreateFootActorCueRenderMeshCpu(backend,PirateRender::WorldFootActorCueKindCpu::TrollShockwave,MakeTrollShockwaveMesh()));
    backend.Publish(Target::TrollSweepTrail,0,0,CreateCombatProjectileOriginalRenderMeshCpu(backend,PirateRender::CombatProjectileMeshCpu::TrollTrail,MakeTrollSweepTrailMesh()));
    auto anchorBladeSource = PirateRender::PrepareRenderMeshCpu(MakeAnchorBladeMesh());
    g_anchorBladeGeometryCpu = PirateRender::CaptureSceneHumanPartGeometryCpu<1024u * 1024u>(anchorBladeSource);
    backend.Publish(Target::AnchorBlade,0,0,backend.CreateRenderMesh(std::move(anchorBladeSource.mesh)));
    backend.Publish(Target::MonsterSpell,0,0,CreateCombatProjectileOriginalRenderMeshCpu(backend,PirateRender::CombatProjectileMeshCpu::MonsterSpell,MakeMonsterSpellMesh()));
    backend.Publish(Target::MonsterTidePool,0,0,CreateCombatProjectileOriginalRenderMeshCpu(backend,PirateRender::CombatProjectileMeshCpu::MonsterPool,MakeMonsterTidePoolMesh()));
    backend.Publish(Target::FirstPersonHeavyTrail,0,0,CreateWorldHitEffectRenderMeshCpu(backend,PirateRender::WorldHitEffectMeshCpu::FirstPersonHeavyTrail,MakeFirstPersonHeavyTrailMesh()));
    backend.Publish(Target::FirstPersonThrustTrail,0,0,CreateFirstPersonOriginalRenderMeshCpu(backend,PirateRender::FirstPersonViewmodelMeshKindCpu::ThrustTrail,MakeFirstPersonThrustTrailMesh()));
    backend.Publish(Target::FirstPersonGuardFlash,0,0,CreateFirstPersonOriginalRenderMeshCpu(backend,PirateRender::FirstPersonViewmodelMeshKindCpu::GuardFlash,MakeFirstPersonGuardFlashMesh()));
    backend.Publish(Target::TrainingDummy,0,0,backend.CreateRenderMesh(MakeBoxMesh({0.34f, 0.96f, 0.34f}, Color(0.46f, 0.28f, 0.12f))));
}
}
// Character meshes can also be replaced by the wardrobe and recruit editors.
// Keep a weak receipt so a changed slot can be rebuilt without retaining its old buffers.
struct SharedVoyageActorVisual
{
    CharacterAppearance appearance{};
    std::weak_ptr<const RenderMesh::OriginalBufferPair> buffers;

    bool Matches(const RenderMesh& mesh, const CharacterAppearance& next) const
    {
        return mesh.originalBufferPair && buffers.lock()==mesh.originalBufferPair &&
            appearance.hat==next.hat && appearance.beard==next.beard &&
            appearance.shirt==next.shirt && appearance.pants==next.pants;
    }
    void Record(const RenderMesh& mesh, const CharacterAppearance& current)
    {
        appearance=current;
        buffers=mesh.originalBufferPair;
    }
};
SharedVoyageActorVisual g_sharedCaptainVisual;
std::array<SharedVoyageActorVisual,std::tuple_size_v<decltype(g_crewCharacterMeshes)>> g_sharedCrewVisuals;
std::array<SharedVoyageActorVisual,std::tuple_size_v<decltype(g_recruitCharacterMeshes)>> g_sharedRecruitVisuals;

void RebuildSharedSceneAssetsPart2()
{
    OriginalSharedPart2Dx11Backend85evCpu backend;
    PirateSharedScenePart2Original85evCpu::RebuildSharedSceneAssetsPart2(backend);
    g_sharedCaptainVisual.Record(g_captainMesh,g_game.appearance);
}

struct OriginalWeatherSkySourceStorageCpu
{
    std::array<PirateRender::PreparedRenderMeshCpu<CpuMesh>,PirateRender::kWeatherSkyMeshCountCpu> prepared;
    std::shared_ptr<PirateRender::WeatherSkyGeometrySourcesCpu> geometry=
        std::make_shared<PirateRender::WeatherSkyGeometrySourcesCpu>();
};
OriginalWeatherSkySourceStorageCpu& OriginalWeatherSkySourceStorage()
{
    static OriginalWeatherSkySourceStorageCpu retained;return retained;
}
const PirateRender::PreparedRenderMeshCpu<CpuMesh>& OriginalWeatherSkyPreparedCpu(std::size_t slot)
{
    // One original builder at its original DX11 asset step. Native requests
    // all sky/lightning products only at its own source preparation; no DX11 load work moves
    // from Part4 into Part3. Retained vectors never change after preparation.
    auto& retained=OriginalWeatherSkySourceStorage();
    if(slot>=PirateRender::kWeatherSkyMeshCountCpu)throw std::runtime_error("Unknown original sky mesh.");
    if(!retained.geometry->meshes[slot]) {
        CpuMesh mesh;
        switch(slot) {
        case 0:mesh=MakeWeatherStarMesh();break;case 1:mesh=MakeSunMesh();break;
        case 2:mesh=MakeSunGlowMesh();break;case 3:mesh=MakeSunHaloMesh();break;
        case 4:mesh=MakeSunAtmosphereHaloMesh();break;case 5:mesh=MakeSunGlareMesh();break;
        case 14:mesh=MakeMoonGlowMesh();break;case 15:mesh=MakeMoonHaloMesh();break;
        case 28:mesh=MakeShipRippleMesh();break;case 29:mesh=MakeCombatImpactCoreMesh();break;
        default:
            if(slot>=6 && slot<14)mesh=MakeMoonPhaseMesh(float(slot-6)/8.0f);
            else if(slot>=16 && slot<20)mesh=MakeWeatherLightningBoltMesh(int(slot-16));
            else if(slot>=20 && slot<24)mesh=MakeWeatherLightningBoltMesh(int(slot-20),WeatherLightningMeshLayer::Glow);
            else if(slot>=24 && slot<28)mesh=MakeWeatherLightningBoltMesh(int(slot-24),WeatherLightningMeshLayer::Leader);
            else throw std::runtime_error("Unknown complete original weather mesh builder.");
            break;
        }
        retained.prepared[slot]=PirateRender::PrepareRenderMeshCpu(std::move(mesh));
        if(retained.prepared[slot].fallbackTriangleAdded)
            throw std::runtime_error("Original sky builder unexpectedly needs a fallback.");
        auto geometry=PirateRender::CaptureSceneHumanPartGeometryCpu(retained.prepared[slot]);
        for(const auto& vertex:geometry->vertices)
            if(vertex.flags.x!=0 || vertex.flags.y!=0)
                throw std::runtime_error("Original sky vertex effect flags changed.");
        retained.geometry->meshes[slot]=std::move(geometry);
    }
    return retained.prepared[slot];
}
std::shared_ptr<const PirateRender::WeatherSkyGeometrySourcesCpu> CaptureOriginalWeatherSkyGeometryCpu()
{
    for(std::size_t slot=0;slot<PirateRender::kWeatherSkyMeshCountCpu;++slot)
        OriginalWeatherSkyPreparedCpu(slot);
    return OriginalWeatherSkySourceStorage().geometry; // All original sky/lightning products; immutable thereafter.
}

#include "rendering/scene/pirate_shared_scene_part34_original85ex_cpu.h"
void RebuildSharedSceneAssetsPart3()
{
    PirateSharedScenePart34Original85exCpu::DefaultDx11Backend backend;
    PirateSharedScenePart34Original85exCpu::RebuildSharedSceneAssetsPart3(backend);
    for (size_t i=0;i<g_crewCharacterMeshes.size();++i)
    {
        g_sharedCrewVisuals[i].Record(g_crewCharacterMeshes[i],g_game.crewMembers[i].appearance);
        g_sharedRecruitVisuals[i].Record(g_recruitCharacterMeshes[i],CrewAppearanceFromSeed(static_cast<int>(i)*19+7));
    }
}

void RefreshSharedCaptainVisual()
{
    if (g_sharedCaptainVisual.Matches(g_captainMesh,g_game.appearance)) return;
    OriginalSharedPart2Dx11Backend85evCpu backend;
    PirateSharedScenePart2Original85evCpu::BuildCaptainVisual(backend);
    g_sharedCaptainVisual.Record(g_captainMesh,g_game.appearance);
}

void RefreshSharedCrewMember(PirateSharedScenePart34Original85exCpu::DefaultDx11Backend& backend, size_t i)
{
    const auto& appearance=g_game.crewMembers[i].appearance;
    if (g_sharedCrewVisuals[i].Matches(g_crewCharacterMeshes[i],appearance)) return;
    PirateSharedScenePart34Original85exCpu::BuildCrewVisual(backend,i,appearance);
    g_sharedCrewVisuals[i].Record(g_crewCharacterMeshes[i],appearance);
}

void RefreshSharedCrewVisuals()
{
    PirateSharedScenePart34Original85exCpu::DefaultDx11Backend backend;
    for (size_t i=0;i<g_crewCharacterMeshes.size();++i)
    {
        RefreshSharedCrewMember(backend,i);
        const auto recruit=CrewAppearanceFromSeed(static_cast<int>(i)*19+7);
        if (!g_sharedRecruitVisuals[i].Matches(g_recruitCharacterMeshes[i],recruit))
        {
            PirateSharedScenePart34Original85exCpu::BuildRecruitVisual(backend,i,recruit);
            g_sharedRecruitVisuals[i].Record(g_recruitCharacterMeshes[i],recruit);
        }
    }
    backend.NormalizeSailRuntimeState();
}

bool g_sharedSceneBuiltWithTown=false;
void RebuildSharedSceneAssetsPart4()
{
    PirateSharedScenePart34Original85exCpu::DefaultDx11Backend backend;
    PirateSharedScenePart34Original85exCpu::RebuildSharedSceneAssetsPart4(backend);
    g_sharedSceneBuiltWithTown=PirateTownContent::Enabled();
}

void RebuildSharedSceneAssets()
{
    RebuildSharedSceneAssetsPart1();
    RebuildSharedSceneAssetsPart2();
    RebuildSharedSceneAssetsPart3();
    RebuildSharedSceneAssetsPart4();
}

bool SharedSceneAssetsAvailable()
{
    if (!g_sharedSceneAssetsReady || g_sharedSceneAssetsHullClass!=g_game.ship.hullClass ||
        !g_hudDarkMesh.vertexBuffer) return false;
    ComPtr<ID3D11Device> owner;
    g_hudDarkMesh.vertexBuffer->GetDevice(owner.GetAddressOf());
    return owner.Get()==g_renderer.device.Get();
}

bool SharedVoyageAssetsReusable()
{
    return !g_sharedSceneBuiltWithTown && !PirateTownContent::Enabled() && SharedSceneAssetsAvailable();
}

void EnsureSharedSceneAssets()
{
    if (!SharedSceneAssetsAvailable())
    {
        RebuildSharedSceneAssets();
    }

}

void BuildShipSceneObjects()
{
    {
        LoadShipAsset();
        PirateRender::EmitFixedShipBaseOriginalObjectsCpu45(g_shipAsset.meshes,kFixedShipAssetScale,
            [](const RenderMesh& mesh) {
                return PirateRender::FixedShipOriginalMeshFactsCpu45{bool(mesh.authoredSurface),
                    mesh.authoredSurface && mesh.authoredSurface->thinGlass,
                    mesh.authoredSurface ? std::string_view(mesh.authoredSurface->sourceName) : std::string_view{}};
            },[](std::size_t,const RenderMesh& mesh,const PirateRender::OriginalObjectMaterializationCpu41& full) {
                Object object;object.mesh=mesh;
                g_shipDeckObjects.push_back(PirateRender::MaterializeOriginalObjectCpu41(std::move(object),full));
            });
        return;
    }
}

struct WorldIslandTownPathPatchCpu
{
    enum class Kind : std::uint8_t { MainRoad, SideRoad, Plaza };
    Kind kind = Kind::MainRoad;
    XMFLOAT3 position{};
    XMFLOAT3 color{};
    float halfX = 0.0f;
    float halfZ = 0.0f;
    float yaw = 0.0f;
};

// Stage-4 Town path order, mesh dimensions/color and terrain-ground placement
// are common CPU facts. Each backend only materializes its own mesh resource.
template<class Emit>
void EmitWorldIslandTownPathPatchesCpu(const Island& island,
    const IslandTownLayout& layout, Emit&& emit)
{
    using Patch = WorldIslandTownPathPatchCpu;
    const XMFLOAT3 pathColor = Color(0.62f, 0.48f, 0.24f);
    const XMFLOAT3 plazaColor = Color(0.54f, 0.42f, 0.22f);
    const auto add = [&](Patch::Kind kind, const XMFLOAT3& localCenter,
        float halfX, float halfZ, float yaw, const XMFLOAT3& color, int layer)
    {
        if (!std::isfinite(localCenter.x) || !std::isfinite(localCenter.z) ||
            !std::isfinite(halfX) || halfX <= 0.0f ||
            !std::isfinite(halfZ) || halfZ <= 0.0f ||
            !std::isfinite(yaw))
            throw std::runtime_error("World island Town path layout is invalid.");
        Patch patch{};
        patch.kind = kind;
        patch.position = {island.position.x + localCenter.x, 0.0f,
            island.position.z + localCenter.z};
        patch.position.y = TownPathPatchLocalGroundY(island, localCenter,
            halfX, halfZ, yaw) + kTownPathPatchGroundLift +
            TownPathPatchLayerLift(layer);
        patch.color = color;
        patch.halfX = halfX;
        patch.halfZ = halfZ;
        patch.yaw = yaw;
        emit(patch);
    };
    const float mainDx = layout.roadB.x - layout.roadA.x;
    const float mainDz = layout.roadB.z - layout.roadA.z;
    const float mainLength = std::sqrt(mainDx * mainDx + mainDz * mainDz);
    const float mainYaw = std::atan2(mainDx, mainDz);
    add(Patch::Kind::MainRoad,
        {(layout.roadA.x + layout.roadB.x) * 0.5f, 0.0f,
            (layout.roadA.z + layout.roadB.z) * 0.5f},
        layout.roadHalfWidth, mainLength * 0.5f, mainYaw, pathColor, 0);

    const float sideDx = layout.sideRoadB.x - layout.sideRoadA.x;
    const float sideDz = layout.sideRoadB.z - layout.sideRoadA.z;
    const float sideLength = std::sqrt(sideDx * sideDx + sideDz * sideDz);
    const float sideYaw = std::atan2(sideDx, sideDz);
    add(Patch::Kind::SideRoad,
        {(layout.sideRoadA.x + layout.sideRoadB.x) * 0.5f, 0.0f,
            (layout.sideRoadA.z + layout.sideRoadB.z) * 0.5f},
        layout.sideRoadHalfWidth, sideLength * 0.5f, sideYaw, pathColor, 1);
    add(Patch::Kind::Plaza, layout.plazaCenter, layout.plazaHalf.x,
        layout.plazaHalf.y, 0.0f, plazaColor, 2);
}

struct WorldIslandPalmPlacementCpu
{
    XMFLOAT3 position{};
    XMFLOAT3 rotation{};
    XMFLOAT3 scale{};
    float foliageWindPhase = 0.0f;
};

// One device-free stage-5 producer for the DX11 Object list.
// The seed reference deliberately leaves the RNG at stage 6's exact
// starting state; changing the traversal order would also move later shops,
// wreck dressing and preview objects.
template<class Emit>
void EmitWorldIslandPalmPlacementsCpu(const Island& island,
    std::uint32_t& islandSeed, float palmMeshLocalMinY,
    int maximumPalmCount, Emit&& emit)
{
    const IslandEcosystemProfile ecosystem =
        IslandEcosystemProfileFor(island.ecosystem);
    const int basePalmCount = island.kind == IslandKind::Town
        ? static_cast<int>(std::round((island.sizeKind == IslandSizeKind::Large
            ? 10 + static_cast<int>(island.radius * 0.13f)
            : (island.sizeKind == IslandSizeKind::Medium
                ? 7 + static_cast<int>(island.radius * 0.09f)
                : 4 + static_cast<int>(island.radius * 0.05f))) *
            TownEditorTreeScale()))
        : static_cast<int>(std::round((island.sizeKind == IslandSizeKind::Small
            ? 3 + static_cast<int>(island.radius * 0.10f)
            : (island.sizeKind == IslandSizeKind::Large
                ? 18 + static_cast<int>(island.radius * 0.34f)
                : 10 + static_cast<int>(island.radius * 0.22f))) *
            WildEditorTreeScale()));
    const int palmCount = IsBirthModelShowcaseIsland(island)
        ? 0
        : std::max(ecosystem.palmDensity > 0.05f ? 1 : 0,
            static_cast<int>(std::round(
                static_cast<float>(basePalmCount) * ecosystem.palmDensity)));
    if (palmCount < 0 || palmCount > maximumPalmCount)
        throw std::runtime_error("World island stage-5 palm count exceeds its bound.");
    const auto addPalmAtLocal = [&](float localX, float localZ, float scaleBias)
    {
        WorldIslandPalmPlacementCpu palm{};
        palm.rotation.y = RandomRange(islandSeed, 0.0f, XM_2PI);
        const float palmScaleBoost =
            (island.kind == IslandKind::Town ? 0.82f :
                (island.sizeKind == IslandSizeKind::Large ? 1.18f : 1.0f)) *
            ecosystem.palmScale;
        palm.scale = {
            RandomRange(islandSeed, 0.75f, 1.10f) * palmScaleBoost * scaleBias,
            RandomRange(islandSeed, 0.70f, 1.10f) * palmScaleBoost * scaleBias,
            RandomRange(islandSeed, 0.75f, 1.10f) * palmScaleBoost * scaleBias};
        palm.position = {island.position.x + localX, 0.0f,
            island.position.z + localZ};
        const float footprintRadius = 0.34f *
            std::max(std::abs(palm.scale.x), std::abs(palm.scale.z));
        const float groundY = SampleIslandGroundForTree(island,
            palm.position.x, palm.position.z, footprintRadius);
        palm.position.y = groundY -
            palmMeshLocalMinY * palm.scale.y - 0.035f;
        palm.foliageWindPhase = RandomRange(islandSeed, 0.0f, XM_2PI);
        emit(palm);
    };

    if (IsShipwreckSliceIsland(island))
    {
        const std::array<XMFLOAT3, 4> clusterCenters{{
            {-island.radius * 0.48f, 0.0f, -island.radius * 0.22f},
            {-island.radius * 0.42f, 0.0f, island.radius * 0.46f},
            {island.radius * 0.50f, 0.0f, island.radius * 0.20f},
            {island.radius * 0.42f, 0.0f, -island.radius * 0.34f},
        }};
        const std::array<int, 4> clusterCounts{{4, 5, 5, 3}};
        for (size_t clusterIndex = 0; clusterIndex < clusterCenters.size();
            ++clusterIndex)
        {
            const XMFLOAT3 center = clusterCenters[clusterIndex];
            const int clusterMemberCount = std::max(1,
                static_cast<int>(std::round(
                    static_cast<float>(clusterCounts[clusterIndex]) *
                    ecosystem.palmDensity)));
            for (int member = 0; member < clusterMemberCount; ++member)
            {
                const float angle = RandomRange(islandSeed, 0.0f, XM_2PI);
                const float distance = RandomRange(islandSeed, 1.8f, 6.8f);
                const float localX = center.x + std::cos(angle) * distance;
                const float localZ = center.z + std::sin(angle) * distance;
                if (ShipwreckVegetationKeepoutAtLocal(island, localX, localZ) > 0.14f ||
                    IslandTerrainWalkRadiusAtAngle(island,
                        std::atan2(localZ, localX)) <
                        std::sqrt(localX * localX + localZ * localZ) + 2.0f)
                    continue;
                addPalmAtLocal(localX, localZ,
                    RandomRange(islandSeed, 0.88f, 1.12f));
            }
        }
    }
    else
    {
        for (int attempt = 0, placed = 0;
            attempt < palmCount * 4 && placed < palmCount; ++attempt)
        {
            const float angle = RandomRange(islandSeed, 0.0f, XM_2PI);
            const float minPalmDistance = island.kind == IslandKind::Town
                ? island.radius * 0.46f
                : (island.sizeKind == IslandSizeKind::Small
                    ? island.radius * 0.18f : island.radius * 0.28f);
            const float maxPalmDistance = island.sizeKind == IslandSizeKind::Large
                ? island.radius * 0.88f : island.radius * 0.82f;
            const float distance = RandomRange(islandSeed,
                minPalmDistance, maxPalmDistance);
            const float localX = std::cos(angle) * distance;
            const float localZ = std::sin(angle) * distance;
            if (TownPathKeepoutAtLocal(island, localX, localZ) > 0.18f)
                continue;
            addPalmAtLocal(localX, localZ, 1.0f);
            ++placed;
        }
    }
}

struct WorldIslandStageSixStaticPlacementCpu
{
    enum class Kind : std::uint8_t
    {
        TownShop,
        CursedWreck,
        CursedBeachDebris,
        CursedCampSignal,
    };
    Kind kind = Kind::TownShop;
    ShopKind shopKind = ShopKind::General;
    XMFLOAT3 position{};
    float yaw = 0.0f;
    float scale = 1.0f;
};

// DX11 consumes these ordered stage-6 placements. Even a
// non-cursed ordinary camp advances the seed once before dynamic previews.
template<class Emit>
void EmitWorldIslandStageSixStaticPlacementsCpu(const Island& island,
    std::uint32_t& islandSeed, Emit&& emit)
{
    using Placement = WorldIslandStageSixStaticPlacementCpu;
    if (island.kind == IslandKind::Town)
    {
        for (int shopIndex = 0; shopIndex < island.shopCount; ++shopIndex)
        {
            const IslandTownShopPlacement shop =
                TownShopPlacement(island, shopIndex);
            Placement placement{};
            placement.kind = Placement::Kind::TownShop;
            placement.shopKind = island.shops[static_cast<size_t>(shopIndex)];
            placement.position = {island.position.x + shop.position.x,
                0.0f, island.position.z + shop.position.z};
            placement.position.y = IslandWorldHeightAt(island,
                placement.position.x, placement.position.z);
            placement.yaw = shop.yaw;
            placement.scale = shop.scale;
            emit(placement);
        }
        return;
    }
    if (IsShipwreckSliceIsland(island)) return;

    const XMFLOAT3 campLocal{
        RandomRange(islandSeed,
            -island.radius * 0.36f, island.radius * 0.36f),
        0.0f,
        island.radius * (island.sizeKind == IslandSizeKind::Large
            ? 0.24f : 0.34f)};
    if (island.prefabKind != IslandPrefabKind::CursedWreck) return;

    Placement wreck{};
    wreck.kind = Placement::Kind::CursedWreck;
    wreck.position = {island.position.x + campLocal.x, 0.0f,
        island.position.z + campLocal.z};
    wreck.position.y = IslandWorldHeightAt(island,
        wreck.position.x, wreck.position.z);
    wreck.yaw = kPi;
    wreck.scale = 1.05f * kIslandHumanScaleMetric;
    emit(wreck);

    Placement debris{};
    debris.kind = Placement::Kind::CursedBeachDebris;
    debris.position = {island.position.x - island.radius * 0.16f,
        0.0f, island.position.z + island.radius * 0.08f};
    debris.position.y = IslandWorldHeightAt(island,
        debris.position.x, debris.position.z);
    debris.yaw = -0.45f;
    debris.scale = 0.88f * kIslandHumanScaleMetric;
    emit(debris);

    Placement signal{};
    signal.kind = Placement::Kind::CursedCampSignal;
    signal.position = {island.position.x + island.radius * 0.12f,
        0.0f, island.position.z + island.radius * 0.20f};
    signal.position.y = IslandWorldHeightAt(island,
        signal.position.x, signal.position.z);
    signal.yaw = 0.30f;
    signal.scale = 0.92f * kIslandHumanScaleMetric;
    emit(signal);
}

struct WorldIslandResourcePreviewPlacementCpu
{
    int resourceIndex = -1;
    bool tradeGood = false;
    XMFLOAT3 position{};
    XMFLOAT3 rotation{};
    XMFLOAT3 scale{};
};

// Stage-6 resource previews are a build-time snapshot. A resource collected
// later is filtered by the live scene; an already-collected source consumes
// no rotation RNG, which also determines the following life-preview poses.
template<class Emit>
void EmitWorldIslandResourcePreviewPlacementsCpu(const Island& island,
    std::uint32_t& islandSeed, Emit&& emit)
{
    const int count = IsShipwreckSliceIsland(island)
        ? 0
        : std::clamp(island.resourceCount, 0,
            static_cast<int>(island.resources.size()));
    for (int resourceIndex = 0; resourceIndex < count; ++resourceIndex)
    {
        const IslandResourceNode& resource =
            island.resources[static_cast<size_t>(resourceIndex)];
        if (resource.collected) continue;
        WorldIslandResourcePreviewPlacementCpu placement{};
        placement.resourceIndex = resourceIndex;
        placement.tradeGood = resource.itemIndex >= 0 &&
            Item(resource.itemIndex).kind == ItemKind::TradeGood;
        placement.position = {island.position.x + resource.position.x,
            GroundY() + 0.08f,
            island.position.z + resource.position.z};
        placement.position.y = IslandWorldHeightAt(island,
            placement.position.x, placement.position.z) + 0.08f;
        placement.rotation = {0.0f,
            RandomRange(islandSeed, 0.0f, XM_2PI), 0.0f};
        const float scale = (placement.tradeGood ? 0.52f : 0.58f) *
            kIslandHumanScaleMetric;
        placement.scale = {scale, scale, scale};
        emit(placement);
    }
}

struct WorldIslandLifePreviewPlacementCpu
{
    using Kind = PirateRender::WorldIslandLifePreviewKindCpu;
    Kind kind = Kind::EnemyCrew;
    XMFLOAT3 position{};
    XMFLOAT3 rotation{};
    XMFLOAT3 scale{};
};

// Runs after the resource-preview prefix, with the same stage-6 seed. The
// chosen kind, placement and draw scale are device-free; DX11 still selects
// its uploaded mesh at materialization time.
template<class Emit>
void EmitWorldIslandLifePreviewPlacementsCpu(const Island& island,
    std::uint32_t& islandSeed, Emit&& emit)
{
    const int baseLifeCount = island.kind == IslandKind::Town
        ? std::min(3, std::max(1, island.shopCount))
        : (island.prefabKind == IslandPrefabKind::CursedWreck ? 6 :
            (island.prefabKind == IslandPrefabKind::WildlifeAtoll ? 5 :
                (island.prefabKind == IslandPrefabKind::TribeLagoon ? 4 :
                    3 + (island.boss ? 2 : 0))));
    const int lifeCount = IsShipwreckSliceIsland(island) ||
        IsBirthModelShowcaseIsland(island)
        ? 0
        : island.kind == IslandKind::Town
        ? baseLifeCount
        : std::max(1, static_cast<int>(std::round(
            static_cast<float>(baseLifeCount) * WildEditorLifeScale())));
    for (int i = 0; i < lifeCount; ++i)
    {
        const float angle = RandomRange(islandSeed, 0.0f, XM_2PI);
        const float distance = RandomRange(islandSeed, island.radius * 0.18f,
            island.radius * (island.sizeKind == IslandSizeKind::Large
                ? 0.70f : 0.58f));
        WorldIslandLifePreviewPlacementCpu placement{};
        float scale = 0.0f;
        if (island.kind == IslandKind::Town)
        {
            placement.kind = WorldIslandLifePreviewPlacementCpu::Kind::Merchant;
            scale = 0.40f;
        }
        else if (island.prefabKind == IslandPrefabKind::WildlifeAtoll)
        {
            if (island.tier >= 2 && i == 0)
            {
                placement.kind = WorldIslandLifePreviewPlacementCpu::Kind::TideMutant;
                scale = MonsterProfile(FootUnitKind::TideMutant).renderScale * 0.66f;
            }
            else if (i < 3)
            {
                placement.kind = WorldIslandLifePreviewPlacementCpu::Kind::TideTouchedIslander;
                scale = MonsterProfile(FootUnitKind::TideTouchedIslander).renderScale * 0.66f;
            }
            else
            {
                placement.kind = Random01(islandSeed) < 0.62f
                    ? WorldIslandLifePreviewPlacementCpu::Kind::Crab
                    : WorldIslandLifePreviewPlacementCpu::Kind::Seabird;
                scale = placement.kind == WorldIslandLifePreviewPlacementCpu::Kind::Crab
                    ? 0.72f : 0.68f;
            }
        }
        else if (island.prefabKind == IslandPrefabKind::CursedWreck)
        {
            FootUnitKind kind = i % 3 == 1
                ? FootUnitKind::BilgeCrawler : FootUnitKind::DrownedDeckhand;
            if (island.tier >= 3 && i == lifeCount - 1)
                kind = FootUnitKind::SeaWitch;
            if ((island.tier >= 4 || island.boss) && i == 0)
                kind = FootUnitKind::AnchorOgre;
            switch (kind)
            {
            case FootUnitKind::BilgeCrawler:
                placement.kind = WorldIslandLifePreviewPlacementCpu::Kind::BilgeCrawler;
                break;
            case FootUnitKind::DrownedDeckhand:
                placement.kind = WorldIslandLifePreviewPlacementCpu::Kind::DrownedDeckhand;
                break;
            case FootUnitKind::SeaWitch:
                placement.kind = WorldIslandLifePreviewPlacementCpu::Kind::SeaWitch;
                break;
            case FootUnitKind::AnchorOgre:
                placement.kind = WorldIslandLifePreviewPlacementCpu::Kind::AnchorOgre;
                break;
            default:
                throw std::logic_error("Invalid cursed island preview kind.");
            }
            scale = MonsterProfile(kind).renderScale * 0.66f;
        }
        else if (island.prefabKind == IslandPrefabKind::TribeLagoon)
        {
            placement.kind = WorldIslandLifePreviewPlacementCpu::Kind::Primitive;
            scale = 0.42f;
        }
        else
        {
            placement.kind = WorldIslandLifePreviewPlacementCpu::Kind::EnemyCrew;
            scale = island.prefabKind == IslandPrefabKind::BossFort
                ? 0.50f : 0.43f;
        }
        placement.scale = {scale, scale, scale};
        placement.position = {island.position.x + std::cos(angle) * distance,
            GroundY(), island.position.z + std::sin(angle) * distance};
        placement.position.y = IslandWorldHeightAt(island,
            placement.position.x, placement.position.z);
        placement.rotation = {0.0f,
            RandomRange(islandSeed, 0.0f, XM_2PI), 0.0f};
        emit(placement);
    }
}

#include "gameplay/prologue/cast.h"
#include "gameplay/prologue/action_playback.h"
namespace GullhookArt {
    inline void CaptainSteps(CubeRigPose&,bool,bool);
    template<class Travel> inline void EnemySteps(CubeRigPose&,Id,const Travel&,float,bool,bool);
}
#include "gameplay/scenes/pirate_gullhook_landmarks.h"

bool BuildWorldIslandAssetStage(
    size_t islandIndex,
    WorldIslandInstance& instance,
    bool asyncCpuGeneration = false)
{
    if (islandIndex >= g_game.islands.size() || instance.assetsBuilt)
    {
        return false;
    }
        const Island& island = g_game.islands[islandIndex];
        const auto originalShorelineSource = PirateRender::SelectWorldIslandOriginalShorelineSourceCpu(
            IsRebuiltGoldenwake(island));
        if (originalShorelineSource == PirateRender::WorldIslandOriginalShorelineSourceCpu::EmptyGoldenwakeAuthored)
        {
            if (IslandOmittedForOceanInspection(island)) return false;
            BuildGoldenwakeWorldAssets(island,instance);
            ++instance.assetLifecycleEpoch;
            return true;
        }
        if (instance.assetBuildStage == 0)
        {
            instance.assetBuildSeed = island.seed ^ 0xA11CEu;
        }
        uint32_t& islandSeed = instance.assetBuildSeed;
        const float islandBoundsRadius = PirateGullhook::IsCove(island) ? 132.f : IsFormalExplorationIsland(island) ? std::hypot(island.radius*1.32f,18.f) : island.radius + 18.0f;
        instance.boundsCenter = {island.position.x, island.position.y + 2.5f, island.position.z};
        instance.boundsRadius = std::max(1.0f, islandBoundsRadius);

        if (instance.assetBuildStage == 0)
        {
            if (asyncCpuGeneration)
            {
                if (!instance.pendingTerrainJob.valid())
                {
                    const Island islandSnapshot = island;
                    instance.pendingTerrainJob = std::async(
                        std::launch::async,
                        [islandSnapshot]() { return MakeIslandMesh(islandSnapshot); });
                    return false;
                }
                if (instance.pendingTerrainJob.wait_for(std::chrono::seconds(0)) !=
                    std::future_status::ready)
                {
                    return false;
                }
                instance.pendingTerrainCpu = instance.pendingTerrainJob.get();
            }
            else
            {
                instance.pendingTerrainCpu = MakeIslandMesh(island);
            }
            instance.assetBuildStage = 1;
            return true;
        }

        if (instance.assetBuildStage == 1)
        {
            Object islandObject;
            islandObject.mesh = CreateRenderMesh(std::move(instance.pendingTerrainCpu));
            instance.pendingTerrainCpu = CpuMesh{};
            const int showcaseIndex = BirthModelShowcaseIslandIndex(island);
            const bool hasExternalBody = showcaseIndex >= 0 &&
                g_externalIslandBodyMeshes[static_cast<size_t>(showcaseIndex) % g_externalIslandBodyMeshes.size()].vertexBuffer;
            const auto original = PirateRender::BuildWorldIslandTerrainOriginalCpu(
                {island.position.x, island.position.y, island.position.z},
                {islandObject.mesh.localBoundsCenter,
                    islandObject.mesh.localBoundsMinY,
                    islandObject.mesh.localBoundsMaxY,
                    islandObject.mesh.localBoundsRadius},
                islandObject.mesh.vertexCount, islandObject.mesh.indexCount,
                hasExternalBody);
            PirateRender::ApplyWorldIslandTerrainObjectOriginalCpu62(islandObject,original);
            instance.objects.push_back(islandObject);
            if (hasExternalBody)
            {
                Object externalBody;
                externalBody.mesh = g_externalIslandBodyMeshes[
                    static_cast<size_t>(showcaseIndex) % g_externalIslandBodyMeshes.size()];
                externalBody.position = island.position;
                externalBody.rotation = {0.0f, static_cast<float>(showcaseIndex) * 0.74f, 0.0f};
                const float bodyScale = island.radius * 0.92f;
                externalBody.scale = {bodyScale, bodyScale, bodyScale};
                externalBody.excludeFromWaterReflection = true;
                externalBody.distantAtmosphereClass = 0.48f;
                instance.objects.push_back(externalBody);
            }
            instance.assetBuildStage = 2;
            return true;
        }

        if (instance.assetBuildStage == 2)
        {
            if (asyncCpuGeneration)
            {
                if (!instance.pendingShorelineJob.valid())
                {
                    const Island islandSnapshot = island;
                    instance.pendingShorelineJob = std::async(
                        std::launch::async,
                        [islandSnapshot]() { return MakeIslandShorelineMesh(islandSnapshot); });
                    return false;
                }
                if (instance.pendingShorelineJob.wait_for(std::chrono::seconds(0)) !=
                    std::future_status::ready)
                {
                    return false;
                }
                instance.pendingShorelineCpu = instance.pendingShorelineJob.get();
            }
            else
            {
                instance.pendingShorelineCpu = MakeIslandShorelineMesh(island);
            }
            instance.assetBuildStage = 3;
            return true;
        }

        if (instance.assetBuildStage == 3)
        {
            instance.shorelineObject.mesh = CreateRenderMesh(std::move(instance.pendingShorelineCpu));
            instance.pendingShorelineCpu = CpuMesh{};
            instance.shorelineObject.position = island.position;
            instance.shorelineObject.scale = {1.0f, 1.0f, 1.0f};
            instance.shorelineObject.shorelineCoastProfile = IslandCoastProfile(island);
            instance.shorelineObject.shorelineCoastSeedA = static_cast<float>(island.seed & 255u) * 0.013f;
            instance.shorelineObject.shorelineCoastSeedB = static_cast<float>((island.seed >> 8) & 255u) * 0.021f;
            instance.assetBuildStage = 4;
            return true;
        }

        if (instance.assetBuildStage == 4)
        {

        // Catalog props are reserved for future per-island authored placement.
        // Do not scatter the model pack into streamed gameplay islands.
        instance.generatedModuleCount = 0;
        instance.rejectedModuleSlotCount = 0;
        if(PirateGullhook::IsCove(island))
        {
            PirateGullhook::Build(island,instance);
            instance.assetsBuilt=true;
            instance.assetBuildStage=7;
            ++instance.assetLifecycleEpoch;
            return true;
        }
        if(IsFormalExplorationIsland(island))
        {
            BuildExplorationIslandContent(island,instance);
            instance.assetsBuilt=true;instance.assetBuildStage=7;
            ++instance.assetLifecycleEpoch;
            return true;
        }

        if (IsShipwreckSliceIsland(island))
        {
            static_assert(PirateRender::kWorldIslandShipwreckLandmarkScaleCpu ==
                1.55f * kIslandHumanScaleMetric);
            // The authored box recipe has no island/editor inputs. Reuse its
            // CPU vertices across world rebuilds; placement remains per island.
            static const CpuMesh landmarkCpu = MakeShipwreckLandmarkMesh();
            const XMFLOAT3 wreckLocal = ShipwreckWreckLocal(island);
            const float localX = wreckLocal.x;
            const float localZ = wreckLocal.z;
            const auto original =
                PirateRender::BuildWorldIslandShipwreckLandmarkOriginalCpu(
                    landmarkCpu,
                    {island.position.x + localX,
                        IslandLocalHeightAt(island, localX, localZ) - 0.10f,
                        island.position.z + localZ});
            const auto& bounds = original.localBounds;
            if (g_shipwreckLandmarkMesh.vertexCount != original.vertices.size() ||
                g_shipwreckLandmarkMesh.indexCount != original.indices.size() ||
                g_shipwreckLandmarkMesh.localBoundsCenter.x != bounds.center.x ||
                g_shipwreckLandmarkMesh.localBoundsCenter.y != bounds.center.y ||
                g_shipwreckLandmarkMesh.localBoundsCenter.z != bounds.center.z ||
                g_shipwreckLandmarkMesh.localBoundsRadius != bounds.radius)
                throw std::runtime_error(
                    "World-island shipwreck landmark differs from its uploaded DX11 mesh.");
            Object wreck;
            wreck.mesh = PirateRender::CopyOriginalRenderMeshProductCpu(g_shipwreckLandmarkMesh);
            PirateRender::ApplyWorldIslandShipwreckObjectOriginalCpu62(wreck,
                {original.position[0],original.position[1],original.position[2]});
            instance.objects.push_back(wreck);
        }

        if (island.kind == IslandKind::Town)
        {
            const IslandTownLayout layout = MakeTownLayout(island);
            EmitWorldIslandTownPathPatchesCpu(island, layout,
                [&](const WorldIslandTownPathPatchCpu& placement)
                {
                    Object patch;
                    patch.mesh = CreateRenderMesh(MakeTownPathPatchMesh(
                        placement.halfX, placement.halfZ, placement.color));
                    PirateRender::ApplyWorldIslandStaticPoseOriginalCpu62(patch,
                        placement.position,{0.0f,placement.yaw,0.0f},{1.0f,1.0f,1.0f});
                    instance.objects.push_back(patch);
                });

            if (island.gridX == kGoldenSliceHomePortGridX &&
                island.gridZ == kGoldenSliceHomePortGridZ)
            {
                Object marketDressing;
                marketDressing.mesh = PirateRender::CopyOriginalRenderMeshProductCpu(g_homePortMarketDressingMesh);
                PirateRender::ApplyWorldIslandStaticPoseOriginalCpu62(marketDressing,
                    PirateRender::BuildWorldIslandHomePortMarketPositionOriginalCpu(
                        island.position,layout.plazaCenter.x,layout.plazaCenter.z,
                        IslandLocalHeightAt(island,layout.plazaCenter.x,layout.plazaCenter.z)),
                    {0.0f,0.0f,0.0f},{1.0f,1.0f,1.0f});
                instance.objects.push_back(marketDressing);
            }
        }
            instance.assetBuildStage = 5;
            return true;
        }

        if (instance.assetBuildStage == 5)
        {
            EmitWorldIslandPalmPlacementsCpu(island, islandSeed,
                g_palmTrunkMesh.localBoundsMinY,
                std::numeric_limits<int>::max(),
                [&](const WorldIslandPalmPlacementCpu& placement)
                {
                    Object palm;
                    palm.mesh = PirateRender::CopyOriginalRenderMeshProductCpu(g_palmTrunkMesh);
                    PirateRender::ApplyWorldIslandPalmObjectOriginalCpu62(palm,placement);
                    instance.objects.push_back(palm);
                });
            instance.assetBuildStage = 6;
            return true;
        }

        if (instance.assetBuildStage == 6)
        {
            EmitWorldIslandStageSixStaticPlacementsCpu(island, islandSeed,
                [&](const WorldIslandStageSixStaticPlacementCpu& placement)
                {
                    Object object;
                    switch (placement.kind)
                    {
                    case WorldIslandStageSixStaticPlacementCpu::Kind::TownShop:
                        object.mesh = PirateRender::CopyOriginalRenderMeshProductCpu(SharedShopBuildingMesh(placement.shopKind));
                        break;
                    case WorldIslandStageSixStaticPlacementCpu::Kind::CursedWreck:
                        object.mesh = PirateRender::CopyOriginalRenderMeshProductCpu(g_shipwreckLandmarkMesh);
                        break;
                    case WorldIslandStageSixStaticPlacementCpu::Kind::CursedBeachDebris:
                        object.mesh = PirateRender::CopyOriginalRenderMeshProductCpu(g_shipwreckBeachDebrisMesh);
                        break;
                    case WorldIslandStageSixStaticPlacementCpu::Kind::CursedCampSignal:
                        object.mesh = PirateRender::CopyOriginalRenderMeshProductCpu(g_shipwreckCampSignalMesh);
                        break;
                    }
                    PirateRender::ApplyWorldIslandStaticPoseOriginalCpu62(object,
                        placement.position,{0.0f,placement.yaw,0.0f},
                        {placement.scale,placement.scale,placement.scale});
                    instance.objects.push_back(object);
                });

        EmitWorldIslandResourcePreviewPlacementsCpu(island, islandSeed,
            [&](const WorldIslandResourcePreviewPlacementCpu& placement)
            {
                Object resourceObject;
                resourceObject.mesh = placement.tradeGood
                    ? g_tradeGoodPickupMesh : g_foodPickupMesh;
                PirateRender::ApplyWorldIslandStaticPoseOriginalCpu62(resourceObject,
                    placement.position,placement.rotation,placement.scale);
                instance.previewObjects.push_back(resourceObject);
                instance.previewResourceIndices.push_back(
                    placement.resourceIndex);
            });

        EmitWorldIslandLifePreviewPlacementsCpu(island, islandSeed,
            [&](const WorldIslandLifePreviewPlacementCpu& placement)
            {
                using Kind = WorldIslandLifePreviewPlacementCpu::Kind;
                Object life;
                switch (placement.kind)
                {
                case Kind::Merchant: life.mesh = g_merchantCharacterMesh; break;
                case Kind::TideMutant:
                    life.mesh = g_monsterPreviewMeshes[MonsterVisualIndex(FootUnitKind::TideMutant)];
                    break;
                case Kind::TideTouchedIslander:
                    life.mesh = g_monsterPreviewMeshes[MonsterVisualIndex(FootUnitKind::TideTouchedIslander)];
                    break;
                case Kind::Crab: life.mesh = g_crabMesh; break;
                case Kind::Seabird: life.mesh = g_seabirdMesh; break;
                case Kind::BilgeCrawler:
                    life.mesh = g_monsterPreviewMeshes[MonsterVisualIndex(FootUnitKind::BilgeCrawler)];
                    break;
                case Kind::DrownedDeckhand:
                    life.mesh = g_monsterPreviewMeshes[MonsterVisualIndex(FootUnitKind::DrownedDeckhand)];
                    break;
                case Kind::SeaWitch:
                    life.mesh = g_monsterPreviewMeshes[MonsterVisualIndex(FootUnitKind::SeaWitch)];
                    break;
                case Kind::AnchorOgre:
                    life.mesh = g_monsterPreviewMeshes[MonsterVisualIndex(FootUnitKind::AnchorOgre)];
                    break;
                case Kind::Primitive: life.mesh = g_primitiveMesh; break;
                case Kind::EnemyCrew: life.mesh = g_enemyCrewMesh; break;
                }
                PirateRender::ApplyWorldIslandStaticPoseOriginalCpu62(life,
                    placement.position,placement.rotation,placement.scale);
                // Preserve DX11's existing fallback when animal uploads are
                // absent or alias the same vertex buffer. The native source
                // retains the intended kind and requires its own mesh proof.
                if (PirateRender::WorldIslandLifePreviewUsesAnimalBufferScaleCpu(placement.kind))
                {
                    PirateRender::ApplyWorldIslandLifePreviewAnimalScaleCpu(life,placement.kind,
                        life.mesh.vertexBuffer.Get()==g_crabMesh.vertexBuffer.Get());
                }
                FootUnitKind targetKind{};
                bool hostile = true;
                switch (placement.kind)
                {
                case Kind::EnemyCrew: targetKind = FootUnitKind::Pirate; break;
                case Kind::TideMutant: targetKind = FootUnitKind::TideMutant; break;
                case Kind::BilgeCrawler: targetKind = FootUnitKind::BilgeCrawler; break;
                case Kind::DrownedDeckhand: targetKind = FootUnitKind::DrownedDeckhand; break;
                case Kind::SeaWitch: targetKind = FootUnitKind::SeaWitch; break;
                case Kind::AnchorOgre: targetKind = FootUnitKind::AnchorOgre; break;
                default: hostile = false; break;
                }
                if (hostile) instance.skyHostilePreviews.push_back({instance.previewObjects.size(),targetKind});
                instance.previewObjects.push_back(life);
                instance.previewResourceIndices.push_back(-1);
            });
        instance.assetsBuilt = true;
        instance.assetBuildStage = 7;
        ++instance.assetLifecycleEpoch;
        return true;
        }
    return false;
}

void BuildWorldIslandAssets(size_t islandIndex, WorldIslandInstance& instance)
{
    while (!instance.assetsBuilt && BuildWorldIslandAssetStage(islandIndex, instance))
    {
    }
}

template<class OriginalHost>
void BuildWorldSceneAssetsOriginalCpu(OriginalHost& host)
{
    g_townPreview.enabled = false;
    g_townPreview.worldInstance = false;
    g_townLighting.active = false;
    DeactivateTownWorldLighting();
    // Also patches development saves created before the temporary showcase
    // was added. The coordinate guard makes this idempotent.
    EnsureBirthModelShowcaseIslands();
    g_worldIslandInstances.clear();
    g_worldIslandInstances.resize(g_game.islands.size());
    g_worldIslandReclaimCooldown = 0.0f;
    g_worldIslandBuildStreamCooldown = 0.0f;
    g_game.debugIslandStreamLastStage = -1;
    g_game.debugIslandStreamLastIsland = -1;
    g_game.debugIslandStreamLastCpuMs = 0.0f;
    g_game.debugIslandStreamPeakCpuMs = 0.0f;
    g_game.debugIslandStreamStagePeakCpuMs.fill(0.0f);
    // The first rendered gameplay frames still warm driver state, dynamic
    // objects and shaders. Do no optional streaming during that window.
    g_worldIslandStreamWarmupTimer = 3.0f;
    for (size_t islandIndex = 0; islandIndex < g_game.islands.size(); ++islandIndex)
    {
        const Island& island = g_game.islands[islandIndex];
        WorldIslandInstance& instance = g_worldIslandInstances[islandIndex];
        instance.islandIndex = static_cast<int>(islandIndex);
        instance.boundsCenter = {island.position.x, island.position.y + 2.5f, island.position.z};
        instance.boundsRadius = PirateGullhook::IsCove(island) ? 132.f : IsFormalExplorationIsland(island)?std::hypot(island.radius*1.32f,18.f):std::max(1.0f, island.radius + 18.0f);
        if (IslandOmittedForOceanInspection(island)) continue;

        // Only the starting neighborhood is required before control is handed
        // to the player. Distant islands keep lightweight descriptors and are
        // materialized when the ship approaches their preload radius.
        const float startupDistanceSq = WorldIslandStreamDistanceSq(island,g_game.shipPosition);
        if (startupDistanceSq <= kWorldIslandUnloadRadius * kWorldIslandUnloadRadius)
        {
            host.BuildWorldIslandAssets(islandIndex, instance);
        }
    }
}

struct OriginalWorldSceneDx11HostCpu
{
    void BuildWorldIslandAssets(size_t islandIndex, WorldIslandInstance& instance) const
    {
        ::BuildWorldIslandAssets(islandIndex, instance);
    }
};
void BuildWorldSceneAssets()
{
    ResetWorldModelStreamingDx11();
    OriginalWorldSceneDx11HostCpu host;
    BuildWorldSceneAssetsOriginalCpu(host);
}
void ReleaseWorldIslandAssets(WorldIslandInstance& instance)
{
    // Swap with empty vectors so both the Object-held GPU resources and the
    // CPU-side vector allocations are returned. Bounds and islandIndex remain
    // as the lightweight streaming descriptor used to load the island again.
    std::vector<Object>().swap(instance.objects);
    instance.goldenwakeBuildingInstances76b.reset();
    std::vector<Object>().swap(instance.interactionObjects);
    std::vector<Object>().swap(instance.previewObjects);
    std::vector<int>().swap(instance.previewResourceIndices);
    std::vector<WorldIslandInstance::HostilePreview>().swap(instance.skyHostilePreviews);
    instance.pendingTerrainCpu = CpuMesh{};
    instance.pendingShorelineCpu = CpuMesh{};
    instance.pendingTerrainJob = std::future<CpuMesh>{};
    instance.pendingShorelineJob = std::future<CpuMesh>{};
    instance.shorelineObject = Object{};
    instance.assetsBuilt = false;
    ++instance.assetLifecycleEpoch;
    instance.assetBuildStage = 0;
    instance.assetBuildSeed = 0;
    instance.generatedModuleCount = 0;
    instance.rejectedModuleSlotCount = 0;
    instance.streamed = false;
}

void ReleaseTownRuntimeResourcesDx11()
{
    if (!g_renderer.device || !g_renderer.context) return;
    ResetWorldModelStreamingDx11();
    ClearBuiltSceneObjects();
    ClearSceneCollision();
    for (auto& instance : g_worldIslandInstances) ReleaseWorldIslandAssets(instance);
    g_worldIslandInstances.clear();
    g_loadedWorldIslandInteractions=-1;
    UnbindTownWorldLighting();
    ID3D11Buffer* emptyBuffer=nullptr;
    g_renderer.context->PSSetConstantBuffers(5,1,&emptyBuffer);
    g_renderer.context->PSSetConstantBuffers(10,1,&emptyBuffer);
    ID3D11ShaderResourceView* emptyViews[4]{};
    g_renderer.context->PSSetShaderResources(20,3,emptyViews);
    g_renderer.context->PSSetShaderResources(47,4,emptyViews);
    ID3D11SamplerState* emptySamplers[2]{};
    g_renderer.context->PSSetSamplers(5,2,emptySamplers);
    g_renderer.context->PSSetSamplers(12,1,emptySamplers);
    TownBakedLighting::Release();
    g_townPreview={};g_townLighting={};g_townWorldLighting={};
    g_goldenwakeWorld={};
    ++g_goldenwakeRawHeightGeneration;
    g_goldenwakeRawHeightCache.Reset(g_goldenwakeRawHeightGeneration);
    g_townGroundGeometryLoaded=false;
    g_townGroundTaggedMeshes={};g_townGroundTaggedVertices={};g_townGroundStepMatches={};
    g_homePortMarketDressingMesh={};g_shopDoorMesh={};g_shopBuildingMeshes={};
    g_weaponRackMesh={};g_tavernTableMesh={};g_musicStageMesh={};
    g_sharedSceneAssetsReady=false;
}

bool WorldIslandAssetsProtectedFromReclaim(int islandIndex)
{
    return IsWorldIslandModelStreamingPending(islandIndex) ||
        islandIndex == g_loadedWorldIslandInteractions ||
        islandIndex == g_game.autoLoadedWorldIslandIndex ||
        islandIndex == g_game.activeWorldIslandIndex ||
        islandIndex == g_game.landedIslandIndex;
}

void ReclaimDistantWorldIslandAssets(float dt, const XMFLOAT3& focus)
{
    g_worldIslandReclaimCooldown = std::max(0.0f, g_worldIslandReclaimCooldown - std::max(0.0f, dt));
    if (g_worldIslandReclaimCooldown > 0.0f)
    {
        return;
    }

    int reclaimIndex = -1;
    float farthestDistanceSq = kWorldIslandAssetReclaimRadius * kWorldIslandAssetReclaimRadius;
    for (int i = 0; i < static_cast<int>(g_worldIslandInstances.size()); ++i)
    {
        const WorldIslandInstance& instance = g_worldIslandInstances[static_cast<size_t>(i)];
        if (!instance.assetsBuilt ||
            instance.islandIndex < 0 ||
            instance.islandIndex >= static_cast<int>(g_game.islands.size()) ||
            WorldIslandAssetsProtectedFromReclaim(instance.islandIndex))
        {
            continue;
        }

        const Island& island = g_game.islands[static_cast<size_t>(instance.islandIndex)];
        const float distanceSq = std::min(
            WorldIslandStreamDistanceSq(island,PirateControlledCreature::OwnsPlayer()?focus:g_game.shipPosition),
            WorldIslandStreamDistanceSq(island,focus));
        if (distanceSq > farthestDistanceSq)
        {
            farthestDistanceSq = distanceSq;
            reclaimIndex = i;
        }
    }

    if (reclaimIndex >= 0)
    {
        ReleaseWorldIslandAssets(g_worldIslandInstances[static_cast<size_t>(reclaimIndex)]);
        // Stagger COM-buffer destruction so leaving a dense island cluster
        // cannot turn one frame into a large resource-release spike.
        g_worldIslandReclaimCooldown = 0.50f;
    }
}

void PreloadNearestWorldIslandAssets(float dt)
{
    if (g_game.flow != GameFlow::Playing ||
        g_game.scene != SceneKind::WorldMap ||
        g_worldIslandInstances.size() != g_game.islands.size())
    {
        return;
    }
    XMFLOAT3 focus = g_game.shipPosition;
    if (g_game.mode == PlayerMode::IslandWalk || g_game.mode == PlayerMode::DeckWalk || g_game.mode == PlayerMode::Swimming)
    {
        focus = CaptainWorldPosition();
    }
    if (PirateControlledCreature::OwnsPlayer()) focus=PirateControlledCreature::FocusPosition();
    g_worldIslandStreamWarmupTimer = std::max(
        0.0f,
        g_worldIslandStreamWarmupTimer - std::max(0.0f, dt));
    if (g_worldIslandStreamWarmupTimer > 0.0f)
    {
        return;
    }
    ReclaimDistantWorldIslandAssets(dt, focus);
    g_worldIslandBuildStreamCooldown = std::max(
        0.0f,
        g_worldIslandBuildStreamCooldown - std::max(0.0f, dt));
    // The visual load/unload hysteresis already gives the streamer 140 metres
    // of advance warning. The old extra world-grid step expanded this to 960 m
    // and caused several whole islands to be constructed immediately after the
    // loading screen disappeared.
    constexpr float kPreloadRadius = kWorldIslandUnloadRadius;
    int nearestIndex = -1;
    float nearestDistanceSq = kPreloadRadius * kPreloadRadius;
    for (int i = 0; i < static_cast<int>(g_worldIslandInstances.size()); ++i)
    {
        const WorldIslandInstance& instance = g_worldIslandInstances[static_cast<size_t>(i)];
        if (instance.assetsBuilt || IslandOmittedForOceanInspection(g_game.islands[static_cast<size_t>(i)]))
        {
            continue;
        }
        const float distanceSq = std::min(
            WorldIslandStreamDistanceSq(g_game.islands[static_cast<size_t>(i)],PirateControlledCreature::OwnsPlayer()?focus:g_game.shipPosition),
            WorldIslandStreamDistanceSq(g_game.islands[static_cast<size_t>(i)],focus));
        if (distanceSq <= nearestDistanceSq)
        {
            nearestDistanceSq = distanceSq;
            nearestIndex = i;
        }
    }
    if (nearestIndex >= 0 &&
        g_worldIslandBuildStreamCooldown <= 0.0f &&
        (g_game.debugFrameTimeMs <= 17.2f ||
            (IsFormalExplorationIsland(g_game.islands[static_cast<size_t>(nearestIndex)]) && nearestDistanceSq<150.f*150.f)))
    {
        WorldIslandInstance& instance =
            g_worldIslandInstances[static_cast<size_t>(nearestIndex)];
        const int completedStage = instance.assetBuildStage;
        const auto stageStart = std::chrono::steady_clock::now();
        const bool stageProgressed = BuildWorldIslandAssetStage(
            static_cast<size_t>(nearestIndex),
            instance,
            true);
        const auto stageEnd = std::chrono::steady_clock::now();
        const float stageCpuMs =
            std::chrono::duration<float, std::milli>(stageEnd - stageStart).count();
        g_game.debugIslandStreamLastStage = completedStage;
        g_game.debugIslandStreamLastIsland = nearestIndex;
        g_game.debugIslandStreamLastCpuMs = stageCpuMs;
        g_game.debugIslandStreamPeakCpuMs =
            std::max(g_game.debugIslandStreamPeakCpuMs, stageCpuMs);
        if (completedStage >= 0 &&
            completedStage < static_cast<int>(g_game.debugIslandStreamStagePeakCpuMs.size()))
        {
            float& stagePeak = g_game.debugIslandStreamStagePeakCpuMs[
                static_cast<size_t>(completedStage)];
            stagePeak = std::max(stagePeak, stageCpuMs);
        }
        g_worldIslandBuildStreamCooldown = stageProgressed ? 0.18f : 0.02f;
        return;
    }
}

void BuildSceneFromPreparedAssets()
{
    ClearPlayerThrowAction();
    ClearBuiltSceneObjects();
    EnsureSharedSceneAssets();
    BuildShipSceneObjects();
    BuildWorldSceneAssets();
}

void ClearSceneShops()
{
    g_game.sceneShopCount = 0;
    for (size_t i = 0; i < g_game.sceneShopPositions.size(); ++i)
    {
        g_game.sceneShopPositions[i] = {0.0f, 0.75f, 0.0f};
        g_game.sceneShopKinds[i] = ShopKind::General;
        g_game.sceneShopScales[i] = 1.0f;
        g_game.sceneShopYaws[i] = 0.0f;
    }
}

template<class Original>
void AddSceneCpuOriginalBoxColliders(const CpuMesh& mesh, const Original& original,
    bool door = false, int shopIndex = -1)
{
    const XMFLOAT3 position{original.position[0], original.position[1], original.position[2]};
    const XMFLOAT3 scale{original.scale[0], original.scale[1], original.scale[2]};
    for (const auto& box : mesh.collisionBoxes)
        AddSceneObjectColliderBoxCpu(box, position, original.rotation[1], scale, door, shopIndex);
}

void AddSceneShopDoorCollider(int index)
{
    if (index < 0 || index >= g_game.sceneShopCount ||
        static_cast<size_t>(index) >= g_game.sceneShopScales.size() ||
        static_cast<size_t>(index) >= g_game.sceneShopYaws.size())
        throw std::runtime_error("Shop door collision has an invalid live shop index.");
    const auto& geometry = ResolveSceneShopDoorGeometryCpu();
    // Collision always retains the door. Its existing `door` flag asks
    // IsShopDoorOpen at collision-query time; visual open/closed filtering must
    // not remove a collider permanently when the player walks away again.
    const auto original = PirateRender::EmitWorldMapShopDoorOriginalCpu(
        geometry, index, g_game.sceneShopScales[static_cast<size_t>(index)],
        g_game.sceneShopYaws[static_cast<size_t>(index)],
        [](int) { return false; }, []() { return false; },
        [](int shopIndex) {
            const XMFLOAT3 position = ShopDoorPosition(shopIndex);
            return std::array<float, 3>{position.x, position.y, position.z};
        },
        [](const std::array<float, 3>& position) {
            return SceneVisualGroundY(XMFLOAT3{position[0], position[1], position[2]});
        });
    if (!original)
        throw std::runtime_error("Shop door collision omitted an original door.");
    AddSceneCpuOriginalBoxColliders(geometry.mesh.mesh, *original, true, index);
}

void AddSceneShop(ShopKind kind, const XMFLOAT3& position, float yaw, float scale)
{
    if (g_game.sceneShopCount >= static_cast<int>(g_game.sceneShopPositions.size()))
    {
        return;
    }

    const int index = g_game.sceneShopCount++;
    g_game.sceneShopKinds[static_cast<size_t>(index)] = kind;
    g_game.sceneShopPositions[static_cast<size_t>(index)] = position;
    g_game.sceneShopScales[static_cast<size_t>(index)] = scale;
    g_game.sceneShopYaws[static_cast<size_t>(index)] = yaw;

    // The streamed island asset stage owns the shop building. This function
    // only registers interaction state and transient interior props.

    AddSceneShopDoorCollider(index);

    const int recruitStart = static_cast<int>(g_game.sceneRecruits.size());
    AddShopInterior(kind, position, yaw, scale, index);
    for (int i = recruitStart; i < static_cast<int>(g_game.sceneRecruits.size()); ++i)
    {
        if (g_renderer.device && i >= 0 && i < static_cast<int>(g_recruitCharacterMeshes.size()))
        {
            const CharacterAppearance& appearance = g_game.sceneRecruits[static_cast<size_t>(i)].appearance;
            g_recruitCharacterMeshes[static_cast<size_t>(i)] =
                CreateStaticHumanVisualMesh(appearance);
            g_recruitCubeRigMeshes[static_cast<size_t>(i)] = CreateHumanVisualMeshes(
                appearance, &g_recruitSceneHumanGeometryCpu[static_cast<size_t>(i)]);
        }
    }
}

XMFLOAT3 RandomLandingUnitPosition(uint32_t& seed, float zMin = 1.0f, float zMax = 18.0f, float xLimit = 16.0f)
{
    return {RandomRange(seed, -xLimit, xLimit), GroundY(), RandomRange(seed, zMin, zMax)};
}

XMFLOAT3 RandomWorldIslandLocalPoint(uint32_t& seed, const Island& island, float minRadiusRatio, float maxRadiusRatio)
{
    const float angle = RandomRange(seed, -XM_PI, XM_PI);
    const float distance = RandomRange(seed, island.radius * minRadiusRatio, island.radius * maxRadiusRatio);
    return {std::sin(angle) * distance, GroundY(), std::cos(angle) * distance};
}

XMFLOAT3 WorldIslandLocalPointNear(uint32_t& seed, const Island& island, const XMFLOAT3& center, float radius)
{
    const float angle = RandomRange(seed, -XM_PI, XM_PI);
    const float distance = RandomRange(seed, radius * 0.28f, radius);
    XMFLOAT3 position{
        center.x + std::sin(angle) * distance,
        GroundY(),
        center.z + std::cos(angle) * distance};
    const float maxDistance = island.radius * 0.78f;
    const float length = std::sqrt(position.x * position.x + position.z * position.z);
    if (length > maxDistance)
    {
        position.x = position.x / length * maxDistance;
        position.z = position.z / length * maxDistance;
    }
    return position;
}

void AddPirateUnit(uint32_t& seed, const Island& island, int unitIndex, const XMFLOAT3* preferredPosition = nullptr)
{
    FootUnit enemy;
    enemy.team = UnitTeam::Enemy;
    enemy.kind = FootUnitKind::Pirate;
    enemy.tier = island.tier;
    enemy.position = preferredPosition ? *preferredPosition : RandomLandingUnitPosition(seed);
    enemy.health = (island.tier <= 1 ? 18 : 24) +
        island.tier * (island.tier <= 1 ? 12 : 16) +
        static_cast<int>(RandomRange(seed, 0.0f, island.tier <= 1 ? 6.0f : 8.0f)) +
        (island.boss && unitIndex == 0 ? 55 : 0);
    enemy.maxHealth = enemy.health;
    enemy.morale = RandomRange(seed, 0.62f, 0.95f);
    enemy.reload = RandomRange(seed, 0.25f, 1.8f);
    enemy.ammunition = enemy.tier > 1 ? 3 + static_cast<int>(RandomRange(seed, 0.0f, 3.0f)) : 0;
    enemy.hostile = true;
    enemy.dropsLoot = true;
    enemy.wanderAngle = RandomRange(seed, -XM_PI, XM_PI);
    enemy.wanderTimer = RandomRange(seed, 0.6f, 2.2f);
    g_game.footUnits.push_back(enemy);
}

void AddFirstContractBanditUnit(
    uint32_t& seed,
    int unitIndex,
    bool ranged,
    const XMFLOAT3& position)
{
    FootUnit enemy;
    enemy.team = UnitTeam::Enemy;
    enemy.kind = ranged ? FootUnitKind::PirateGunner : FootUnitKind::Pirate;
    enemy.tier = 1;
    enemy.position = position;
    enemy.commandPosition = position;
    enemy.health = ranged
        ? 26 + static_cast<int>(RandomRange(seed, 0.0f, 5.0f))
        : 32 + static_cast<int>(RandomRange(seed, 0.0f, 7.0f));
    enemy.maxHealth = enemy.health;
    enemy.morale = RandomRange(seed, 0.58f, 0.78f);
    enemy.reload = ranged ? RandomRange(seed, 0.55f, 1.15f) : 0.0f;
    enemy.meleeCooldown = 0.45f + static_cast<float>(unitIndex) * 0.12f;
    enemy.ammunition = ranged ? 5 : 0;
    enemy.hostile = true;
    enemy.aggroOnProximity = false;
    enemy.dropsLoot = true;
    enemy.wanderAngle = RandomRange(seed, -XM_PI, XM_PI);
    enemy.wanderTimer = RandomRange(seed, 0.8f, 1.8f);
    g_game.footUnits.push_back(enemy);
}

void AddTrollUnit(uint32_t& seed, const Island& island, const XMFLOAT3* preferredPosition = nullptr)
{
    FootUnit troll;
    troll.team = UnitTeam::Enemy;
    troll.kind = FootUnitKind::Troll;
    troll.tier = std::max(2, island.tier);
    troll.position = preferredPosition ? *preferredPosition : RandomWorldIslandLocalPoint(seed, island, 0.20f, 0.42f);
    troll.commandPosition = troll.position;
    troll.health = 320 + troll.tier * 70;
    troll.maxHealth = troll.health;
    troll.morale = 1.0f;
    troll.reload = RandomRange(seed, 1.2f, 2.4f);
    troll.meleeCooldown = 1.2f;
    troll.specialCooldown = 0.9f;
    troll.hostile = true;
    troll.aggroOnProximity = false;
    troll.dropsLoot = true;
    troll.wanderAngle = RandomRange(seed, -XM_PI, XM_PI);
    troll.wanderTimer = RandomRange(seed, 0.6f, 1.4f);
    g_game.footUnits.push_back(troll);
}

void AddWildlifeUnit(uint32_t& seed, float zMin = 0.0f, float zMax = 18.0f, const XMFLOAT3* preferredPosition = nullptr)
{
    FootUnit animal;
    animal.team = UnitTeam::Enemy;
    animal.kind = Random01(seed) < 0.58f ? FootUnitKind::Crab : FootUnitKind::Seabird;
    animal.tier = 1;
    animal.position = preferredPosition ? *preferredPosition : RandomLandingUnitPosition(seed, zMin, zMax);
    animal.health = animal.kind == FootUnitKind::Crab
        ? 12 + static_cast<int>(RandomRange(seed, 0.0f, 5.0f))
        : 8 + static_cast<int>(RandomRange(seed, 0.0f, 4.0f));
    animal.maxHealth = animal.health;
    animal.morale = RandomRange(seed, 0.72f, 1.0f);
    animal.reload = RandomRange(seed, 0.4f, 1.4f);
    animal.hostile = false;
    animal.aggroOnProximity = false;
    animal.dropsLoot = false;
    animal.wanderAngle = RandomRange(seed, -XM_PI, XM_PI);
    animal.wanderTimer = RandomRange(seed, 0.4f, 2.4f);
    g_game.footUnits.push_back(animal);
}

void AddPrimitiveUnit(uint32_t& seed, const Island& island, const XMFLOAT3* preferredPosition = nullptr)
{
    FootUnit warrior;
    warrior.team = UnitTeam::Enemy;
    warrior.kind = FootUnitKind::Primitive;
    warrior.tier = std::min(island.tier + 1, 3);
    warrior.position = preferredPosition ? *preferredPosition : RandomLandingUnitPosition(seed, 2.5f, 18.0f);
    warrior.health = 22 + warrior.tier * 14 + static_cast<int>(RandomRange(seed, 0.0f, 8.0f));
    warrior.maxHealth = warrior.health;
    warrior.morale = RandomRange(seed, 0.70f, 0.96f);
    warrior.reload = RandomRange(seed, 0.35f, 1.4f);
    warrior.hostile = false;
    warrior.aggroOnProximity = true;
    warrior.dropsLoot = true;
    warrior.wanderAngle = RandomRange(seed, -XM_PI, XM_PI);
    warrior.wanderTimer = RandomRange(seed, 0.4f, 1.8f);
    g_game.footUnits.push_back(warrior);
}

void AddIslandResourcePickups(int islandIndex)
{
    if (islandIndex < 0 || static_cast<size_t>(islandIndex) >= g_game.islands.size())
    {
        return;
    }

    Island& island = g_game.islands[static_cast<size_t>(islandIndex)];
    const int count = std::clamp(island.resourceCount, 0, static_cast<int>(island.resources.size()));
    for (int i = 0; i < count; ++i)
    {
        const IslandResourceNode& resource = island.resources[static_cast<size_t>(i)];
        if (resource.collected)
        {
            continue;
        }

        ScenePickup pickup;
        pickup.kind = PickupKind::Item;
        pickup.position = resource.position;
        pickup.itemIndex = resource.itemIndex;
        pickup.charges = resource.charges;
        pickup.sourceIslandIndex = islandIndex;
        pickup.sourceResourceIndex = i;
        if(!PirateHarvest::Project(island,resource,pickup))continue;
        g_game.scenePickups.push_back(pickup);
    }
}

XMFLOAT3 IslandLocalToWorld(const Island& island, const XMFLOAT3& local)
{
    const float worldX = island.position.x + local.x;
    const float worldZ = island.position.z + local.z;
    XMFLOAT3 world{worldX, 0.0f, worldZ};
    int islandIndex = -1;
    for (size_t i = 0; i < g_game.islands.size(); ++i)
    {
        if (&g_game.islands[i] == &island)
        {
            islandIndex = static_cast<int>(i);
            break;
        }
    }
    if (islandIndex >= 0 && islandIndex < static_cast<int>(g_game.islands.size()))
    {
        ClampPositionToWorldIslandTerrain(world, islandIndex, 0.18f, island.radius * 0.40f);
    }
    world.y = IslandWorldHeightAt(island, world.x, world.z) + std::max(0.0f, local.y - GroundY());
    return world;
}

void AddMonsterUnit(uint32_t& seed, const Island& island, FootUnitKind kind, const XMFLOAT3* preferredPosition = nullptr)
{
    const MonsterCombatProfile& profile = MonsterProfile(kind);
    FootUnit monster;
    monster.team = UnitTeam::Enemy;
    monster.kind = kind;
    monster.tier = std::clamp(island.tier, 1, 4);
    monster.position = preferredPosition ? *preferredPosition : RandomWorldIslandLocalPoint(seed, island, 0.20f, 0.54f);
    monster.commandPosition = monster.position;
    monster.health = profile.baseHealth + profile.healthPerTier * monster.tier + static_cast<int>(RandomRange(seed, 0.0f, static_cast<float>(profile.healthPerTier + 1)));
    monster.maxHealth = monster.health;
    monster.maxPosture = profile.maxPosture + static_cast<float>(monster.tier) * (profile.large ? 22.0f : 8.0f);
    monster.posture = monster.maxPosture;
    monster.morale = profile.large ? 1.0f : RandomRange(seed, 0.74f, 1.0f);
    monster.reload = RandomRange(seed, 0.4f, 1.2f);
    monster.meleeCooldown = RandomRange(seed, 0.45f, 1.05f);
    monster.specialCooldown = RandomRange(seed, 0.55f, 1.25f);
    monster.hostile = !profile.neutral;
    monster.aggroOnProximity = false;
    monster.dropsLoot = !profile.neutral;
    monster.wanderAngle = RandomRange(seed, -XM_PI, XM_PI);
    monster.wanderTimer = RandomRange(seed, 0.6f, 2.0f);
    g_game.footUnits.push_back(monster);
}

void PrepareSkyRavagerIslandTargets(const XMFLOAT3& root,const XMFLOAT3& eye)
{
    // Activate only streamed hostiles in aiming range. Keep the units at their
    // preview posts and append them without replacing any existing naval crew.
    constexpr float activationRange=420.0f;
    const auto nearby=[&](const XMFLOAT3& p,const XMFLOAT3& focus) {
        const float x=p.x-focus.x,y=p.y-focus.y,z=p.z-focus.z;
        return x*x+y*y+z*z<=activationRange*activationRange;
    };
    for(auto& instance:g_worldIslandInstances) {
        if(!instance.streamed || instance.islandIndex==g_loadedWorldIslandInteractions ||
            instance.skyHostilePreviews.empty() ||
            instance.islandIndex<0 || static_cast<std::size_t>(instance.islandIndex)>=g_game.islands.size())continue;
        const bool reachable=std::any_of(instance.skyHostilePreviews.begin(),instance.skyHostilePreviews.end(),
            [&](const auto& entry) {
                const auto& p=instance.previewObjects[entry.objectIndex].position;
                return nearby(p,root) || nearby(p,eye);
            });
        if(!reachable)continue;
        if(instance.skyHostilesActivated &&
            std::any_of(g_game.footUnits.begin(),g_game.footUnits.end(),[&](const FootUnit& actor) {
                return actor.skyIslandIndex==instance.islandIndex;
            }))continue;
        const auto& island=g_game.islands[static_cast<std::size_t>(instance.islandIndex)];
        std::uint32_t seed=island.seed;
        for(std::size_t slot=0;slot<instance.skyHostilePreviews.size();++slot) {
            const auto& entry=instance.skyHostilePreviews[slot];
            const auto& object=instance.previewObjects[entry.objectIndex];
            if(entry.kind==FootUnitKind::Pirate)AddPirateUnit(seed,island,int(slot),&object.position);
            else AddMonsterUnit(seed,island,entry.kind,&object.position);
            auto& unit=g_game.footUnits.back();
            unit.commandPosition=unit.position;
            unit.yaw=object.rotation.y;
            unit.dropsLoot=false;
            unit.skyIslandIndex=instance.islandIndex;
            unit.skyIslandPreviewSlot=int(slot);
        }
        instance.skyHostilesActivated=true;
    }
}

XMFLOAT3 HomePortGuideAnchorWorldPosition()
{
    const int islandIndex = IslandIndexAtGrid(kGoldenSliceHomePortGridX, kGoldenSliceHomePortGridZ);
    if (islandIndex < 0 || islandIndex >= static_cast<int>(g_game.islands.size()))
    {
        return g_game.captainPosition;
    }
    const Island& island = g_game.islands[static_cast<size_t>(islandIndex)];
    const IslandTownLayout layout = MakeTownLayout(island);
    XMFLOAT3 local = layout.plazaCenter;
    local.x -= 2.4f;
    local.z += 0.8f;
    local.y = GroundY();
    return IslandLocalToWorld(island, local);
}

XMFLOAT3 HomePortGuideWorldPosition()
{
    if ((g_game.onboarding.objectiveFlags & OnboardingGuideInitialized) != 0)
    {
        return g_game.onboarding.guidePosition;
    }
    return HomePortGuideAnchorWorldPosition();
}

bool HomePortNoticeBoardIsAvailable()
{
    return HomePortContractWorkIsAvailable() && g_townPreview.worldInstance &&
        g_townPreview.enabled && g_townPreview.worldSeed == g_game.worldSeed &&
        g_townPreview.islandIndex == g_game.activeWorldIslandIndex &&
        g_townLighting.sourceSignature != 0;
}

bool HomePortContractWorkIsAvailable()
{
    return IsWorldIslandWalk() && IsRebuiltGoldenwake(
        g_game.islands[static_cast<size_t>(g_game.activeWorldIslandIndex)]);
}

XMFLOAT3 HomePortNoticeBoardWorldPosition()
{
    if (!HomePortNoticeBoardIsAvailable())
    {
        const int islandIndex = IslandIndexAtGrid(kGoldenSliceHomePortGridX, kGoldenSliceHomePortGridZ);
        return islandIndex >= 0 && islandIndex < static_cast<int>(g_game.islands.size())
            ? g_game.islands[static_cast<size_t>(islandIndex)].position : g_game.captainPosition;
    }
    // Reuse the eight signed PTNOTE01 rectangles of the retained tavern board.
    // No plaza stand-in coordinates and no implicit contract acceptance.
    const auto& anchors = EnsureTownNoticeOriginalAnchorsCpu();
    XMFLOAT3 center{};
    for (const auto& anchor : anchors)
    {
        center.x += anchor.center.x; center.y += anchor.center.y; center.z += anchor.center.z;
    }
    const float inverse = 1.f / static_cast<float>(anchors.size());
    center.x *= inverse; center.y *= inverse; center.z *= inverse;
    const auto building = XMMatrixScaling(kTownPreviewScale, kTownPreviewScale, kTownPreviewScale) *
        XMMatrixRotationY(g_townPreview.yaw) * XMMatrixTranslation(
            g_townPreview.position.x, g_townPreview.position.y, g_townPreview.position.z);
    XMFLOAT3 position{};
    XMStoreFloat3(&position, XMVector3TransformCoord(XMLoadFloat3(&center), building));
    return position;
}

void AddWorldIslandTerrainSupportColliders(int islandIndex)
{
    if (islandIndex < 0 || islandIndex >= static_cast<int>(g_game.islands.size()))
    {
        return;
    }

    for (const WorldIslandInstance& instance : g_worldIslandInstances)
    {
        if (instance.islandIndex != islandIndex)
        {
            continue;
        }
        for (const Object& object : instance.objects)
        {
            AddSceneObjectTerrainTriangles(object);
        }
        break;
    }
}

void OffsetSceneRuntimeObjectsToIslandWorld(const Island& island, int shopStart, int recruitStart, int pickupStart, int unitStart)
{
    for (int i = shopStart; i < g_game.sceneShopCount; ++i)
    {
        XMFLOAT3& position = g_game.sceneShopPositions[static_cast<size_t>(i)];
        position = IslandLocalToWorld(island, position);
    }
    for (int i = recruitStart; i < static_cast<int>(g_game.sceneRecruits.size()); ++i)
    {
        SceneRecruit& recruit = g_game.sceneRecruits[static_cast<size_t>(i)];
        recruit.position = IslandLocalToWorld(island, recruit.position);
    }
    for (int i = pickupStart; i < static_cast<int>(g_game.scenePickups.size()); ++i)
    {
        ScenePickup& pickup = g_game.scenePickups[static_cast<size_t>(i)];
        if(!PirateHarvest::IsBoundPickup(pickup))pickup.position = IslandLocalToWorld(island, pickup.position);
    }
    for (int i = unitStart; i < static_cast<int>(g_game.footUnits.size()); ++i)
    {
        FootUnit& unit = g_game.footUnits[static_cast<size_t>(i)];
        unit.position = IslandLocalToWorld(island, unit.position);
        unit.commandPosition = IslandLocalToWorld(island, unit.commandPosition);
        unit.position.y = IslandWorldHeightAt(island, unit.position.x, unit.position.z);
        unit.commandPosition.y = IslandWorldHeightAt(island, unit.commandPosition.x, unit.commandPosition.z);
    }
}

void AddWorldIslandInteractionColliders(int islandIndex)
{
    if (islandIndex < 0 || islandIndex >= static_cast<int>(g_game.islands.size()))
    {
        return;
    }

    const Island& collisionIsland=g_game.islands[static_cast<size_t>(islandIndex)];
    if (IslandOmittedForOceanInspection(collisionIsland)) return;
    if (IsRebuiltGoldenwake(collisionIsland))
    {
        AddGoldenwakeWorldColliders(collisionIsland);
        g_sceneCollisionWorldIslandIndex=islandIndex;
        return;
    }
    AddWorldIslandTerrainSupportColliders(islandIndex);

    for (const WorldIslandInstance& instance : g_worldIslandInstances)
    {
        if (instance.islandIndex != islandIndex)
        {
            continue;
        }
        for (const Object& object : instance.objects)
        {
            AddSceneObjectColliders(object);
        }
        for (const Object& object : instance.interactionObjects)
        {
            AddSceneObjectColliders(object);
        }
        break;
    }
    g_sceneCollisionWorldIslandIndex = islandIndex;
}

void OffsetActiveInteractionObjectsToIslandWorld(
    const Island& island,
    size_t objectStart)
{
    auto* interactionObjects = ActiveWorldIslandInteractionObjectSink();
    if (!interactionObjects) return;
    for (size_t i = objectStart; i < interactionObjects->size(); ++i)
    {
        Object& object = (*interactionObjects)[i];
        const auto position = PirateRender::OffsetShopInteriorOriginalToIslandCpu(
            {object.position.x, object.position.y, object.position.z},
            {island.position.x, island.position.y, island.position.z}, GroundY(),
            [&island](float x, float z) { return IslandWorldHeightAt(island, x, z); });
        object.position = {position[0], position[1], position[2]};
    }
}

bool AddActiveSideQuestEncounter(
    const Island& island,
    uint32_t& seed,
    const XMFLOAT3& campCenterLocal)
{
    const auto matchesActiveQuest = [&](SideQuestId id)
    {
        const SideQuestRuntime& runtime =
            g_game.questBoard.sideQuests[static_cast<size_t>(id)];
        return (runtime.status == SideQuestStatus::Active ||
                runtime.status == SideQuestStatus::ReadyToTurnIn) &&
            runtime.targetGridX == island.gridX &&
            runtime.targetGridZ == island.gridZ;
    };

    SideQuestId questId = SideQuestId::Count;
    if (matchesActiveQuest(SideQuestId::DreadcrownHunt))
    {
        questId = SideQuestId::DreadcrownHunt;
    }
    else if (matchesActiveQuest(SideQuestId::BlackfinRaiders))
    {
        questId = SideQuestId::BlackfinRaiders;
    }
    else if (matchesActiveQuest(SideQuestId::VerdantFog))
    {
        questId = SideQuestId::VerdantFog;
    }
    if (questId == SideQuestId::Count)
    {
        return false;
    }

    SideQuestRuntime& runtime =
        g_game.questBoard.sideQuests[static_cast<size_t>(questId)];
    const SideQuestDefinition& definition = SideQuestDef(questId);
    const int remaining = std::max(0, definition.requiredProgress - runtime.progress);
    const int unitStart = static_cast<int>(g_game.footUnits.size());

    for (int i = 0; i < remaining; ++i)
    {
        const XMFLOAT3 position = WorldIslandLocalPointNear(
            seed,
            island,
            campCenterLocal,
            island.radius * (questId == SideQuestId::DreadcrownHunt ? 0.08f : 0.18f));

        if (questId == SideQuestId::DreadcrownHunt)
        {
            AddTrollUnit(seed, island, &position);
        }
        else if (questId == SideQuestId::BlackfinRaiders)
        {
            AddFirstContractBanditUnit(seed, i, i == remaining - 1, position);
            g_game.footUnits.back().tier = 2;
        }
        else
        {
            const FootUnitKind kind = !runtime.localWeatherDissipating && i == 0
                ? FootUnitKind::SeaWitch
                : FootUnitKind::TideMutant;
            AddMonsterUnit(seed, island, kind, &position);
        }

        FootUnit& unit = g_game.footUnits.back();
        unit.sideQuestId = static_cast<int>(questId);
        unit.hostile = true;
        unit.aggroOnProximity = false;
    }

    OffsetSceneRuntimeObjectsToIslandWorld(
        island,
        g_game.sceneShopCount,
        static_cast<int>(g_game.sceneRecruits.size()),
        static_cast<int>(g_game.scenePickups.size()),
        unitStart);
    return true;
}

Object MakeSceneBreakableBarrelObject(const SceneBreakableBarrel& barrel)
{
    // Native collision and snapshot consumers use the CPU original directly.
    // Do not certify a visual Object with an absent DX11 materialization.
    if (!g_renderer.device)
        throw std::runtime_error("Breakable barrel Object requires DX11 materialization.");
    const auto& geometry = ResolveSceneBreakableBarrelGeometryCpu();
    const auto original = PirateRender::EmitWorldMapBreakableBarrelOriginalObjectCpu(
        geometry, barrel);
    Object object;
    object.mesh = g_foodBarrelMesh;
    if(!original.materialization44)
        throw std::runtime_error("Original breakable barrel full Object producer is Missing.");
    return PirateRender::MaterializeOriginalObjectCpu41(std::move(object),*original.materialization44);
}

void AddIslandBreakableBarrel(
    int islandIndex,
    int barrelIndex,
    const XMFLOAT3& localPosition,
    float yaw,
    float authoredScale)
{
    if (islandIndex < 0 ||
        islandIndex >= static_cast<int>(g_game.islands.size()) ||
        barrelIndex < 0 ||
        barrelIndex >= 32)
    {
        return;
    }

    Island& island = g_game.islands[static_cast<size_t>(islandIndex)];
    const uint32_t barrelBit = 1u << static_cast<uint32_t>(barrelIndex);
    if ((island.destroyedBarrelMask & barrelBit) != 0u)
    {
        return;
    }

    SceneBreakableBarrel barrel;
    barrel.position = {
        island.position.x + localPosition.x,
        0.0f,
        island.position.z + localPosition.z};
    barrel.position.y = IslandWorldHeightAt(
        island,
        barrel.position.x,
        barrel.position.z);
    barrel.yaw = yaw;
    barrel.scale = 0.72f * kIslandHumanScaleMetric * authoredScale;
    barrel.sourceIslandIndex = islandIndex;
    barrel.sourceBarrelIndex = barrelIndex;
    g_game.sceneBreakableBarrels.push_back(barrel);
}

void AddIslandBreakableBarrels(
    int islandIndex,
    const IslandTownLayout& townLayout,
    const XMFLOAT3& campCenterLocal)
{
    if (islandIndex < 0 || islandIndex >= static_cast<int>(g_game.islands.size()))
    {
        return;
    }

    const Island& island = g_game.islands[static_cast<size_t>(islandIndex)];
    if (island.kind == IslandKind::Town)
    {
        if (island.gridX == kGoldenSliceHomePortGridX &&
            island.gridZ == kGoldenSliceHomePortGridZ)
        {
            AddIslandBreakableBarrel(islandIndex, 0, {townLayout.plazaCenter.x + 6.6f, 0.0f, townLayout.plazaCenter.z - 2.9f}, -0.18f, 1.0f);
            AddIslandBreakableBarrel(islandIndex, 1, {townLayout.plazaCenter.x + 7.4f, 0.0f, townLayout.plazaCenter.z - 2.5f}, 0.24f, 0.82f);
            AddIslandBreakableBarrel(islandIndex, 2, {townLayout.plazaCenter.x + 7.2f, 0.0f, townLayout.plazaCenter.z + 7.0f}, -0.10f, 0.90f);
            return;
        }

        AddIslandBreakableBarrel(
            islandIndex,
            0,
            {townLayout.plazaCenter.x + townLayout.plazaHalf.x * 0.68f,
             0.0f,
             townLayout.plazaCenter.z - townLayout.plazaHalf.y * 0.54f},
            -0.20f,
            1.0f);
        AddIslandBreakableBarrel(
            islandIndex,
            1,
            {townLayout.plazaCenter.x + townLayout.plazaHalf.x * 0.76f,
             0.0f,
             townLayout.plazaCenter.z - townLayout.plazaHalf.y * 0.40f},
            0.28f,
            0.86f);
        AddIslandBreakableBarrel(
            islandIndex,
            2,
            {townLayout.plazaCenter.x - townLayout.plazaHalf.x * 0.72f,
             0.0f,
             townLayout.plazaCenter.z + townLayout.plazaHalf.y * 0.62f},
            0.12f,
            0.92f);
        return;
    }

    const bool hasHumanCamp =
        island.banditCamp ||
        island.flavor == WildIslandFlavor::EnemyCamp ||
        island.flavor == WildIslandFlavor::Tribe ||
        island.prefabKind == IslandPrefabKind::CursedWreck ||
        IsShipwreckSliceIsland(island);
    if (!hasHumanCamp)
    {
        return;
    }

    AddIslandBreakableBarrel(
        islandIndex,
        0,
        {campCenterLocal.x - 5.2f, 0.0f, campCenterLocal.z + 3.2f},
        -0.16f,
        0.94f);
    AddIslandBreakableBarrel(
        islandIndex,
        1,
        {campCenterLocal.x - 5.9f, 0.0f, campCenterLocal.z + 4.4f},
        0.22f,
        0.86f);
}

void RebuildWorldIslandInteractionColliders(int islandIndex)
{
    ClearSceneCollision();
    if (g_game.scene == SceneKind::WorldMap)
    {
        AddWorldShipDeckColliders();
    }
    AddWorldIslandInteractionColliders(islandIndex);
    if (islandIndex>=0 && islandIndex<static_cast<int>(g_game.islands.size()) &&
        IsRebuiltGoldenwake(g_game.islands[static_cast<size_t>(islandIndex)])) return;
    for (int i = 0; i < g_game.sceneShopCount; ++i)
    {
        AddSceneShopDoorCollider(i);
    }
    for (const SceneBreakableBarrel& barrel : g_game.sceneBreakableBarrels)
    {
        if (!barrel.destroyed && barrel.sourceIslandIndex == islandIndex)
        {
            const auto& geometry = ResolveSceneBreakableBarrelGeometryCpu();
            const auto original = PirateRender::EmitWorldMapBreakableBarrelOriginalObjectCpu(
                geometry, barrel);
            AddSceneCpuOriginalBoxColliders(geometry.mesh.mesh, original);
        }
    }
    g_sceneCollisionWorldIslandIndex = islandIndex;
}

void PrepareWorldIslandInteractions(int islandIndex)
{
    if (IsWorldIslandLandingBlockedByStreaming(islandIndex)) return;
    // Visual island streaming may continue, but this function owns and clears
    // the shared actor vectors. A live naval session owns those actors instead.
    if (NavalRuntimeActive() && IsShipBattleActive()) return;
    if (islandIndex >= 0 && islandIndex < static_cast<int>(g_game.islands.size()) &&
        IslandOmittedForOceanInspection(g_game.islands[static_cast<size_t>(islandIndex)])) islandIndex = -1;
    if (islandIndex >= 0 &&
        islandIndex < static_cast<int>(g_game.islands.size()) &&
        g_loadedWorldIslandInteractions == islandIndex)
    {
        return;
    }
    for (WorldIslandInstance& instance : g_worldIslandInstances)
    {
        instance.interactionObjects.clear();
    }
    if (islandIndex < 0 || islandIndex >= static_cast<int>(g_game.islands.size()))
    {
        g_loadedWorldIslandInteractions = -1;
        if (g_townPreview.worldInstance)
        {
            g_townPreview.worldInstance=false; g_townPreview.enabled=false; g_townLighting.active=false;
            DeactivateTownWorldLighting();
        }
        ClearSceneCollision();
        SyncActiveAllyFootUnitsToCrew();
        g_game.footUnits.clear();
        g_game.footShots.clear();
        g_game.scenePickups.clear();
        g_game.sceneBreakableBarrels.clear();
        g_game.lootContainers.clear();
        g_game.sceneRecruits.clear();
        g_game.pendingRecruitIndex = -1;
        ClearSceneShops();
        return;
    }
    if (static_cast<size_t>(islandIndex) < g_worldIslandInstances.size())
    {
        BuildWorldIslandAssets(
            static_cast<size_t>(islandIndex),
            g_worldIslandInstances[static_cast<size_t>(islandIndex)]);
    }

    g_loadedWorldIslandInteractions = islandIndex;
    ClearSceneCollision();
    SyncActiveAllyFootUnitsToCrew();
    g_game.footUnits.clear();
    g_game.footShots.clear();
    g_game.scenePickups.clear();
    g_game.sceneBreakableBarrels.clear();
    g_game.lootContainers.clear();
    g_game.sceneRecruits.clear();
    g_game.pendingRecruitIndex = -1;
    ClearSceneShops();

    Island& island = g_game.islands[static_cast<size_t>(islandIndex)];
    uint32_t seed = island.seed;
    g_game.sceneTier = std::clamp(island.tier, 1, 4);
    g_game.landedIslandIndex = islandIndex;
    AddWorldIslandInteractionColliders(islandIndex);
    // This lab's first stage owns terrain support only, without unrelated
    // island enemies, recruits, pickups or reward transactions.
    if (PirateControlledCreature::Active()) return;
    // The cove has its own props and encounter. Streaming the coast must not
    // wake its guards while the player is still at sea.
    if (PiratePrologue::Active() && island.gridX == kFirstContractIslandGridX &&
        island.gridZ == kFirstContractIslandGridZ)
    {
        RebuildWorldIslandInteractionColliders(islandIndex);
        return;
    }
    if (IsRebuiltGoldenwake(island))
    {
        ActivateGoldenwakeWorldTavern(island,islandIndex);
        // Building interiors are still being authored. Keep trade at the new
        // street entrances without spawning the old shop shells or furniture.
        for (int i=0;i<island.shopCount;++i)
        {
            const auto placement=TownShopPlacement(island,i);
            const size_t slot=static_cast<size_t>(g_game.sceneShopCount++);
            g_game.sceneShopKinds[slot]=island.shops[static_cast<size_t>(i)];
            g_game.sceneShopPositions[slot]={island.position.x+placement.position.x,
                GoldenwakeLocalHeightAt(placement.position.x,placement.position.z),island.position.z+placement.position.z};
            g_game.sceneShopScales[slot]=placement.scale;
            g_game.sceneShopYaws[slot]=placement.yaw;
        }
        for (int i=0;i<3;++i)
        {
            const auto p=GoldenwakeWorldPoint(island,-2.5f,5.f+2.f*i);
            AddSceneRecruit(p,-XM_PIDIV2,1.f,{},TavernRecruitWorkPriority(i+2),1+i%2);
            {
                const auto& appearance=g_game.sceneRecruits.back().appearance;
                g_recruitCharacterMeshes[static_cast<size_t>(i)]=CreateStaticHumanVisualMesh(appearance);
                g_recruitCubeRigMeshes[static_cast<size_t>(i)]=CreateHumanVisualMeshes(
                    appearance, &g_recruitSceneHumanGeometryCpu[static_cast<size_t>(i)]);
            }
        }
        return;
    }
    if (g_townPreview.worldInstance)
    {
        g_townPreview.worldInstance=false; g_townPreview.enabled=false; g_townLighting.active=false;
        DeactivateTownWorldLighting();
    }
    if(IsFormalExplorationIsland(island))
    {
        AddIslandResourcePickups(islandIndex);
        RebuildWorldIslandInteractionColliders(islandIndex);
        return; // Only the selected ordinary exploration content, no old generic encounter.
    }
    if (IsBirthModelShowcaseIsland(island))
    {
        // These temporary islands are a clean visual test range: no enemies,
        // loot, shops, recruits, or resource persistence.
        return;
    }

    const float islandBack = -island.radius * 0.48f;
    const float islandForward = island.radius * 0.78f;
    const IslandTownLayout townLayout = island.kind == IslandKind::Town ? MakeTownLayout(island) : IslandTownLayout{};
    const bool generatedSmallCove =
        island.gridX == kFirstContractIslandGridX &&
        island.gridZ == kFirstContractIslandGridZ &&
        BuildIslandGenerationProfile(island).archetype ==
            IslandGenerationArchetype::SmallCove;
    const IslandTraversalLayout generatedLayout =
        generatedSmallCove
            ? BuildIslandTraversalLayout(island)
            : IslandTraversalLayout{};
    const XMFLOAT3 treasureLocal = island.kind == IslandKind::Town
        ? townLayout.treasureLocal
        : (IsShipwreckSliceIsland(island)
            ? ShipwreckRewardLocal(island)
            : (generatedSmallCove
                ? generatedLayout.landmarkLocal
                : RandomWorldIslandLocalPoint(seed, island, 0.18f, (island.sizeKind == IslandSizeKind::Large ? 0.62f : 0.54f) * WildEditorChestDistanceScale())));
    const XMFLOAT3 campCenterLocal = island.kind == IslandKind::Town
        ? townLayout.plazaCenter
        : (IsShipwreckSliceIsland(island)
            ? ShipwreckCampLocal(island)
            : (generatedSmallCove
                ? generatedLayout.poiLocal
                : RandomWorldIslandLocalPoint(seed, island, 0.18f, (island.sizeKind == IslandSizeKind::Large ? 0.50f : 0.42f) * WildEditorCampDistanceScale())));
    const XMFLOAT3 treasureGuardCenterLocal = WorldIslandLocalPointNear(seed, island, treasureLocal, island.radius * 0.12f);

    AddIslandBreakableBarrels(islandIndex, townLayout, campCenterLocal);
    AddIslandResourcePickups(islandIndex);
    OffsetSceneRuntimeObjectsToIslandWorld(island, 0, 0, 0, 0);

    if (AddActiveSideQuestEncounter(island, seed, campCenterLocal))
    {
        RebuildWorldIslandInteractionColliders(islandIndex);
        return;
    }

    if (island.banditCamp)
    {
        if ((g_game.firstContract.objectiveFlags & FirstContractBanditsDefeated) == 0)
        {
            const int unitStart = static_cast<int>(g_game.footUnits.size());
            const int banditCount = 3 + static_cast<int>((island.seed >> 5u) & 1u);
            const int rangedIndex = banditCount - 1;
            for (int i = 0; i < banditCount; ++i)
            {
                const XMFLOAT3 position = WorldIslandLocalPointNear(
                    seed,
                    island,
                    campCenterLocal,
                    island.radius * (i == rangedIndex ? 0.11f : 0.075f));
                AddFirstContractBanditUnit(seed, i, i == rangedIndex, position);
            }
            OffsetSceneRuntimeObjectsToIslandWorld(island, g_game.sceneShopCount, static_cast<int>(g_game.sceneRecruits.size()), static_cast<int>(g_game.scenePickups.size()), unitStart);
            LogMessage(L"A small bandit crew is roaming near the camp ahead. One of them carries a pistol.");
        }
        else
        {
            if ((g_game.firstContract.objectiveFlags & FirstContractTrophySecured) == 0)
            {
                SpawnFirstContractTrophyPickup(IslandLocalToWorld(island, campCenterLocal));
                LogMessage(L"The bandit camp is quiet. Their gang token still lies near the camp.");
            }
            else
            {
                LogMessage(L"The bandit camp is quiet. Their gang token is already secured.");
            }
        }
        RebuildWorldIslandInteractionColliders(islandIndex);
        return;
    }

    if (island.kind == IslandKind::Town)
    {
        for (int i = 0; i < island.shopCount; ++i)
        {
            const int shopStart = g_game.sceneShopCount;
            const int recruitStart = static_cast<int>(g_game.sceneRecruits.size());
            const std::vector<Object>* interactionObjects =
                ActiveWorldIslandInteractionObjectSink();
            const size_t interactionObjectStart = interactionObjects ? interactionObjects->size() : 0;
            const IslandTownShopPlacement placement = TownShopPlacement(island, i);
            AddSceneShop(island.shops[static_cast<size_t>(i)], placement.position, placement.yaw, placement.scale);
            OffsetActiveInteractionObjectsToIslandWorld(
                island,
                interactionObjectStart);
            OffsetSceneRuntimeObjectsToIslandWorld(island, shopStart, recruitStart, static_cast<int>(g_game.scenePickups.size()), static_cast<int>(g_game.footUnits.size()));
        }

        const int wildlifeCount = 1 + static_cast<int>(RandomRange(seed, 0.0f, 3.0f));
        const int unitStart = static_cast<int>(g_game.footUnits.size());
        for (int i = 0; i < wildlifeCount; ++i)
        {
            const XMFLOAT3 position = WorldIslandLocalPointNear(seed, island, {0.0f, GroundY(), island.radius * 0.18f}, island.radius * 0.46f);
            AddWildlifeUnit(seed, islandBack, islandForward, &position);
        }
        OffsetSceneRuntimeObjectsToIslandWorld(island, g_game.sceneShopCount, static_cast<int>(g_game.sceneRecruits.size()), static_cast<int>(g_game.scenePickups.size()), unitStart);
        RebuildWorldIslandInteractionColliders(islandIndex);
        return;
    }

    if (island.flavor == WildIslandFlavor::Haunted)
    {
        const int unitStart = static_cast<int>(g_game.footUnits.size());
        const int monsterCount = 3 + island.tier + static_cast<int>(RandomRange(seed, 0.0f, 3.0f));
        for (int i = 0; i < monsterCount; ++i)
        {
            FootUnitKind kind = (i % 3 == 1) ? FootUnitKind::BilgeCrawler : FootUnitKind::DrownedDeckhand;
            if (island.tier >= 3 && i == monsterCount - 1) kind = FootUnitKind::SeaWitch;
            if ((island.tier >= 4 || island.boss) && i == 0) kind = FootUnitKind::AnchorOgre;
            const XMFLOAT3 center = i == 0 ? treasureGuardCenterLocal : campCenterLocal;
            const XMFLOAT3 position = WorldIslandLocalPointNear(seed, island, center, i == 0 ? island.radius * 0.10f : island.radius * 0.22f);
            AddMonsterUnit(seed, island, kind, &position);
        }
        OffsetSceneRuntimeObjectsToIslandWorld(island, g_game.sceneShopCount, static_cast<int>(g_game.sceneRecruits.size()), static_cast<int>(g_game.scenePickups.size()), unitStart);
    }
    else if (island.flavor == WildIslandFlavor::Wildlife)
    {
        const int wildlifeCount = 4 + island.tier + static_cast<int>(RandomRange(seed, 0.0f, 3.0f));
        const int unitStart = static_cast<int>(g_game.footUnits.size());
        for (int i = 0; i < wildlifeCount; ++i)
        {
            const XMFLOAT3 denCenter = i < wildlifeCount / 2 ? treasureGuardCenterLocal : campCenterLocal;
            const XMFLOAT3 position = WorldIslandLocalPointNear(seed, island, denCenter, i < wildlifeCount / 2 ? island.radius * 0.16f : island.radius * 0.24f);
            if (i == 0 && island.tier >= 2)
                AddMonsterUnit(seed, island, FootUnitKind::TideMutant, &position);
            else if (i < 3)
                AddMonsterUnit(seed, island, FootUnitKind::TideTouchedIslander, &position);
            else
                AddWildlifeUnit(seed, islandBack, islandForward, &position);
        }
        OffsetSceneRuntimeObjectsToIslandWorld(island, g_game.sceneShopCount, static_cast<int>(g_game.sceneRecruits.size()), static_cast<int>(g_game.scenePickups.size()), unitStart);
    }
    else if (island.flavor == WildIslandFlavor::Tribe)
    {
        const int unitStart = static_cast<int>(g_game.footUnits.size());
        const int tribeCount = 2 + island.tier + static_cast<int>(RandomRange(seed, 0.0f, 2.0f));
        for (int i = 0; i < tribeCount; ++i)
        {
            const XMFLOAT3 center = i == 0 ? treasureGuardCenterLocal : campCenterLocal;
            const XMFLOAT3 position = WorldIslandLocalPointNear(seed, island, center, i == 0 ? island.radius * 0.12f : island.radius * 0.22f);
            AddPrimitiveUnit(seed, island, &position);
        }
        const int wildlifeCount = 1 + static_cast<int>(RandomRange(seed, 0.0f, 2.0f));
        for (int i = 0; i < wildlifeCount; ++i)
        {
            const XMFLOAT3 position = WorldIslandLocalPointNear(seed, island, treasureGuardCenterLocal, island.radius * 0.24f);
            AddWildlifeUnit(seed, islandBack, islandForward, &position);
        }
        OffsetSceneRuntimeObjectsToIslandWorld(island, g_game.sceneShopCount, static_cast<int>(g_game.sceneRecruits.size()), static_cast<int>(g_game.scenePickups.size()), unitStart);
    }
    else
    {
        const int unitStart = static_cast<int>(g_game.footUnits.size());
        if (IsShipwreckSliceIsland(island))
        {
            const XMFLOAT3 wreck = ShipwreckWreckLocal(island);
            const XMFLOAT3 camp = ShipwreckCampLocal(island);
            const XMFLOAT3 reward = ShipwreckRewardLocal(island);
            const XMFLOAT3 shortcut = ShipwreckShortcutLocal(island);
            const std::array<XMFLOAT3, 6> authoredPositions{{
                {wreck.x + 5.0f, GroundY(), wreck.z - 3.0f},
                {camp.x - 4.0f, GroundY(), camp.z - 2.0f},
                {camp.x + 4.5f, GroundY(), camp.z + 2.5f},
                {reward.x - 4.0f, GroundY(), reward.z - 2.0f},
                {reward.x + 4.5f, GroundY(), reward.z + 1.5f},
                {shortcut.x, GroundY(), shortcut.z},
            }};
            for (int i = 0; i < static_cast<int>(authoredPositions.size()); ++i)
            {
                AddPirateUnit(seed, island, i, &authoredPositions[static_cast<size_t>(i)]);
            }
            OffsetSceneRuntimeObjectsToIslandWorld(island, g_game.sceneShopCount, static_cast<int>(g_game.sceneRecruits.size()), static_cast<int>(g_game.scenePickups.size()), unitStart);
            RebuildWorldIslandInteractionColliders(islandIndex);
            return;
        }

        const int enemyCount = island.tier <= 1
            ? 1 + static_cast<int>(RandomRange(seed, 0.0f, 2.0f))
            : 3 + island.tier + static_cast<int>(RandomRange(seed, 0.0f, 3.0f)) + (island.boss ? 2 : 0);
        for (int i = 0; i < enemyCount; ++i)
        {
            const bool treasureGuard = i == 0 || (island.boss && i < 3);
            const bool patrol = !treasureGuard && (i % 3 == 2);
            const XMFLOAT3 center = treasureGuard ? treasureGuardCenterLocal : (patrol ? RandomWorldIslandLocalPoint(seed, island, 0.20f, 0.70f) : campCenterLocal);
            const XMFLOAT3 position = WorldIslandLocalPointNear(seed, island, center, treasureGuard ? island.radius * 0.10f : (patrol ? island.radius * 0.14f : island.radius * 0.20f));
            AddPirateUnit(seed, island, i, &position);
        }
        const int wildlifeCount = static_cast<int>(RandomRange(seed, 0.0f, 2.0f));
        for (int i = 0; i < wildlifeCount; ++i)
        {
            const XMFLOAT3 position = WorldIslandLocalPointNear(seed, island, treasureGuardCenterLocal, island.radius * 0.26f);
            AddWildlifeUnit(seed, islandBack, islandForward, &position);
        }
        OffsetSceneRuntimeObjectsToIslandWorld(island, g_game.sceneShopCount, static_cast<int>(g_game.sceneRecruits.size()), static_cast<int>(g_game.scenePickups.size()), unitStart);
    }
    RebuildWorldIslandInteractionColliders(islandIndex);
}

using FootLimbPlacementCpu = PirateRender::WorldFootActorNonOverrideCpu;
FootLimbPlacementCpu MakeFootLimbPlacementCpu(const XMFLOAT3& root, float yaw,
    float side, float rootY, float rootZ, float pitch, const XMFLOAT3& scale)
{
    const XMFLOAT3 right = ShipRight(yaw);
    const XMFLOAT3 forward = ShipForward(yaw);
    FootLimbPlacementCpu limb;
    limb.position = {
        root.x + right.x * side * scale.x + forward.x * rootZ * scale.z,
        root.y + rootY * scale.y,
        root.z + right.z * side * scale.x + forward.z * rootZ * scale.z};
    limb.rotation = {pitch, CharacterRenderYaw(yaw), 0.0f};
    limb.scale = scale;
    return limb;
}

XMFLOAT3 FootLimbPointToWorldCpu(const XMFLOAT3& root, float yaw, float side,
    float rootY, float rootZ, float pitch, const XMFLOAT3& scale, const XMFLOAT3& localPoint)
{
    const auto limb = MakeFootLimbPlacementCpu(root,yaw,side,rootY,rootZ,pitch,scale);
    XMFLOAT3 worldPoint{};
    XMStoreFloat3(&worldPoint,XMVector3TransformCoord(XMLoadFloat3(&localPoint),
        PirateRender::WorldFootActorPrimitiveWorldCpu(limb)));
    return worldPoint;
}

Object MakeLimbObject(const RenderMesh& mesh, const XMFLOAT3& root, float yaw, float side, float rootY, float rootZ, float pitch, const XMFLOAT3& scale)
{
    const auto placement = MakeFootLimbPlacementCpu(root,yaw,side,rootY,rootZ,pitch,scale);
    Object limb;
    limb.mesh = mesh;
    return PirateRender::MaterializeOriginalObjectCpu41(std::move(limb),
        PirateRender::MakeOriginalFreshOrdinaryObjectCpu43(placement.position,placement.rotation,placement.scale));
}

void AddLimbObject(const RenderMesh& mesh, const XMFLOAT3& root, float yaw, float side, float rootY, float rootZ, float pitch, const XMFLOAT3& scale)
{
    g_dynamicObjects.push_back(MakeLimbObject(mesh, root, yaw, side, rootY, rootZ, pitch, scale));
}

float TrollSpecialProgress(const FootUnit& unit);
float FootUnitRenderYaw(const FootUnit& unit);
float SmoothMeleeProgress(float t);
float FootUnitMeleeCollisionHeight(const FootUnit& unit);
XMFLOAT3 LimbPointToWorld(const RenderMesh& mesh, const XMFLOAT3& root, float yaw, float side, float rootY, float rootZ, float pitch, const XMFLOAT3& scale, const XMFLOAT3& localPoint);

void AppendEnemyAttackWarningPlacementsCpu(
    std::vector<PirateRender::WorldFootActorCuePlacementCpu>& result,
    float cameraYaw,
    const XMFLOAT3& center,
    float scale,
    float progress,
    float timeSeconds,
    float phaseSeed,
    bool unblockable,
    float attackSide,
    float attackAngleOverride = 100.0f)
{
    const float t = Clamp01(progress);
    const float eased = t * t * (3.0f - 2.0f * t);
    const float frequency = 11.0f + t * 25.0f;
    const float pulse = 1.0f + std::sin(timeSeconds * frequency + phaseSeed) * (0.045f + t * 0.035f);
    const float billboardYaw = CharacterRenderYaw(cameraYaw);

    // Broad, broken rings contract toward the strike point. The two opposing
    // rotations create readable anticipation without falling back to an icon.
    PirateRender::WorldFootActorCuePlacementCpu outerHalo;
    outerHalo.kind = PirateRender::WorldFootActorCueKindCpu::WarningHalo;
    outerHalo.position = center;
    outerHalo.rotation = {0.0f, billboardYaw, timeSeconds * (0.34f + t * 0.82f) + phaseSeed};
    const float outerScale = scale * (0.74f - eased * 0.29f) * pulse;
    outerHalo.scale = {outerScale, outerScale, outerScale};
    outerHalo.alphaBlended = true;
    outerHalo.additiveBlended = true;
    outerHalo.renderAfterWeather = true;
    result.push_back(outerHalo);

    PirateRender::WorldFootActorCuePlacementCpu innerHalo = outerHalo;
    innerHalo.rotation.z = -timeSeconds * (0.62f + t * 1.18f) + phaseSeed * 0.47f;
    const float innerScale = scale * (0.42f - eased * 0.15f) * (2.0f - pulse);
    innerHalo.scale = {innerScale, innerScale, innerScale};
    result.push_back(innerHalo);

    // A single diagonal energy cut carries attack direction. A short echo sits
    // behind it, giving the flash volume and motion instead of a flat cross.
    PirateRender::WorldFootActorCuePlacementCpu slash;
    slash.kind = PirateRender::WorldFootActorCueKindCpu::WarningSlash;
    slash.position = center;
    slash.rotation = {
        0.0f,
        billboardYaw,
        std::abs(attackAngleOverride) < 10.0f
            ? attackAngleOverride
            : attackSide * (0.48f - eased * 0.16f) +
                std::sin(phaseSeed) * 0.12f};
    slash.scale = {
        scale * (0.32f + eased * 0.48f),
        scale * (0.23f + eased * 0.16f),
        scale * 0.35f};
    slash.alphaBlended = true;
    slash.additiveBlended = true;
    slash.renderAfterWeather = true;
    result.push_back(slash);

    PirateRender::WorldFootActorCuePlacementCpu slashEcho = slash;
    slashEcho.rotation.z += attackSide * 0.23f;
    slashEcho.scale.x *= 0.58f;
    slashEcho.scale.y *= 0.46f;
    slashEcho.position.y -= scale * 0.055f;
    result.push_back(slashEcho);

    PirateRender::WorldFootActorCuePlacementCpu core;
    core.kind = PirateRender::WorldFootActorCueKindCpu::WarningCore;
    core.position = center;
    core.rotation = {0.0f, billboardYaw, -timeSeconds * (0.48f + t * 1.65f) + phaseSeed};
    const float coreScale = scale * (0.18f + eased * 0.20f) * pulse;
    core.scale = {coreScale, coreScale, coreScale};
    core.alphaBlended = true;
    core.additiveBlended = true;
    core.renderAfterWeather = true;
    result.push_back(core);

    if (unblockable)
    {
        PirateRender::WorldFootActorCuePlacementCpu dangerCore;
        dangerCore.kind = PirateRender::WorldFootActorCueKindCpu::Unblockable;
        dangerCore.position = center;
        dangerCore.rotation = {0.0f, billboardYaw, 0.0f};
        const float dangerScale = scale * (0.30f + eased * 0.11f) * pulse;
        dangerCore.scale = {dangerScale, dangerScale, dangerScale};
        dangerCore.alphaBlended = true;
        dangerCore.additiveBlended = true;
        dangerCore.renderAfterWeather = true;
        result.push_back(dangerCore);
    }

    // Deterministic inward sparks: no persistent emitter allocation, stable
    // under hit-stop, and bounded to six small draw objects per active cue.
    const XMFLOAT3 cameraRight = ShipRight(cameraYaw);
    constexpr int sparkCount = 6;
    for (int i = 0; i < sparkCount; ++i)
    {
        const float sparkPhase = phaseSeed * 1.37f + static_cast<float>(i) * 2.39996f + timeSeconds * (0.42f + static_cast<float>(i % 3) * 0.11f);
        const float radius = scale * (0.60f - eased * 0.40f) *
            (0.88f + std::sin(timeSeconds * 4.2f + static_cast<float>(i)) * 0.12f);
        const float x = std::cos(sparkPhase) * radius;
        const float y = std::sin(sparkPhase) * radius * 0.72f;
        PirateRender::WorldFootActorCuePlacementCpu spark;
        spark.kind = PirateRender::WorldFootActorCueKindCpu::WarningSpark;
        spark.position = {
            center.x + cameraRight.x * x,
            center.y + y,
            center.z + cameraRight.z * x};
        spark.rotation = {0.0f, billboardYaw, sparkPhase + attackSide * 0.22f};
        const float sparkLength = scale * (0.080f + eased * 0.075f) * (i % 2 == 0 ? 1.0f : 0.72f);
        spark.scale = {sparkLength, scale * 0.040f, sparkLength};
        spark.alphaBlended = true;
        spark.additiveBlended = true;
        spark.renderAfterWeather = true;
        result.push_back(spark);
    }
}

std::vector<PirateRender::WorldFootActorCuePlacementCpu> EvaluatePlayerMeleeSoftLockPlacementsCpu(
    const FootUnit& unit, bool active, float timeSeconds, float cameraYaw, const XMFLOAT3& cameraPosition)
{
    std::vector<PirateRender::WorldFootActorCuePlacementCpu> result;
    if (!active) return result;

    const XMFLOAT3 towardCamera = Direction2D(unit.position, cameraPosition);
    const float markerHeight = FootUnitMeleeCollisionHeight(unit) * 0.60f;
    const float pulse = 1.0f + std::sin(timeSeconds * 8.5f) * 0.075f;
    const XMFLOAT3 markerPosition{
        unit.position.x + towardCamera.x * 0.10f,
        unit.position.y + markerHeight,
        unit.position.z + towardCamera.z * 0.10f};

    PirateRender::WorldFootActorCuePlacementCpu halo;
    halo.kind = PirateRender::WorldFootActorCueKindCpu::SoftLock;
    halo.position = markerPosition;
    halo.rotation = {
        0.0f,
        CharacterRenderYaw(cameraYaw),
        timeSeconds * 0.72f};
    const float scale = (IsLargeMonsterKind(unit.kind) ? 0.22f : 0.17f) * pulse;
    halo.scale = {scale, scale, scale};
    halo.alphaBlended = true;
    halo.additiveBlended = true;
    halo.renderAfterWeather = true;
    result.push_back(halo);

    PirateRender::WorldFootActorCuePlacementCpu core = halo;
    core.rotation.z = -timeSeconds * 1.18f;
    core.scale = {scale * 0.43f, scale * 0.43f, scale * 0.43f};
    core.position.x += towardCamera.x * 0.012f;
    core.position.z += towardCamera.z * 0.012f;
    result.push_back(core);
    return result;
}

std::vector<PirateRender::WorldFootActorCuePlacementCpu> EvaluateTrollCuePlacementsCpu(
    const FootUnit& unit, const XMFLOAT3& basePosition, float unitScale, float timeSeconds, float cameraYaw)
{
    std::vector<PirateRender::WorldFootActorCuePlacementCpu> result;
    const bool trollBerserk =
        unit.kind == FootUnitKind::Troll &&
        unit.health > 0 &&
        static_cast<float>(unit.health) <= static_cast<float>(std::max(1, unit.maxHealth)) * 0.30f;
    if (trollBerserk)
    {
        const XMFLOAT3 forward = ShipForward(unit.yaw);
        PirateRender::WorldFootActorCuePlacementCpu eyes;
        eyes.kind = PirateRender::WorldFootActorCueKindCpu::BerserkEye;
        eyes.position = {
            basePosition.x + forward.x * unitScale * 0.34f,
            basePosition.y + unitScale * 1.78f,
            basePosition.z + forward.z * unitScale * 0.34f};
        eyes.rotation = {0.0f, CharacterRenderYaw(unit.yaw), 0.0f};
        const float pulse = 1.0f + std::sin(timeSeconds * 16.0f) * 0.14f;
        eyes.scale = {unitScale * pulse, unitScale * pulse, unitScale * pulse};
        result.push_back(eyes);
    }

    if (unit.executionAvailable && unit.staggerTimer > 0.0f)
    {
        PirateRender::WorldFootActorCuePlacementCpu cue;
        cue.kind = PirateRender::WorldFootActorCueKindCpu::Parry;
        cue.position = {basePosition.x, basePosition.y + unitScale * (unit.postureBreakPose == 2 ? 0.78f : 1.62f), basePosition.z};
        cue.rotation = {0.0f, CharacterRenderYaw(cameraYaw), timeSeconds * 0.46f};
        const float pulse = 0.34f + std::sin(timeSeconds * 10.0f) * 0.035f;
        cue.scale = {pulse, pulse, pulse};
        cue.alphaBlended = true;
        result.push_back(cue);
    }

    const HumanoidAttackTelegraphState basicTelegraph =
        FootUnitBasicAttackTelegraph(unit);
    const bool basicParryCue = basicTelegraph.visible;
    const bool trollParryCue = unit.kind == FootUnitKind::Troll && unit.specialState == 3 && unit.windupTimer > 0.0f;
    const bool unblockableCue = unit.team == UnitTeam::Enemy && unit.windupTimer > 0.0f &&
        (unit.kind == FootUnitKind::PirateBrute || unit.kind == FootUnitKind::Primitive ||
            (unit.kind == FootUnitKind::Troll && (unit.specialState == 2 || unit.specialState == 4)));
    if (basicParryCue)
    {
        const float attackYaw = unit.meleeActionBasisValid
            ? unit.meleeActionYaw
            : unit.yaw;
        const XMFLOAT3 forward = ShipForward(attackYaw);
        const XMFLOAT3 right = ShipRight(attackYaw);
        const bool overhead = basicTelegraph.direction ==
            HumanoidAttackDirection::Overhead;
        const bool thrust = basicTelegraph.direction ==
            HumanoidAttackDirection::Thrust;
        const float lateralOffset = overhead || thrust
            ? 0.0f
            : basicTelegraph.side * unitScale * 0.46f;
        const float forwardOffset = unitScale *
            (thrust ? 0.78f : (overhead ? 0.48f : 0.62f));
        const float heightOffset = unitScale *
            (overhead ? 1.62f : (thrust ? 1.02f : 1.28f));
        const float warningAngle = overhead
            ? 1.32f
            : (thrust
                ? 0.0f
                : basicTelegraph.side *
                    (0.48f - basicTelegraph.progress * 0.16f));
        const XMFLOAT3 warningPosition{
            basePosition.x + forward.x * forwardOffset +
                right.x * lateralOffset,
            basePosition.y + heightOffset,
            basePosition.z + forward.z * forwardOffset +
                right.z * lateralOffset};
        AppendEnemyAttackWarningPlacementsCpu(result, cameraYaw,
            warningPosition,
            unitScale * (overhead ? 0.72f : (thrust ? 0.54f : 0.62f)),
            basicTelegraph.progress,
            timeSeconds,
            unit.position.x * 0.73f + unit.position.z * 0.41f,
            false,
            basicTelegraph.side,
            warningAngle);
    }
    if (trollParryCue)
    {
        const bool trollSweep = true;
        const float cueDuration = FootUnitLegacyWindupDuration(unit);
        const float cueTimer = unit.windupTimer;
        const float attackCueProgress = Clamp01(1.0f - cueTimer / cueDuration);
        const XMFLOAT3 forward = ShipForward(unit.yaw);
        const XMFLOAT3 right = ShipRight(unit.yaw);
        const float side = -1.0f;
        const XMFLOAT3 warningPosition{
            basePosition.x + forward.x * unitScale * (trollSweep ? 0.72f : (0.58f + attackCueProgress * 0.12f)) + right.x * side * unitScale * (trollSweep ? 0.62f : 0.34f),
            basePosition.y + unitScale * (trollSweep ? 1.18f : (0.72f + attackCueProgress * 0.12f)),
            basePosition.z + forward.z * unitScale * (trollSweep ? 0.72f : (0.58f + attackCueProgress * 0.12f)) + right.z * side * unitScale * (trollSweep ? 0.62f : 0.34f)};
        AppendEnemyAttackWarningPlacementsCpu(result, cameraYaw,
            warningPosition,
            unitScale * 0.82f,
            attackCueProgress,
            timeSeconds,
            unit.position.x * 0.73f + unit.position.z * 0.41f,
            false,
            side);
    }
    if (unblockableCue)
    {
        const float unblockableDuration = FootUnitLegacyWindupDuration(unit);
        const float attackCueProgress = Clamp01(1.0f - unit.windupTimer / unblockableDuration);
        AppendEnemyAttackWarningPlacementsCpu(result, cameraYaw,
            {basePosition.x, basePosition.y + 1.70f * unitScale + 0.30f, basePosition.z},
            unitScale * (unit.kind == FootUnitKind::Troll ? 1.04f : 0.78f),
            attackCueProgress,
            timeSeconds,
            unit.position.x * 0.59f + unit.position.z * 0.83f,
            true,
            unit.attackVariant % 2 == 0 ? 1.0f : -1.0f);
    }

    if (unit.kind == FootUnitKind::Troll && unit.fireSuppressionTimer <= 0.0f && unit.health < unit.maxHealth)
    {
        PirateRender::WorldFootActorCuePlacementCpu regen;
        regen.kind = PirateRender::WorldFootActorCueKindCpu::HitSpark;
        regen.position = basePosition;
        regen.position.y += unitScale * 1.36f;
        regen.rotation = {timeSeconds * 3.0f, timeSeconds * 5.0f, 0.0f};
        const float pulse = 0.12f + std::sin(timeSeconds * 6.0f) * 0.035f;
        regen.scale = {pulse, pulse, pulse};
        result.push_back(regen);
    }

    if (unit.kind == FootUnitKind::Troll)
    {
        const float specialProgress = TrollSpecialProgress(unit);
        if ((unit.specialState == 1 || unit.specialState == 2) && specialProgress >= 0.0f)
        {
            const bool groundSlam = unit.specialState == 2;
            const XMFLOAT3 forward = ShipForward(unit.yaw);
            PirateRender::WorldFootActorCuePlacementCpu danger;
            danger.kind = PirateRender::WorldFootActorCueKindCpu::TrollDanger;
            danger.position = groundSlam
                ? XMFLOAT3{basePosition.x + forward.x * 2.35f, basePosition.y + 0.025f, basePosition.z + forward.z * 2.35f}
                : XMFLOAT3{basePosition.x, basePosition.y + 0.025f, basePosition.z};
            danger.rotation = {0.0f, timeSeconds * 0.12f, 0.0f};
            const float radius = groundSlam ? 2.25f : 5.20f;
            const float warningBuild = 0.72f + specialProgress * 0.28f;
            const float warningPulse = 1.0f + std::sin(timeSeconds * (10.0f + specialProgress * 14.0f)) * (0.018f + specialProgress * 0.025f);
            danger.scale = {radius * warningBuild * warningPulse, 1.0f + specialProgress * 0.55f, radius * warningBuild * warningPulse};
            danger.alphaBlended = true;
            result.push_back(danger);
        }
        if (unit.specialState == 1 && specialProgress > 0.42f)
        {
            PirateRender::WorldFootActorCuePlacementCpu ring;
            ring.kind = PirateRender::WorldFootActorCueKindCpu::TrollShockwave;
            ring.position = {basePosition.x, basePosition.y + 0.04f, basePosition.z};
            ring.rotation = {0.0f, timeSeconds * 0.35f, 0.0f};
            const float expansion = (specialProgress - 0.42f) / 0.58f;
            ring.scale = {unitScale * (1.0f + expansion * 5.2f), 1.0f, unitScale * (1.0f + expansion * 5.2f)};
            result.push_back(ring);
        }
        if (unit.specialState == 2 && specialProgress > 0.58f)
        {
            const XMFLOAT3 forward = ShipForward(unit.yaw);
            PirateRender::WorldFootActorCuePlacementCpu ring;
            ring.kind = PirateRender::WorldFootActorCueKindCpu::TrollShockwave;
            ring.position = {basePosition.x + forward.x * unitScale * 2.4f, basePosition.y + 0.04f, basePosition.z + forward.z * unitScale * 2.4f};
            const float expansion = (specialProgress - 0.58f) / 0.42f;
            ring.scale = {unitScale * (0.8f + expansion * 4.4f), 1.0f, unitScale * (0.8f + expansion * 4.4f)};
            result.push_back(ring);
        }
        if (trollBerserk)
        {
            const float pulse = 0.10f + std::sin(timeSeconds * 9.0f) * 0.025f;
            for (int i = 0; i < 3; ++i)
            {
                PirateRender::WorldFootActorCuePlacementCpu ember;
                ember.kind = PirateRender::WorldFootActorCueKindCpu::WarningCore;
                const float phase = timeSeconds * (1.8f + static_cast<float>(i) * 0.25f) + static_cast<float>(i) * 2.1f;
                ember.position = {basePosition.x + std::sin(phase) * unitScale * 0.48f, basePosition.y + unitScale * (0.48f + static_cast<float>(i) * 0.34f), basePosition.z + std::cos(phase) * unitScale * 0.48f};
                ember.scale = {pulse, pulse, pulse};
                result.push_back(ember);
            }
        }
    }
    return result;
}

void MaterializeFootActorCuePlacements(const std::vector<PirateRender::WorldFootActorCuePlacementCpu>& placements)
{
    using Kind = PirateRender::WorldFootActorCueKindCpu;
    for (const auto& placement : placements)
    {
        Object object;
        switch (placement.kind)
        {
        case Kind::BerserkEye: object.mesh = g_trollBerserkEyeMesh; break;
        case Kind::Parry: object.mesh = g_parryCueMesh; break;
        case Kind::NavalWindMageRing: object.mesh = g_parryRingMesh; break;
        case Kind::WarningHalo: object.mesh = g_attackWarningHaloMesh; break;
        case Kind::WarningSlash: object.mesh = g_attackWarningSlashMesh; break;
        case Kind::WarningCore: object.mesh = g_attackWarningMesh; break;
        case Kind::Unblockable: object.mesh = g_unblockableWarningMesh; break;
        case Kind::WarningSpark: object.mesh = g_attackWarningSparkMesh; break;
        case Kind::HitSpark: object.mesh = g_hitEffectMesh; break;
        case Kind::TrollDanger: object.mesh = g_trollDangerVolumeMesh; break;
        case Kind::TrollShockwave: object.mesh = g_trollShockwaveMesh; break;
        case Kind::SoftLock: object.mesh = g_meleeSoftLockMesh; break;
        default: throw std::runtime_error("FootActor cue materialization kind is invalid.");
        }
        object=PirateRender::MaterializeOriginalObjectCpu41(std::move(object),
            PirateRender::CaptureWorldFootActorCueObjectCpu79i(placement));
        g_dynamicObjects.push_back(object);
    }
}

void AddEnemyAttackWarningFx(
    const XMFLOAT3& center,
    float scale,
    float progress,
    float timeSeconds,
    float phaseSeed,
    bool unblockable,
    float attackSide,
    float attackAngleOverride = 100.0f)
{
    std::vector<PirateRender::WorldFootActorCuePlacementCpu> placements;
    AppendEnemyAttackWarningPlacementsCpu(placements, g_game.camera.yaw, center, scale, progress,
        timeSeconds, phaseSeed, unblockable, attackSide, attackAngleOverride);
    MaterializeFootActorCuePlacements(placements);
}

std::vector<PirateRender::WorldFootActorCuePlacementCpu> FootUnitRigWarningPlacementsCpu(
    const FootUnit& unit, bool monster, const XMFLOAT3& visualRoot, const XMFLOAT3& scale, float timeSeconds)
{
    std::vector<PirateRender::WorldFootActorCuePlacementCpu> placements;
    if (!monster || !(unit.windupTimer > 0.0f) || unit.specialState < 20) return placements;
    const bool unblockable = unit.kind == FootUnitKind::AnchorOgre &&
        (unit.specialState == 30 || unit.specialState == 32);
    const float cueDuration = FootUnitLegacyWindupDuration(unit);
    const float attackCueProgress = Clamp01(1.0f - unit.windupTimer / cueDuration);
    AppendEnemyAttackWarningPlacementsCpu(placements,g_game.camera.yaw,
        {visualRoot.x,visualRoot.y+scale.y*1.75f,visualRoot.z},
        std::max(0.62f,scale.y*(unblockable ? 1.18f : 0.92f)),attackCueProgress,timeSeconds,
        unit.position.x*0.67f+unit.position.z*0.37f+static_cast<float>(unit.specialState)*0.13f,
        unblockable,unit.attackVariant % 2 == 0 ? 1.0f : -1.0f,100.0f);
    return placements;
}

bool FootActorMeleeSoftLockActiveCpu(const FootUnit& unit)
{
    return !(!g_game.playerMeleeActive || g_game.playerMeleeAssistTarget < 0 ||
        g_game.playerMeleeAssistTarget >= static_cast<int>(g_game.footUnits.size()) ||
        &unit != &g_game.footUnits[static_cast<size_t>(g_game.playerMeleeAssistTarget)] ||
        !IsHostileToCrew(unit));
}

void AddPlayerMeleeSoftLockMarker(const FootUnit& unit, float timeSeconds)
{
    if(PirateControlledCreature::OwnsPlayer())return;
    MaterializeFootActorCuePlacements(EvaluatePlayerMeleeSoftLockPlacementsCpu(unit,
        FootActorMeleeSoftLockActiveCpu(unit),timeSeconds,g_game.camera.yaw,g_game.camera.position));
}

void AddTrollCueObjects(const FootUnit& unit, const XMFLOAT3& basePosition, float unitScale, float timeSeconds)
{
    MaterializeFootActorCuePlacements(EvaluateTrollCuePlacementsCpu(unit,basePosition,unitScale,
        timeSeconds,g_game.camera.yaw));
}

XMFLOAT3 LimbPointToWorld(const RenderMesh& mesh, const XMFLOAT3& root, float yaw, float side, float rootY, float rootZ, float pitch, const XMFLOAT3& scale, const XMFLOAT3& localPoint);
float SmoothMeleeProgress(float t);
float FootUnitRenderYaw(const FootUnit& unit);
void CaptureBladeTrailFromWeapon(
    WeaponTrail& trail,
    const Object& weapon,
    WeaponFamily family,
    int itemIndex,
    bool active,
    bool critical,
    int emissionSerial = -1);

float TrollSpecialProgress(const FootUnit& unit)
{
    if (unit.kind != FootUnitKind::Troll || unit.specialState == 0)
    {
        return -1.0f;
    }
    const float duration = FootUnitLegacyWindupDuration(unit);
    return Clamp01(1.0f - unit.windupTimer / std::max(duration, 0.001f));
}

struct TrollLimbPoseCpu
{
    float yaw=0,progress=0,leftArm=0,rightArm=0,leftLeg=0,rightLeg=0;
    int state=0;
    bool berserk=false;
    XMFLOAT3 forward{},animatedRoot{};
};
TrollLimbPoseCpu EvaluateTrollLimbPoseCpu(const FootUnit& unit, const XMFLOAT3& root,
    const XMFLOAT3& scale, float timeSeconds)
{
    const float yaw = FootUnitRenderYaw(unit);
    const XMFLOAT3 forward = ShipForward(yaw);
    const XMFLOAT3 right = ShipRight(yaw);
    const bool berserk = unit.health > 0 && static_cast<float>(unit.health) <= static_cast<float>(std::max(1, unit.maxHealth)) * 0.30f;
    const float walk = unit.moving ? std::sin(unit.moveAnim) : 0.0f;
    const float idle = std::sin(timeSeconds * (berserk ? 5.4f : 2.2f) + root.x * 0.17f) * 0.055f;
    const float progress = TrollSpecialProgress(unit);
    const int state = unit.specialState;
    float leftArm = 0.18f + walk * 0.48f + idle;
    float rightArm = -0.18f - walk * 0.48f - idle;
    float leftLeg = -walk * 0.58f;
    float rightLeg = walk * 0.58f;
    float bodyDip = 0.0f;

    if (progress >= 0.0f)
    {
        const float rise = SmoothMeleeProgress(Clamp01(progress / 0.62f));
        const float release = SmoothMeleeProgress(Clamp01((progress - 0.58f) / 0.42f));
        switch (state)
        {
        case 1:
            leftArm = -0.35f - rise * 0.70f;
            rightArm = -0.35f - rise * 0.70f;
            leftLeg = -0.20f;
            rightLeg = 0.20f;
            bodyDip = -std::sin(progress * kPi) * 0.10f;
            break;
        case 2:
            leftArm = 0.42f + rise * 1.52f - release * 2.42f;
            rightArm = 0.62f + rise * 1.68f - release * 2.76f;
            leftLeg = -0.46f + release * 0.66f;
            rightLeg = 0.40f - release * 0.58f;
            bodyDip = -rise * 0.06f + release * -0.38f;
            break;
        case 3:
            leftArm = 0.20f + rise * 0.78f - release * 0.72f;
            rightArm = 1.72f - release * 2.06f;
            leftLeg = 0.38f - release * 0.68f;
            rightLeg = -0.34f + release * 0.62f;
            bodyDip = -std::sin(progress * kPi) * 0.12f;
            break;
        case 4:
            leftArm = 0.18f + rise * 0.92f - release * 0.72f;
            rightArm = 0.18f + rise * 0.92f - release * 0.72f;
            leftLeg = -0.22f;
            rightLeg = 0.22f;
            bodyDip = -rise * 0.12f + release * 0.20f;
            break;
        case 5:
            // Dig with both hands, tear the rock free, then drive the throwing
            // shoulder far behind the head before release.
            leftArm = -0.82f + rise * 2.18f - release * 0.72f;
            rightArm = -1.02f + rise * 2.82f - release * 2.44f;
            leftLeg = -0.42f + rise * 0.18f;
            rightLeg = 0.38f - release * 0.34f;
            bodyDip = -0.28f * (1.0f - rise) + release * 0.16f;
            break;
        default: break;
        }
    }

    const XMFLOAT3 animatedRoot{root.x, root.y + bodyDip * scale.y, root.z};
    return {yaw,progress,leftArm,rightArm,leftLeg,rightLeg,state,berserk,forward,animatedRoot};
}

struct TrollAttachmentPlacementsCpu
{
    PirateRender::WorldFootActorNonOverrideCpu weapon;
    std::optional<PirateRender::WorldFootActorNonOverrideCpu> heldRock;
};
TrollAttachmentPlacementsCpu EvaluateTrollAttachmentPlacementsCpu(
    const TrollLimbPoseCpu& pose, const XMFLOAT3& scale, float timeSeconds)
{
    const auto& animatedRoot = pose.animatedRoot;
    const auto& forward = pose.forward;
    const float yaw = pose.yaw, rightArm = pose.rightArm;
    const XMFLOAT3 hand = FootLimbPointToWorldCpu(animatedRoot,yaw,0.34f,0.78f,0.0f,rightArm,scale,{0.0f,-0.48f,0.0f});
    TrollAttachmentPlacementsCpu result;
    auto& weapon = result.weapon;
    weapon.position = {hand.x + forward.x * 0.16f * scale.x, hand.y + 0.08f * scale.y, hand.z + forward.z * 0.16f * scale.z};
    weapon.rotation = {-1.72f + rightArm * 0.38f, CharacterRenderYaw(yaw), -0.18f};
    weapon.scale = ApplyEditorScale({scale.x * 1.12f, scale.y * 1.12f, scale.z * 1.12f}, EditorTarget::MeleeWeapon);
    if (pose.state == 5 && pose.progress >= 0.0f && pose.progress < 0.96f)
    {
        const float lift = SmoothMeleeProgress(Clamp01((pose.progress - 0.16f) / 0.48f));
        const XMFLOAT3 leftHand = FootLimbPointToWorldCpu(animatedRoot,yaw,-0.34f,0.78f,0.0f,pose.leftArm,scale,{0.0f,-0.48f,0.0f});
        PirateRender::WorldFootActorNonOverrideCpu rock;
        rock.position = {
            (hand.x + leftHand.x) * 0.5f + forward.x * scale.x * (0.28f - lift * 0.16f),
            (hand.y + leftHand.y) * 0.5f - (1.0f - lift) * scale.y * 0.38f,
            (hand.z + leftHand.z) * 0.5f + forward.z * scale.z * (0.28f - lift * 0.16f)};
        rock.rotation = {timeSeconds * 0.32f, timeSeconds * 0.48f, timeSeconds * 0.21f};
        const float rockScale = scale.x * (0.78f + lift * 0.22f);
        rock.scale = {rockScale, rockScale * 0.86f, rockScale};
        result.heldRock = rock;
    }
    return result;
}

void AddTrollAnimatedLimbs(FootUnit& unit, const XMFLOAT3& root, const XMFLOAT3& scale, float timeSeconds, int meleeItemIndex)
{
    const auto sampled = EvaluateTrollLimbPoseCpu(unit,root,scale,timeSeconds);
    const float yaw=sampled.yaw,progress=sampled.progress,leftArm=sampled.leftArm,rightArm=sampled.rightArm;
    const float leftLeg=sampled.leftLeg,rightLeg=sampled.rightLeg;
    const int state=sampled.state;
    const bool berserk=sampled.berserk;
    const XMFLOAT3 animatedRoot=sampled.animatedRoot;
    AddLimbObject(g_trollArmMesh, animatedRoot, yaw, -0.34f, 0.78f, 0.0f, leftArm, scale);
    AddLimbObject(g_trollArmMesh, animatedRoot, yaw, 0.34f, 0.78f, 0.0f, rightArm, scale);
    AddLimbObject(g_trollLegMesh, animatedRoot, yaw, -0.16f, 0.34f, 0.0f, leftLeg, scale);
    AddLimbObject(g_trollLegMesh, animatedRoot, yaw, 0.16f, 0.34f, 0.0f, rightLeg, scale);

    const auto attachments = EvaluateTrollAttachmentPlacementsCpu(sampled,scale,timeSeconds);
    Object weapon;
    weapon.mesh = MeleeDisplayMeshForItem(meleeItemIndex);
    weapon=PirateRender::MaterializeOriginalObjectCpu41(std::move(weapon),
        PirateRender::MakeOriginalFreshOrdinaryObjectCpu43(attachments.weapon.position,attachments.weapon.rotation,attachments.weapon.scale));
    g_dynamicObjects.push_back(weapon);
    const bool trollTrailActive = progress >= 0.0f && progress > 0.48f && progress < 0.92f &&
        (state == 2 || state == 3 || state == 5);
    CaptureBladeTrailFromWeapon(unit.weaponTrail, weapon, WeaponFamily::Heavy, meleeItemIndex, trollTrailActive, berserk);

    if (attachments.heldRock)
    {
        Object rock;
        rock.mesh = g_explosionStoneDebrisMesh;
        rock=PirateRender::MaterializeOriginalObjectCpu41(std::move(rock),
            PirateRender::MakeOriginalFreshOrdinaryObjectCpu43(attachments.heldRock->position,attachments.heldRock->rotation,attachments.heldRock->scale));
        g_dynamicObjects.push_back(rock);
    }
}

XMFLOAT3 LimbPointToWorld(const RenderMesh& mesh, const XMFLOAT3& root, float yaw, float side, float rootY, float rootZ, float pitch, const XMFLOAT3& scale, const XMFLOAT3& localPoint)
{
    (void)mesh; // The original non-override transform never depended on mesh.
    return FootLimbPointToWorldCpu(root,yaw,side,rootY,rootZ,pitch,scale,localPoint);
}

XMFLOAT3 TransformWeaponTrailPoint(const Object& weapon, const XMFLOAT3& localPoint)
{
    return PirateRender::TransformBladeWeaponPointCpu(ObjectWorld(weapon),localPoint);
}

float MeleeWeaponTrailRootHeightCpu(WeaponFamily family)
{
    return family == WeaponFamily::Long ? 0.68f : (family == WeaponFamily::Heavy ? 0.48f : 0.42f);
}

float MeleeWeaponTrailTipHeight(WeaponFamily family, int itemIndex)
{
    if (family == WeaponFamily::Long)
    {
        return 1.58f;
    }
    if (family == WeaponFamily::Heavy)
    {
        return 1.02f;
    }
    if (family == WeaponFamily::LightBlade)
    {
        const bool dueling = IsValidItemIndex(itemIndex) && ItemNameHas(Item(itemIndex), "DUELING");
        return dueling ? 1.08f : 0.89f;
    }
    const bool longCutlass = IsValidItemIndex(itemIndex) &&
        (ItemNameHas(Item(itemIndex), "KINGS") || ItemNameHas(Item(itemIndex), "SABER"));
    return longCutlass ? 1.30f : 1.16f;
}

XMFLOAT3 MeleeWeaponFireTipLocalCpu(float localBoundsMaxY, WeaponFamily family, int itemIndex)
{
    // Match MakeMeleeWeaponMesh/AddCutlassBlade, including the rotated tip.
    // Combat and trail endpoints deliberately retain their authored reach.
    XMFLOAT3 localTip{0.0f, localBoundsMaxY, 0.0f};
    if (family == WeaponFamily::Cutlass && IsValidItemIndex(itemIndex))
    {
        const ItemDef& item = Item(itemIndex);
        const float length = ItemNameHas(item, "KINGS") ? 0.96f : (ItemNameHas(item, "SABER") ? 0.86f : 0.76f);
        localTip.x = 0.10f + std::sin(0.10f) * length * 0.12f;
    }
    return localTip;
}

XMFLOAT3 MeleeWeaponFireTip(const Object& weapon, WeaponFamily family, int itemIndex)
{
    return TransformWeaponTrailPoint(weapon,MeleeWeaponFireTipLocalCpu(weapon.mesh.localBoundsMaxY,family,itemIndex));
}

PirateRender::BladeWeaponAttachmentPointsCpu CaptureBladeWeaponAttachmentPointsCpu(
    const XMMATRIX& world,float localBoundsMaxY,WeaponFamily family,int itemIndex)
{
    PirateRender::BladeWeaponAttachmentPointsCpu points;
    points.localRoot={0.0f,MeleeWeaponTrailRootHeightCpu(family),0.0f};
    points.localTip={0.0f,MeleeWeaponTrailTipHeight(family,itemIndex),0.0f};
    points.localFireTip=MeleeWeaponFireTipLocalCpu(localBoundsMaxY,family,itemIndex);
    points.worldRoot=PirateRender::TransformBladeWeaponPointCpu(world,points.localRoot);
    points.worldTip=PirateRender::TransformBladeWeaponPointCpu(world,points.localTip);
    points.worldFireTip=PirateRender::TransformBladeWeaponPointCpu(world,points.localFireTip);
    return points;
}

void ConfigureBladeTrail(WeaponTrail& trail, WeaponFamily family, bool critical)
{
    trail.kind = WeaponTrailKind::Blade;
    trail.maxSegmentLength = family == WeaponFamily::LightBlade ? 0.045f : (family == WeaponFamily::Heavy ? 0.080f : 0.060f);
    trail.width = 0.0f;
    trail.lifetime = family == WeaponFamily::LightBlade ? 0.13f : (family == WeaponFamily::Heavy ? 0.26f : (family == WeaponFamily::Long ? 0.20f : 0.17f));
    trail.intensity = critical ? 1.45f : (family == WeaponFamily::Heavy ? 1.22f : 1.0f);
    trail.rootColor = family == WeaponFamily::Heavy ? Color(0.96f, 0.24f, 0.04f) : Color(0.26f, 0.58f, 1.0f);
    trail.tipColor = critical ? Color(1.0f, 0.98f, 0.82f) : Color(1.0f, 0.84f, 0.28f);
}

void AppendWeaponTrailSection(WeaponTrail& trail, const XMFLOAT3& root, const XMFLOAT3& tip)
{
    if (trail.sampleCount >= static_cast<int>(trail.samples.size()))
    {
        trail.sampleHead = (trail.sampleHead + 1) % static_cast<int>(trail.samples.size());
        --trail.sampleCount;
    }
    const int physicalIndex = WeaponTrailPhysicalIndex(trail, trail.sampleCount);
    trail.samples[static_cast<size_t>(physicalIndex)] = {root, tip, 0.0f, trail.lifetime};
    ++trail.sampleCount;
}

void AddWeaponTrailSample(WeaponTrail& trail, const XMFLOAT3& root, const XMFLOAT3& tip)
{

    if (!trail.initialized || trail.sampleCount <= 0)
    {
        trail.sampleHead = 0;
        trail.sampleCount = 0;
        AppendWeaponTrailSection(trail, root, tip);
        trail.initialized = true;
        return;
    }

    const WeaponTrailSample last = WeaponTrailSampleAt(trail, trail.sampleCount - 1);
    const float rootDx = root.x - last.rootPosition.x;
    const float rootDy = root.y - last.rootPosition.y;
    const float rootDz = root.z - last.rootPosition.z;
    const float tipDx = tip.x - last.tipPosition.x;
    const float tipDy = tip.y - last.tipPosition.y;
    const float tipDz = tip.z - last.tipPosition.z;
    const float distance = std::max(
        std::sqrt(rootDx * rootDx + rootDy * rootDy + rootDz * rootDz),
        std::sqrt(tipDx * tipDx + tipDy * tipDy + tipDz * tipDz));
    if (distance <= 0.0005f)
    {
        return;
    }
    const int steps = std::clamp(static_cast<int>(std::ceil(distance / std::max(trail.maxSegmentLength, 0.01f))), 1, 12);
    for (int step = 1; step <= steps; ++step)
    {
        const float t = static_cast<float>(step) / static_cast<float>(steps);
        AppendWeaponTrailSection(
            trail,
            {last.rootPosition.x + rootDx * t, last.rootPosition.y + rootDy * t, last.rootPosition.z + rootDz * t},
            {last.tipPosition.x + tipDx * t, last.tipPosition.y + tipDy * t, last.tipPosition.z + tipDz * t});
    }
}

void AddWeaponTrailTransformSample(
    WeaponTrail& trail,
    const XMMATRIX& currentTransform,
    const XMFLOAT3& localRoot,
    const XMFLOAT3& localTip)
{
    const auto transformPoint = [](const XMFLOAT3& point, const XMMATRIX& transform)
    {
        XMFLOAT3 result{};
        XMStoreFloat3(&result, XMVector3TransformCoord(XMLoadFloat3(&point), transform));
        return result;
    };

    if (!trail.previousWeaponTransformValid)
    {
        if (trail.sampleCount >= 2)
        {
            WeaponTrail detached = trail;
            detached.emitting = false;
            detached.previousWeaponTransformValid = false;
            g_game.detachedWeaponTrails.push_back(detached);
        }
        // A single surviving point is not useful as a detached ribbon either,
        // but keeping it would draw a long bridge into the next attack.
        trail.sampleHead = 0;
        trail.sampleCount = 0;
        trail.initialized = false;
        AddWeaponTrailSample(trail, transformPoint(localRoot, currentTransform), transformPoint(localTip, currentTransform));
        XMStoreFloat4x4(&trail.previousWeaponTransform, currentTransform);
        trail.previousWeaponTransformValid = true;
        return;
    }

    const XMMATRIX previousTransform = XMLoadFloat4x4(&trail.previousWeaponTransform);
    XMVECTOR previousScale{};
    XMVECTOR previousRotation{};
    XMVECTOR previousTranslation{};
    XMVECTOR currentScale{};
    XMVECTOR currentRotation{};
    XMVECTOR currentTranslation{};
    const bool decomposed = XMMatrixDecompose(&previousScale, &previousRotation, &previousTranslation, previousTransform) &&
        XMMatrixDecompose(&currentScale, &currentRotation, &currentTranslation, currentTransform);
    if (!decomposed)
    {
        AddWeaponTrailSample(trail, transformPoint(localRoot, currentTransform), transformPoint(localTip, currentTransform));
        XMStoreFloat4x4(&trail.previousWeaponTransform, currentTransform);
        return;
    }

    const XMFLOAT3 previousTip = transformPoint(localTip, previousTransform);
    const XMFLOAT3 currentTip = transformPoint(localTip, currentTransform);
    const XMFLOAT3 previousRoot = transformPoint(localRoot, previousTransform);
    const XMFLOAT3 currentRoot = transformPoint(localRoot, currentTransform);
    const auto pointDistance = [](const XMFLOAT3& a, const XMFLOAT3& b)
    {
        const float dx = b.x - a.x;
        const float dy = b.y - a.y;
        const float dz = b.z - a.z;
        return std::sqrt(dx * dx + dy * dy + dz * dz);
    };
    const float distance = std::max(pointDistance(previousTip, currentTip), pointDistance(previousRoot, currentRoot));
    const int steps = std::clamp(
        static_cast<int>(std::ceil(distance / std::max(trail.maxSegmentLength, 0.01f))),
        1,
        24);
    for (int step = 1; step <= steps; ++step)
    {
        const float t = static_cast<float>(step) / static_cast<float>(steps);
        const XMVECTOR scale = XMVectorLerp(previousScale, currentScale, t);
        const XMVECTOR rotation = XMQuaternionSlerp(previousRotation, currentRotation, t);
        const XMVECTOR translation = XMVectorLerp(previousTranslation, currentTranslation, t);
        const XMMATRIX transform = XMMatrixScalingFromVector(scale) *
            XMMatrixRotationQuaternion(rotation) *
            XMMatrixTranslationFromVector(translation);
        AppendWeaponTrailSection(trail, transformPoint(localRoot, transform), transformPoint(localTip, transform));
    }
    trail.initialized = true;
    XMStoreFloat4x4(&trail.previousWeaponTransform, currentTransform);
}

void AgeWeaponTrail(WeaponTrail& trail, float dt)
{
    for (int i = 0; i < trail.sampleCount; ++i)
    {
        WeaponTrailSampleAt(trail, i).age += dt;
    }
    while (trail.sampleCount > 0)
    {
        const WeaponTrailSample& oldest = WeaponTrailSampleAt(trail, 0);
        if (oldest.age < std::max(oldest.life, 0.001f)) break;
        trail.sampleHead = (trail.sampleHead + 1) % static_cast<int>(trail.samples.size());
        --trail.sampleCount;
    }
    if (trail.sampleCount <= 0 && !trail.emitting)
    {
        trail.sampleHead = 0;
        trail.initialized = false;
    }
}

void BeginWeaponTrailFrame(float dt)
{
    AgeWeaponTrail(g_game.playerWeaponTrail, dt);
    g_game.playerWeaponTrail.emitting = false;
    for (FootUnit& unit : g_game.footUnits)
    {
        AgeWeaponTrail(unit.weaponTrail, dt);
        unit.weaponTrail.emitting = false;
    }
    for (WeaponTrail& trail : g_game.detachedWeaponTrails)
    {
        AgeWeaponTrail(trail, dt);
        trail.emitting = false;
    }
    g_game.detachedWeaponTrails.erase(
        std::remove_if(
            g_game.detachedWeaponTrails.begin(),
            g_game.detachedWeaponTrails.end(),
            [](const WeaponTrail& trail) { return trail.sampleCount < 2;
}),
        g_game.detachedWeaponTrails.end());
}

template<class OriginalSources>
bool PlayerMeleeTrailWindowActiveOriginalCpu(const OriginalSources& sources)
{
    if (!sources.State().playerMeleeActive || !sources.State().playerMeleeArmed || !IsValidItemIndex(sources.State().playerMeleeItemIndex))
    {
        return false;
    }
    const ItemDef& weapon = Item(sources.State().playerMeleeItemIndex);
    const WeaponActionStep& step = PlayerWeaponActionStep(sources.State().playerWeaponAction, weapon, true, sources.State().playerMeleeComboIndex);
    const float start = std::max(0.0f, PlayerMeleeStartupSecondsOriginalCpu(sources.State(), step) - 0.025f);
    const float end = start + PlayerMeleeActiveSecondsOriginalCpu(sources.State(), step) + 0.065f;
    return sources.State().playerMeleeTimer >= start && sources.State().playerMeleeTimer <= end;
}

bool PlayerMeleeTrailWindowActive()
{
    PlayerHeldSelectionDefaultSourcesCpu sources;
    return PlayerMeleeTrailWindowActiveOriginalCpu(sources);
}

// Same gameplay commit from a CPU transform, without fabricating a DX11
// Object/RenderMesh. The original DX11 wrapper and native render owner share it.
void CaptureBladeTrailFromWorldCpu(
    WeaponTrail& trail,const XMMATRIX& weaponWorld,float localBoundsMaxY,bool firstPersonViewmodel,
    WeaponFamily family,int itemIndex,bool active,bool critical,int emissionSerial)
{
    const float tipHeight = MeleeWeaponTrailTipHeight(family, itemIndex);
    const float rootHeight = MeleeWeaponTrailRootHeightCpu(family);
    if (&trail == &g_game.playerWeaponTrail)
    {
        const auto points=CaptureBladeWeaponAttachmentPointsCpu(weaponWorld,localBoundsMaxY,family,itemIndex);
        g_game.playerRenderedBladeRoot = points.worldRoot;
        g_game.playerRenderedBladeTip = points.worldTip;
        g_game.bladeFireVisualTips[0] = points.worldFireTip;
        g_game.playerRenderedBladeValid = true;
        g_game.playerRenderedBladeFirstPerson = firstPersonViewmodel;
        g_game.playerRenderedBladeAttackSerial = emissionSerial;
    }
    if (!active)
    {
        trail.emitting = false;
        trail.previousWeaponTransformValid = false;
        return;
    }
    if (emissionSerial >= 0 && trail.emissionSerial != emissionSerial)
    {
        if (trail.sampleCount >= 2)
        {
            WeaponTrail detached = trail;
            detached.emitting = false;
            g_game.detachedWeaponTrails.push_back(detached);
        }
        trail = WeaponTrail{};
        trail.emissionSerial = emissionSerial;
    }
    ConfigureBladeTrail(trail, family, critical);
    if (&trail == &g_game.playerWeaponTrail)
    {
        if (PlayerFireEnchantActive())
        {
            trail.element = WeaponTrailElement::Fire;
            trail.maxSegmentLength = std::min(trail.maxSegmentLength, 0.042f);
            trail.lifetime = std::max(trail.lifetime, 0.22f);
            trail.intensity *= 1.42f;
            trail.rootColor = Color(1.0f, 0.16f, 0.015f);
            trail.tipColor = Color(1.0f, 0.88f, 0.12f);
        }
        else if (g_game.playerLightningEnchantTimer > 0.0f)
        {
            trail.element = WeaponTrailElement::Lightning;
            trail.maxSegmentLength = std::min(trail.maxSegmentLength, 0.030f);
            trail.lifetime = std::min(trail.lifetime, 0.09f);
            trail.intensity *= 0.90f;
            trail.rootColor = Color(0.52f, 0.64f, 0.82f);
            trail.tipColor = Color(0.90f, 0.96f, 1.0f);
        }
        else
        {
            trail.element = WeaponTrailElement::None;
        }
    }
    trail.emitting = true;
    AddWeaponTrailTransformSample(
        trail,
        weaponWorld,
        {0.0f, rootHeight, 0.0f},
        {0.0f, tipHeight, 0.0f});
}

void CaptureBladeTrailFromWeapon(
    WeaponTrail& trail,
    const Object& weapon,
    WeaponFamily family,
    int itemIndex,
    bool active,
    bool critical,
    int emissionSerial)
{
    CaptureBladeTrailFromWorldCpu(trail,ObjectWorld(weapon),weapon.mesh.localBoundsMaxY,
        weapon.firstPersonViewmodel,family,itemIndex,active,critical,emissionSerial);
}

void PublishFirstPersonGuardBladeFromWorldCpu(
    const XMMATRIX& weaponWorld,float localBoundsMaxY,WeaponFamily family,int itemIndex)
{
    const auto points=CaptureBladeWeaponAttachmentPointsCpu(weaponWorld,localBoundsMaxY,family,itemIndex);
    g_game.playerRenderedBladeRoot=points.worldRoot;
    g_game.playerRenderedBladeTip=points.worldTip;
    g_game.bladeFireVisualTips[0]=points.worldFireTip;
    g_game.playerRenderedBladeValid=true;
    g_game.playerRenderedBladeFirstPerson=true;
    g_game.playerRenderedBladeAttackSerial=-1;
}

void ConfigureProjectileTrail(WeaponTrail& trail, WeaponTrailKind kind, const XMFLOAT3& color, float width, float lifetime, float intensity)
{
    trail.kind = kind;
    trail.maxSegmentLength = kind == WeaponTrailKind::Arrow ? 0.12f : 0.18f;
    trail.width = width;
    trail.lifetime = lifetime;
    trail.intensity = intensity;
    trail.rootColor = {color.x * 0.28f, color.y * 0.34f, color.z * 0.42f};
    trail.tipColor = color;
    trail.emitting = true;
    if (trail.initialized && trail.sampleCount > 0)
    {
        const WeaponTrailSample& last = WeaponTrailSampleAt(trail, trail.sampleCount - 1);
        const float dx = last.tipPosition.x - last.rootPosition.x;
        const float dy = last.tipPosition.y - last.rootPosition.y;
        const float dz = last.tipPosition.z - last.rootPosition.z;
        const float currentWidth = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (currentWidth > width * 3.0f)
        {
            trail.sampleCount = 0;
            trail.sampleHead = 0;
            trail.initialized = false;
        }
    }
}

void CaptureProjectileRibbon(
    WeaponTrail& trail,
    const XMFLOAT3& previousPosition,
    const XMFLOAT3& position,
    const XMFLOAT3& velocity,
    WeaponTrailKind kind,
    const XMFLOAT3& color,
    float width,
    float lifetime,
    float intensity)
{
    ConfigureProjectileTrail(trail, kind, color, width, lifetime, intensity);
    XMVECTOR direction = XMLoadFloat3(&velocity);
    if (XMVectorGetX(XMVector3LengthSq(direction)) <= 0.000001f)
    {
        return;
    }
    direction = XMVector3Normalize(direction);
    XMVECTOR side = XMVector3Cross(direction, XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f));
    if (XMVectorGetX(XMVector3LengthSq(side)) <= 0.000001f)
    {
        side = XMVector3Cross(direction, XMVectorSet(1.0f, 0.0f, 0.0f, 0.0f));
    }
    side = XMVectorScale(XMVector3Normalize(side), width);
    XMFLOAT3 sideOffset{};
    XMStoreFloat3(&sideOffset, side);
    const XMFLOAT3 root{position.x - sideOffset.x, position.y - sideOffset.y, position.z - sideOffset.z};
    const XMFLOAT3 tip{position.x + sideOffset.x, position.y + sideOffset.y, position.z + sideOffset.z};
    if (!trail.initialized)
    {
        AddWeaponTrailSample(
            trail,
            {previousPosition.x - sideOffset.x, previousPosition.y - sideOffset.y, previousPosition.z - sideOffset.z},
            {previousPosition.x + sideOffset.x, previousPosition.y + sideOffset.y, previousPosition.z + sideOffset.z});
    }
    AddWeaponTrailSample(trail, root, tip);
}

void DetachFinishedTrail(WeaponTrail& trail)
{
    if (trail.sampleCount >= 2)
    {
        trail.emitting = false;
        g_game.detachedWeaponTrails.push_back(trail);
    }
    trail = WeaponTrail{};
}

CpuMesh BuildWeaponTrailMesh(const WeaponTrail& trail)
{
    auto mesh=PirateRender::BuildWeaponTrailMeshCpu<CpuMesh>(trail);
    mesh.collisionBoxes.clear();
    return mesh;
}

#include "rendering/effects/pirate_weapon_lightning.h"

template<class Emit>
void EmitWeaponTrailRenderOriginalsCpu(Emit&& emit)
{
    size_t meshIndex = 0;
    const auto emitTrail = [&meshIndex,&emit](const WeaponTrail& trail, bool firstPersonViewmodel,
        PirateRender::WorldWeaponTrailOriginCpu origin,size_t sourceOrdinal,bool fireEcho)
    {
        if (trail.sampleCount < 2 || meshIndex >= kWeaponTrailRenderMeshCount)
        {
            return;
        }
        const auto originalObject=PirateRender::CaptureOriginalWeaponTrailObjectCpu79u(
            firstPersonViewmodel,trail.kind==WeaponTrailKind::CannonSmoke);
        emit(trail,firstPersonViewmodel,origin,sourceOrdinal,fireEcho,meshIndex++,originalObject);
    };
    const auto addTrail = [&emitTrail](const WeaponTrail& trail,
        PirateRender::WorldWeaponTrailOriginCpu origin,size_t sourceOrdinal,bool firstPersonViewmodel = false)
    {
        emitTrail(trail, firstPersonViewmodel,origin,sourceOrdinal,false);
        if (trail.element == WeaponTrailElement::None || trail.element == WeaponTrailElement::Lightning || trail.sampleCount < 2)
        {
            return;
        }

        WeaponTrail echo = trail;
        echo.intensity *= trail.element == WeaponTrailElement::Fire ? 0.46f : 0.58f;
        echo.rootColor = trail.element == WeaponTrailElement::Fire
            ? Color(0.82f, 0.045f, 0.005f)
            : Color(0.02f, 0.12f, 0.82f);
        echo.tipColor = trail.element == WeaponTrailElement::Fire
            ? Color(1.0f, 0.46f, 0.035f)
            : Color(0.40f, 0.86f, 1.0f);
        for (int i = 0; i < echo.sampleCount; ++i)
        {
            WeaponTrailSample& sample = WeaponTrailSampleAt(echo, i);
            const float phase = static_cast<float>(i) * 2.71f + static_cast<float>(std::max(0, echo.emissionSerial));
            const float offset = trail.element == WeaponTrailElement::Fire
                ? 0.018f + std::sin(phase) * 0.010f
                : std::sin(phase * 1.91f) * 0.036f;
            sample.rootPosition.y += offset * 0.45f;
            sample.tipPosition.y += offset;
            if (trail.element == WeaponTrailElement::Lightning)
            {
                sample.rootPosition.x -= offset * 0.30f;
                sample.tipPosition.x -= offset * 0.72f;
                sample.tipPosition.z += offset * 0.42f;
            }
        }
        emitTrail(echo, firstPersonViewmodel,origin,sourceOrdinal,true);
    };

    using Origin=PirateRender::WorldWeaponTrailOriginCpu;
    addTrail(g_game.playerWeaponTrail,Origin::Captain,0,g_game.firstPerson);
    size_t sourceOrdinal=0;
    for (const FootUnit& unit : g_game.footUnits)
    {
        addTrail(unit.weaponTrail,Origin::FootUnit,sourceOrdinal++);
    }
    sourceOrdinal=0;
    for (const FootShot& shot : g_game.footShots)
    {
        addTrail(shot.trail,Origin::FootShot,sourceOrdinal++);
    }
    sourceOrdinal=0;
    for (const Projectile& projectile : g_game.projectiles)
    {
        addTrail(projectile.trail,Origin::Projectile,sourceOrdinal++);
    }
    sourceOrdinal=0;
    for (const WeaponTrail& trail : g_game.detachedWeaponTrails)
    {
        addTrail(trail,Origin::Detached,sourceOrdinal++);
    }
}

void AddWeaponTrailRenderObjects()
{
    // Discharge geometry retains its original preceding owner and GPU path.
    AddWeaponLightningRenderObjects();
    EmitWeaponTrailRenderOriginalsCpu([](const WeaponTrail& trail,bool,
        PirateRender::WorldWeaponTrailOriginCpu,size_t,bool,size_t meshIndex,
        const PirateRender::OriginalObjectMaterializationCpu41& originalObject) {
        CpuMesh mesh = BuildWeaponTrailMesh(trail);
        UpdateDynamicRenderMeshVertices(g_weaponTrailMeshes[meshIndex], mesh);
        Object object;
        object.mesh = g_weaponTrailMeshes[meshIndex];
        object=PirateRender::MaterializeOriginalObjectCpu41(std::move(object),originalObject);
        g_dynamicObjects.push_back(object);
    });
}

float MeleeComboSide(int combo)
{
    return combo % 2 == 1 ? -1.0f : 1.0f;
}

float SmoothMeleeProgress(float t)
{
    t = Clamp01(t);
    return t * t * (3.0f - 2.0f * t);
}

float FootUnitHitReactionWeight(const FootUnit& unit)
{
    if (unit.hitReactionTimer <= 0.0f || unit.hitReactionDuration <= 0.001f)
    {
        return 0.0f;
    }
    const float life = Clamp01(unit.hitReactionTimer / unit.hitReactionDuration);
    return std::sin(life * kPi) * life;
}

float FootUnitRenderYaw(const FootUnit& unit)
{
    if (!unit.alive)
    {
        return unit.deathYaw;
    }
    float attackTwist = 0.0f;
    const float progress = FootUnitBasicAttackProgress(unit);
    if (progress >= 0.0f)
    {
        const float prepare = SmoothMeleeProgress(Clamp01(progress / 0.34f));
        const float strike = SmoothMeleeProgress(Clamp01((progress - 0.34f) / 0.42f));
        const float recover = SmoothMeleeProgress(Clamp01((progress - 0.76f) / 0.24f));
        const float side = MeleeComboSide(unit.attackVariant);
        const float windupTwist = unit.attackVariant == 2 ? side * 0.12f : side * 0.30f;
        const float followTwist = unit.attackVariant == 2 ? -side * 0.10f : -side * 0.38f;
        attackTwist = (windupTwist + (followTwist - windupTwist) * strike) * prepare * (1.0f - recover);
    }
    return unit.yaw + attackTwist + unit.hitReactionYawOffset * FootUnitHitReactionWeight(unit);
}

float FootUnitRenderLean(const FootUnit& unit)
{
    if (!unit.alive)
    {
        return 0.0f;
    }
    if (unit.executionAvailable && unit.staggerTimer > 0.0f)
    {
        return unit.postureBreakPose == 2 ? -1.28f : -0.52f;
    }
    float attackLean = 0.0f;
    const float progress = FootUnitBasicAttackProgress(unit);
    if (progress >= 0.0f)
    {
        const float prepare = SmoothMeleeProgress(Clamp01(progress / 0.34f));
        const float strike = SmoothMeleeProgress(Clamp01((progress - 0.34f) / 0.42f));
        const float recover = SmoothMeleeProgress(Clamp01((progress - 0.76f) / 0.24f));
        const float windupLean = unit.attackVariant == 2 ? -0.18f : -0.07f;
        const float driveLean = unit.attackVariant == 2 ? 0.24f : (unit.attackVariant == 1 ? 0.18f : 0.13f);
        attackLean = (windupLean + (driveLean - windupLean) * strike) * prepare * (1.0f - recover);
    }
    return attackLean - unit.hitReactionLean * FootUnitHitReactionWeight(unit);
}

float FootUnitPostureBreakGroundOffset(const FootUnit& unit, float unitScale)
{
    if (!unit.executionAvailable || unit.staggerTimer <= 0.0f)
    {
        return 0.0f;
    }
    return unit.postureBreakPose == 2 ? unitScale * 0.20f : -unitScale * 0.08f;
}

float FootUnitRangedAimBlend(const FootUnit& unit)
{
    const bool rangedEnemy = unit.team == UnitTeam::Enemy &&
        unit.ammunition > 0 &&
        (unit.kind == FootUnitKind::PirateGunner || (unit.kind == FootUnitKind::Pirate && unit.tier > 1));
    const bool rangedAlly = unit.team == UnitTeam::Ally &&
        unit.crewIndex >= 0 && unit.crewIndex < ActiveCrewCount() &&
        g_game.crewEquipment[static_cast<size_t>(unit.crewIndex)].ranged >= 0 &&
        Item(g_game.crewEquipment[static_cast<size_t>(unit.crewIndex)].ranged).kind == ItemKind::Ranged;
    if ((!rangedEnemy && !rangedAlly) || unit.reload <= 0.0f || unit.reload > 0.26f)
    {
        return 0.0f;
    }
    return Clamp01(1.0f - unit.reload / 0.26f);
}

bool FootUnitHasRenderableRangedWeapon(const FootUnit& unit)
{
    return unit.team == UnitTeam::Enemy &&
        (unit.kind == FootUnitKind::PirateGunner ||
            (unit.kind == FootUnitKind::Pirate && unit.tier > 1)) &&
        (!unit.alive || unit.ammunition > 0 || unit.rangedAnim > 0.0f ||
            (unit.rangedReloadDuration > 0.0f && unit.reload > 0.0f));
}

float PlayerItemUsePulse(float progress, bool reading)
{
    if (reading)
    {
        return 0.0f;
    }
    const float raise = SmoothStep01(Clamp01(progress / 0.12f));
    const float lower = 1.0f - SmoothStep01(Clamp01((progress - 0.90f) / 0.10f));
    const float cycle = 0.5f - 0.5f * std::cos(Clamp01(progress) * kPi * 8.0f);
    return cycle * raise * lower;
}

XMMATRIX ItemIconBillboardWorldOriginalCpu(const Camera& camera, const XMFLOAT3& position, float scale, float roll)
{
    const XMFLOAT3 cameraForward = CameraForward(camera.yaw, camera.pitch);
    const XMFLOAT3 cameraRight = ShipRight(camera.yaw);
    const XMFLOAT3 cameraUp = CameraUp(camera.yaw, camera.pitch);
    const float cosine = std::cos(roll);
    const float sine = std::sin(roll);
    const XMVECTOR iconX = XMLoadFloat3(&cameraRight) * cosine + XMLoadFloat3(&cameraUp) * sine;
    const XMVECTOR iconY = XMLoadFloat3(&cameraUp) * cosine - XMLoadFloat3(&cameraRight) * sine;
    const XMVECTOR iconZ = -XMLoadFloat3(&cameraForward);
    return XMMatrixScaling(scale, scale, scale) *
        XMMATRIX(iconX, iconY, iconZ, XMVectorSet(0.0f, 0.0f, 0.0f, 1.0f)) *
        XMMatrixTranslation(position.x, position.y, position.z);
}

XMMATRIX ItemIconBillboardWorldCpu(const XMFLOAT3& position, float scale, float roll)
{
    return ItemIconBillboardWorldOriginalCpu(g_game.camera,position,scale,roll);
}

void SetItemIconBillboardWorld(Object& object, const XMFLOAT3& position, float scale, float roll = 0.0f)
{
    object.position = position;
    SetObjectWorldOverride(object,ItemIconBillboardWorldCpu(position,scale,roll));
}

struct LegacyCharacterLimbPoseCpu
{
    float leftArm=0,rightArm=0,leftLeg=0,rightLeg=0,itemUseT=0;
    bool meleeActive=false,itemUseActive=false,readingItem=false,holdingUsableItem=false;
    int heldUsableItemIndex=-1;
};
LegacyCharacterLimbPoseCpu EvaluateLegacyCharacterLimbPoseCpu(
    bool captainVisual, float moveAnim, float meleeAnim, float rangedAnim,
    bool hasMeleeWeapon, bool hasRangedWeapon, int meleeComboIndex,
    WeaponFamily meleeFamily, float meleeAnimDuration, float meleeProgressOverride,
    bool guarding, float guardBlend, float guardImpact, float parryRecoil,
    bool rangedAiming, float rangedAimBlend, float rangedRecoil,
    float rangedReloadProgress, PlayerWeaponAction weaponAction)
{
    const float walk = std::sin(moveAnim);
    const float walkPower = Clamp01(std::abs(moveAnim) > 0.001f ? 1.0f : 0.0f);
    float leftArm = walk * 0.28f * walkPower;
    float rightArm = -walk * 0.28f * walkPower;
    float leftLeg = -walk * 0.42f * walkPower;
    float rightLeg = walk * 0.42f * walkPower;
    const bool meleeActive = meleeAnim > 0.0f;
    // Phase-1 CubeRig bridge: prove the converted clips in the live third-
    // person player path while attacks, aiming and every non-player actor keep
    // their established procedural fallback.  The rigid two-segment renderer
    // will consume the full model pose in the next migration slice.
    if (captainVisual && !meleeActive && rangedAnim <= 0.0f &&
        !guarding && !rangedAiming)
    {
        SampleCubeRigLegacyLimbAngles(
            g_game.timeSeconds,
            walkPower > 0.0f,
            leftArm,
            rightArm,
            leftLeg,
            rightLeg);
    }
    const bool itemUseActive = g_game.playerItemUseActive && captainVisual;
    const float itemUseT = itemUseActive
        ? Clamp01(g_game.playerItemUseTimer / std::max(g_game.playerItemUseDuration, 0.001f))
        : 0.0f;
    const bool readingItem = itemUseActive && IsValidItemIndex(g_game.playerItemUseItemIndex) &&
        Item(g_game.playerItemUseItemIndex).kind == ItemKind::Book;
    const int heldUsableItemIndex = captainVisual
        ? HeldItemIndex(CurrentHeldItemSlotConst())
        : -1;
    const bool holdingUsableItem = !itemUseActive && IsValidItemIndex(heldUsableItemIndex) &&
        (Item(heldUsableItemIndex).kind == ItemKind::Consumable ||
            Item(heldUsableItemIndex).kind == ItemKind::Book);

    if (itemUseActive)
    {
        const float raise = SmoothMeleeProgress(Clamp01(itemUseT / 0.24f));
        const float lower = SmoothMeleeProgress(Clamp01((itemUseT - 0.78f) / 0.22f));
        const float hold = raise * (1.0f - lower);
        if (readingItem)
        {
            const float pageTurn = std::sin(Clamp01((itemUseT - 0.40f) / 0.28f) * kPi);
            leftArm = 0.92f * hold + pageTurn * 0.10f;
            rightArm = 0.86f * hold - pageTurn * 0.08f;
        }
        else
        {
            const ItemDef& usedItem = Item(g_game.playerItemUseItemIndex);
            const bool twoHanded = std::strcmp(usedItem.name, "BANDAGE") == 0 || std::strcmp(usedItem.name, "BREAD") == 0;
            const float usePulse = PlayerItemUsePulse(itemUseT, false);
            rightArm = (twoHanded ? 1.02f : 1.06f + usePulse * 0.30f) * hold;
            leftArm = (twoHanded ? 0.88f : 0.18f) * hold;
        }
        leftLeg = -0.08f * hold;
        rightLeg = 0.08f * hold;
    }
    else if ((guarding || guardBlend > 0.01f) && hasMeleeWeapon)
    {
        const float guard = Clamp01(guardBlend);
        const float impact = std::sin(Clamp01(guardImpact / 0.20f) * kPi);
        const float parry = std::sin(Clamp01(parryRecoil / 0.24f) * kPi);
        leftArm = leftArm + (0.56f + impact * 0.22f - parry * 0.20f - leftArm) * guard;
        rightArm = rightArm + (1.08f + impact * 0.34f - parry * 0.46f - rightArm) * guard;
        leftLeg = leftLeg + (-0.24f - impact * 0.14f - leftLeg) * guard;
        rightLeg = rightLeg + (0.28f + impact * 0.18f - rightLeg) * guard;
    }
    else if (meleeActive)
    {
        const float t = meleeProgressOverride >= 0.0f ? Clamp01(meleeProgressOverride) : 1.0f - Clamp01(meleeAnim / std::max(0.10f, meleeAnimDuration));
        const int combo = std::clamp(meleeComboIndex, 0, 3);
        const bool heavyFamily = meleeFamily == WeaponFamily::Heavy;
        const bool lightFamily = meleeFamily == WeaponFamily::LightBlade;
        const float windupEnd = heavyFamily ? 0.42f : (lightFamily ? 0.27f : 0.34f);
        const float contactEnd = heavyFamily ? 0.67f : (lightFamily ? 0.52f : 0.59f);
        const float followEnd = heavyFamily ? 0.84f : 0.78f;
        const float prepare = SmoothMeleeProgress(Clamp01(t / std::max(windupEnd, 0.001f)));
        const float strike = SmoothMeleeProgress(Clamp01((t - windupEnd) / std::max(contactEnd - windupEnd, 0.001f)));
        const float follow = SmoothMeleeProgress(Clamp01((t - contactEnd) / std::max(followEnd - contactEnd, 0.001f)));
        const float recover = SmoothMeleeProgress(Clamp01((t - followEnd) / std::max(1.0f - followEnd, 0.001f)));
        const float side = MeleeComboSide(combo);
        if (weaponAction != PlayerWeaponAction::Normal)
        {
            switch (weaponAction)
            {
            case PlayerWeaponAction::ExecutionStrike:
                if (meleeFamily == WeaponFamily::Heavy)
                {
                    rightArm = -1.62f + prepare * 0.18f + strike * 3.34f - recover * 1.18f;
                    leftArm = -1.28f + prepare * 0.16f + strike * 2.76f - recover * 0.96f;
                }
                else if (meleeFamily == WeaponFamily::Long)
                {
                    rightArm = 0.18f - prepare * 0.74f + strike * 0.42f - recover * 0.20f;
                    leftArm = 0.48f - prepare * 0.82f + strike * 0.46f - recover * 0.18f;
                }
                else
                {
                    rightArm = -1.08f + prepare * 0.22f + strike * 2.72f - recover * 0.98f;
                    leftArm = 0.22f - prepare * 0.34f + strike * 0.68f - recover * 0.26f;
                }
                leftLeg = -0.54f + strike * 0.72f - recover * 0.26f;
                rightLeg = 0.46f - strike * 0.62f + recover * 0.22f;
                break;
            case PlayerWeaponAction::CutlassCounterSlash:
                rightArm = -0.82f + prepare * 0.34f + strike * 2.28f - recover * 0.72f;
                leftArm = 0.48f - strike * 0.74f + recover * 0.24f;
                leftLeg = -0.42f + strike * 0.58f - recover * 0.22f;
                rightLeg = 0.34f - strike * 0.42f + recover * 0.18f;
                break;
            case PlayerWeaponAction::CutlassTurningGuard:
                rightArm = 0.78f - prepare * 1.20f + strike * 1.78f - recover * 0.50f;
                leftArm = -0.30f + prepare * 0.72f - strike * 0.58f + recover * 0.18f;
                leftLeg = 0.44f - strike * 0.76f + recover * 0.24f;
                rightLeg = -0.38f + strike * 0.68f - recover * 0.20f;
                break;
            case PlayerWeaponAction::CutlassSpinFinisher:
                rightArm = -0.46f + prepare * 0.88f + strike * 2.46f - recover * 0.92f;
                leftArm = 0.52f - strike * 1.04f + recover * 0.34f;
                leftLeg = -0.52f + strike * 1.08f - recover * 0.40f;
                rightLeg = 0.50f - strike * 1.02f + recover * 0.38f;
                break;
            case PlayerWeaponAction::CutlassCharge:
                rightArm = -1.18f;
                leftArm = -0.44f;
                leftLeg = -0.28f;
                rightLeg = 0.30f;
                break;
            case PlayerWeaponAction::CutlassWaveFinisher:
                rightArm = -1.34f + prepare * 0.26f + strike * 3.02f - recover * 1.10f;
                leftArm = -0.62f + strike * 1.18f - recover * 0.38f;
                leftLeg = -0.48f + strike * 0.72f - recover * 0.26f;
                rightLeg = 0.42f - strike * 0.62f + recover * 0.22f;
                break;
            case PlayerWeaponAction::AxeHeavyChop:
                rightArm = -1.42f + strike * 3.18f - recover * 1.08f;
                leftArm = -1.02f + strike * 2.42f - recover * 0.82f;
                leftLeg = -0.38f + strike * 0.74f - recover * 0.28f;
                rightLeg = 0.40f - strike * 0.66f + recover * 0.24f;
                break;
            case PlayerWeaponAction::AxeHeavyFollowup:
                rightArm = 1.04f - prepare * 1.28f - strike * 1.72f + recover * 0.62f;
                leftArm = 0.66f - prepare * 0.86f - strike * 1.18f + recover * 0.42f;
                leftLeg = 0.48f - strike * 0.84f + recover * 0.30f;
                rightLeg = -0.44f + strike * 0.76f - recover * 0.28f;
                break;
            case PlayerWeaponAction::AxeExecutionChop:
                rightArm = -1.62f + strike * 3.44f - recover * 1.14f;
                leftArm = -1.18f + strike * 2.72f - recover * 0.90f;
                leftLeg = -0.56f + strike * 0.92f - recover * 0.34f;
                rightLeg = 0.52f - strike * 0.82f + recover * 0.30f;
                break;
            case PlayerWeaponAction::AxeUppercut:
                rightArm = 1.36f - prepare * 0.30f - strike * 2.92f + recover * 1.02f;
                leftArm = 0.92f - strike * 2.08f + recover * 0.72f;
                leftLeg = 0.50f - strike * 0.88f + recover * 0.32f;
                rightLeg = -0.46f + strike * 0.80f - recover * 0.30f;
                break;
            case PlayerWeaponAction::AxeWhirlwind:
                rightArm = -0.62f + prepare * 0.76f + strike * 2.84f - recover * 1.02f;
                leftArm = -0.38f + prepare * 0.58f + strike * 2.18f - recover * 0.78f;
                leftLeg = -0.58f + strike * 1.16f - recover * 0.42f;
                rightLeg = 0.56f - strike * 1.10f + recover * 0.40f;
                break;
            case PlayerWeaponAction::LightSpecialThrust:
                rightArm = -0.62f + prepare * 0.38f + strike * 1.48f - recover * 0.50f;
                leftArm = 0.22f - strike * 0.48f + recover * 0.16f;
                leftLeg = -0.36f + strike * 0.62f - recover * 0.22f;
                rightLeg = 0.32f - strike * 0.54f + recover * 0.20f;
                break;
            case PlayerWeaponAction::LightTurningCut:
                rightArm = 0.82f - prepare * 0.92f - strike * 1.62f + recover * 0.58f;
                leftArm = -0.20f + prepare * 0.42f - strike * 0.60f + recover * 0.20f;
                leftLeg = 0.42f - strike * 0.78f + recover * 0.28f;
                rightLeg = -0.38f + strike * 0.70f - recover * 0.26f;
                break;
            case PlayerWeaponAction::LightSideCut:
                rightArm = -0.24f + prepare * 0.72f + strike * 1.58f - recover * 0.58f;
                leftArm = 0.34f - strike * 0.72f + recover * 0.24f;
                leftLeg = -0.44f + strike * 0.84f - recover * 0.30f;
                rightLeg = 0.40f - strike * 0.76f + recover * 0.28f;
                break;
            case PlayerWeaponAction::LightPassThrough:
                rightArm = -0.92f + prepare * 0.42f + strike * 1.84f - recover * 0.62f;
                leftArm = 0.14f - strike * 0.52f + recover * 0.18f;
                leftLeg = -0.58f + strike * 1.12f - recover * 0.40f;
                rightLeg = 0.54f - strike * 0.98f + recover * 0.36f;
                break;
            case PlayerWeaponAction::LightDodgeFlurry:
                rightArm = -0.48f + prepare * 0.62f + strike * 2.72f - recover * 0.94f;
                leftArm = 0.48f - strike * 1.02f + recover * 0.34f;
                leftLeg = -0.62f + strike * 1.22f - recover * 0.44f;
                rightLeg = 0.60f - strike * 1.16f + recover * 0.42f;
                break;
            case PlayerWeaponAction::UnarmedPush:
                rightArm = -0.18f + prepare * 0.42f + strike * 1.06f - recover * 0.38f;
                leftArm = -0.12f + prepare * 0.36f + strike * 0.92f - recover * 0.34f;
                leftLeg = -0.26f + strike * 0.42f - recover * 0.16f;
                rightLeg = 0.24f - strike * 0.38f + recover * 0.14f;
                break;
            case PlayerWeaponAction::UnarmedKnee:
                rightArm = 0.42f - strike * 0.58f + recover * 0.20f;
                leftArm = -0.38f + strike * 0.52f - recover * 0.18f;
                leftLeg = -0.82f + strike * 1.52f - recover * 0.54f;
                rightLeg = 0.34f - strike * 0.42f + recover * 0.16f;
                break;
            case PlayerWeaponAction::UnarmedElbow:
                rightArm = -0.94f + prepare * 0.52f + strike * 1.78f - recover * 0.62f;
                leftArm = 0.36f - strike * 0.62f + recover * 0.22f;
                leftLeg = -0.38f + strike * 0.70f - recover * 0.26f;
                rightLeg = 0.34f - strike * 0.62f + recover * 0.24f;
                break;
            case PlayerWeaponAction::UnarmedThrow:
                rightArm = -1.18f + prepare * 0.48f + strike * 2.16f - recover * 0.76f;
                leftArm = -0.92f + prepare * 0.42f + strike * 1.84f - recover * 0.64f;
                leftLeg = 0.54f - strike * 1.02f + recover * 0.38f;
                rightLeg = -0.50f + strike * 0.92f - recover * 0.34f;
                break;
            case PlayerWeaponAction::UnarmedFinisher:
                rightArm = -0.72f + prepare * 0.88f + strike * 2.82f - recover * 0.98f;
                leftArm = 0.68f - prepare * 0.54f - strike * 2.18f + recover * 0.76f;
                leftLeg = -0.66f + strike * 1.28f - recover * 0.46f;
                rightLeg = 0.62f - strike * 1.18f + recover * 0.42f;
                break;
            case PlayerWeaponAction::LongBraceThrust:
                rightArm = -0.72f + prepare * 0.34f + strike * 1.18f - recover * 0.42f;
                leftArm = -0.54f + prepare * 0.26f + strike * 0.92f - recover * 0.34f;
                leftLeg = -0.36f + strike * 0.58f - recover * 0.22f;
                rightLeg = 0.34f - strike * 0.50f + recover * 0.20f;
                break;
            case PlayerWeaponAction::LongSweep:
                rightArm = 0.64f - prepare * 0.82f - strike * 1.72f + recover * 0.62f;
                leftArm = 0.38f - prepare * 0.58f - strike * 1.26f + recover * 0.44f;
                leftLeg = 0.46f - strike * 0.82f + recover * 0.30f;
                rightLeg = -0.42f + strike * 0.74f - recover * 0.28f;
                break;
            case PlayerWeaponAction::LongRetreatThrust:
                rightArm = -0.38f + prepare * 0.52f + strike * 1.02f - recover * 0.38f;
                leftArm = -0.24f + prepare * 0.34f + strike * 0.78f - recover * 0.28f;
                leftLeg = 0.54f - strike * 0.92f + recover * 0.34f;
                rightLeg = -0.50f + strike * 0.84f - recover * 0.30f;
                break;
            case PlayerWeaponAction::LongPiercingRush:
                rightArm = -1.02f + prepare * 0.46f + strike * 1.72f - recover * 0.58f;
                leftArm = -0.82f + prepare * 0.38f + strike * 1.42f - recover * 0.48f;
                leftLeg = -0.62f + strike * 1.18f - recover * 0.42f;
                rightLeg = 0.58f - strike * 1.02f + recover * 0.38f;
                break;
            default: break;
            }
        }
        else if (meleeFamily == WeaponFamily::Cutlass)
        {
            if (combo == 2)
            {
                // Delayed overhead chop: both shoulders load high, the front
                // knee bends, then the whole body drops through the cut.
                rightArm = 0.12f - prepare * 1.18f + strike * 2.04f + follow * 0.20f - recover * 0.70f;
                leftArm = 0.02f - prepare * 0.54f + strike * 0.82f + follow * 0.10f - recover * 0.28f;
                leftLeg = -0.22f + prepare * 0.12f + strike * 0.38f - recover * 0.20f;
                rightLeg = 0.20f - prepare * 0.08f - strike * 0.32f + recover * 0.17f;
            }
            else if (combo == 1)
            {
                // Reverse cut starts low across the hip and finishes high.
                rightArm = 0.20f + prepare * 0.42f - strike * 1.28f - follow * 0.18f + recover * 0.48f;
                leftArm = -0.04f + prepare * 0.28f - strike * 0.34f + recover * 0.10f;
                leftLeg = 0.16f - strike * 0.30f + recover * 0.14f;
                rightLeg = -0.13f + strike * 0.24f - recover * 0.11f;
            }
            else
            {
                // Broad forehand cut: rear shoulder opens in the windup and
                // the opposite arm counterbalances the follow-through.
                rightArm = 0.16f - prepare * 0.82f + strike * 1.48f + follow * 0.16f - recover * 0.52f;
                leftArm = -0.06f + prepare * 0.22f - strike * 0.30f - follow * 0.08f + recover * 0.12f;
                leftLeg = -0.15f + strike * 0.32f - recover * 0.17f;
                rightLeg = 0.13f - strike * 0.26f + recover * 0.13f;
            }
        }
        else if (meleeFamily == WeaponFamily::Long || (meleeFamily == WeaponFamily::LightBlade && combo >= 2))
        {
            rightArm = 0.12f - prepare * 0.34f + strike * 1.18f + follow * 0.08f - recover * 0.56f;
            leftArm = 0.08f - prepare * 0.18f + strike * 0.50f + follow * 0.05f - recover * 0.22f;
            leftLeg = -0.18f + strike * 0.26f - recover * 0.10f;
            rightLeg = 0.16f - strike * 0.22f + recover * 0.08f;
        }
        else if (meleeFamily == WeaponFamily::Heavy)
        {
            rightArm = 0.24f - prepare * 1.22f + strike * 2.02f + follow * 0.16f - recover * 0.68f;
            leftArm = 0.18f - prepare * 0.56f + strike * 0.96f + follow * 0.10f - recover * 0.32f;
            leftLeg = -0.20f + strike * 0.38f - recover * 0.16f;
            rightLeg = 0.20f - strike * 0.32f + recover * 0.14f;
        }
        else
        {
            rightArm = 0.14f - prepare * 0.66f + strike * 1.18f + follow * 0.10f - recover * 0.46f;
            leftArm = -0.06f - prepare * 0.14f + strike * 0.18f + follow * 0.04f - recover * 0.05f;
            leftLeg = -side * 0.12f + side * strike * 0.24f - side * recover * 0.12f;
            rightLeg = side * 0.10f - side * strike * 0.20f + side * recover * 0.10f;
        }
    }
    else if (hasRangedWeapon)
    {
        const float aim = rangedAiming ? Clamp01(rangedAimBlend) : 0.0f;
        const float kick = std::max(Clamp01(rangedAnim / 0.28f), Clamp01(rangedRecoil));
        const bool reloading = rangedReloadProgress >= 0.0f && rangedReloadProgress < 1.0f;
        const float reloadCycle = reloading ? std::sin(Clamp01(rangedReloadProgress) * kPi) : 0.0f;
        rightArm = std::max(rightArm, 0.42f + aim * 0.78f - kick * 0.18f - reloadCycle * 0.48f);
        leftArm = std::max(leftArm, 0.10f + aim * 0.62f - kick * 0.10f + reloadCycle * 0.34f);
        leftLeg -= aim * 0.10f;
        rightLeg += aim * 0.12f;
    }

    return {leftArm,rightArm,leftLeg,rightLeg,itemUseT,meleeActive,itemUseActive,
        readingItem,holdingUsableItem,heldUsableItemIndex};
}

struct LegacyCharacterWeaponPlacementCpu
{
    PirateRender::WorldMapFootActorWeaponKindCpu kind = PirateRender::WorldMapFootActorWeaponKindCpu::None;
    int itemIndex = -1;
    PirateRender::WorldFootActorNonOverrideCpu placement;
    bool captureBladeTrail = false;
    float meleeProgress = 0.0f;
};
LegacyCharacterWeaponPlacementCpu EvaluateLegacyCharacterWeaponPlacementCpu(
    const XMFLOAT3& rightHand, float yaw, const XMFLOAT3& scale,
    float meleeAnim, float rangedAnim, bool hasMeleeWeapon, bool hasRangedWeapon,
    bool meleeCrit, int meleeComboIndex, WeaponFamily meleeFamily,
    float meleeAnimDuration, float meleeProgressOverride, int meleeItemIndex, int rangedItemIndex,
    bool guarding, float guardBlend, float guardImpact, float parryRecoil,
    bool rangedAiming, float rangedAimBlend, float rangedRecoil, float rangedReloadProgress,
    PlayerWeaponAction weaponAction)
{
    LegacyCharacterWeaponPlacementCpu result;
    const bool meleeActive = meleeAnim > 0.0f;
    const XMFLOAT3 forward = ShipForward(yaw);
    const XMFLOAT3 right = ShipRight(yaw);
    if (hasMeleeWeapon && (guarding || guardBlend > 0.01f))
    {
        const float impact = std::sin(Clamp01(guardImpact / 0.20f) * kPi);
        const float parry = std::sin(Clamp01(parryRecoil / 0.24f) * kPi);
        result.kind = PirateRender::WorldMapFootActorWeaponKindCpu::MeleeItem;
        result.itemIndex = meleeItemIndex;
        auto& weapon = result.placement;
        weapon.position = {
            rightHand.x + forward.x * (0.19f - impact * 0.08f + parry * 0.12f) * scale.x - right.x * (0.05f + parry * 0.08f) * scale.x,
            rightHand.y + (0.22f + impact * 0.06f - parry * 0.04f) * scale.y,
            rightHand.z + forward.z * (0.19f - impact * 0.08f + parry * 0.12f) * scale.z - right.z * (0.05f + parry * 0.08f) * scale.z};
        weapon.rotation = {-1.82f + impact * 0.24f - parry * 0.42f, CharacterRenderYaw(yaw + 0.08f - parry * 0.10f), -0.52f + parry * 0.34f};
        weapon.scale = ApplyEditorScale({scale.x * 0.82f, scale.y * 0.82f, scale.z * 0.82f}, EditorTarget::MeleeWeapon);
    }
    else if (hasMeleeWeapon && meleeActive)
    {
        const float t = meleeProgressOverride >= 0.0f ? Clamp01(meleeProgressOverride) : 1.0f - Clamp01(meleeAnim / std::max(0.10f, meleeAnimDuration));
        const int combo = std::clamp(meleeComboIndex, 0, 3);
        const float comboSide = MeleeComboSide(combo);
        const bool thrustAttack = meleeFamily == WeaponFamily::Long || (meleeFamily == WeaponFamily::LightBlade && combo >= 2);
        const bool heavyAttack = meleeFamily == WeaponFamily::Heavy;
        const float windupEnd = heavyAttack ? 0.42f : (meleeFamily == WeaponFamily::LightBlade ? 0.27f : 0.34f);
        const float contactEnd = heavyAttack ? 0.67f : (meleeFamily == WeaponFamily::LightBlade ? 0.52f : 0.59f);
        const float followEnd = heavyAttack ? 0.84f : 0.78f;
        const float prepare = SmoothMeleeProgress(Clamp01(t / std::max(windupEnd, 0.001f)));
        const float strike = SmoothMeleeProgress(Clamp01((t - windupEnd) / std::max(contactEnd - windupEnd, 0.001f)));
        const float follow = SmoothMeleeProgress(Clamp01((t - contactEnd) / std::max(followEnd - contactEnd, 0.001f)));
        const float recover = SmoothMeleeProgress(Clamp01((t - followEnd) / std::max(1.0f - followEnd, 0.001f)));
        const float actionEnvelope = prepare * (1.0f - recover);
        result.kind = PirateRender::WorldMapFootActorWeaponKindCpu::MeleeItem;
        result.itemIndex = meleeItemIndex;
        auto& weapon = result.placement;
        const float familyScale = meleeFamily == WeaponFamily::Long ? 1.10f : (meleeFamily == WeaponFamily::LightBlade ? 0.68f : 0.82f);
        weapon.scale = ApplyEditorScale({scale.x * familyScale, scale.y * familyScale, scale.z * familyScale}, EditorTarget::MeleeWeapon);

        if (weaponAction != PlayerWeaponAction::Normal)
        {
            const float orbit = strike * kPi;
            float forwardReach = 0.08f + strike * 0.10f;
            float lateral = 0.0f;
            float lift = 0.04f;
            float pitch = -0.72f;
            float yawOffset = 0.0f;
            float roll = 0.0f;
            switch (weaponAction)
            {
            case PlayerWeaponAction::CutlassCounterSlash:
                lateral = 0.18f - strike * 0.36f;
                pitch = -1.28f + strike * 1.52f;
                yawOffset = 0.82f - strike * 1.64f;
                roll = 0.76f - strike * 1.52f;
                break;
            case PlayerWeaponAction::CutlassTurningGuard:
                lateral = -0.22f + strike * 0.44f;
                pitch = -0.24f - strike * 0.76f;
                yawOffset = -1.04f + strike * 2.08f;
                roll = -0.90f + strike * 1.80f;
                break;
            case PlayerWeaponAction::CutlassSpinFinisher:
                lateral = std::cos(orbit) * 0.25f;
                forwardReach = 0.10f + std::sin(orbit) * 0.18f;
                pitch = -0.44f + std::sin(orbit) * 0.34f;
                yawOffset = -1.68f + strike * 3.36f;
                roll = -1.22f + strike * 2.44f;
                break;
            case PlayerWeaponAction::CutlassCharge:
                lateral = 0.08f;
                pitch = -1.86f;
                yawOffset = 0.24f;
                roll = -0.44f;
                break;
            case PlayerWeaponAction::CutlassWaveFinisher:
                lift = 0.12f - strike * 0.12f;
                forwardReach = 0.06f + strike * 0.24f;
                pitch = -2.12f + strike * 2.72f;
                yawOffset = 0.16f - strike * 0.32f;
                roll = -0.22f + strike * 0.44f;
                break;
            case PlayerWeaponAction::AxeHeavyChop:
            case PlayerWeaponAction::AxeExecutionChop:
                lift = 0.18f - strike * 0.22f;
                forwardReach = 0.02f + strike * 0.18f;
                pitch = -2.48f + strike * 3.18f;
                yawOffset = 0.18f - strike * 0.36f;
                roll = -0.30f + strike * 0.60f;
                break;
            case PlayerWeaponAction::AxeHeavyFollowup:
                lateral = -0.28f + strike * 0.56f;
                pitch = 0.36f - strike * 1.32f;
                yawOffset = -1.30f + strike * 2.60f;
                roll = -0.88f + strike * 1.76f;
                break;
            case PlayerWeaponAction::AxeUppercut:
                lift = -0.08f + strike * 0.28f;
                forwardReach = 0.04f + strike * 0.16f;
                pitch = 0.92f - strike * 2.58f;
                yawOffset = -0.24f + strike * 0.48f;
                roll = 0.38f - strike * 0.76f;
                break;
            case PlayerWeaponAction::AxeWhirlwind:
                lateral = std::cos(orbit) * 0.30f;
                forwardReach = 0.10f + std::sin(orbit) * 0.20f;
                pitch = -0.58f + std::sin(orbit) * 0.30f;
                yawOffset = -1.76f + strike * 3.52f;
                roll = -1.28f + strike * 2.56f;
                break;
            case PlayerWeaponAction::LightSpecialThrust:
                forwardReach = 0.16f + strike * 0.44f;
                lateral = 0.08f - strike * 0.16f;
                pitch = -0.18f + strike * 0.10f;
                yawOffset = 0.12f - strike * 0.24f;
                roll = 0.10f - strike * 0.20f;
                break;
            case PlayerWeaponAction::LightTurningCut:
                lateral = -0.24f + strike * 0.48f;
                forwardReach = 0.10f + std::sin(orbit) * 0.16f;
                pitch = -0.38f + std::sin(orbit) * 0.22f;
                yawOffset = -1.18f + strike * 2.36f;
                roll = -0.84f + strike * 1.68f;
                break;
            case PlayerWeaponAction::LightSideCut:
                lateral = 0.28f - strike * 0.56f;
                forwardReach = 0.12f + std::sin(orbit) * 0.14f;
                pitch = -0.52f + std::sin(orbit) * 0.18f;
                yawOffset = 1.26f - strike * 2.52f;
                roll = 0.92f - strike * 1.84f;
                break;
            case PlayerWeaponAction::LightPassThrough:
                forwardReach = 0.18f + strike * 0.68f;
                lateral = -0.10f + strike * 0.20f;
                pitch = -0.12f + strike * 0.08f;
                yawOffset = -0.16f + strike * 0.32f;
                roll = -0.12f + strike * 0.24f;
                break;
            case PlayerWeaponAction::LightDodgeFlurry:
                lateral = std::cos(orbit * 2.0f) * 0.26f;
                forwardReach = 0.12f + std::sin(orbit) * 0.34f;
                pitch = -0.42f + std::sin(orbit * 2.0f) * 0.26f;
                yawOffset = -1.62f + strike * 3.24f;
                roll = -1.16f + strike * 2.32f;
                break;
            case PlayerWeaponAction::LongBraceThrust:
                forwardReach = 0.16f + strike * 0.48f;
                lift = 0.02f - strike * 0.03f;
                pitch = -0.18f + strike * 0.12f;
                yawOffset = 0.02f;
                roll = -0.08f;
                break;
            case PlayerWeaponAction::LongSweep:
                lateral = -0.34f + strike * 0.68f;
                forwardReach = 0.16f + std::sin(orbit) * 0.22f;
                pitch = -0.34f + std::sin(orbit) * 0.18f;
                yawOffset = -1.42f + strike * 2.84f;
                roll = -0.64f + strike * 1.28f;
                break;
            case PlayerWeaponAction::LongRetreatThrust:
                forwardReach = 0.30f + strike * 0.34f;
                lateral = 0.08f - strike * 0.16f;
                pitch = -0.12f;
                yawOffset = -0.10f + strike * 0.20f;
                roll = 0.10f - strike * 0.20f;
                break;
            case PlayerWeaponAction::LongPiercingRush:
                forwardReach = 0.24f + strike * 0.72f;
                lift = 0.08f - strike * 0.08f;
                pitch = -0.08f + strike * 0.08f;
                yawOffset = 0.0f;
                roll = -0.04f;
                break;
            default: break;
            }
            weapon.position = {
                rightHand.x + forward.x * forwardReach * scale.x + right.x * lateral * scale.x,
                rightHand.y + lift * scale.y,
                rightHand.z + forward.z * forwardReach * scale.z + right.z * lateral * scale.z};
            weapon.rotation = {pitch, CharacterRenderYaw(yaw + yawOffset), roll};
        }
        else if (meleeCrit)
        {
            weapon.position = {
                rightHand.x + forward.x * 0.15f * scale.x + right.x * 0.02f * scale.x,
                rightHand.y + 0.11f * scale.y,
                rightHand.z + forward.z * 0.15f * scale.z + right.z * 0.02f * scale.z};
            weapon.rotation = {
                -2.10f + strike * 2.35f,
                CharacterRenderYaw(yaw) - 0.06f + strike * 0.12f,
                -0.10f + strike * 0.20f};
        }
        else if (thrustAttack)
        {
            const float thrust = std::sin(strike * kPi);
            weapon.position = {
                rightHand.x + forward.x * (0.035f + thrust * 0.16f) * scale.x + right.x * 0.018f * scale.x,
                rightHand.y + 0.025f * scale.y,
                rightHand.z + forward.z * (0.035f + thrust * 0.16f) * scale.z + right.z * 0.018f * scale.z};
            weapon.rotation = {
                -0.42f + thrust * 0.18f,
                CharacterRenderYaw(yaw),
                -0.14f + thrust * 0.08f};
        }
        else if (heavyAttack)
        {
            const float chop = std::sin(strike * kPi);
            weapon.position = {
                rightHand.x + forward.x * (0.025f + chop * 0.08f) * scale.x + right.x * (0.025f - strike * 0.05f) * scale.x,
                rightHand.y + (0.045f - strike * 0.055f) * scale.y,
                rightHand.z + forward.z * (0.025f + chop * 0.08f) * scale.z + right.z * (0.025f - strike * 0.05f) * scale.z};
            weapon.rotation = {
                -2.35f + strike * 2.95f,
                CharacterRenderYaw(yaw + 0.08f),
                -0.18f + chop * 0.28f};
        }
        else if (meleeFamily == WeaponFamily::Cutlass && combo == 2)
        {
            const float chop = std::sin(strike * kPi);
            weapon.position = {
                rightHand.x + forward.x * (0.030f + chop * 0.09f) * scale.x + right.x * (0.035f - strike * 0.07f) * scale.x,
                rightHand.y + (0.040f - strike * 0.045f) * scale.y,
                rightHand.z + forward.z * (0.030f + chop * 0.09f) * scale.z + right.z * (0.035f - strike * 0.07f) * scale.z};
            weapon.rotation = {
                -2.02f + strike * 2.38f,
                CharacterRenderYaw(yaw + 0.10f - strike * 0.20f),
                -0.28f + chop * 0.22f};
        }
        else
        {
            const float motionSide = comboSide;
            const float lateral = motionSide * (0.10f + prepare * 0.06f - strike * 0.20f - follow * 0.04f) * actionEnvelope;
            const float sweepYaw = yaw + motionSide * (0.92f + prepare * 0.16f - strike * 1.84f - follow * 0.12f) * actionEnvelope;
            weapon.position = {
                rightHand.x + forward.x * (0.025f + strike * 0.075f - follow * 0.025f) * scale.x + right.x * lateral * scale.x,
                rightHand.y + (combo == 1 ? -0.015f + strike * 0.075f : 0.025f) * scale.y,
                rightHand.z + forward.z * (0.025f + strike * 0.075f - follow * 0.025f) * scale.z + right.z * lateral * scale.z};
            weapon.rotation = {
                combo == 1 ? (-0.72f - prepare * 0.28f + strike * 0.56f) : (-1.30f + strike * 0.18f),
                CharacterRenderYaw(sweepYaw),
                motionSide * (1.04f + prepare * 0.16f - strike * 2.08f - follow * 0.12f) * actionEnvelope};
        }

        result.captureBladeTrail = true;
        result.meleeProgress = t;
    }
    else if (hasMeleeWeapon)
    {
        result.kind = PirateRender::WorldMapFootActorWeaponKindCpu::MeleeItem;
        result.itemIndex = meleeItemIndex;
        auto& weapon = result.placement;
        weapon.position = {
            rightHand.x + forward.x * 0.10f * scale.x + right.x * 0.06f * scale.x,
            rightHand.y + 0.08f * scale.y,
            rightHand.z + forward.z * 0.10f * scale.z + right.z * 0.06f * scale.z};
        weapon.rotation = {-0.22f, CharacterRenderYaw(yaw), -0.24f};
        weapon.scale = ApplyEditorScale({scale.x * 0.78f, scale.y * 0.78f, scale.z * 0.78f}, EditorTarget::MeleeWeapon);
    }
    else if (hasRangedWeapon)
    {
        const float aim = rangedAiming ? Clamp01(rangedAimBlend) : 0.0f;
        const float kick = std::max(Clamp01(rangedAnim / 0.28f), Clamp01(rangedRecoil));
        const bool reloading = rangedReloadProgress >= 0.0f && rangedReloadProgress < 1.0f;
        const float reloadCycle = reloading ? std::sin(Clamp01(rangedReloadProgress) * kPi) : 0.0f;
        const RangedWeaponFamily rangedFamily = IsValidItemIndex(rangedItemIndex)
            ? RangedFamily(Item(rangedItemIndex))
            : RangedWeaponFamily::Pistol;
        const bool bow = rangedFamily == RangedWeaponFamily::Bow;
        const bool longGun = rangedFamily != RangedWeaponFamily::Pistol && !bow;
        const float support = longGun ? 1.0f : 0.0f;
        result.kind = PirateRender::WorldMapFootActorWeaponKindCpu::RangedItem;
        result.itemIndex = rangedItemIndex;
        auto& weapon = result.placement;
        weapon.position = {
            rightHand.x + forward.x * (0.24f + support * 0.12f + aim * 0.18f - kick * (0.08f + support * 0.05f) - reloadCycle * 0.16f) * scale.x + right.x * (0.10f - aim * 0.06f + reloadCycle * 0.14f) * scale.x,
            rightHand.y + (0.07f + aim * (0.12f + support * 0.06f) + kick * 0.04f - reloadCycle * 0.16f) * scale.y,
            rightHand.z + forward.z * (0.24f + support * 0.12f + aim * 0.18f - kick * (0.08f + support * 0.05f) - reloadCycle * 0.16f) * scale.z + right.z * (0.10f - aim * 0.06f + reloadCycle * 0.14f) * scale.z};
        weapon.rotation = {
            -0.16f + aim * 0.10f - kick * (0.10f + support * 0.08f) + reloadCycle * (longGun ? 0.48f : 0.72f),
            CharacterRenderYaw(yaw) + XM_PIDIV2 + reloadCycle * 0.18f,
            (longGun ? 0.08f : 0.20f) - aim * 0.12f + reloadCycle * (longGun ? 0.34f : 0.54f)};
        const float weaponScale = bow ? 0.58f : (rangedFamily == RangedWeaponFamily::DragonGun ? 0.43f : (longGun ? 0.46f : 0.48f));
        weapon.scale = ApplyEditorScale({scale.x * weaponScale, scale.y * weaponScale, scale.z * weaponScale}, EditorTarget::RangedWeapon);
    }
    return result;
}

void AddAnimatedCharacterLimbs(
    const RenderMesh& armMesh,
    const RenderMesh& legMesh,
    const XMFLOAT3& root,
    float yaw,
    const XMFLOAT3& scale,
    float moveAnim,
    float meleeAnim,
    float rangedAnim,
    bool hasMeleeWeapon,
    bool hasRangedWeapon,
    bool meleeCrit,
    int meleeComboIndex,
    WeaponFamily meleeFamily,
    float meleeAnimDuration,
    float meleeProgressOverride,
    int meleeItemIndex,
    int rangedItemIndex,
    bool guarding,
    float guardBlend,
    float guardImpact,
    float parryRecoil,
    bool rangedAiming,
    float rangedAimBlend,
    float rangedRecoil,
    float rangedReloadProgress,
    PlayerWeaponAction weaponAction,
    WeaponTrail* weaponTrail)
{
    const auto pose = EvaluateLegacyCharacterLimbPoseCpu(&armMesh == &g_captainArmMesh,
        moveAnim,meleeAnim,rangedAnim,hasMeleeWeapon,hasRangedWeapon,meleeComboIndex,
        meleeFamily,meleeAnimDuration,meleeProgressOverride,guarding,guardBlend,
        guardImpact,parryRecoil,rangedAiming,rangedAimBlend,rangedRecoil,
        rangedReloadProgress,weaponAction);
    const float leftArm=pose.leftArm,rightArm=pose.rightArm,leftLeg=pose.leftLeg,rightLeg=pose.rightLeg;
    const float itemUseT=pose.itemUseT;
    const bool itemUseActive=pose.itemUseActive;
    const bool readingItem=pose.readingItem,holdingUsableItem=pose.holdingUsableItem;
    const int heldUsableItemIndex=pose.heldUsableItemIndex;
    const XMFLOAT3 forward = ShipForward(yaw);
    const XMFLOAT3 right = ShipRight(yaw);

    AddLimbObject(armMesh, root, yaw, -0.28f, 0.72f, 0.0f, leftArm, scale);
    AddLimbObject(armMesh, root, yaw, 0.28f, 0.72f, 0.0f, rightArm, scale);
    AddLimbObject(legMesh, root, yaw, -0.12f, 0.36f, 0.0f, leftLeg, scale);
    AddLimbObject(legMesh, root, yaw, 0.12f, 0.36f, 0.0f, rightLeg, scale);

    const XMFLOAT3 rightHand = LimbPointToWorld(armMesh, root, yaw, 0.28f, 0.72f, 0.0f, rightArm, scale, {0.0f, -0.41f, 0.0f});
    const XMFLOAT3 leftHand = LimbPointToWorld(armMesh, root, yaw, -0.28f, 0.72f, 0.0f, leftArm, scale, {0.0f, -0.41f, 0.0f});

    if (itemUseActive && IsValidItemIndex(g_game.playerItemUseItemIndex))
    {
        Object usedItem;
        usedItem.mesh = ItemUseDisplayMesh(g_game.playerItemUseItemIndex);
        if (readingItem)
        {
            usedItem.position = {
                (leftHand.x + rightHand.x) * 0.5f + forward.x * 0.10f * scale.x,
                (leftHand.y + rightHand.y) * 0.5f + 0.05f * scale.y,
                (leftHand.z + rightHand.z) * 0.5f + forward.z * 0.10f * scale.z};
            SetItemIconBillboardWorld(usedItem, usedItem.position, scale.x * 0.38f, 0.04f);
        }
        else
        {
            const float usePulse = PlayerItemUsePulse(itemUseT, false);
            usedItem.position = {
                rightHand.x + forward.x * (0.04f + usePulse * 0.03f) * scale.x,
                rightHand.y + (0.03f + usePulse * 0.05f) * scale.y,
                rightHand.z + forward.z * (0.04f + usePulse * 0.03f) * scale.z};
            SetItemIconBillboardWorld(
                usedItem,
                usedItem.position,
                scale.x * (0.32f + usePulse * 0.035f),
                0.12f + usePulse * 0.10f);
        }
        g_dynamicObjects.push_back(usedItem);
    }
    else if (holdingUsableItem)
    {
        Object heldItem;
        heldItem.mesh = ItemUseDisplayMesh(heldUsableItemIndex);
        heldItem.position = {
            rightHand.x + forward.x * 0.03f * scale.x,
            rightHand.y + 0.02f * scale.y,
            rightHand.z + forward.z * 0.03f * scale.z};
        SetItemIconBillboardWorld(heldItem, heldItem.position, scale.x * 0.30f, 0.10f);
        g_dynamicObjects.push_back(heldItem);
    }

    if (itemUseActive)
    {
        return;
    }
    const auto placed = EvaluateLegacyCharacterWeaponPlacementCpu(rightHand,yaw,scale,
        meleeAnim,rangedAnim,hasMeleeWeapon,hasRangedWeapon,meleeCrit,meleeComboIndex,
        meleeFamily,meleeAnimDuration,meleeProgressOverride,meleeItemIndex,rangedItemIndex,
        guarding,guardBlend,guardImpact,parryRecoil,rangedAiming,rangedAimBlend,
        rangedRecoil,rangedReloadProgress,weaponAction);
    if (placed.kind != PirateRender::WorldMapFootActorWeaponKindCpu::None)
    {
        Object weapon;
        weapon.mesh = placed.kind == PirateRender::WorldMapFootActorWeaponKindCpu::MeleeItem
            ? MeleeDisplayMeshForItem(placed.itemIndex) : RangedDisplayMeshForItem(placed.itemIndex);
        weapon=PirateRender::MaterializeOriginalObjectCpu41(std::move(weapon),
            PirateRender::CaptureWorldFootActorPlainObjectCpu79j(placed.placement));
        g_dynamicObjects.push_back(weapon);
        if (placed.captureBladeTrail)
        {
            const float t = placed.meleeProgress;
            const bool attackTrailVisible = &armMesh == &g_captainArmMesh
                ? PlayerMeleeTrailWindowActive()
                : meleeProgressOverride >= 0.0f ? (t >= 0.34f && t < 0.76f) : (t > 0.18f && t < 0.82f);
            if (weaponTrail)
                CaptureBladeTrailFromWeapon(*weaponTrail,weapon,meleeFamily,meleeItemIndex,attackTrailVisible,meleeCrit);
        }
    }
}

template<class OriginalSources>
int PlayerRenderMeleeItemIndexOriginalCpu(const OriginalSources& sources)
{
    if (sources.State().playerMeleeActive && IsValidItemIndex(sources.State().playerMeleeItemIndex) && Item(sources.State().playerMeleeItemIndex).kind == ItemKind::Melee)
    {
        return sources.State().playerMeleeItemIndex;
    }
    return HasPlayerMeleeOriginalCpu(sources) ? sources.State().playerEquipment.melee : -1;
}

int PlayerRenderMeleeItemIndex()
{
    PlayerHeldSelectionDefaultSourcesCpu sources;
    return PlayerRenderMeleeItemIndexOriginalCpu(sources);
}

template<class OriginalSources>
int PlayerRenderRangedItemIndexOriginalCpu(const OriginalSources& sources)
{
    if (IsValidItemIndex(sources.State().playerRangedItemIndex) && Item(sources.State().playerRangedItemIndex).kind == ItemKind::Ranged &&
        (sources.State().playerRangedAiming || sources.State().playerReload > 0.0f || sources.State().playerRangedAnim > 0.0f || IsPlayerHoldingRangedWeaponOriginalCpu(sources)))
    {
        return sources.State().playerRangedItemIndex;
    }
    return HasPlayerRangedOriginalCpu(sources) ? sources.State().playerEquipment.ranged : -1;
}

int PlayerRenderRangedItemIndex()
{
    PlayerHeldSelectionDefaultSourcesCpu sources;
    return PlayerRenderRangedItemIndexOriginalCpu(sources);
}

template<class OriginalSources>
WeaponFamily PlayerRenderMeleeFamilyOriginalCpu(const OriginalSources& sources)
{
    // An attack owns the weapon family it started with. Quick-slot changes and
    // arena rewards may update playerEquipment before the recovery pose ends;
    // reading the live equipment here made a locked dagger attack render with
    // another family's pose while its damage still used the dagger profile.
    const bool activeArmed = sources.State().playerMeleeActive && sources.State().playerMeleeArmed &&
        IsValidItemIndex(sources.State().playerMeleeItemIndex) &&
        Item(sources.State().playerMeleeItemIndex).kind == ItemKind::Melee;
    if (activeArmed)
    {
        return MeleeWeaponFamily(Item(sources.State().playerMeleeItemIndex), true);
    }
    const bool armed = HasPlayerMeleeOriginalCpu(sources);
    return MeleeWeaponFamily(armed ? Item(sources.State().playerEquipment.melee) : kItems[0], armed);
}

WeaponFamily PlayerRenderMeleeFamily()
{
    PlayerHeldSelectionDefaultSourcesCpu sources;
    return PlayerRenderMeleeFamilyOriginalCpu(sources);
}

template<class OriginalSources>
float PlayerRenderMeleeAnimDurationOriginalCpu(const OriginalSources& sources)
{
    return sources.State().playerMeleeActive ? std::max(0.10f, sources.State().playerMeleeDuration) : 0.34f;
}

float PlayerRenderMeleeAnimDuration()
{
    PlayerHeldSelectionDefaultSourcesCpu sources;
    return PlayerRenderMeleeAnimDurationOriginalCpu(sources);
}

template<class OriginalSources>
float PlayerRenderMeleeProgressOriginalCpu(const OriginalSources& sources)
{
    if (!sources.State().playerMeleeActive)
    {
        return 1.0f - Clamp01(sources.State().meleeAnim / PlayerRenderMeleeAnimDurationOriginalCpu(sources));
    }

    const bool armed = sources.State().playerMeleeArmed &&
        sources.State().playerMeleeItemIndex >= 0 &&
        sources.State().playerMeleeItemIndex < static_cast<int>(kItems.size()) &&
        Item(sources.State().playerMeleeItemIndex).kind == ItemKind::Melee;
    const ItemDef& melee = armed ? Item(sources.State().playerMeleeItemIndex) : kItems[0];
    const WeaponActionStep& step = PlayerWeaponActionStep(sources.State().playerWeaponAction, melee, armed, sources.State().playerMeleeComboIndex);
    const float timer = sources.State().playerMeleeTimer;
    const float hitMoment = MeleeHitMomentSecondsOriginalCpu(sources.State(), step);
    if (timer <= hitMoment)
    {
        return Clamp01(timer / std::max(0.04f, hitMoment)) * 0.62f;
    }

    const float recovery = std::max(0.06f, sources.State().playerMeleeDuration - hitMoment);
    return 0.62f + Clamp01((timer - hitMoment) / recovery) * 0.38f;
}

float PlayerRenderMeleeProgress()
{
    PlayerHeldSelectionDefaultSourcesCpu sources;
    return PlayerRenderMeleeProgressOriginalCpu(sources);
}

#include "rendering/animation/pirate_captain_action_yaw_original_cpu.h"
float PlayerRenderActionYaw()
{
    PlayerHeldSelectionDefaultSourcesCpu sources;
    return PlayerRenderActionYawOriginalCpu(sources);
}

bool CubeRigCaptainArmedMeleeAttackActive()
{
    if (!g_game.playerMeleeActive || !g_game.playerMeleeArmed ||
        !IsValidItemIndex(g_game.playerMeleeItemIndex) ||
        Item(g_game.playerMeleeItemIndex).kind != ItemKind::Melee)
    {
        return false;
}
    const WeaponFamily family = MeleeWeaponFamily(
        Item(g_game.playerMeleeItemIndex), true);
    return family == WeaponFamily::Cutlass ||
        family == WeaponFamily::Heavy ||
        family == WeaponFamily::LightBlade ||
        family == WeaponFamily::Long;
}

const char* CubeRigNormalMeleeClipPath(WeaponFamily family, int comboIndex)
{
    return HumanoidMeleeActionDefinitionFor(family, comboIndex).clipPath;
}

template<class OriginalSources>
int PlayerRenderGrappleItemIndexOriginalCpu(const OriginalSources& sources)
{
    if ((sources.State().playerGrappleActive || sources.State().playerGrappleFiring || sources.State().playerGrappleRetracting) &&
        sources.State().playerGrappleStyle != GrappleStyle::None)
    {
        for (size_t i = 0; i < kItems.size(); ++i)
        {
            if (kItems[i].kind == ItemKind::Grapple && kItems[i].grappleStyle == sources.State().playerGrappleStyle)
                return static_cast<int>(i);
        }
    }
    const int heldItemIndex = HeldItemIndexOriginalCpu(sources, CurrentHeldItemSlotConstOriginalCpu(sources));
    if (IsValidItemIndex(heldItemIndex) && Item(heldItemIndex).kind == ItemKind::Grapple)
    {
        return heldItemIndex;
    }
    return IsValidItemIndex(sources.State().playerEquipment.grapple) &&
        Item(sources.State().playerEquipment.grapple).kind == ItemKind::Grapple
        ? sources.State().playerEquipment.grapple
        : 43;
}

int PlayerRenderGrappleItemIndex()
{
    PlayerHeldSelectionDefaultSourcesCpu sources;
    return PlayerRenderGrappleItemIndexOriginalCpu(sources);
}

const char* CubeRigCaptainArmedMeleeClipPath(
    WeaponFamily family,
    PlayerWeaponAction action,
    int comboIndex)
{
    if (action == PlayerWeaponAction::Normal)
    {
        return CubeRigNormalMeleeClipPath(family, comboIndex);
    }
    switch (action)
    {
    case PlayerWeaponAction::CutlassCharge:
        return "assets/animations/piratedx/clips/melee/block.cuberigclip";
    case PlayerWeaponAction::CutlassSpinFinisher:
    case PlayerWeaponAction::LightDodgeFlurry:
        return "assets/animations/piratedx/clips/melee/attack_regular_combo.cuberigclip";
    case PlayerWeaponAction::AxeWhirlwind:
        return "assets/animations/piratedx/clips/melee/attack_heavy_combo.cuberigclip";
    case PlayerWeaponAction::CutlassWaveFinisher:
    case PlayerWeaponAction::LightSpecialThrust:
    case PlayerWeaponAction::LightPassThrough:
    case PlayerWeaponAction::LongBraceThrust:
    case PlayerWeaponAction::LongRetreatThrust:
    case PlayerWeaponAction::LongPiercingRush:
        return "assets/animations/piratedx/clips/melee/attack_dash.cuberigclip";
    case PlayerWeaponAction::CutlassCounterSlash:
    case PlayerWeaponAction::AxeHeavyFollowup:
    case PlayerWeaponAction::LightTurningCut:
        return "assets/animations/piratedx/clips/melee/attack_fast_b.cuberigclip";
    case PlayerWeaponAction::ExecutionStrike:
    case PlayerWeaponAction::AxeHeavyChop:
    case PlayerWeaponAction::AxeExecutionChop:
    case PlayerWeaponAction::LightSideCut:
    case PlayerWeaponAction::LongSweep:
        return "assets/animations/piratedx/clips/melee/attack_regular_c.cuberigclip";
    default:
        return family == WeaponFamily::Heavy
            ? "assets/animations/piratedx/clips/melee/attack_regular_c.cuberigclip"
            : "assets/animations/piratedx/clips/melee/attack_regular_a.cuberigclip";
    }
}

bool CubeRigCaptainUnarmedAttackActive()
{
    if (!g_game.playerMeleeActive || g_game.playerMeleeArmed) return false;
    return g_game.playerWeaponAction == PlayerWeaponAction::Normal ||
        (g_game.playerWeaponAction >= PlayerWeaponAction::UnarmedPush &&
            g_game.playerWeaponAction <= PlayerWeaponAction::UnarmedFinisher);
}

#include "rendering/animation/pirate_captain_pose_original_sources_cpu.h"

template<class OriginalSources>
const char* CubeRigCaptainUnarmedClipPathOriginalCpu(OriginalSources& sources)
{
    // Running strikes use a choice captured at attack start, never live keys.
    if (sources.VisualActionsActive() && sources.State().playerWeaponAction == PlayerWeaponAction::Normal &&
        sources.State().playerSprintAttack)
        return sources.ArenaPath(sources.RunningPunch(), "assets/animations/piratedx/clips/unarmed/punch_jab.cuberigclip");
    if (sources.VisualActionsActive() && sources.State().playerWeaponAction == PlayerWeaponAction::Normal)
        return sources.ArenaPath((sources.State().playerMeleeComboIndex & 1) ? "standing_left" : "standing_right",
            "assets/animations/piratedx/clips/unarmed/punch_jab.cuberigclip");
    switch (sources.State().playerWeaponAction)
    {
    case PlayerWeaponAction::UnarmedPush:
        return "assets/animations/piratedx/clips/unarmed/punch_jab.cuberigclip";
    case PlayerWeaponAction::UnarmedKnee:
        return "assets/animations/piratedx/clips/unarmed/punch_cross.cuberigclip";
    case PlayerWeaponAction::UnarmedElbow:
        return "assets/animations/piratedx/clips/unarmed/punch_hook_fast.cuberigclip";
    case PlayerWeaponAction::UnarmedThrow:
    case PlayerWeaponAction::UnarmedFinisher:
        return "assets/animations/piratedx/clips/unarmed/punch_hook.cuberigclip";
    case PlayerWeaponAction::Normal:
    default:
        return sources.State().playerMeleeComboIndex == 2
            ? "assets/animations/piratedx/clips/unarmed/punch_hook.cuberigclip"
            : ((sources.State().playerMeleeComboIndex & 1)
                ? "assets/animations/piratedx/clips/unarmed/punch_cross.cuberigclip"
                : "assets/animations/piratedx/clips/unarmed/punch_jab.cuberigclip");
    }
}

const char* CubeRigCaptainUnarmedClipPath()
{
    CaptainPoseOriginalSourcesCpu sources;
    return CubeRigCaptainUnarmedClipPathOriginalCpu(sources);
}

void AddCubeRigLocalRotation(
    CubeRigPose& pose,
    CubeRigNodeId node,
    float pitch,
    float yaw,
    float roll)
{
    XMFLOAT4& rotation = pose.rotations[static_cast<size_t>(node)];
    XMStoreFloat4(
        &rotation,
        XMQuaternionNormalize(XMQuaternionMultiply(
            XMLoadFloat4(&rotation),
            XMQuaternionRotationRollPitchYaw(pitch, yaw, roll))));
}

void ApplyCubeRigCutlassComboVariant(
    CubeRigPose& pose,
    int comboIndex,
    float progress);

void ApplyCubeRigUnarmedSkillVariant(
    CubeRigPose& pose,
    PlayerWeaponAction action,
    float normalizedTime)
{
    if (action == PlayerWeaponAction::Normal) return;
    const float drive = std::sin(Clamp01(normalizedTime) * kPi);
    switch (action)
    {
    case PlayerWeaponAction::UnarmedPush:
        // Turn the jab into a committed two-shoulder shove without changing
        // the simulation-owned lunge or hit shape.
        AddCubeRigLocalRotation(pose, CubeRigNodeId::Chest, -0.10f * drive, 0.0f, 0.0f);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::LeftShoulder, -0.28f * drive, 0.0f, 0.0f);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::LeftElbow, 0.34f * drive, 0.0f, 0.0f);
        break;
    case PlayerWeaponAction::UnarmedKnee:
        AddCubeRigLocalRotation(pose, CubeRigNodeId::Hips, -0.12f * drive, 0.0f, 0.0f);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::RightHip, -1.00f * drive, 0.0f, 0.0f);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::RightKnee, 1.30f * drive, 0.0f, 0.0f);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::Chest, 0.18f * drive, 0.0f, 0.0f);
        break;
    case PlayerWeaponAction::UnarmedElbow:
        AddCubeRigLocalRotation(pose, CubeRigNodeId::Chest, -0.08f * drive, 0.32f * drive, 0.0f);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::RightShoulder, -0.18f * drive, 0.0f, -0.30f * drive);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::RightElbow, 1.02f * drive, 0.0f, 0.0f);
        break;
    case PlayerWeaponAction::UnarmedThrow:
        AddCubeRigLocalRotation(pose, CubeRigNodeId::Hips, 0.24f * drive, -0.42f * drive, 0.0f);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::Chest, 0.38f * drive, 0.58f * drive, 0.0f);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::LeftShoulder, -0.62f * drive, 0.0f, 0.24f * drive);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::RightShoulder, -0.72f * drive, 0.0f, -0.24f * drive);
        break;
    case PlayerWeaponAction::UnarmedFinisher:
        AddCubeRigLocalRotation(pose, CubeRigNodeId::Hips, -0.18f * drive, 0.34f * drive, 0.0f);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::Chest, -0.28f * drive, -0.38f * drive, 0.12f * drive);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::RightShoulder, -0.42f * drive, 0.0f, -0.26f * drive);
        break;
    default:
        break;
    }
}

void ApplyCubeRigArmedMeleeVariant(
    CubeRigPose& pose,
    WeaponFamily family,
    PlayerWeaponAction action,
    int comboIndex,
    float normalizedTime)
{
    const float t = Clamp01(normalizedTime);
    const float drive = action == PlayerWeaponAction::CutlassCharge
        ? SmoothStep01(t)
        : std::sin(t * kPi);

    // Start with a family silhouette so normal attacks and every promoted
    // skill keep the correct one-/two-handed visual language even while they
    // share the first-generation authored attack clip.
    switch (family)
    {
    case WeaponFamily::Heavy:
        AddCubeRigLocalRotation(pose, CubeRigNodeId::Chest, -0.18f * drive, 0.0f, 0.0f);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::RightShoulder, -0.34f * drive, 0.0f, -0.18f * drive);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::LeftShoulder, -0.26f * drive, 0.0f, 0.20f * drive);
        break;
    case WeaponFamily::LightBlade:
        AddCubeRigLocalRotation(pose, CubeRigNodeId::Chest, 0.0f, -0.16f * drive, 0.12f * drive);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::RightShoulder, 0.16f * drive, 0.0f, -0.12f * drive);
        break;
    case WeaponFamily::Long:
        AddCubeRigLocalRotation(pose, CubeRigNodeId::Chest, -0.12f * drive, 0.0f, 0.0f);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::LeftShoulder, -0.54f * drive, 0.18f * drive, 0.30f * drive);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::LeftElbow, 0.72f * drive, 0.0f, 0.0f);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::RightShoulder, -0.22f * drive, 0.0f, -0.12f * drive);
        break;
    case WeaponFamily::Cutlass:
        if (action == PlayerWeaponAction::Normal)
            ApplyCubeRigCutlassComboVariant(pose, comboIndex, t);
        break;
    default:
        break;
    }

    switch (action)
    {
    case PlayerWeaponAction::ExecutionStrike:
    case PlayerWeaponAction::AxeExecutionChop:
        AddCubeRigLocalRotation(pose, CubeRigNodeId::Hips, -0.22f * drive, 0.0f, 0.0f);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::Chest, -0.36f * drive, 0.0f, 0.0f);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::RightShoulder, -0.62f * drive, 0.0f, 0.0f);
        break;
    case PlayerWeaponAction::CutlassCounterSlash:
    case PlayerWeaponAction::CutlassTurningGuard:
    case PlayerWeaponAction::LightTurningCut:
        AddCubeRigLocalRotation(pose, CubeRigNodeId::Hips, 0.0f, 0.48f * drive, 0.0f);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::Chest, 0.0f, -0.42f * drive, 0.0f);
        break;
    case PlayerWeaponAction::CutlassSpinFinisher:
    case PlayerWeaponAction::AxeWhirlwind:
        AddCubeRigLocalRotation(pose, CubeRigNodeId::Hips, 0.0f, 0.86f * drive, 0.0f);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::Chest, -0.12f * drive, 0.62f * drive, 0.0f);
        break;
    case PlayerWeaponAction::CutlassCharge:
        AddCubeRigLocalRotation(pose, CubeRigNodeId::Hips, 0.18f * drive, -0.28f * drive, 0.0f);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::Chest, -0.24f * drive, 0.36f * drive, 0.0f);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::RightShoulder, -0.46f * drive, 0.0f, -0.22f * drive);
        break;
    case PlayerWeaponAction::CutlassWaveFinisher:
    case PlayerWeaponAction::LightSpecialThrust:
    case PlayerWeaponAction::LightPassThrough:
    case PlayerWeaponAction::LongBraceThrust:
    case PlayerWeaponAction::LongRetreatThrust:
    case PlayerWeaponAction::LongPiercingRush:
        AddCubeRigLocalRotation(pose, CubeRigNodeId::Hips, -0.16f * drive, 0.0f, 0.0f);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::Chest, -0.26f * drive, 0.0f, 0.0f);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::RightShoulder, -0.38f * drive, 0.0f, 0.0f);
        break;
    case PlayerWeaponAction::AxeHeavyChop:
    case PlayerWeaponAction::AxeHeavyFollowup:
    case PlayerWeaponAction::AxeUppercut:
        AddCubeRigLocalRotation(pose, CubeRigNodeId::Hips, -0.18f * drive, 0.24f * drive, 0.0f);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::Chest, -0.30f * drive, -0.20f * drive, 0.0f);
        break;
    case PlayerWeaponAction::LightSideCut:
    case PlayerWeaponAction::LightDodgeFlurry:
    case PlayerWeaponAction::LongSweep:
        AddCubeRigLocalRotation(pose, CubeRigNodeId::Hips, 0.0f, -0.38f * drive, 0.0f);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::Chest, 0.0f, 0.46f * drive, 0.12f * drive);
        break;
    default:
        break;
    }
}

template<class OriginalSources>
bool SampleHumanoidNormalMeleeActionOriginalCpu(OriginalSources& sources,
    WeaponFamily family,
    int comboIndex,
    float progress,
    HumanoidMeleePoseSample& sample)
{
    sample = {};
    const HumanoidMeleeActionDefinition& definition =
        HumanoidMeleeActionDefinitionFor(family, comboIndex);
    const CubeRigClip* clip = sources.ReadClip(definition.clipPath);
    if (!clip)
    {
        return false;
    }

    sample.definition = &definition;
    sample.clip = clip;
    sample.progress = Clamp01(progress);
    sample.clipTime = HumanoidMeleeClipTime(
        definition, *clip, sample.progress);
    if (!sources.Sample(*clip, sample.clipTime, sample.localPose))
    {
        return false;
    }
    const size_t root = static_cast<size_t>(CubeRigNodeId::Root);
    sample.localPose.positions[root].x = kCubeRigNodeSpecs[root].restPosition.x;
    sample.localPose.positions[root].z = kCubeRigNodeSpecs[root].restPosition.z;
    // The three cutlass reference actions are already authored as distinct
    // complete attacks. Do not reshape them again at runtime: the old combo-C
    // shoulder/chest patch made the rendered blade depend on a second hidden
    // animation layer. Other families keep their temporary silhouette layer
    // until their own authored clips are promoted in P6.
    if (family != WeaponFamily::Cutlass)
    {
        ApplyCubeRigArmedMeleeVariant(
            sample.localPose,
            family,
            PlayerWeaponAction::Normal,
            comboIndex,
            sample.progress);
    }
    sample.modelPose = EvaluateCubeRigModelPose(sample.localPose);
    sample.phase = HumanoidMeleePhaseAt(definition, sample.progress);
    sample.blendWeight = HumanoidMeleeBlendWeight(
        definition, sample.progress);
    sample.contactWindowOpen =
        sample.progress >= definition.contactOpen &&
        sample.progress <= definition.contactClose;
    sample.valid = true;
    return true;
}

bool SampleHumanoidNormalMeleeAction(
    WeaponFamily family,
    int comboIndex,
    float progress,
    HumanoidMeleePoseSample& sample)
{
    CaptainPoseOriginalSourcesCpu sources;
    return SampleHumanoidNormalMeleeActionOriginalCpu(sources, family, comboIndex, progress, sample);
}

bool CubeRigCaptainPistolActive()
{
    const int itemIndex = PlayerRenderRangedItemIndex();
    return IsPlayerHoldingRangedWeapon() &&
        IsValidItemIndex(itemIndex) &&
        Item(itemIndex).kind == ItemKind::Ranged &&
        RangedFamily(Item(itemIndex)) == RangedWeaponFamily::Pistol;
}

bool CubeRigCaptainSafeForRigidPose()
{
    return true;
}

constexpr float kCubeRigSwimPlaybackRate = 0.30f;

template<class OriginalSources>
float CubeRigPlayerWalkSampleTimeOriginalCpu(OriginalSources& sources, const CubeRigClip& clip)
{
    // Runner's authored run cycle is 0.533 s. At the ordinary 4.35 m/s run
    // speed the old playerMoveAnim clock looped it in about 0.278 s. Integrate
    // a display-only phase so changing walk/run keeps the feet continuous;
    // simulation motion, attack clocks and throw release retain their clocks.
    float& inputPhase=sources.State().playerVisualMoveInputPhase;
    float& displayPhase=sources.State().playerVisualMoveDisplayPhase;
    const float current=sources.State().playerMoveAnim;
    if (!std::isfinite(current) || current<inputPhase)
    {
        inputPhase=std::isfinite(current)?current:0.0f;
        displayPhase=inputPhase;
    }
    else if (current>inputPhase)
    {
        const float rate=sources.VisualActionsActive() &&
            sources.State().playerMovementDebug.running ? 0.55f : 1.0f;
        displayPhase+=(current-inputPhase)*rate;
        inputPhase=current;
    }
    return displayPhase*clip.duration/(2.0f*kPi);
}

float CubeRigPlayerWalkSampleTime(const CubeRigClip& clip)
{
    CaptainPoseOriginalSourcesCpu sources;
    return CubeRigPlayerWalkSampleTimeOriginalCpu(sources, clip);
}

#include "rendering/animation/pirate_player_revision_actions.h"

template<class OriginalSources>
bool SampleCubeRigCaptainNeutralPoseOriginalCpu(OriginalSources& sources, float timeSeconds, CubeRigPose& pose)
{
    const char* path = CubeRigCaptainPistolActive()
        ? "assets/animations/piratedx/clips/ranged/pistol_idle.cuberigclip"
        : IsWorldSwimmingInWater()
        ? (sources.State().playerSwimAnimationBlend > 0.5f
            ? PlayerRevisionClipPathOriginalCpu(sources,"assets/animations/piratedx/clips/player/swim_forward.cuberigclip",
                "assets/animations/piratedx/clips/common/swim_forward.cuberigclip")
            : "assets/animations/piratedx/clips/common/swim_idle.cuberigclip")
        : (IsPlayerHoldingMeleeWeapon()
        ? "assets/animations/piratedx/clips/cutlass/idle.cuberigclip"
        : "assets/animations/piratedx/clips/common/idle.cuberigclip");
    if (sources.VisualActionsActive() && !CubeRigCaptainPistolActive() && !IsWorldSwimmingInWater())
        path = sources.ArenaPath(IsPlayerHoldingMeleeWeapon() ? "armed_idle" : "idle", path);
    const CubeRigClip* clip = sources.ReadClip(path);
    const float sampleTime = IsWorldSwimmingInWater()
        ? timeSeconds * kCubeRigSwimPlaybackRate
        : timeSeconds;
    return clip && sources.Sample(*clip, sampleTime, pose);
}

bool SampleCubeRigCaptainNeutralPose(float timeSeconds, CubeRigPose& pose)
{
    CaptainPoseOriginalSourcesCpu sources;
    return SampleCubeRigCaptainNeutralPoseOriginalCpu(sources, timeSeconds, pose);
}

// Locomotion owns the pelvis-to-head chain, including the chest counter-turn.
// A carry pose only supplies the occupied arm chains and their hand sockets.
// Copying a whole idle upper body here erases walking balance and locks the
// empty arm. Keep the source rotations/bone lengths and calibrated grip intact.
void CopyPlayerMovingWeaponCarryPose(const CubeRigPose& carry, CubeRigPose& locomotion,
    bool bothArms)
{
    const size_t first = static_cast<size_t>(bothArms
        ? CubeRigNodeId::LeftClavicle : CubeRigNodeId::RightClavicle);
    for (size_t node = first; node <= static_cast<size_t>(CubeRigNodeId::RightHandSocket); ++node)
    {
        locomotion.positions[node] = carry.positions[node];
        locomotion.rotations[node] = carry.rotations[node];
    }
    for (CubeRigNodeId node : {CubeRigNodeId::WeaponGrip, CubeRigNodeId::WeaponTip})
    {
        const size_t index = static_cast<size_t>(node);
        locomotion.positions[index] = carry.positions[index];
        locomotion.rotations[index] = carry.rotations[index];
    }
    if (bothArms)
        for (CubeRigNodeId node : {CubeRigNodeId::ShieldGrip, CubeRigNodeId::ShieldFront})
        {
            const size_t index = static_cast<size_t>(node);
            locomotion.positions[index] = carry.positions[index];
            locomotion.rotations[index] = carry.rotations[index];
        }
}

template<class OriginalSources>
bool SampleCubeRigPistolReadyPoseOriginalCpu(OriginalSources& sources, float timeSeconds, bool moving, CubeRigPose& pose)
{
    const CubeRigClip* idleClip = sources.ReadClip(
        "assets/animations/piratedx/clips/ranged/pistol_idle.cuberigclip");
    const CubeRigClip* aimClip = sources.ReadClip(
        "assets/animations/piratedx/clips/ranged/pistol_aim.cuberigclip");
    CubeRigPose idlePose;
    CubeRigPose aimPose;
    if (!idleClip || !aimClip ||
        !sources.Sample(*idleClip, timeSeconds, idlePose) ||
        !sources.Sample(*aimClip, std::min(0.10f, aimClip->duration), aimPose))
    {
        return false;
    }
    CubeRigPose directionalAimPose = aimPose;
    const float authoredPitch = std::clamp(sources.State().camera.pitch, -0.72f, 0.72f);
    AddCubeRigLocalRotation(
        directionalAimPose, CubeRigNodeId::Chest, -authoredPitch * 0.22f, 0.0f, 0.0f);
    AddCubeRigLocalRotation(
        directionalAimPose, CubeRigNodeId::RightShoulder, -authoredPitch * 0.58f, 0.0f, 0.0f);
    AddCubeRigLocalRotation(
        directionalAimPose, CubeRigNodeId::LeftShoulder, -authoredPitch * 0.46f, 0.0f, 0.0f);
    const CubeRigPose upperPose = BlendCubeRigPose(
        idlePose,
        directionalAimPose,
        SmoothStep01(Clamp01(sources.State().playerRangedAimBlend)));
    if (!moving)
    {
        pose = upperPose;
        return true;
    }

    const CubeRigClip* walkClip = sources.ReadClip(
        sources.ArenaPath(sources.State().playerMovementDebug.running ? "run" : "walk",
            "assets/animations/piratedx/clips/common/walk.cuberigclip"));
    if (!walkClip || !sources.Sample(
            *walkClip,
            CubeRigPlayerWalkSampleTimeOriginalCpu(sources,*walkClip),
            pose))
    {
        return false;
}
    CopyPlayerMovingWeaponCarryPose(upperPose, pose, true);
    AddCubeRigLocalRotation(pose, CubeRigNodeId::Chest,
        -authoredPitch * 0.22f * SmoothStep01(Clamp01(sources.State().playerRangedAimBlend)), 0.0f, 0.0f);
    return true;
}

bool SampleCubeRigPistolReadyPose(float timeSeconds, bool moving, CubeRigPose& pose)
{
    CaptainPoseOriginalSourcesCpu sources;
    return SampleCubeRigPistolReadyPoseOriginalCpu(sources, timeSeconds, moving, pose);
}

template<class OriginalSources>
bool SampleCubeRigFullBodyActionOriginalCpu(OriginalSources& sources, const char* path, float normalizedTime, CubeRigPose& pose)
{
    const CubeRigClip* clip = sources.ReadClip(path);
    if (!clip || !sources.Sample(*clip, Clamp01(normalizedTime) * clip->duration, pose))
    {
        return false;
    }
    // Converted source clips retain metadata for authored root travel, while
    // PirateDX movement/collision remains simulation-owned. Strip horizontal
    // visual root motion so actions cannot double-translate the actor.
    const size_t root = static_cast<size_t>(CubeRigNodeId::Root);
    pose.positions[root].x = kCubeRigNodeSpecs[root].restPosition.x;
    pose.positions[root].z = kCubeRigNodeSpecs[root].restPosition.z;
    return true;
}

bool SampleCubeRigFullBodyAction(const char* path, float normalizedTime, CubeRigPose& pose)
{
    CaptainPoseOriginalSourcesCpu sources;
    return SampleCubeRigFullBodyActionOriginalCpu(sources, path, normalizedTime, pose);
}

template<class OriginalSources>
bool SampleCubeRigLoopingFullBodyActionOriginalCpu(OriginalSources& sources, const char* path, float time, CubeRigPose& pose)
{
    const CubeRigClip* clip = sources.ReadClip(path);
    if (!clip || !sources.Sample(*clip, time, pose)) return false;
    const size_t root = static_cast<size_t>(CubeRigNodeId::Root);
    pose.positions[root].x = kCubeRigNodeSpecs[root].restPosition.x;
    pose.positions[root].z = kCubeRigNodeSpecs[root].restPosition.z;
    return true;
}

bool SampleCubeRigLoopingFullBodyAction(const char* path, float time, CubeRigPose& pose)
{
    CaptainPoseOriginalSourcesCpu sources;
    return SampleCubeRigLoopingFullBodyActionOriginalCpu(sources, path, time, pose);
}

void CopyCubeRigUpperBody(const CubeRigPose& source, CubeRigPose& destination)
{
    for (CubeRigNodeId node : {
        CubeRigNodeId::Spine, CubeRigNodeId::Chest, CubeRigNodeId::Neck,
        CubeRigNodeId::Head, CubeRigNodeId::LeftClavicle,
        CubeRigNodeId::LeftShoulder, CubeRigNodeId::LeftElbow,
        CubeRigNodeId::LeftWrist, CubeRigNodeId::LeftHandSocket,
        CubeRigNodeId::RightClavicle, CubeRigNodeId::RightShoulder,
        CubeRigNodeId::RightElbow, CubeRigNodeId::RightWrist,
        CubeRigNodeId::RightHandSocket, CubeRigNodeId::BackSocket,
        CubeRigNodeId::WeaponGrip, CubeRigNodeId::WeaponTip,
        CubeRigNodeId::ShieldGrip, CubeRigNodeId::ShieldFront})
    {
        const size_t index = static_cast<size_t>(node);
        destination.positions[index] = source.positions[index];
        destination.rotations[index] = source.rotations[index];
    }
}

template<class OriginalSources>
bool SampleCubeRigGenericRangedReadyPoseOriginalCpu(OriginalSources& sources,
    float timeSeconds,
    bool moving,
    RangedWeaponFamily family,
    CubeRigPose& pose)
{
    CubeRigPose upperPose, revisionReference;
    const bool revisionLongGun = SamplePlayerRevisionLongGunPoseOriginalCpu(sources,family, false, 0.0f,
        upperPose, revisionReference);
    if (!revisionLongGun && !SampleCubeRigPistolReadyPoseOriginalCpu(sources,timeSeconds, false, upperPose)) return false;
    if (revisionLongGun)
    {
        const float pitch = std::clamp(sources.State().camera.pitch, -0.72f, 0.72f);
        AddCubeRigLocalRotation(upperPose, CubeRigNodeId::Chest, -pitch * 0.22f, 0, 0);
        AddCubeRigLocalRotation(upperPose, CubeRigNodeId::RightShoulder, -pitch * 0.58f, 0, 0);
        AddCubeRigLocalRotation(upperPose, CubeRigNodeId::LeftShoulder, -pitch * 0.46f, 0, 0);
    }
    if (moving)
    {
        const CubeRigClip* walkClip = sources.ReadClip(
            sources.ArenaPath(sources.State().playerMovementDebug.running ? "run" : "walk",
                "assets/animations/piratedx/clips/common/walk.cuberigclip"));
        if (!walkClip || !sources.Sample(
                *walkClip,
                CubeRigPlayerWalkSampleTimeOriginalCpu(sources,*walkClip),
                pose))
        {
            return false;
        }
        CopyPlayerMovingWeaponCarryPose(upperPose, pose, true);
        // Preserve the existing aimed chest pitch on top of the moving torso.
        const float pitchWeight = revisionLongGun ? 1.0f
            : SmoothStep01(Clamp01(sources.State().playerRangedAimBlend));
        AddCubeRigLocalRotation(pose, CubeRigNodeId::Chest,
            -std::clamp(sources.State().camera.pitch, -0.72f, 0.72f) * 0.22f * pitchWeight, 0, 0);
    }
    else
    {
        pose = upperPose;
    }

    const float aim = SmoothStep01(Clamp01(sources.State().playerRangedAimBlend));
    const float skillLevel = static_cast<float>(RequiredWeaponSkillLevel(
        sources.State().playerRangedAction)) / 10.0f;
    if (family == RangedWeaponFamily::Bow)
    {
        const float draw = sources.State().playerBowCharging
            ? Clamp01(sources.State().playerBowCharge)
            : aim * 0.32f;
        AddCubeRigLocalRotation(pose, CubeRigNodeId::Chest, 0.0f, -0.16f * draw, 0.0f);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::LeftShoulder, -0.62f * aim, 0.18f * aim, 0.36f * aim);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::LeftElbow, 0.48f * aim, 0.0f, 0.0f);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::RightShoulder, -0.28f * draw, -0.34f * draw, -0.20f * draw);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::RightElbow, 0.72f * draw, 0.0f, 0.0f);
    }
    else
    {
        const float longGun = family == RangedWeaponFamily::Musket ||
            family == RangedWeaponFamily::Carbine ||
            family == RangedWeaponFamily::DragonGun;
        if (longGun && !revisionLongGun)
        {
            AddCubeRigLocalRotation(pose, CubeRigNodeId::Chest, -0.08f * aim, 0.0f, 0.0f);
            AddCubeRigLocalRotation(pose, CubeRigNodeId::LeftShoulder, -0.52f * aim, 0.14f * aim, 0.30f * aim);
            AddCubeRigLocalRotation(pose, CubeRigNodeId::LeftElbow, 0.78f * aim, 0.0f, 0.0f);
            AddCubeRigLocalRotation(pose, CubeRigNodeId::RightShoulder, -0.22f * aim, 0.0f, -0.12f * aim);
        }
    }
    if (skillLevel > 0.0f)
    {
        AddCubeRigLocalRotation(pose, CubeRigNodeId::Chest, -0.08f * skillLevel * aim, 0.12f * skillLevel * aim, 0.0f);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::RightShoulder, -0.12f * skillLevel * aim, 0.0f, -0.08f * skillLevel * aim);
    }
    return true;
}

bool SampleCubeRigGenericRangedReadyPose(
    float timeSeconds,
    bool moving,
    RangedWeaponFamily family,
    CubeRigPose& pose)
{
    CaptainPoseOriginalSourcesCpu sources;
    return SampleCubeRigGenericRangedReadyPoseOriginalCpu(sources, timeSeconds, moving, family, pose);
}

template<class OriginalSources>
bool SampleCubeRigGuardPoseOriginalCpu(OriginalSources& sources, float timeSeconds, CubeRigPose& pose)
{
    CubeRigPose neutralPose;
    CubeRigPose blockPose;
    if (!SampleCubeRigCaptainNeutralPoseOriginalCpu(sources,timeSeconds, neutralPose) ||
        !SampleCubeRigFullBodyActionOriginalCpu(sources,
            sources.ArenaPath("guard", "assets/animations/piratedx/clips/melee/block.cuberigclip"),
            0.60f,
            blockPose))
    {
        return false;
    }
    const float guard = Clamp01(std::max(
        sources.State().playerGuardBlend,
        sources.State().playerGuardActive ? 1.0f : 0.0f));
    // Sword_Block contains a deep authored crouch. It reads well in its source
    // context, but moving the complete body into it made an unshielded PirateDX
    // guard look collapsed. Preserve locomotion/stance and borrow only the
    // useful weapon-side upper body at a restrained weight.
    const WeaponFamily family = PlayerRenderMeleeFamily();
    const bool twoHanded = family == WeaponFamily::Heavy ||
        family == WeaponFamily::Long;
    CubeRigPose upperBlockPose = neutralPose;
    CopyCubeRigUpperBody(blockPose, upperBlockPose);
    if (!twoHanded)
    {
        // The source raises its off hand as if a shield were present. Cutlass
        // and light-blade loadouts have no shield, so retain their neutral
        // off-hand chain instead of displaying an empty shield grip.
        for (CubeRigNodeId node : {
            CubeRigNodeId::LeftClavicle, CubeRigNodeId::LeftShoulder,
            CubeRigNodeId::LeftElbow, CubeRigNodeId::LeftWrist,
            CubeRigNodeId::LeftHandSocket, CubeRigNodeId::ShieldGrip,
            CubeRigNodeId::ShieldFront})
        {
            const size_t index = static_cast<size_t>(node);
            upperBlockPose.positions[index] = neutralPose.positions[index];
            upperBlockPose.rotations[index] = neutralPose.rotations[index];
        }
    }
    const float guardBlend = SmoothStep01(guard);
    pose = BlendCubeRigPose(neutralPose, upperBlockPose, guardBlend * 0.68f);

    AddCubeRigLocalRotation(pose, CubeRigNodeId::Chest, -0.05f * guardBlend, -0.10f * guardBlend, 0.0f);
    AddCubeRigLocalRotation(pose, CubeRigNodeId::RightShoulder, -0.12f * guardBlend, 0.0f, -0.08f * guardBlend);
    AddCubeRigLocalRotation(pose, CubeRigNodeId::RightElbow, 0.22f * guardBlend, 0.0f, 0.0f);
    if (twoHanded)
    {
        AddCubeRigLocalRotation(pose, CubeRigNodeId::LeftShoulder, -0.24f * guardBlend, 0.10f * guardBlend, 0.16f * guardBlend);
        AddCubeRigLocalRotation(pose, CubeRigNodeId::LeftElbow, 0.42f * guardBlend, 0.0f, 0.0f);
    }

    const float impact = std::sin(Clamp01(sources.State().playerGuardImpactTimer / 0.20f) * kPi);
    const float parry = std::sin(Clamp01(sources.State().playerParryRecoilTimer / 0.24f) * kPi);
    const float familyMass = twoHanded ? 0.72f : 1.0f;
    AddCubeRigLocalRotation(pose, CubeRigNodeId::Chest,
        (0.12f * impact - 0.08f * parry) * familyMass,
        -0.10f * parry,
        0.06f * impact);
    AddCubeRigLocalRotation(pose, CubeRigNodeId::RightShoulder,
        (0.18f * impact - 0.24f * parry) * familyMass,
        0.0f,
        0.10f * parry);
    AddCubeRigLocalRotation(pose, CubeRigNodeId::RightElbow,
        -0.16f * impact + 0.20f * parry,
        0.0f,
        0.0f);
    AddCubeRigLocalRotation(pose, CubeRigNodeId::RightWrist,
        0.0f,
        0.0f,
        -0.14f * impact + 0.22f * parry);
    return true;
}

bool SampleCubeRigGuardPose(float timeSeconds, CubeRigPose& pose)
{
    CaptainPoseOriginalSourcesCpu sources;
    return SampleCubeRigGuardPoseOriginalCpu(sources, timeSeconds, pose);
}

void ApplyCubeRigCutlassComboVariant(CubeRigPose& pose, int comboIndex, float progress)
{
    const int combo = std::clamp(comboIndex, 0, 2);
    const float actionEnvelope = std::sin(Clamp01(progress) * kPi);
    if (combo == 2)
    {
        // A/B/C are now three separately authored source actions. In
        // particular, B must not receive the old synthetic full-body mirror:
        // doing both inverted its already-authored return slash. The finisher
        // keeps a small family-specific commitment layer.
        // hips/chest drive and a higher weapon shoulder. This is deliberately
        // a pose-space variant, not a gameplay yaw or hit-shape change.
        const auto addRotation = [&pose](CubeRigNodeId node, float pitch, float yaw, float roll)
        {
            XMFLOAT4& value = pose.rotations[static_cast<size_t>(node)];
            XMStoreFloat4(
                &value,
                XMQuaternionNormalize(XMQuaternionMultiply(
                    XMLoadFloat4(&value),
                    XMQuaternionRotationRollPitchYaw(pitch, yaw, roll))));
        };
        addRotation(CubeRigNodeId::Hips, -0.10f * actionEnvelope, 0.34f * actionEnvelope, 0.0f);
        addRotation(CubeRigNodeId::Chest, -0.16f * actionEnvelope, -0.22f * actionEnvelope, 0.12f * actionEnvelope);
        addRotation(CubeRigNodeId::RightShoulder, -0.38f * actionEnvelope, 0.0f, -0.24f * actionEnvelope);
    }
}

void AddCubeRigBoundObject(
    const RenderMesh& mesh,
    CubeRigNodeId node,
    const CubeRigModelPose& pose,
    const XMMATRIX& actorWorld,
    std::vector<Object>& output = g_dynamicObjects)
{
    Object object;
    object.mesh = mesh;
    SetObjectWorldOverride(object, pose.nodes[static_cast<size_t>(node)] * actorWorld);
    output.push_back(object);
}

XMMATRIX CubeRigRangedWeaponLocalMount(
    RangedWeaponFamily family,
    float uniformScale)
{
    XMMATRIX mount = XMMatrixScaling(
        uniformScale,
        uniformScale,
        uniformScale);
    if (family != RangedWeaponFamily::Bow)
    {
        // CubeRig's WeaponGrip/WeaponTip chain points along local +Y, matching
        // the melee assets. Firearm meshes are authored barrel-first along
        // local +X. Roll around that barrel first so the authored -Y grip faces
        // down, then turn +X onto CubeRig's +Y weapon axis.
        mount *= XMMatrixRotationX(-XM_PIDIV2) *
            XMMatrixRotationZ(XM_PIDIV2);
    }
    return mount;
}

// One original body-node order shared by DX11 Object materialization and the
// device-free scene-human source. Not the retired sixteen weighted slices.
template<class Emit>
void EmitCubeRigRigidBodyPartsCpu(const CubeRigModelPose& pose,
    const XMMATRIX& actorWorld, Emit&& emit)
{
    struct Binding { std::uint8_t shape; CubeRigNodeId node; };
    constexpr std::array<Binding, 16> bindings{{
        {0, CubeRigNodeId::Hips}, {1, CubeRigNodeId::Spine},
        {2, CubeRigNodeId::Chest}, {3, CubeRigNodeId::Head},
        {4, CubeRigNodeId::LeftShoulder}, {4, CubeRigNodeId::RightShoulder},
        {5, CubeRigNodeId::LeftElbow}, {5, CubeRigNodeId::RightElbow},
        {6, CubeRigNodeId::LeftWrist}, {6, CubeRigNodeId::RightWrist},
        {7, CubeRigNodeId::LeftHip}, {7, CubeRigNodeId::RightHip},
        {8, CubeRigNodeId::LeftKnee}, {8, CubeRigNodeId::RightKnee},
        {9, CubeRigNodeId::LeftAnkle}, {9, CubeRigNodeId::RightAnkle}}};
    for (const auto& binding : bindings)
        emit(binding.shape, binding.node,
            pose.nodes[static_cast<std::size_t>(binding.node)] * actorWorld);
}

void AddCubeRigRigidBodyObjects(
    const HumanVisualMeshes& meshes,
    const CubeRigModelPose& pose,
    const XMMATRIX& actorWorld,
    HumanBakedClip bakedClip = HumanBakedClip::Idle,
    float bakedSampleTime = 0.0f,
    const char* nativeClipOverride = nullptr,
    HumanBakedClip lowerBodyClip = HumanBakedClip::Idle,
    float lowerBodySampleTime = 0.0f,
    float upperBodyBlend = 1.0f,
    XMMATRIX* rightHandSocket = nullptr,
    HumanoidIkMode ikMode = HumanoidIkMode::None,
    float ikWeight = 1.0f,
    bool nativeSampleNormalized = false,
    const char* nativeLowerBodyOverride = nullptr,
    std::vector<Object>& output = g_dynamicObjects, int carriedProp = -1)
{
    if(PiratePrologue::Active()){
        using GullhookArt::Studio::Beat;
        GullhookArt::Studio::Cue cue;
        // A carried idle is an upper-body layer. Let regular travel keep
        // its own stride, including the long climb out of the clearing.
        const bool upperIdle=nativeClipOverride && std::string_view(nativeClipOverride).substr(0,5)=="idle_";
        if(!nativeClipOverride || (PiratePrologue::Stage()==4 && upperIdle)){
            if(bakedClip==HumanBakedClip::Idle)cue.beat=Beat::Rest;
            if(bakedClip==HumanBakedClip::Run || bakedClip==HumanBakedClip::Walk)cue.beat=Beat::Stride;
            if(bakedClip==HumanBakedClip::Hit)cue={Beat::Impact,Clamp01(bakedSampleTime/std::max(.001f,HumanBakedAnimationSpec(bakedClip).duration))};
        }
        if(GullhookArt::Body(GullhookArt::Role(meshes),pose,actorWorld,output,carriedProp,cue))return;
    }
    // Blender evaluates the source armature and original skin weights into
    // closed PMESH frames.  This keeps the good source proportions and joint
    // deformation while CubeRig continues to own gameplay timing and sockets.
    if constexpr (kHumanAnimationBackend == HumanAnimationBackend::HumanoidWeightedSkin)
    for (size_t profileIndex = 0; profileIndex < g_humanModelProfileMeshes.size(); ++profileIndex)
    {
        const HumanVisualMeshes& cached = g_humanModelProfileMeshes[profileIndex];
        if (meshes[0].vertexBuffer.Get() == cached[0].vertexBuffer.Get() &&
            g_humanModelStaticMeshes[profileIndex].vertexBuffer)
        {
            const auto nativeName = [](HumanBakedClip clip)
            {
                switch (clip)
                {
                case HumanBakedClip::Walk: return "walk";
                case HumanBakedClip::Run: return "run";
                case HumanBakedClip::SwordSlash: return "sword_slash";
                case HumanBakedClip::Punch: return "punch_right";
                case HumanBakedClip::GunShoot: return "gun_shoot";
                case HumanBakedClip::Hit: return "hitrecieve";
                case HumanBakedClip::Death: return "death";
                default: return "idle_neutral";
                }
            };
            const char* actionName = nativeClipOverride
                ? nativeClipOverride
                : nativeName(bakedClip);
            const bool upperBodyAction = nativeLowerBodyOverride ||
                HumanoidPlaybackModeForClip(actionName) ==
                HumanoidPlaybackMode::UpperBodyOverlay;
            const char* baseName = upperBodyAction
                ? (nativeLowerBodyOverride ? nativeLowerBodyOverride : nativeName(lowerBodyClip))
                : actionName;
            float nativeActionTime = bakedSampleTime;
            if (nativeSampleNormalized)
            {
                const float duration = HumanoidClipDuration(profileIndex, actionName);
                if (duration > 0.0f)
                    nativeActionTime = Clamp01(bakedSampleTime) * duration;
            }
            Object nativeBody;
            if (BuildHumanoidSkinnedObject(
                profileIndex,
                baseName,
                upperBodyAction ? lowerBodySampleTime : nativeActionTime,
                upperBodyAction ? actionName : nullptr,
                nativeActionTime,
                upperBodyAction ? upperBodyBlend : 0.0f,
                actorWorld,
                nativeBody,
                rightHandSocket,
                ikMode,
                ikWeight))
            {
                output.push_back(nativeBody);
                return;
            }
            Object stableBody;
            const RenderMesh* animationFrame = HumanBakedAnimationFrame(
                profileIndex,
                bakedClip,
                bakedSampleTime);
            stableBody.mesh = animationFrame
                ? *animationFrame
                : g_humanModelStaticMeshes[profileIndex];
            SetObjectWorldOverride(stableBody, actorWorld);
            output.push_back(stableBody);
            return;
        }
    }

    EmitCubeRigRigidBodyPartsCpu(pose, actorWorld,
        [&meshes, &output](std::uint8_t shape, CubeRigNodeId, const XMMATRIX& world) {
            Object object;
            object.mesh = meshes[shape];
            object=PirateRender::MaterializeOriginalObjectCpu41(std::move(object),
                PirateRender::CaptureWorldFootActorFreshOverrideCpu79j(world));
            output.push_back(object);
        });
}

XMMATRIX HumanoidSocketAdjustedGrip(
    const XMMATRIX& cubeRigGrip,
    const XMMATRIX& humanoidHand)
{
    if constexpr (kHumanAnimationBackend == HumanAnimationBackend::CubeRigRigidParts)
    {
        (void)humanoidHand;
        return cubeRigGrip;
    }
    else
    {
        (void)cubeRigGrip;
        return humanoidHand;
    }
}

float HumanoidAuthoredImpactProgress(const char* clipName)
{
    if (!clipName) return 0.35f;
    if (std::strcmp(clipName, "melee_dash") == 0) return 0.52f;
    if (std::strcmp(clipName, "melee_heavy") == 0) return 0.44f;
    if (std::strcmp(clipName, "melee_combo") == 0) return 0.40f;
    if (std::strncmp(clipName, "melee_light_", 12) == 0) return 0.38f;
    if (std::strncmp(clipName, "punch_", 6) == 0 ||
        std::strncmp(clipName, "kick_", 5) == 0)
        return 0.32f;
    return 0.36f;
}

float RemapHumanoidActionProgressToImpact(
    const char* clipName,
    float gameplayProgress,
    float gameplayImpactProgress)
{
    const float sourceImpact = std::clamp(
        HumanoidAuthoredImpactProgress(clipName), 0.05f, 0.95f);
    const float gameplayImpact = std::clamp(
        gameplayImpactProgress, 0.05f, 0.95f);
    const float progress = Clamp01(gameplayProgress);
    return progress <= gameplayImpact
        ? progress / gameplayImpact * sourceImpact
        : sourceImpact + (progress - gameplayImpact) /
            (1.0f - gameplayImpact) * (1.0f - sourceImpact);
}

void AddMonsterCubeRigRigidBodyObjects(
    const std::array<RenderMesh, 10>& meshes,
    const CubeRigModelPose& pose,
    const XMMATRIX& actorWorld)
{
    EmitCubeRigRigidBodyPartsCpu(pose, actorWorld,
        [&meshes](std::uint8_t shape, CubeRigNodeId, const XMMATRIX& world) {
            Object object;
            object.mesh = meshes[shape];
            object=PirateRender::MaterializeOriginalObjectCpu41(std::move(object),
                PirateRender::CaptureWorldFootActorFreshOverrideCpu79j(world));
            g_dynamicObjects.push_back(object);
        });
}

template<class OriginalSources>
bool SampleCubeRigCaptainLadderPoseOriginalCpu(OriginalSources& sources, float timeSeconds, CubeRigPose& pose)
{
    const CubeRigClip* revisionCycle = PlayerRevisionClipOriginalCpu(sources,"assets/animations/piratedx/clips/player/ladder_cycle.cuberigclip");
    const CubeRigClip* revisionMount = PlayerRevisionClipOriginalCpu(sources,"assets/animations/piratedx/clips/player/ladder_mount.cuberigclip");
    const char* revisionIdlePath = sources.ArenaPath("idle", nullptr);
    const CubeRigClip* revisionIdle = revisionIdlePath ? sources.ReadClip(revisionIdlePath) : nullptr;
    if (revisionCycle && revisionMount && revisionIdle)
    {
        CubeRigPose idle, climbing;
        if (!sources.Sample(*revisionIdle, timeSeconds, idle)) return false;
        RemovePlayerRevisionRootTravel(idle);
        const auto climbAtRung = [&](float rung)
        {
            // Two alternating rungs per source cycle; negative descent phases
            // wrap explicitly instead of being clamped to the first key.
            float cycle = std::fmod(rung * 0.5f, 1.0f);
            if (cycle < 0.0f) cycle += 1.0f;
            return sources.Sample(*revisionCycle, cycle * revisionCycle->duration, climbing);
        };
        if (TownCellarLadderActive())
        {
            if (!climbAtRung(sources.State().townLadder.posePhase)) return false;
            pose = BlendCubeRigPose(idle, climbing, sources.State().townLadder.poseBlend);
            return true;
        }
        constexpr float mountDuration = 0.56f;
        const float snap = std::max(0.05f, sources.State().playerBoardShipSnapDuration);
        const float climb = std::max(0.20f, sources.State().playerBoardShipDuration - snap - mountDuration);
        const float elapsed = std::max(0.0f, sources.State().playerBoardShipTimer - snap);
        const float progress = SmoothStep01(Clamp01(elapsed / climb));
        const float height = sources.State().playerBoardShipAttachLocal.y +
            (pirate::fixed_ship::kBoardingLadder.y * kFixedShipAssetScale - sources.State().playerBoardShipAttachLocal.y) * progress;
        const float rung = (height - pirate::fixed_ship::kBoardingLower.y * kFixedShipAssetScale) /
            (pirate::fixed_ship::kBoardingRungSpacing * kFixedShipAssetScale);
        if (!climbAtRung(rung)) return false;
        if (elapsed >= climb)
        {
            const float mountTime = elapsed - climb;
            const float mountProgress = Clamp01(mountTime / mountDuration);
            CubeRigPose mount;
            if (!sources.Sample(*revisionMount, mountProgress * revisionMount->duration, mount)) return false;
            pose = BlendCubeRigPose(climbing, mount, SmoothStep01(Clamp01(mountTime / 0.16f)));
            pose = BlendCubeRigPose(pose, idle, SmoothStep01(Clamp01((mountProgress - 0.78f) / 0.22f)));
        }
        else if (sources.State().playerBoardShipTimer < snap)
        {
            CubeRigPose swim;
            const CubeRigClip* oldTread = sources.ReadClip("assets/animations/piratedx/clips/common/swim_idle.cuberigclip");
            if (!oldTread || !sources.Sample(*oldTread, timeSeconds * kCubeRigSwimPlaybackRate, swim)) return false;
            RemovePlayerRevisionRootTravel(swim);
            pose = BlendCubeRigPose(swim, climbing, SmoothStep01(Clamp01(sources.State().playerBoardShipTimer / snap)));
        }
        else pose = climbing;
        return true;
    }
    if (TownCellarLadderActive())
    {
        const auto* idle=sources.ReadClip("assets/animations/piratedx/clips/common/idle.cuberigclip");
        if (!idle || !sources.Sample(*idle,timeSeconds,pose)) return false;
        pose.positions[static_cast<size_t>(CubeRigNodeId::Root)]=kCubeRigNodeSpecs[static_cast<size_t>(CubeRigNodeId::Root)].restPosition;
        CubeRigPose climbing=pose;
        const float stride=std::sin(sources.State().townLadder.posePhase*kPi);
        AddCubeRigLocalRotation(climbing,CubeRigNodeId::Chest,-.14f,0,0);
        AddCubeRigLocalRotation(climbing,CubeRigNodeId::LeftShoulder,-1.28f-.34f*stride,.08f,.24f);
        AddCubeRigLocalRotation(climbing,CubeRigNodeId::RightShoulder,-1.28f+.34f*stride,-.08f,-.24f);
        AddCubeRigLocalRotation(climbing,CubeRigNodeId::LeftElbow,.72f+.24f*stride,0,0);
        AddCubeRigLocalRotation(climbing,CubeRigNodeId::RightElbow,.72f-.24f*stride,0,0);
        AddCubeRigLocalRotation(climbing,CubeRigNodeId::LeftWrist,-.20f,0,0);
        AddCubeRigLocalRotation(climbing,CubeRigNodeId::RightWrist,-.20f,0,0);
        AddCubeRigLocalRotation(climbing,CubeRigNodeId::LeftHip,.52f*stride,0,0);
        AddCubeRigLocalRotation(climbing,CubeRigNodeId::RightHip,-.52f*stride,0,0);
        AddCubeRigLocalRotation(climbing,CubeRigNodeId::LeftKnee,.66f-.28f*stride,0,0);
        AddCubeRigLocalRotation(climbing,CubeRigNodeId::RightKnee,.66f+.28f*stride,0,0);
        pose=BlendCubeRigPose(pose,climbing,sources.State().townLadder.poseBlend);
        return true;
    }
    constexpr float kTopMountDuration = 0.56f;
    const float snapDuration = std::max(0.05f, sources.State().playerBoardShipSnapDuration);
    const float climbDuration = std::max(
        0.20f,
        sources.State().playerBoardShipDuration - snapDuration - kTopMountDuration);
    const float mountStart = snapDuration + climbDuration;
    const size_t root = static_cast<size_t>(CubeRigNodeId::Root);
    const bool playingTopTransition = sources.State().playerBoardShipTimer >= mountStart;

    const CubeRigClip* idleClip = sources.ReadClip(
        "assets/animations/piratedx/clips/common/idle.cuberigclip");
    if (!idleClip || !sources.Sample(*idleClip, timeSeconds, pose))
        return false;
    pose.positions[root] = kCubeRigNodeSpecs[root].restPosition;

    const float climbTime = std::max(
        0.0f,
        sources.State().playerBoardShipTimer - snapDuration);
    float stride = std::sin(climbTime * 2.0f * kPi * 1.15f);
    {
        const float progress = SmoothStep01(Clamp01(climbTime/climbDuration));
        const float height = sources.State().playerBoardShipAttachLocal.y +
            (pirate::fixed_ship::kBoardingLadder.y*kFixedShipAssetScale-sources.State().playerBoardShipAttachLocal.y)*progress;
        // One alternating leg stroke per rung; follows distance instead of a
        // free-running clock, including the eased start/end of the climb.
        stride = std::sin((height-pirate::fixed_ship::kBoardingLower.y*kFixedShipAssetScale)*kPi /
            (pirate::fixed_ship::kBoardingRungSpacing*kFixedShipAssetScale));
    }
    CubeRigPose ladderPose = pose;
    AddCubeRigLocalRotation(ladderPose, CubeRigNodeId::Chest, -0.14f, 0.0f, 0.0f);
    AddCubeRigLocalRotation(ladderPose, CubeRigNodeId::LeftShoulder, -1.28f - 0.34f * stride, 0.08f, 0.24f);
    AddCubeRigLocalRotation(ladderPose, CubeRigNodeId::RightShoulder, -1.28f + 0.34f * stride, -0.08f, -0.24f);
    AddCubeRigLocalRotation(ladderPose, CubeRigNodeId::LeftElbow, 0.72f + 0.24f * stride, 0.0f, 0.0f);
    AddCubeRigLocalRotation(ladderPose, CubeRigNodeId::RightElbow, 0.72f - 0.24f * stride, 0.0f, 0.0f);
    AddCubeRigLocalRotation(ladderPose, CubeRigNodeId::LeftWrist, -0.20f, 0.0f, 0.0f);
    AddCubeRigLocalRotation(ladderPose, CubeRigNodeId::RightWrist, -0.20f, 0.0f, 0.0f);
    AddCubeRigLocalRotation(ladderPose, CubeRigNodeId::LeftHip, 0.52f * stride, 0.0f, 0.0f);
    AddCubeRigLocalRotation(ladderPose, CubeRigNodeId::RightHip, -0.52f * stride, 0.0f, 0.0f);
    AddCubeRigLocalRotation(ladderPose, CubeRigNodeId::LeftKnee, 0.66f - 0.28f * stride, 0.0f, 0.0f);
    AddCubeRigLocalRotation(ladderPose, CubeRigNodeId::RightKnee, 0.66f + 0.28f * stride, 0.0f, 0.0f);

    if (playingTopTransition)
    {
        constexpr float kMountCrossFadeDuration = 0.16f;
        const float mountTime = sources.State().playerBoardShipTimer - mountStart;
        const float progress = Clamp01(mountTime / kTopMountDuration);
        CubeRigPose mountPose;
        if (!SampleCubeRigFullBodyActionOriginalCpu(sources,
                "assets/animations/piratedx/clips/common/climb_up.cuberigclip",
                progress,
                mountPose))
        {
            return false;
        }
        // The simulation moves the capsule over the gunwale. Keep authored
        // limb motion, but do not apply the source clip's Root Motion twice.
        mountPose.positions[root] = kCubeRigNodeSpecs[root].restPosition;
        CubeRigPose transitionPose = BlendCubeRigPose(
            ladderPose,
            mountPose,
            SmoothStep01(Clamp01(mountTime / kMountCrossFadeDuration)));
        constexpr float kMountExitBlendStart = 0.78f;
        const float exitBlend = SmoothStep01(Clamp01(
            (progress - kMountExitBlendStart) /
            (1.0f - kMountExitBlendStart)));
        pose = BlendCubeRigPose(transitionPose, pose, exitBlend);
        return true;
    }

    if (sources.State().playerBoardShipTimer < snapDuration)
    {
        const CubeRigClip* swimClip = sources.ReadClip(
            "assets/animations/piratedx/clips/common/swim_idle.cuberigclip");
        CubeRigPose swimPose;
        if (!swimClip || !sources.Sample(
                *swimClip,
                timeSeconds * kCubeRigSwimPlaybackRate,
                swimPose))
            return false;
        swimPose.positions[root] = kCubeRigNodeSpecs[root].restPosition;
        pose = BlendCubeRigPose(
            swimPose,
            ladderPose,
            SmoothStep01(Clamp01(sources.State().playerBoardShipTimer / snapDuration)));
    }
    else
    {
        pose = ladderPose;
    }
    return true;
}

bool SampleCubeRigCaptainLadderPose(float timeSeconds, CubeRigPose& pose)
{
    CaptainPoseOriginalSourcesCpu sources;
    return SampleCubeRigCaptainLadderPoseOriginalCpu(sources, timeSeconds, pose);
}

template<class OriginalSources>
bool SamplePlayerUnarmedVisualPoseOriginalCpu(OriginalSources& sources, float timeSeconds, CubeRigPose& pose)
{
    const char* attackPath = CubeRigCaptainUnarmedClipPathOriginalCpu(sources);
    const CubeRigClip* attackClip = sources.ReadClip(attackPath);
    const CubeRigClip* idleClip = sources.ReadClip(
        sources.ArenaPath("idle", "assets/animations/piratedx/clips/common/idle.cuberigclip"));
    if (!attackClip || !idleClip) return false;
    const WeaponActionStep& step = PlayerWeaponActionStep(
        sources.State().playerWeaponAction,
        kItems[0],
        false,
        sources.State().playerMeleeComboIndex);
    const float gameplayImpact = std::clamp(
        MeleeHitMomentSecondsOriginalCpu(sources.State(),step),
        0.001f,
        std::max(0.001f, sources.State().playerMeleeDuration - 0.001f));
    const float clipImpact = std::clamp(
        CubeRigMarkerTime(*attackClip, "Impact", attackClip->duration * 0.25f),
        0.001f,
        attackClip->duration - 0.001f);
    const float timer = std::clamp(
        sources.State().playerMeleeTimer,
        0.0f,
        sources.State().playerMeleeDuration);
    const float clipTime = timer <= gameplayImpact
        ? timer / gameplayImpact * clipImpact
        : clipImpact + (timer - gameplayImpact) /
            std::max(0.001f, sources.State().playerMeleeDuration - gameplayImpact) *
            (attackClip->duration - clipImpact);
    CubeRigPose attackPose;
    CubeRigPose idlePose;
    if (!sources.Sample(*attackClip, clipTime, attackPose) ||
        !sources.Sample(*idleClip, timeSeconds, idlePose))
    {
        return false;
    }
    const size_t root = static_cast<size_t>(CubeRigNodeId::Root);
    attackPose.positions[root].x = kCubeRigNodeSpecs[root].restPosition.x;
    attackPose.positions[root].z = kCubeRigNodeSpecs[root].restPosition.z;
    ApplyCubeRigUnarmedSkillVariant(
        attackPose,
        sources.State().playerWeaponAction,
        timer / std::max(0.001f, sources.State().playerMeleeDuration));
    const float blendIn = SmoothStep01(Clamp01(timer / 0.055f));
    const float blendOut = SmoothStep01(Clamp01(
        (sources.State().playerMeleeDuration - timer) / 0.085f));
    pose = BlendCubeRigPose(
        idlePose,
        attackPose,
        std::min(blendIn, blendOut));
    return true;
}

bool SamplePlayerUnarmedVisualPose(float timeSeconds, CubeRigPose& pose)
{
    CaptainPoseOriginalSourcesCpu sources;
    return SamplePlayerUnarmedVisualPoseOriginalCpu(sources, timeSeconds, pose);
}

struct CubeRigCaptainPoseSampleCpu
{
    CubeRigModelPose modelPose;
    XMMATRIX actorWorld = XMMatrixIdentity(), humanoidRightHand = XMMatrixIdentity();
    HumanBakedClip bakedClip = HumanBakedClip::Idle, lowerBodyClip = HumanBakedClip::Idle;
    float bakedSampleTime = 0;
    const char* nativeClipOverride = nullptr;
    HumanoidIkMode humanoidIkMode = HumanoidIkMode::None;
    bool nativeSampleNormalized = false;
    bool deathAction = false, hitAction = false, ladderAction = false, dodgeAction = false;
    bool jumpAction = false, swimAction = false, itemUseAction = false, grappleAction = false;
    bool armedMeleeAttack = false, unarmedAttack = false, floatingUpperBody = false;
};
// CPU pose selection shares the original visual walk/transition state. It
// must be called once by the scene owner, never by an extra draw/CSM pass.
template<class OriginalSources>
bool SampleCubeRigCaptainPoseCpuOriginalCpu(OriginalSources& sources, const XMFLOAT3& visualRoot, float yaw, const XMFLOAT3& scale,
    float timeSeconds, bool moving, CubeRigCaptainPoseSampleCpu& sample)
{
    if (!CubeRigCaptainSafeForRigidPose()) return false;
    auto nativeDisplay = sources.NativeDisplay(PolygonPlayerRequestedSelectionCpu(true) > 0);
    CubeRigPose localPose;
    const bool deathAction = sources.State().playerHealth <= 0;
    const bool hitAction = !deathAction && sources.State().playerHitReactionTimer > 0.0f;
    const bool ladderAction = !deathAction && !hitAction && (sources.State().playerClimbingShipLadder || TownCellarLadderActive());
    const bool dodgeAction = !deathAction && !hitAction && !ladderAction && sources.State().playerDodgeActive;
    const bool jumpAction = !deathAction && !hitAction && !dodgeAction &&
        sources.State().playerJumpAnimationActive;
    const bool landAction = !deathAction && !hitAction && !dodgeAction && !jumpAction &&
        sources.State().playerLandAnimationTimer > 0.0f;
    const bool floatingWeaponAction = IsWorldSurfaceFloating() &&
        (IsPlayerHoldingMeleeWeapon() || IsPlayerHoldingRangedWeapon() ||
            IsPlayerHoldingGrapple() || sources.State().playerGrappleActive ||
            sources.State().playerGrappleFiring || sources.State().playerGrappleRetracting ||
            sources.State().playerMeleeActive || sources.State().playerItemUseActive || sources.State().playerThrowActive ||
            sources.State().playerRangedAnim > 0.0f);
    const bool swimAction = !deathAction && !hitAction && !dodgeAction && !jumpAction &&
        !landAction && !ladderAction && IsWorldSwimmingInWater() && !floatingWeaponAction;
    const bool itemUseAction = !deathAction && !hitAction && !dodgeAction &&
        !jumpAction && !landAction && !swimAction && sources.State().playerItemUseActive;
    const bool throwAction = !deathAction && !hitAction && !dodgeAction &&
        !ladderAction && !swimAction && !itemUseAction &&
        (sources.State().playerThrowActive || (!jumpAction && !landAction &&
            sources.State().playerRangedAnim > 0.0f && !IsPlayerHoldingRangedWeapon())) &&
        !sources.State().playerMeleeActive;
    const bool grappleAction = !deathAction && !hitAction && !dodgeAction &&
        !jumpAction && !landAction && !swimAction && !itemUseAction &&
        !throwAction && (IsPlayerHoldingGrapple() || sources.State().playerGrappleActive ||
            sources.State().playerGrappleFiring || sources.State().playerGrappleRetracting);
    const bool guardAction = !deathAction && !hitAction && !dodgeAction &&
        !jumpAction && !landAction && !swimAction && !itemUseAction &&
        !throwAction && !grappleAction &&
        (sources.State().playerGuardActive || sources.State().playerGuardBlend > 0.01f) &&
        HasPlayerMelee();
    const bool pistolAction = !deathAction && !hitAction && !dodgeAction && !jumpAction &&
        !landAction && !swimAction && !itemUseAction && !throwAction &&
        !grappleAction && !guardAction && CubeRigCaptainPistolActive();
    const int rangedItemIndex = PlayerRenderRangedItemIndex();
    const bool genericRangedAction = !deathAction && !hitAction && !dodgeAction &&
        !jumpAction && !landAction && !swimAction && !itemUseAction &&
        !throwAction && !grappleAction && !guardAction && !pistolAction &&
        IsPlayerHoldingRangedWeapon() && IsValidItemIndex(rangedItemIndex) &&
        Item(rangedItemIndex).kind == ItemKind::Ranged;
    const bool armedMeleeAttack = !deathAction && !hitAction && !dodgeAction &&
        !jumpAction && !landAction && !swimAction && !itemUseAction &&
        !throwAction && !grappleAction && !guardAction && !pistolAction &&
        !genericRangedAction &&
        CubeRigCaptainArmedMeleeAttackActive();
    const bool unarmedAttack = !deathAction && !hitAction && !dodgeAction &&
        !jumpAction && !landAction && !swimAction && !itemUseAction &&
        !throwAction && !grappleAction && !guardAction && !pistolAction &&
        !genericRangedAction &&
        !armedMeleeAttack && CubeRigCaptainUnarmedAttackActive();
    if (deathAction)
    {
        const char* deathPath = sources.ArenaPath("death",
            "assets/animations/piratedx/clips/common/death_01.cuberigclip");
        const CubeRigClip* clip = sources.ReadClip(deathPath);
        CubeRigPose neutralPose;
        if (!clip || !SampleCubeRigFullBodyActionOriginalCpu(sources,
                deathPath,
                sources.State().playerDeathAnimTimer / std::max(0.001f, clip->duration),
                localPose) ||
            !SampleCubeRigCaptainNeutralPoseOriginalCpu(sources,timeSeconds, neutralPose))
        {
            return false;
        }
        const float blendIn = SmoothStep01(Clamp01(sources.State().playerDeathAnimTimer / 0.08f));
        localPose = BlendCubeRigPose(neutralPose, localPose, blendIn);
    }
    else if (hitAction)
    {
        CubeRigPose neutralPose;
        const float duration = std::max(0.001f, sources.State().playerHitReactionDuration);
        const float elapsed = std::clamp(duration - sources.State().playerHitReactionTimer, 0.0f, duration);
        const char* hitPath = sources.State().playerHitReactionWeight >= 0.68f
            ? "assets/animations/piratedx/clips/common/hit_head.cuberigclip"
            : "assets/animations/piratedx/clips/common/hit_chest.cuberigclip";
        hitPath = sources.ArenaPath(
            sources.State().playerHitReactionWeight >= 0.68f ? "hit_head" : "hit_body", hitPath);
        if (!SampleCubeRigFullBodyActionOriginalCpu(sources,
                hitPath,
                elapsed / duration,
                localPose) ||
            !SampleCubeRigCaptainNeutralPoseOriginalCpu(sources,timeSeconds, neutralPose))
        {
            return false;
        }
        const float blendIn = SmoothStep01(Clamp01(elapsed / 0.045f));
        const float blendOut = SmoothStep01(Clamp01(sources.State().playerHitReactionTimer / 0.065f));
        localPose = BlendCubeRigPose(neutralPose, localPose, std::min(blendIn, blendOut));
    }
    else if (ladderAction)
    {
        if (!SampleCubeRigCaptainLadderPoseOriginalCpu(sources,timeSeconds, localPose))
            return false;
    }
    else if (dodgeAction)
    {
        CubeRigPose neutralPose;
        const float duration = std::max(0.001f, sources.State().playerDodgeDuration);
        const float normalized = Clamp01(sources.State().playerDodgeTimer / duration);
        if (!SampleCubeRigFullBodyActionOriginalCpu(sources,
                sources.ArenaPath(sources.State().actionTestArena ? sources.DodgeAction() : "roll_front", "assets/animations/piratedx/clips/common/dodge_roll.cuberigclip"),
                normalized,
                localPose) ||
            !SampleCubeRigCaptainNeutralPoseOriginalCpu(sources,timeSeconds, neutralPose))
        {
            return false;
        }
        const float blendIn = SmoothStep01(Clamp01(sources.State().playerDodgeTimer / 0.035f));
        const float blendOut = SmoothStep01(Clamp01(
            (duration - sources.State().playerDodgeTimer) / 0.055f));
        localPose = BlendCubeRigPose(neutralPose, localPose, std::min(blendIn, blendOut));
    }
    else if (jumpAction)
    {
        CubeRigPose neutralPose;
        constexpr float kJumpStartVisualSeconds = 0.22f;
        const bool startPhase = sources.State().playerJumpAnimationTimer < kJumpStartVisualSeconds;
        const bool sampled = startPhase
            ? SampleCubeRigFullBodyActionOriginalCpu(sources,
                sources.ArenaPath("jump_start", "assets/animations/piratedx/clips/common/jump_start.cuberigclip"),
                sources.State().playerJumpAnimationTimer / kJumpStartVisualSeconds,
                localPose)
            : SampleCubeRigLoopingFullBodyActionOriginalCpu(sources,
                sources.ArenaPath("jump_loop_z0", "assets/animations/piratedx/clips/common/jump_loop.cuberigclip"),
                sources.State().playerJumpAnimationTimer - kJumpStartVisualSeconds,
                localPose);
        if (!sampled || !SampleCubeRigCaptainNeutralPoseOriginalCpu(sources,timeSeconds, neutralPose))
        {
            return false;
        }
        if (CharacterRevisionEnabled() && sources.VisualActionsActive())
        {
            for (CubeRigNodeId node : {CubeRigNodeId::Root, CubeRigNodeId::Hips})
                localPose.positions[static_cast<size_t>(node)] = kCubeRigNodeSpecs[static_cast<size_t>(node)].restPosition;
        }
        const float blendIn = SmoothStep01(Clamp01(sources.State().playerJumpAnimationTimer / 0.045f));
        localPose = BlendCubeRigPose(neutralPose, localPose, blendIn);
    }
    else if (landAction)
    {
        CubeRigPose neutralPose;
        const float duration = std::max(0.001f, sources.State().playerLandAnimationDuration);
        const float elapsed = std::clamp(duration - sources.State().playerLandAnimationTimer, 0.0f, duration);
        if (!SampleCubeRigFullBodyActionOriginalCpu(sources,
                sources.ArenaPath("jump_landing", "assets/animations/piratedx/clips/common/jump_land.cuberigclip"),
                elapsed / duration,
                localPose) ||
            !SampleCubeRigCaptainNeutralPoseOriginalCpu(sources,timeSeconds, neutralPose))
        {
            return false;
        }
        if (CharacterRevisionEnabled() && sources.VisualActionsActive())
        {
            for (CubeRigNodeId node : {CubeRigNodeId::Root, CubeRigNodeId::Hips})
                localPose.positions[static_cast<size_t>(node)] = kCubeRigNodeSpecs[static_cast<size_t>(node)].restPosition;
        }
        const float blendOut = SmoothStep01(Clamp01(sources.State().playerLandAnimationTimer / 0.07f));
        localPose = BlendCubeRigPose(neutralPose, localPose, blendOut);
    }
    else if (swimAction)
    {
        const CubeRigClip* idleClip = sources.ReadClip(
            "assets/animations/piratedx/clips/common/swim_idle.cuberigclip");
        const CubeRigClip* forwardClip = sources.ReadClip(
            PlayerRevisionClipPathOriginalCpu(sources,"assets/animations/piratedx/clips/player/swim_forward.cuberigclip",
                "assets/animations/piratedx/clips/common/swim_forward.cuberigclip"));
        CubeRigPose idlePose;
        CubeRigPose forwardPose;
        if (!idleClip || !forwardClip ||
            !sources.Sample(
                *idleClip,
                timeSeconds * kCubeRigSwimPlaybackRate,
                idlePose) ||
            !sources.Sample(
                *forwardClip,
                sources.State().playerMoveAnim * forwardClip->duration /
                    (2.0f * kPi) * kCubeRigSwimPlaybackRate,
                forwardPose))
        {
            return false;
        }
        const size_t root = static_cast<size_t>(CubeRigNodeId::Root);
        idlePose.positions[root].x = kCubeRigNodeSpecs[root].restPosition.x;
        idlePose.positions[root].z = kCubeRigNodeSpecs[root].restPosition.z;
        forwardPose.positions[root].x = kCubeRigNodeSpecs[root].restPosition.x;
        forwardPose.positions[root].z = kCubeRigNodeSpecs[root].restPosition.z;
        localPose = BlendCubeRigPose(
            idlePose,
            forwardPose,
            SmoothStep01(Clamp01(sources.State().playerSwimAnimationBlend)));
    }
    else if (itemUseAction)
    {
        const bool reading = IsValidItemIndex(sources.State().playerItemUseItemIndex) &&
            Item(sources.State().playerItemUseItemIndex).kind == ItemKind::Book;
        const float progress = Clamp01(
            sources.State().playerItemUseTimer /
            std::max(0.001f, sources.State().playerItemUseDuration));
        CubeRigPose revisionReference;
        if (!SamplePlayerRevisionItemPoseOriginalCpu(sources,sources.State().playerItemUseItemIndex, progress,
                localPose, revisionReference) && !SampleCubeRigFullBodyActionOriginalCpu(sources,
                reading
                    ? "assets/animations/piratedx/clips/common/interact.cuberigclip"
                    : "assets/animations/piratedx/clips/common/consume.cuberigclip",
                progress,
                localPose))
        {
            return false;
        }
    }
    else if (throwAction)
    {
        const float progress = sources.State().playerThrowActive
            ? Clamp01(sources.State().playerThrowTimer / kPlayerThrowDuration)
            : Clamp01(1.0f - sources.State().playerRangedAnim / 0.44f);
        if (!SamplePlayerRevisionThirdPersonThrowPoseOriginalCpu(sources,localPose) && !SampleCubeRigFullBodyActionOriginalCpu(sources,
                "assets/animations/piratedx/clips/common/throw.cuberigclip",
                progress,
                localPose))
        {
            return false;
        }
    }
    else if (grappleAction)
    {
        float progress = 0.52f;
        if (sources.State().playerGrappleFiring)
        {
            progress = 0.18f + 0.42f * Clamp01(
                sources.State().playerGrappleFireTimer /
                std::max(0.001f, sources.State().playerGrappleFireDuration));
        }
        else if (sources.State().playerGrappleRetracting)
        {
            progress = 0.60f + 0.40f * Clamp01(
                sources.State().playerGrappleRetractTimer /
                std::max(0.001f, sources.State().playerGrappleRetractDuration));
        }
        if (!SampleCubeRigFullBodyActionOriginalCpu(sources,
                "assets/animations/piratedx/clips/common/throw.cuberigclip",
                progress,
                localPose))
        {
            return false;
        }
        AddCubeRigLocalRotation(localPose, CubeRigNodeId::LeftShoulder, -0.24f, 0.0f, 0.18f);
        AddCubeRigLocalRotation(localPose, CubeRigNodeId::LeftElbow, 0.42f, 0.0f, 0.0f);
    }
    else if (guardAction)
    {
        if (!SampleCubeRigGuardPoseOriginalCpu(sources,timeSeconds, localPose)) return false;
    }
    else if (pistolAction)
    {
        CubeRigPose readyPose;
        if (!SampleCubeRigPistolReadyPoseOriginalCpu(sources,timeSeconds, moving, readyPose)) return false;
        if (sources.State().playerRangedAnim > 0.0f)
        {
            constexpr float kPistolGameplayShootSeconds = 0.28f;
            const float progress = Clamp01(
                1.0f - sources.State().playerRangedAnim / kPistolGameplayShootSeconds);
            CubeRigPose shootPose;
            if (!SampleCubeRigFullBodyActionOriginalCpu(sources,
                    "assets/animations/piratedx/clips/ranged/pistol_shoot.cuberigclip",
                    progress,
                    shootPose))
            {
                return false;
            }
            const float blendOut = SmoothStep01(Clamp01((1.0f - progress) / 0.14f));
            localPose = BlendCubeRigPose(readyPose, shootPose, blendOut);
        }
        else if (sources.State().playerReload > 0.0f)
        {
            const float duration = std::max(0.001f, sources.State().playerRangedReloadDuration);
            const float elapsed = std::clamp(duration - sources.State().playerReload, 0.0f, duration);
            // Gameplay starts reload and recoil together. Delay the visual
            // reload clock until the short shoot pose has finished so the
            // authored reload cannot appear halfway complete after one frame.
            constexpr float kPistolGameplayShootSeconds = 0.28f;
            const float visualProgress = Clamp01(
                (elapsed - kPistolGameplayShootSeconds) /
                std::max(0.001f, duration - kPistolGameplayShootSeconds));
            CubeRigPose reloadPose;
            if (!SampleCubeRigFullBodyActionOriginalCpu(sources,
                    "assets/animations/piratedx/clips/ranged/pistol_reload.cuberigclip",
                    visualProgress,
                    reloadPose))
            {
                return false;
            }
            const float blendIn = SmoothStep01(Clamp01(visualProgress / 0.10f));
            const float blendOut = SmoothStep01(Clamp01((1.0f - visualProgress) / 0.10f));
            localPose = BlendCubeRigPose(
                readyPose,
                reloadPose,
                std::min(blendIn, blendOut));
        }
        else
        {
            localPose = readyPose;
        }
    }
    else if (genericRangedAction)
    {
        const RangedWeaponFamily family = RangedFamily(Item(rangedItemIndex));
        CubeRigPose readyPose;
        if (!SampleCubeRigGenericRangedReadyPoseOriginalCpu(sources,
                timeSeconds,
                moving,
                family,
                readyPose))
        {
            return false;
        }
        if (sources.State().playerRangedAnim > 0.0f || sources.State().playerBowReleaseTimer > 0.0f)
        {
            const float shootSeconds = family == RangedWeaponFamily::Bow
                ? 0.24f
                : (family == RangedWeaponFamily::DragonGun
                    ? 0.46f
                    : (family == RangedWeaponFamily::Musket ? 0.38f : 0.28f));
            const float remaining = family == RangedWeaponFamily::Bow
                ? sources.State().playerBowReleaseTimer
                : sources.State().playerRangedAnim;
            const float progress = Clamp01(1.0f - remaining / shootSeconds);
            CubeRigPose shootPose, revisionReference;
            const bool revisionShot = SamplePlayerRevisionLongGunPoseOriginalCpu(sources,family, true, progress,
                shootPose, revisionReference);
            if (!revisionShot && !SampleCubeRigFullBodyActionOriginalCpu(sources,
                    "assets/animations/piratedx/clips/ranged/pistol_shoot.cuberigclip", progress, shootPose)) return false;
            if (revisionShot)
            {
                const float pitch = std::clamp(sources.State().camera.pitch, -0.72f, 0.72f);
                AddCubeRigLocalRotation(shootPose, CubeRigNodeId::Chest, -pitch * 0.22f, 0, 0);
                AddCubeRigLocalRotation(shootPose, CubeRigNodeId::RightShoulder, -pitch * 0.58f, 0, 0);
                AddCubeRigLocalRotation(shootPose, CubeRigNodeId::LeftShoulder, -pitch * 0.46f, 0, 0);
            }
            CopyCubeRigUpperBody(shootPose, readyPose);
            localPose = readyPose;
            const float kick = revisionShot ? 0.0f : std::sin(progress * kPi);
            AddCubeRigLocalRotation(localPose, CubeRigNodeId::Chest, 0.12f * kick, 0.0f, 0.0f);
            AddCubeRigLocalRotation(localPose, CubeRigNodeId::RightShoulder, 0.22f * kick, 0.0f, 0.0f);
        }
        else if (sources.State().playerReload > 0.0f && family != RangedWeaponFamily::Bow)
        {
            CubeRigPose reloadPose;
            const float progress = PlayerRangedReloadProgress();
            if (!SampleCubeRigFullBodyActionOriginalCpu(sources,
                    "assets/animations/piratedx/clips/ranged/pistol_reload.cuberigclip",
                    progress,
                    reloadPose))
            {
                return false;
            }
            const float blend = std::sin(Clamp01(progress) * kPi);
            localPose = BlendCubeRigPose(readyPose, reloadPose, blend);
            // Keep the support hand near the long weapon instead of inheriting
            // the pistol clip's free left arm.
            if (family != RangedWeaponFamily::Pistol)
            {
                AddCubeRigLocalRotation(localPose, CubeRigNodeId::LeftShoulder, -0.34f * blend, 0.0f, 0.20f * blend);
                AddCubeRigLocalRotation(localPose, CubeRigNodeId::LeftElbow, 0.52f * blend, 0.0f, 0.0f);
            }
        }
        else
        {
            localPose = readyPose;
        }
    }
    else if (armedMeleeAttack)
    {
        const ItemDef& weapon = Item(sources.State().playerMeleeItemIndex);
        const WeaponFamily family = MeleeWeaponFamily(weapon, true);
        const CubeRigClip* idleClip = sources.ReadClip(
            sources.ArenaPath("armed_idle", "assets/animations/piratedx/clips/cutlass/idle.cuberigclip"));
        if (!idleClip) return false;
        const WeaponActionStep& step = PlayerWeaponActionStep(
            sources.State().playerWeaponAction,
            weapon,
            true,
            sources.State().playerMeleeComboIndex);
        const bool chargeAction =
            sources.State().playerWeaponAction == PlayerWeaponAction::CutlassCharge;
        const float gameplayImpact = std::clamp(
            MeleeHitMomentSeconds(step),
            0.001f,
            std::max(0.001f, sources.State().playerMeleeDuration - 0.001f));
        const float timer = std::clamp(sources.State().playerMeleeTimer, 0.0f, sources.State().playerMeleeDuration);
        const float chargeBlend = SmoothStep01(Clamp01(timer / 0.22f));
        CubeRigPose attackPose;
        CubeRigPose idlePose;
        if (!sources.Sample(*idleClip, timeSeconds, idlePose))
        {
            return false;
        }
        float actionBlend = 0.0f;
        const PlayerRevisionMeleeBinding* revisionBinding = nullptr;
        CubeRigPose revisionReference;
        if (family==WeaponFamily::Cutlass && sources.State().playerWeaponAction==PlayerWeaponAction::Normal &&
            !idlePose.nativeFrames && !sources.State().actionTestArena &&
            (sources.State().mode==PlayerMode::IslandWalk || sources.State().mode==PlayerMode::DeckWalk))
        {
            // The display pass will apply the cut on top of this live idle,
            // or the current gait. Never blend through the legacy combat idle.
            attackPose=idlePose;
            actionBlend=1.f;
        }
        else if (SamplePlayerRevisionMeleePoseOriginalCpu(sources,attackPose, revisionReference, revisionBinding))
        {
            // This sample already includes its own reference-pose transitions.
            actionBlend = 1.0f;
        }
        else if (sources.State().playerWeaponAction == PlayerWeaponAction::Normal)
        {
            const HumanoidMeleeActionDefinition& definition =
                HumanoidMeleeActionDefinitionFor(
                    family, sources.State().playerMeleeComboIndex);
            const float actionProgress =
                HumanoidMeleeProgressFromGameplayTime(
                    definition,
                    timer,
                    sources.State().playerMeleeDuration,
                    gameplayImpact);
            HumanoidMeleePoseSample actionSample;
            if (!SampleHumanoidNormalMeleeActionOriginalCpu(sources,
                    family,
                    sources.State().playerMeleeComboIndex,
                    actionProgress,
                    actionSample))
            {
                return false;
            }
            attackPose = actionSample.localPose;
            actionBlend = actionSample.blendWeight;
        }
        else
        {
            const char* attackPath = CubeRigCaptainArmedMeleeClipPath(
                family,
                sources.State().playerWeaponAction,
                sources.State().playerMeleeComboIndex);
            const CubeRigClip* attackClip = sources.ReadClip(attackPath);
            if (!attackClip) return false;
            const float clipImpact = std::clamp(
                CubeRigMarkerTime(
                    *attackClip,
                    "Impact",
                    attackClip->duration * 0.35f),
                0.001f,
                attackClip->duration - 0.001f);
            const float clipTime = chargeAction
                ? attackClip->duration * 0.52f * chargeBlend
                : (timer <= gameplayImpact
                    ? timer / gameplayImpact * clipImpact
                    : clipImpact + (timer - gameplayImpact) /
                        std::max(
                            0.001f,
                            sources.State().playerMeleeDuration - gameplayImpact) *
                        (attackClip->duration - clipImpact));
            if (!sources.Sample(*attackClip, clipTime, attackPose))
                return false;
            const size_t root = static_cast<size_t>(CubeRigNodeId::Root);
            attackPose.positions[root].x = kCubeRigNodeSpecs[root].restPosition.x;
            attackPose.positions[root].z = kCubeRigNodeSpecs[root].restPosition.z;
            const float blendIn = SmoothStep01(Clamp01(timer / 0.075f));
            const float blendOut = chargeAction
                ? 1.0f
                : SmoothStep01(Clamp01(
                    (sources.State().playerMeleeDuration - timer) / 0.10f));
            ApplyCubeRigArmedMeleeVariant(
                attackPose,
                family,
                sources.State().playerWeaponAction,
                sources.State().playerMeleeComboIndex,
                chargeAction
                    ? chargeBlend
                    : timer / std::max(0.001f, sources.State().playerMeleeDuration));
            actionBlend = std::min(blendIn, blendOut);
        }
        localPose = BlendCubeRigPose(
            idlePose, attackPose, actionBlend);
    }
    else if (unarmedAttack)
    {
        if (!SamplePlayerUnarmedVisualPoseOriginalCpu(sources,timeSeconds, localPose)) return false;
    }
    else
    {
        const char* clipPath = moving
            ? "assets/animations/piratedx/clips/common/walk.cuberigclip"
            : "assets/animations/piratedx/clips/common/idle.cuberigclip";
        clipPath = sources.ArenaPath(moving
            ? (sources.State().playerMovementDebug.running ? "run" : "walk") : "idle", clipPath);
        const CubeRigClip* clip = sources.ReadClip(clipPath);
        if (!clip) return false;
        const float sampleTime = moving
            ? CubeRigPlayerWalkSampleTimeOriginalCpu(sources,*clip)
            : timeSeconds;
        if (!sources.Sample(*clip, sampleTime, localPose)) return false;
        if (IsPlayerHoldingMeleeWeapon())
        {
            const CubeRigClip* cutlassIdle = sources.ReadClip(
                sources.ArenaPath("armed_idle", "assets/animations/piratedx/clips/cutlass/idle.cuberigclip"));
            CubeRigPose upperPose;
            if (!cutlassIdle || !sources.Sample(*cutlassIdle, timeSeconds, upperPose)) return false;
            if (moving)
            {
                const WeaponFamily family = PlayerRenderMeleeFamily();
                CopyPlayerMovingWeaponCarryPose(upperPose, localPose,
                    family == WeaponFamily::Heavy || family == WeaponFamily::Long);
            }
            else CopyCubeRigUpperBody(upperPose, localPose);
        }
        if (sources.State().debugPlayerMovementLeanEnabled)
        {
            AddCubeRigLocalRotation(
                localPose,
                CubeRigNodeId::Hips,
                sources.State().playerMovementLeanPitch * 0.38f,
                0.0f,
                sources.State().playerMovementLeanRoll * 0.38f);
            AddCubeRigLocalRotation(
                localPose,
                CubeRigNodeId::Chest,
                sources.State().playerMovementLeanPitch * 0.62f,
                0.0f,
                sources.State().playerMovementLeanRoll * 0.62f);
        }
    }
    if (throwAction && sources.State().playerThrowActive && (jumpAction || landAction))
    {
        // Jump/landing owns the root, pelvis and legs. Only the throwing upper
        // body is overlaid; simulation remains the sole owner of vertical travel.
        CubeRigPose upperPose;
        if (SamplePlayerRevisionThirdPersonThrowPoseOriginalCpu(sources,upperPose))
        {
            for (size_t node = static_cast<size_t>(CubeRigNodeId::Spine);
                node <= static_cast<size_t>(CubeRigNodeId::RightHandSocket); ++node)
            {
                localPose.positions[node] = upperPose.positions[node];
                localPose.rotations[node] = upperPose.rotations[node];
            }
            for (CubeRigNodeId node : {CubeRigNodeId::BackSocket, CubeRigNodeId::WeaponGrip,
                CubeRigNodeId::WeaponTip, CubeRigNodeId::ShieldGrip, CubeRigNodeId::ShieldFront})
            {
                const size_t index = static_cast<size_t>(node);
                localPose.positions[index] = upperPose.positions[index];
                localPose.rotations[index] = upperPose.rotations[index];
            }
        }
    }
    float hitReactionPulse = 0.0f;
    if (hitAction)
    {
        const float duration = std::max(0.001f, sources.State().playerHitReactionDuration);
        const float elapsed = std::clamp(duration - sources.State().playerHitReactionTimer, 0.0f, duration);
        hitReactionPulse = std::sin(Clamp01(elapsed / duration) * kPi);
        AddCubeRigLocalRotation(
            localPose,
            CubeRigNodeId::Hips,
            sources.State().playerHitReactionPitch * hitReactionPulse * 0.34f,
            0.0f,
            sources.State().playerHitReactionRoll * hitReactionPulse * 0.34f);
        AddCubeRigLocalRotation(
            localPose,
            CubeRigNodeId::Chest,
            sources.State().playerHitReactionPitch * hitReactionPulse * 0.66f,
            0.0f,
            sources.State().playerHitReactionRoll * hitReactionPulse * 0.66f);
    }
    const bool floatingUpperBody = floatingWeaponAction && !deathAction && !hitAction && !ladderAction;
    if (floatingUpperBody)
    {
        const CubeRigClip* floatClip = sources.ReadClip(
            "assets/animations/piratedx/clips/common/swim_idle.cuberigclip");
        CubeRigPose floatPose;
        if (floatClip && sources.Sample(*floatClip, timeSeconds * kCubeRigSwimPlaybackRate, floatPose))
        {
            // Keep the weapon pose above the waist while the legs tread water.
            for (CubeRigNodeId node : {CubeRigNodeId::Hips,
                CubeRigNodeId::LeftHip, CubeRigNodeId::LeftKnee, CubeRigNodeId::LeftAnkle,
                CubeRigNodeId::RightHip, CubeRigNodeId::RightKnee, CubeRigNodeId::RightAnkle})
            {
                const size_t index = static_cast<size_t>(node);
                localPose.positions[index] = floatPose.positions[index];
                localPose.rotations[index] = floatPose.rotations[index];
            }
        }
    }
    const char* arenaAction = deathAction ? "death" : hitAction ? "hit" : dodgeAction ? "dodge"
        : jumpAction ? "jump" : landAction ? "land" : ladderAction ? "ladder"
        : itemUseAction ? "item" : throwAction ? "throw" : grappleAction ? "grapple"
        : guardAction ? "guard" : pistolAction || genericRangedAction
            ? (moving ? (sources.State().playerMovementDebug.running ? "ranged_run" : "ranged_walk") : "ranged")
        : armedMeleeAttack ? "armed_attack" : unarmedAttack ? CubeRigCaptainUnarmedClipPathOriginalCpu(sources)
        : IsPlayerHoldingMeleeWeapon()
            ? (moving ? (sources.State().playerMovementDebug.running ? "armed_run" : "armed_walk") : "armed_idle")
        : moving ? (sources.State().playerMovementDebug.running ? "run" : "walk") : "idle";
    if (sources.State().playerThrowActive && throwAction)
    {
        // Switching view near release must not restart a 90 ms display blend.
        sources.Transition().action = arenaAction;
        sources.Transition().visible = localPose;
        sources.Transition().changedAt = timeSeconds - 1.0f;
        sources.Transition().initialized = true;
    }
    else sources.BlendTransition(localPose, arenaAction, timeSeconds);
    GullhookArt::Adapt(localPose,GullhookArt::Bell);
    if(PiratePrologue::Active() && !localPose.nativeFrames &&
       (std::string_view(arenaAction)=="idle" || std::string_view(arenaAction)=="armed_idle" ||
        std::string_view(arenaAction)=="walk" || std::string_view(arenaAction)=="run" ||
        std::string_view(arenaAction)=="armed_walk" || std::string_view(arenaAction)=="armed_run"))
        GullhookArt::CaptainSteps(localPose,moving,IsPlayerHoldingMeleeWeapon());


    // The external normal-proportioned geometry shares CubeRig's humanoid
    // rest proportions. Keep one uniform world calibration after evaluation.
    constexpr float kRigToPirateScale = 0.66f;
    float rootY = visualRoot.y - CharacterVisualRootLift(scale.y) - 0.03f * scale.y;
    if (IsWorldSwimmingInWater() && !ladderAction)
    {
        // Treading water is upright and needs a deeper root than the nearly
        // horizontal forward stroke. Blend the visual-only sink with the pose
        // so the waterline stays around the torso instead of the feet/hips.
        const float swimSinkModels = 0.42f - 0.22f * SmoothStep01(Clamp01(sources.State().playerSwimAnimationBlend));
        rootY -= scale.y * swimSinkModels;
    }
    const XMMATRIX actorWorld =
        XMMatrixScaling(
            scale.x * kRigToPirateScale,
            scale.y * kRigToPirateScale,
            scale.z * kRigToPirateScale) *
        // CubeRig is authored +Z-forward. CharacterRenderYaw adds PI solely
        // for legacy -Z-forward meshes and must never be applied here.
        XMMatrixRotationY(yaw + sources.State().playerHitReactionYawOffset * hitReactionPulse) *
        XMMatrixTranslation(visualRoot.x, rootY, visualRoot.z);
    if(!deathAction && !hitAction && !dodgeAction && !armedMeleeAttack && !unarmedAttack && !swimAction)
        GullhookArt::CaptainPose(localPose,timeSeconds,actorWorld);
    if(ActionPlayback::Enabled()){
        const auto& state=sources.State();
        if(hitAction)
            ActionPlayback::Hit(localPose,state.playerHitReactionTimer,state.playerHitReactionDuration);
        else if(armedMeleeAttack && state.playerWeaponAction==PlayerWeaponAction::Normal &&
                PlayerRenderMeleeFamily()==WeaponFamily::Cutlass)
            ActionPlayback::Strike(localPose,state.playerMeleeComboIndex,
                state.playerMeleeTimer/std::max(.001f,state.playerMeleeDuration));
        else if(!swimAction && !floatingUpperBody){
            const std::string_view action=arenaAction;
            if(action=="idle" || action=="armed_idle" || action=="walk" || action=="run" ||
               action=="armed_walk" || action=="armed_run"){
                const auto& g=VoyageMotion::travel;
                ActionPlayback::Travel(localPose,moving,IsPlayerHoldingMeleeWeapon(),timeSeconds,
                    g.phase,g.speed,g.lateral,g.forward);
            }
        }
    }
    if(PiratePrologue::Active() && (pistolAction || genericRangedAction) &&
       !deathAction && !hitAction && !dodgeAction && !swimAction && !ladderAction &&
       IsValidItemIndex(rangedItemIndex) && GullhookArt::Has(GullhookArt::Bell)){
        const auto family=RangedFamily(Item(rangedItemIndex));
        if(family!=RangedWeaponFamily::Bow)
            GullhookArt::FramePropArms(localPose,GullhookArt::Bell,
                family==RangedWeaponFamily::Pistol?GullhookArt::PropShort:GullhookArt::PropLong);
    }
    const CubeRigModelPose modelPose = EvaluateCubeRigModelPose(localPose);

    HumanBakedClip bakedClip = moving ? HumanBakedClip::Run : HumanBakedClip::Idle;
    float bakedSampleTime = timeSeconds;
    if (deathAction)
    {
        bakedClip = HumanBakedClip::Death;
        bakedSampleTime = sources.State().playerDeathAnimTimer;
    }
    else if (hitAction)
    {
        bakedClip = HumanBakedClip::Hit;
        const float duration = std::max(0.001f, sources.State().playerHitReactionDuration);
        const float elapsed = std::clamp(duration - sources.State().playerHitReactionTimer, 0.0f, duration);
        bakedSampleTime = elapsed / duration * HumanBakedAnimationSpec(bakedClip).duration;
    }
    else if ((pistolAction || genericRangedAction) && sources.State().playerRangedAnim > 0.0f)
    {
        bakedClip = HumanBakedClip::GunShoot;
        constexpr float kGameplayShootSeconds = 0.44f;
        bakedSampleTime = Clamp01(1.0f - sources.State().playerRangedAnim / kGameplayShootSeconds) *
            HumanBakedAnimationSpec(bakedClip).duration;
    }
    else if (armedMeleeAttack)
    {
        bakedClip = HumanBakedClip::SwordSlash;
        bakedSampleTime = sources.State().playerMeleeTimer /
            std::max(0.001f, sources.State().playerMeleeDuration) *
            HumanBakedAnimationSpec(bakedClip).duration;
    }
    else if (unarmedAttack)
    {
        bakedClip = HumanBakedClip::Punch;
        bakedSampleTime = sources.State().playerMeleeTimer /
            std::max(0.001f, sources.State().playerMeleeDuration) *
            HumanBakedAnimationSpec(bakedClip).duration;
    }
    const char* nativeClipOverride = nullptr;
    bool nativeSampleNormalized = false;
    if (dodgeAction)
    {
        nativeClipOverride = "roll";
        bakedSampleTime = sources.State().playerDodgeTimer /
            std::max(0.001f, sources.State().playerDodgeDuration);
        nativeSampleNormalized = true;
    }
    else if (ladderAction)
    {
        nativeClipOverride = "climb_up";
        bakedSampleTime = TownCellarLadderActive() ? (sources.State().townLadder.posePhase+2.0f)*.40f : timeSeconds;
    }
    else if (jumpAction)
    {
        constexpr float kJumpStartVisualSeconds = 0.22f;
        const bool startPhase = sources.State().playerJumpAnimationTimer < kJumpStartVisualSeconds;
        nativeClipOverride = startPhase ? "jump_start" : "jump_loop";
        bakedSampleTime = startPhase
            ? sources.State().playerJumpAnimationTimer / kJumpStartVisualSeconds
            : sources.State().playerJumpAnimationTimer - kJumpStartVisualSeconds;
        nativeSampleNormalized = startPhase;
    }
    else if (landAction)
    {
        nativeClipOverride = "jump_land";
        const float duration = std::max(0.001f, sources.State().playerLandAnimationDuration);
        bakedSampleTime = Clamp01((duration - sources.State().playerLandAnimationTimer) / duration);
        nativeSampleNormalized = true;
    }
    else if (swimAction)
    {
        nativeClipOverride = sources.State().playerSwimAnimationBlend > 0.15f
            ? "swim_forward"
            : "swim_idle";
        bakedSampleTime = sources.State().playerSwimAnimationBlend > 0.15f
            ? sources.State().playerMoveAnim / (2.0f * kPi)
            : timeSeconds * kCubeRigSwimPlaybackRate;
    }
    else if (itemUseAction)
    {
        const bool reading = IsValidItemIndex(sources.State().playerItemUseItemIndex) &&
            Item(sources.State().playerItemUseItemIndex).kind == ItemKind::Book;
        nativeClipOverride = reading ? "interact" : "consume";
        bakedSampleTime = Clamp01(sources.State().playerItemUseTimer /
            std::max(0.001f, sources.State().playerItemUseDuration));
        nativeSampleNormalized = true;
    }
    else if (throwAction || grappleAction)
    {
        nativeClipOverride = "throw";
        bakedSampleTime = throwAction
            ? Clamp01(1.0f - sources.State().playerRangedAnim / 0.44f)
            : 0.52f;
        nativeSampleNormalized = true;
    }
    else if (guardAction)
    {
        nativeClipOverride = "melee_block";
    }
    else if (pistolAction || genericRangedAction)
    {
        const RangedWeaponFamily family = IsValidItemIndex(rangedItemIndex)
            ? RangedFamily(Item(rangedItemIndex))
            : RangedWeaponFamily::Pistol;
        if (sources.State().playerRangedAnim > 0.0f || sources.State().playerBowReleaseTimer > 0.0f)
        {
            const float shootSeconds = family == RangedWeaponFamily::Bow
                ? 0.24f
                : (family == RangedWeaponFamily::DragonGun
                    ? 0.46f
                    : (family == RangedWeaponFamily::Musket ? 0.38f : 0.28f));
            const float remaining = family == RangedWeaponFamily::Bow
                ? sources.State().playerBowReleaseTimer
                : sources.State().playerRangedAnim;
            nativeClipOverride = family == RangedWeaponFamily::Bow
                ? "bow_idle"
                : (family == RangedWeaponFamily::Pistol ? "pistol_shoot" : "rifle_shoot");
            bakedSampleTime = Clamp01(1.0f - remaining / shootSeconds);
            nativeSampleNormalized = true;
        }
        else if (sources.State().playerReload > 0.0f && family != RangedWeaponFamily::Bow)
        {
            nativeClipOverride = family == RangedWeaponFamily::Pistol
                ? "pistol_reload"
                : "rifle_reload";
            bakedSampleTime = PlayerRangedReloadProgress();
            nativeSampleNormalized = true;
        }
        else
        {
            nativeClipOverride = family == RangedWeaponFamily::Bow
                ? "bow_idle"
                : (family == RangedWeaponFamily::Pistol ? "pistol_idle" : "rifle_idle");
        }
    }
    else if (armedMeleeAttack)
    {
        const int itemIndex = PlayerRenderMeleeItemIndex();
        const WeaponFamily family = IsValidItemIndex(itemIndex)
            ? MeleeWeaponFamily(Item(itemIndex), true)
            : WeaponFamily::Cutlass;
        const int variant = ((sources.State().playerMeleeComboIndex % 4) + 4) % 4;
        if (family == WeaponFamily::Heavy || family == WeaponFamily::Long)
            nativeClipOverride = variant == 3 ? "melee_dash" : "melee_heavy";
        else if (family == WeaponFamily::LightBlade)
            nativeClipOverride = variant & 1 ? "melee_light_b" : "melee_light_a";
        else
        {
            constexpr std::array<const char*, 4> attacks{
                "melee_regular_a", "melee_regular_b", "melee_regular_c", "melee_combo"};
            nativeClipOverride = attacks[static_cast<size_t>(variant)];
        }
        const ItemDef& melee = Item(itemIndex);
        const WeaponActionStep& step = PlayerWeaponActionStep(
            sources.State().playerWeaponAction,
            melee,
            true,
            sources.State().playerMeleeComboIndex);
        const float gameplayProgress = Clamp01(sources.State().playerMeleeTimer /
            std::max(0.001f, sources.State().playerMeleeDuration));
        const float gameplayImpact = Clamp01(
            MeleeHitMomentSeconds(step) /
            std::max(0.001f, sources.State().playerMeleeDuration));
        bakedSampleTime = RemapHumanoidActionProgressToImpact(
            nativeClipOverride, gameplayProgress, gameplayImpact);
        nativeSampleNormalized = true;
    }
    else if (unarmedAttack)
    {
        const int variant = ((sources.State().playerMeleeComboIndex % 3) + 3) % 3;
        nativeClipOverride = variant == 2
            ? "kick_right"
            : (variant == 1 ? "punch_left" : "punch_right");
        const WeaponActionStep& step = PlayerWeaponActionStep(
            sources.State().playerWeaponAction,
            kItems[0],
            false,
            sources.State().playerMeleeComboIndex);
        const float gameplayProgress = Clamp01(sources.State().playerMeleeTimer /
            std::max(0.001f, sources.State().playerMeleeDuration));
        const float gameplayImpact = Clamp01(
            MeleeHitMomentSeconds(step) /
            std::max(0.001f, sources.State().playerMeleeDuration));
        bakedSampleTime = RemapHumanoidActionProgressToImpact(
            nativeClipOverride, gameplayProgress, gameplayImpact);
        nativeSampleNormalized = true;
    }
    const HumanBakedClip lowerBodyClip = moving
        ? HumanBakedClip::Run
        : HumanBakedClip::Idle;
    XMMATRIX humanoidRightHand =
        modelPose.nodes[static_cast<size_t>(CubeRigNodeId::WeaponGrip)];
    HumanoidIkMode humanoidIkMode = HumanoidIkMode::None;
    if (!armedMeleeAttack && IsPlayerHoldingMeleeWeapon())
    {
        const int itemIndex = PlayerRenderMeleeItemIndex();
        if (IsValidItemIndex(itemIndex))
        {
            const WeaponFamily family = MeleeWeaponFamily(Item(itemIndex), true);
            if (family == WeaponFamily::Heavy || family == WeaponFamily::Long)
                humanoidIkMode = HumanoidIkMode::TwoHandedMelee;
        }
    }
    else if (IsPlayerHoldingRangedWeapon())
    {
        const int itemIndex = PlayerRenderRangedItemIndex();
        if (IsValidItemIndex(itemIndex))
        {
            const RangedWeaponFamily family = RangedFamily(Item(itemIndex));
            humanoidIkMode = family == RangedWeaponFamily::Bow
                ? HumanoidIkMode::Bow
                : (family == RangedWeaponFamily::Pistol
                    ? HumanoidIkMode::None
                    : HumanoidIkMode::LongGun);
        }
    }
    sample.modelPose = modelPose; sample.actorWorld = actorWorld;
    sample.humanoidRightHand = humanoidRightHand; sample.humanoidIkMode = humanoidIkMode;
    sample.bakedClip = bakedClip; sample.bakedSampleTime = bakedSampleTime;
    sample.nativeClipOverride = nativeClipOverride; sample.lowerBodyClip = lowerBodyClip;
    sample.nativeSampleNormalized = nativeSampleNormalized;
    sample.deathAction = deathAction; sample.hitAction = hitAction; sample.ladderAction = ladderAction;
    sample.dodgeAction = dodgeAction; sample.jumpAction = jumpAction; sample.swimAction = swimAction;
    sample.itemUseAction = itemUseAction; sample.grappleAction = grappleAction;
    sample.armedMeleeAttack = armedMeleeAttack; sample.unarmedAttack = unarmedAttack;
    sample.floatingUpperBody = floatingUpperBody;
    return true;
}

bool SampleCubeRigCaptainPoseCpu(const XMFLOAT3& visualRoot, float yaw, const XMFLOAT3& scale,
    float timeSeconds, bool moving, CubeRigCaptainPoseSampleCpu& sample)
{
    CaptainPoseOriginalSourcesCpu sources;
    ActionPlayback::Actor lab(GullhookArt::Bell);
    return SampleCubeRigCaptainPoseCpuOriginalCpu(sources, visualRoot, yaw, scale, timeSeconds, moving, sample);
}

PirateRender::WorldCaptainEquipmentSelectionCpu SelectCubeRigCaptainEquipmentCpu(
    const CubeRigCaptainPoseSampleCpu& sample)
{
    using Kind=PirateRender::WorldCaptainEquipmentKindCpu;
    if (sample.ladderAction) return {};
    if (sample.itemUseAction && IsValidItemIndex(g_game.playerItemUseItemIndex))
        return {Kind::UsingIcon,g_game.playerItemUseItemIndex};
    const int heldItemIndex=g_game.playerThrowActive
        ? (g_game.playerThrowReleased ? -1 : g_game.playerThrowItem)
        : HeldItemIndex(CurrentHeldItemSlotConst());
    if (IsValidItemIndex(heldItemIndex) &&
        (Item(heldItemIndex).kind==ItemKind::Consumable || Item(heldItemIndex).kind==ItemKind::Book))
        return {Kind::HeldIcon,heldItemIndex};
    // Preserve the original else-if priority even if the selected weapon is
    // invalid. An invalid melee/ranged branch must not fall through to an icon.
    if (IsPlayerHoldingMeleeWeapon() || sample.armedMeleeAttack) {
        const int item=PlayerRenderMeleeItemIndex();
        return IsValidItemIndex(item) ? PirateRender::WorldCaptainEquipmentSelectionCpu{Kind::Melee,item}
            : PirateRender::WorldCaptainEquipmentSelectionCpu{};
    }
    if (IsPlayerHoldingRangedWeapon()) {
        const int item=PlayerRenderRangedItemIndex();
        return IsValidItemIndex(item) ? PirateRender::WorldCaptainEquipmentSelectionCpu{Kind::Ranged,item}
            : PirateRender::WorldCaptainEquipmentSelectionCpu{};
    }
    if (IsPlayerHoldingGrapple() || sample.grappleAction) {
        const int item=PlayerRenderGrappleItemIndex();
        // Admission only: each backend must observe its actual original icon.
        // Missing grapple icons do not fall through to another display route.
        return IsValidItemIndex(item) ? PirateRender::WorldCaptainEquipmentSelectionCpu{Kind::GrappleIcon,item}
            : PirateRender::WorldCaptainEquipmentSelectionCpu{};
    }
    return IsValidItemIndex(heldItemIndex) && Item(heldItemIndex).kind==ItemKind::Throwable
        ? PirateRender::WorldCaptainEquipmentSelectionCpu{Kind::Throwable,heldItemIndex}
        : PirateRender::WorldCaptainEquipmentSelectionCpu{};
}

XMMATRIX CubeRigCaptainWeaponWorldCpu(const PirateRender::WorldCaptainEquipmentSelectionCpu& selection,
    const XMMATRIX& playerModelGrip, const XMMATRIX& actorWorld)
{
    using Kind=PirateRender::WorldCaptainEquipmentKindCpu;
    constexpr float kThirdPersonHeldWeaponScale=2.0f/3.0f;
    if (selection.kind==Kind::Melee)
        return XMMatrixScaling(1.18f*kThirdPersonHeldWeaponScale,1.18f*kThirdPersonHeldWeaponScale,
            1.18f*kThirdPersonHeldWeaponScale)*playerModelGrip*actorWorld;
    if (selection.kind==Kind::Ranged) {
        const RangedWeaponFamily family=RangedFamily(Item(selection.itemIndex));
        const float weaponScale=family==RangedWeaponFamily::Pistol ? 0.72f
            : (family==RangedWeaponFamily::Bow ? 0.58f : 0.52f);
        return CubeRigRangedWeaponLocalMount(family,weaponScale*kThirdPersonHeldWeaponScale)*playerModelGrip*actorWorld;
    }
    throw std::runtime_error("Captain weapon world requested for a non-weapon route.");
}

struct CubeRigCaptainIconPlacementCpu
{
    XMFLOAT3 position{};
    float size=0,roll=0;
};
CubeRigCaptainIconPlacementCpu CaptureCubeRigCaptainIconPlacementCpu(
    const PirateRender::WorldCaptainEquipmentSelectionCpu& selection,
    const XMMATRIX& playerModelGrip,const XMMATRIX& actorWorld,const XMFLOAT3& scale)
{
    using Kind=PirateRender::WorldCaptainEquipmentKindCpu;
    CubeRigCaptainIconPlacementCpu placement;
    const XMMATRIX gripWorld=playerModelGrip*actorWorld;
    XMStoreFloat3(&placement.position,XMVector3TransformCoord(XMVectorZero(),gripWorld));
    if (selection.kind==Kind::UsingIcon) {
        const bool reading=Item(selection.itemIndex).kind==ItemKind::Book;
        const float progress=Clamp01(g_game.playerItemUseTimer/std::max(0.001f,g_game.playerItemUseDuration));
        const float usePulse=PlayerItemUsePulse(progress,reading);
        placement.size=std::max(0.20f,scale.x*(reading ? 0.38f : 0.32f+usePulse*0.035f));
        placement.roll=reading ? 0.04f : 0.12f+usePulse*0.10f;
    } else if (selection.kind==Kind::HeldIcon) {
        placement.size=std::max(0.20f,scale.x*0.30f);placement.roll=0.10f;
    } else if (selection.kind==Kind::GrappleIcon) {
        placement.size=std::max(0.22f,scale.x*0.32f);placement.roll=-0.10f;
        placement.position=Add3D(placement.position,
            Scale3D(CameraUp(g_game.camera.yaw,g_game.camera.pitch),placement.size*0.30f));
    } else throw std::runtime_error("Captain icon placement requested for a non-icon route.");
    return placement;
}

bool AddCubeRigCaptainObjects(const XMFLOAT3& visualRoot, float yaw, const XMFLOAT3& scale, float timeSeconds, bool moving, bool shadowOnly = false)
{
    if(PirateControlledCreature::OwnsPlayer())return true;
    if (!CubeRigCaptainSafeForRigidPose()) return false;
    auto& output = shadowOnly ? g_playerShadowObjects : g_dynamicObjects;
    CubeRigNativeDisplayScope nativeDisplay(PolygonPlayerRequestedSelectionCpu(true) > 0);
    CubeRigCaptainPoseSampleCpu sample;
    if (!SampleCubeRigCaptainPoseCpu(visualRoot,yaw,scale,timeSeconds,moving,sample)) return false;
    const auto& modelPose = sample.modelPose;
    const auto actorWorld = sample.actorWorld;
    XMMATRIX humanoidRightHand = sample.humanoidRightHand;
    const auto humanoidIkMode = sample.humanoidIkMode;
    const auto bakedClip = sample.bakedClip, lowerBodyClip = sample.lowerBodyClip;
    const auto bakedSampleTime = sample.bakedSampleTime;
    const auto nativeClipOverride = sample.nativeClipOverride;
    const auto nativeSampleNormalized = sample.nativeSampleNormalized;
    const auto deathAction = sample.deathAction, hitAction = sample.hitAction, ladderAction = sample.ladderAction;
    const auto dodgeAction = sample.dodgeAction, jumpAction = sample.jumpAction, swimAction = sample.swimAction;
    const auto armedMeleeAttack = sample.armedMeleeAttack, unarmedAttack = sample.unarmedAttack;
    const auto floatingUpperBody = sample.floatingUpperBody;
    constexpr float kRigToPirateScale = 0.66f;
    const bool polygonBody = !PiratePrologue::Active() && AddPolygonPlayerBody(modelPose, actorWorld, &humanoidRightHand,
        !deathAction && !hitAction && !dodgeAction && !jumpAction && !ladderAction && !swimAction && !floatingUpperBody,
        0.03f / kRigToPirateScale, unarmedAttack, output, shadowOnly);
    const auto equipment=SelectCubeRigCaptainEquipmentCpu(sample);
    using Equipment=PirateRender::WorldCaptainEquipmentKindCpu;
    int displayProp=-1;
    if(PiratePrologue::Active() && GullhookArt::Has(GullhookArt::Bell)){
        if(equipment.kind==Equipment::Melee && GullhookArt::CarriesProp(GullhookArt::Bell,equipment.itemIndex))
            displayProp=equipment.itemIndex;
        if(equipment.kind==Equipment::Ranged && IsValidItemIndex(equipment.itemIndex)){
            const auto family=RangedFamily(Item(equipment.itemIndex));
            if(family!=RangedWeaponFamily::Bow)
                displayProp=family==RangedWeaponFamily::Pistol?GullhookArt::PropShort:GullhookArt::PropLong;
        }
    }
    if (!polygonBody)
    AddCubeRigRigidBodyObjects(
        g_captainCubeRigMeshes,
        modelPose,
        actorWorld,
        bakedClip,
        bakedSampleTime,
        nativeClipOverride,
        lowerBodyClip,
        floatingUpperBody ? timeSeconds * kCubeRigSwimPlaybackRate : timeSeconds,
        1.0f,
        &humanoidRightHand,
        humanoidIkMode,
        0.82f,
        nativeSampleNormalized,
        floatingUpperBody ? "swim_idle" : nullptr, output,displayProp);

    // POLYGON has already calibrated its hand. The legacy backend selector
    // must not discard that correction merely because CubeRig rigid is default.
    const XMMATRIX playerModelGrip = polygonBody ? humanoidRightHand
        : HumanoidSocketAdjustedGrip(
            modelPose.nodes[static_cast<size_t>(CubeRigNodeId::WeaponGrip)],humanoidRightHand);
    const auto displayedWorld=[&](){
        return displayProp!=-1 ? GullhookArt::CarriedProp(GullhookArt::Bell,displayProp,modelPose)*actorWorld :
            CubeRigCaptainWeaponWorldCpu(equipment,playerModelGrip,actorWorld);
    };

    if (equipment.kind==Equipment::UsingIcon)
    {
        const int itemIndex=equipment.itemIndex;
        const auto placement=CaptureCubeRigCaptainIconPlacementCpu(equipment,playerModelGrip,actorWorld,scale);
        Object usedItem;
        usedItem.mesh = ItemUseDisplayMesh(itemIndex);
        usedItem=PirateRender::MaterializeOriginalObjectCpu41(std::move(usedItem),
            PirateRender::CaptureWorldFootActorFreshOverrideCpu79j(ItemIconBillboardWorldCpu(placement.position,placement.size,placement.roll)));
        output.push_back(usedItem);
        return true;
    }
    else if (equipment.kind==Equipment::HeldIcon)
    {
        const int heldItemIndex = equipment.itemIndex;
        const auto placement=CaptureCubeRigCaptainIconPlacementCpu(equipment,playerModelGrip,actorWorld,scale);
        Object heldItem;
        heldItem.mesh = ItemUseDisplayMesh(heldItemIndex);
        heldItem=PirateRender::MaterializeOriginalObjectCpu41(std::move(heldItem),
            PirateRender::CaptureWorldFootActorFreshOverrideCpu79j(ItemIconBillboardWorldCpu(placement.position,placement.size,placement.roll)));
        output.push_back(heldItem);
        return true;
    }
    // Runtime PMESH weapon catalog places each grip/trigger at local origin.
    // Scale around that exact authored point before the calibrated hand socket.
    if (equipment.kind==Equipment::Melee)
    {
        const int itemIndex = equipment.itemIndex;
        if (IsValidItemIndex(itemIndex))
        {
            Object weapon;
            weapon.mesh = MeleeDisplayMeshForItem(itemIndex);
            weapon=PirateRender::MaterializeOriginalObjectCpu41(std::move(weapon),
                PirateRender::CaptureWorldFootActorFreshOverrideCpu79j(displayedWorld()));
            output.push_back(weapon);
            const WeaponFamily family = MeleeWeaponFamily(Item(itemIndex), true);
            // Hidden full-body geometry must not overwrite the visible viewmodel trail.
            if (!shadowOnly) CaptureBladeTrailFromWeapon(
                g_game.playerWeaponTrail,
                weapon,
                family,
                itemIndex,
                armedMeleeAttack && PlayerMeleeTrailWindowActive(),
                g_game.meleeCrit,
                g_game.playerMeleeAttackSerial);
        }
    }
    else if (equipment.kind==Equipment::Ranged)
    {
        const int itemIndex = equipment.itemIndex;
        if (IsValidItemIndex(itemIndex))
        {
            Object weapon;
            weapon.mesh = RangedDisplayMeshForItem(itemIndex);
            weapon=PirateRender::MaterializeOriginalObjectCpu41(std::move(weapon),
                PirateRender::CaptureWorldFootActorFreshOverrideCpu79j(displayedWorld()));
            output.push_back(weapon);
        }
    }
    else if (equipment.kind==Equipment::GrappleIcon)
    {
        const int itemIndex = equipment.itemIndex;
        if (IsValidItemIndex(itemIndex) && g_itemIconMeshes[static_cast<size_t>(itemIndex)].indexCount > 0)
        {
            const auto placement=CaptureCubeRigCaptainIconPlacementCpu(equipment,playerModelGrip,actorWorld,scale);
            Object grapple;
            grapple.mesh = g_itemIconMeshes[static_cast<size_t>(itemIndex)];
            grapple=PirateRender::MaterializeOriginalObjectCpu41(std::move(grapple),
                PirateRender::CaptureWorldFootActorFreshOverrideCpu79j(ItemIconBillboardWorldCpu(placement.position,placement.size,placement.roll)));
            output.push_back(grapple);
        }
    }
    else if (equipment.kind==Equipment::Throwable)
    {
        const int heldItemIndex = equipment.itemIndex;
        if (IsValidItemIndex(heldItemIndex) &&
            Item(heldItemIndex).kind == ItemKind::Throwable)
        {
            Object throwable;
            throwable.mesh = ThrowableMeshForItem(heldItemIndex);
            throwable=PirateRender::MaterializeOriginalObjectCpu41(std::move(throwable),
                PirateRender::CaptureWorldFootActorFreshOverrideCpu79j(CubeRigCaptainThrowableWorldCpu(heldItemIndex,playerModelGrip,actorWorld)));
            output.push_back(throwable);
        }
    }
    return true;
}

bool CubeRigFootUnitBaseCandidate(const FootUnit& unit)
{
    if (unit.team == UnitTeam::Ally)
    {
        return unit.crewIndex >= 0 &&
            unit.crewIndex < static_cast<int>(g_crewCubeRigMeshes.size());
    }
    if (unit.team != UnitTeam::Enemy) return false;
    switch (unit.kind)
    {
    case FootUnitKind::Pirate:
    case FootUnitKind::PirateGunner:
    case FootUnitKind::PirateBrute:
    case FootUnitKind::PirateRaider:
    case FootUnitKind::PirateSaboteur:
    case FootUnitKind::HarborWarden:
    case FootUnitKind::Primitive:
        return true;
    default:
        return IsMonsterKind(unit.kind);
    }
}

#include "rendering/animation/pirate_foot_unit_pose_original_sources_cpu.h"

bool CubeRigFootUnitDeathVisible(const FootUnit& unit)
{
    constexpr float kDeathVisibleSeconds = 3.20f;
    return !unit.alive &&
        CubeRigFootUnitBaseCandidate(unit) &&
        unit.deathAnimationTimer <= kDeathVisibleSeconds;
}

bool WorldMapFootActorSelectedCpu(const FootUnit& unit)
{
    if(unit.skyIslandIndex>=0)return false; // Drawn with its island preview instance.
    if(PirateControlledCreature::OwnsPlayer() && unit.team==UnitTeam::Player)return false;
    return unit.alive || CubeRigFootUnitDeathVisible(unit);
}

template<class OriginalSources>
PirateRender::WorldMapFootActorSelectionCpu ResolveWorldMapFootActorSelectionOriginalCpu(OriginalSources& sources,
    const FootUnit& unit, std::size_t ordinal, float timeSeconds, bool navalDeck)
{
    using Shape = PirateRender::WorldMapFootActorLegacyShapeCpu;
    PirateRender::WorldMapFootActorSelectionCpu selected;
    selected.sourceOrdinal = ordinal;
    selected.team = static_cast<int>(unit.team);
    selected.kind = static_cast<int>(unit.kind);
    selected.tier = unit.tier;
    selected.crewIndex = unit.crewIndex;
    selected.alive = unit.alive;
    selected.cubeRigCandidate = sources.BaseCandidate(unit);
    selected.rigYaw = unit.yaw;
    if (navalDeck) {
        selected.sourcePosition = unit.position;
        selected.navalWindMage = unit.navalWindMage;
        selected.navalWindCasting = unit.navalWindCharge > 0.0f || unit.navalWindRemaining > 0.0f;
        selected.health = unit.health;
    }
    selected.hasMelee = true;
    selected.hasRanged = FootUnitHasRenderableRangedWeapon(unit);
    selected.meleeItemIndex = FootUnitMeleeDisplayItemIndex(unit.kind, unit.tier);
    selected.rangedItemIndex = selected.hasRanged
        ? FootUnitRangedDisplayItemIndex(unit.kind, unit.tier) : -1;
    // Preserve the original ally-equipment branch before Troll/animal checks.
    if (unit.team == UnitTeam::Ally && unit.crewIndex >= 0 &&
        unit.crewIndex < static_cast<int>(sources.CrewSlotCount()))
    {
        const Equipment& eq = sources.CrewEquipment()[static_cast<std::size_t>(unit.crewIndex)];
        selected.hasMelee = eq.melee >= 0 && Item(eq.melee).kind == ItemKind::Melee;
        selected.hasRanged = eq.ranged >= 0 && Item(eq.ranged).kind == ItemKind::Ranged;
        selected.meleeItemIndex = eq.melee;
        selected.rangedItemIndex = eq.ranged;
    }
    else if (unit.kind == FootUnitKind::Troll)
    {
        selected.legacyShape = Shape::Troll;
        selected.hasRanged = false;
        selected.meleeItemIndex = FootUnitMeleeDisplayItemIndex(unit.kind, unit.tier);
        selected.rangedItemIndex = -1;
    }
    else if (!navalDeck && (unit.kind == FootUnitKind::Crab || unit.kind == FootUnitKind::Seabird))
    {
        selected.legacyShape = unit.kind == FootUnitKind::Crab ? Shape::Crab : Shape::Seabird;
        selected.position = unit.position;
        selected.position.y = unit.position.y + (unit.kind == FootUnitKind::Seabird
            ? 0.34f + std::sin(timeSeconds * 5.0f + unit.moveAnim) * 0.08f : 0.0f);
        selected.rotation = {FootUnitRenderLean(unit), CharacterRenderYaw(FootUnitRenderYaw(unit)), 0.0f};
        const float animalScale = unit.kind == FootUnitKind::Crab ? 0.82f : 0.78f;
        const float hostilePulse = unit.hostile ? 1.08f + std::sin(timeSeconds * 8.0f) * 0.04f : 1.0f;
        selected.uneditedScale = animalScale;
        selected.scale = {animalScale * hostilePulse, animalScale, animalScale * hostilePulse};
        return selected;
    }
    selected.position = navalDeck && !sources.NavalRuntime()
        ? XMFLOAT3{unit.position.x, DeckGroundY(), unit.position.z} : unit.position;
    selected.rotation = {FootUnitRenderLean(unit), CharacterRenderYaw(FootUnitRenderYaw(unit)), 0.0f};
    float unitScale = IsMonsterKind(unit.kind) ? MonsterProfile(unit.kind).renderScale :
        (unit.kind == FootUnitKind::Troll ? 1.02f : (unit.kind == FootUnitKind::PirateBrute ? 0.57f : 0.48f));
    if (unit.kind == FootUnitKind::PirateRaider) unitScale = 0.44f;
    else if (unit.kind == FootUnitKind::PirateSaboteur) unitScale = 0.51f;
    selected.uneditedScale = unitScale;
    selected.scale = ApplyEditorScale(
        {unitScale, unitScale * (unit.panicTimer > 0.0f ? 0.82f : 1.0f), unitScale}, EditorTarget::Crew);
    selected.position.y += FootUnitPostureBreakGroundOffset(unit, unitScale);
    if (unit.kind != FootUnitKind::Troll)
        selected.position.y += CharacterVisualRootLift(selected.scale.y);
    return selected;
}

PirateRender::WorldMapFootActorSelectionCpu ResolveWorldMapFootActorSelectionCpu(
    const FootUnit& unit, std::size_t ordinal, float timeSeconds, bool navalDeck = false)
{
    FootUnitPoseOriginalSourcesCpu sources;
    return ResolveWorldMapFootActorSelectionOriginalCpu(sources,unit,ordinal,timeSeconds,navalDeck);
}

bool WorldNavalDeckActorDeadExcludedCpu(const FootUnit& unit, bool runtime)
{
    if(PirateControlledCreature::OwnsPlayer() && unit.team==UnitTeam::Player)return true;
    return !unit.alive && (!runtime || unit.deathAnimationTimer > 4.0f);
}
bool WorldNavalDeckActorOffDeckExcludedCpu(const FootUnit& unit, bool runtime)
{
    return runtime && unit.navalHomeShip > 0 && unit.navalFrameShip < 0 && !unit.navalGangwayCrossing;
}

float FootUnitOriginalMeleeAttackProgressCpu(const FootUnit& unit, WeaponFamily meleeFamily)
{
    const bool monster = IsMonsterKind(unit.kind);
    const bool deathAction = !unit.alive;
    const bool hitAction = !deathAction && unit.hitReactionTimer > 0.0f;
    float attackProgress = !deathAction && !hitAction &&
        unit.staggerTimer <= 0.0f && !unit.executionAvailable
        ? FootUnitBasicAttackProgress(unit)
        : -1.0f;
    if (attackProgress < 0.0f && !deathAction && !hitAction &&
        unit.staggerTimer <= 0.0f && !unit.executionAvailable &&
        (unit.meleeAnim > 0.0f || unit.windupTimer > 0.0f))
    {
        // Brute/raider legacy combat timers do not expose the three-phase
        // progress used by regular attacks. Map their complete timer onto a
        // full visual strike instead of dropping the actor back to old limbs.
        const float remaining = std::max(unit.meleeAnim, unit.windupTimer);
        const bool legacyHeavyHuman =
            unit.kind == FootUnitKind::PirateBrute ||
            unit.kind == FootUnitKind::Primitive;
        const float duration = monster && unit.windupDuration > 0.0f
            ? unit.windupDuration + 0.42f
            : (legacyHeavyHuman && unit.windupDuration > 0.0f
                ? unit.windupDuration + 0.20f
                : (meleeFamily == WeaponFamily::Heavy ? 0.82f : 0.66f));
        attackProgress = Clamp01(1.0f - remaining / duration);
    }
    return attackProgress;
}

#include "gameplay/prologue/crew_combat.h"
// Same CPU animation sample for either backend. No RenderMesh, Object append,
// blade/fire-tip or trail mutation is permitted in these evaluators.
struct FootUnitMeleePoseCpu
{
    bool admitted = false, monster = false;
    bool deathAction = false, hitAction = false, attackAction = false, staggerAction = false;
    float attackProgress = -1.0f;
    WeaponFamily actionMeleeFamily = WeaponFamily::Unarmed;
    CubeRigModelPose modelPose{};
    XMMATRIX actorWorld = XMMatrixIdentity();
};

template<class OriginalSources>
bool EvaluateFootUnitMeleePoseOriginalCpu(OriginalSources& sources,
    const FootUnit& unit, const XMFLOAT3& visualRoot, float yaw,
    const XMFLOAT3& scale, float timeSeconds, bool hasMeleeWeapon,
    bool hasRangedWeapon, int meleeItemIndex, FootUnitMeleePoseCpu& output,
    const XMMATRIX* parentWorld)
{
    output = {};
    const bool armed = hasMeleeWeapon && IsValidItemIndex(meleeItemIndex) &&
        Item(meleeItemIndex).kind == ItemKind::Melee;
    const WeaponFamily meleeFamily = armed
        ? MeleeWeaponFamily(Item(meleeItemIndex), true)
        : WeaponFamily::Unarmed;
    const bool unarmed = !hasMeleeWeapon;
    if (!sources.BaseCandidate(unit) ||
        hasRangedWeapon || (!armed && !unarmed))
    {
        return false;
    }
    output.admitted = true;
    const bool monster = IsMonsterKind(unit.kind);
    const MonsterAnimationProfile& monsterAnimations = MonsterAnimations(unit.kind);

    const bool deathAction = !unit.alive;
    const bool hitAction = !deathAction && unit.hitReactionTimer > 0.0f;
    const float attackProgress = FootUnitOriginalMeleeAttackProgressCpu(unit,meleeFamily);
    const bool attackAction = attackProgress >= 0.0f;
    const WeaponFamily actionMeleeFamily =
        attackAction && unit.meleeActionBasisValid
            ? unit.meleeActionFamily
            : meleeFamily;
    const bool staggerAction = !deathAction && !hitAction && !attackAction &&
        (unit.staggerTimer > 0.0f || unit.executionAvailable);

    const bool stridePose=PiratePrologue::Active() && unit.team==UnitTeam::Enemy && !monster &&
        unit.gullhookGait.tracked && GullhookArt::Has(unit.gullhookFlagCaptain?GullhookArt::Rex:GullhookArt::Raider);
    const char* locomotionPath = monster
        ? (unit.moving ? monsterAnimations.run : monsterAnimations.idle)
        : (unit.moving && !stridePose
            ? "assets/animations/piratedx/clips/common/walk.cuberigclip"
            : "assets/animations/piratedx/clips/common/idle.cuberigclip");
    const CubeRigClip* locomotionClip = sources.ReadClip(locomotionPath);
    CubeRigPose neutralPose;
    const float locomotionTime = unit.moving && !stridePose && locomotionClip
        ? unit.moveAnim * locomotionClip->duration / (2.0f * kPi)
        : timeSeconds;
    if (!locomotionClip ||
        !sources.Sample(*locomotionClip, locomotionTime, neutralPose))
    {
        return false;
    }

    if (armed && !monster)
    {
        const CubeRigClip* cutlassIdleClip = sources.ReadClip(
            "assets/animations/piratedx/clips/cutlass/idle.cuberigclip");
        CubeRigPose cutlassPose;
        if (!cutlassIdleClip ||
            !sources.Sample(*cutlassIdleClip, timeSeconds, cutlassPose))
        {
            return false;
        }
        for (CubeRigNodeId node : {
            CubeRigNodeId::Spine, CubeRigNodeId::Chest, CubeRigNodeId::Neck,
            CubeRigNodeId::Head, CubeRigNodeId::LeftClavicle,
            CubeRigNodeId::LeftShoulder, CubeRigNodeId::LeftElbow,
            CubeRigNodeId::LeftWrist, CubeRigNodeId::LeftHandSocket,
            CubeRigNodeId::RightClavicle, CubeRigNodeId::RightShoulder,
            CubeRigNodeId::RightElbow, CubeRigNodeId::RightWrist,
            CubeRigNodeId::RightHandSocket, CubeRigNodeId::BackSocket,
            CubeRigNodeId::WeaponGrip, CubeRigNodeId::WeaponTip})
        {
            const size_t index = static_cast<size_t>(node);
            neutralPose.positions[index] = cutlassPose.positions[index];
            neutralPose.rotations[index] = cutlassPose.rotations[index];
        }
    }

    if(stridePose)
        GullhookArt::EnemySteps(neutralPose,unit.gullhookFlagCaptain?GullhookArt::Rex:GullhookArt::Raider,
            unit.gullhookGait,scale.y,armed,false);
    const auto actorRole=GullhookArt::CombatRole(unit);
    CubeRigPose localPose = neutralPose;
    if (deathAction)
    {
        const char* deathPath = monster
            ? monsterAnimations.death
            : "assets/animations/piratedx/clips/common/death_01.cuberigclip";
        const CubeRigClip* deathClip = sources.ReadClip(deathPath);
        CubeRigPose deathPose;
        if (!deathClip) return false; // Do not read duration from a missing clip.
        const float deathProgress = unit.team == UnitTeam::Ally && unit.crewLifeState == CrewCombatLifeState::Dead
            ? 0.68f + Clamp01(unit.deathAnimationTimer / 1.10f) * 0.32f
            : Clamp01(unit.deathAnimationTimer / std::max(0.001f, deathClip->duration));
        if (!deathClip || !SampleCubeRigFullBodyActionOriginalCpu(sources,
                deathPath,
                deathProgress,
                deathPose))
        {
            return false;
        }
        const float actionTimer = unit.team == UnitTeam::Ally && unit.crewLifeState == CrewCombatLifeState::Dead
            ? 0.08f + unit.deathAnimationTimer : unit.deathAnimationTimer;
        const float blendIn = SmoothStep01(Clamp01(actionTimer / 0.08f));
        localPose = BlendCubeRigPose(neutralPose, deathPose, blendIn);
    }
    else if (hitAction)
    {
        const float duration = std::max(0.001f, unit.hitReactionDuration);
        const float elapsed = std::clamp(duration - unit.hitReactionTimer, 0.0f, duration);
        CubeRigPose hitPose;
        const char* hitPath = monster
            ? monsterAnimations.hit
            : (std::abs(unit.hitReactionYawOffset) > 0.42f
                ? "assets/animations/piratedx/clips/common/hit_head.cuberigclip"
                : "assets/animations/piratedx/clips/common/hit_chest.cuberigclip");
        if (!SampleCubeRigFullBodyActionOriginalCpu(sources,
                hitPath,
                elapsed / duration,
                hitPose))
        {
            return false;
        }
        const float blendIn = SmoothStep01(Clamp01(elapsed / 0.045f));
        const float blendOut = SmoothStep01(Clamp01(unit.hitReactionTimer / 0.065f));
        localPose = BlendCubeRigPose(neutralPose, hitPose, std::min(blendIn, blendOut));
        if(actorRole!=GullhookArt::Count && !localPose.nativeFrames)
            GullhookArt::CrewHit(localPose,actorRole,elapsed/duration,unit.hitReactionYawOffset);
        else if(!monster && !localPose.nativeFrames)
            VoyageMotion::Flinch(localPose,elapsed/duration,.78f);
    }
    else if (attackAction)
    {
        CubeRigPose attackPose;
        float actionBlend = 0.0f;
        const bool crewAction=actorRole!=GullhookArt::Count && !neutralPose.nativeFrames;
        const bool crewCut=crewAction && armed && (actionMeleeFamily==WeaponFamily::Cutlass ||
            (actionMeleeFamily==WeaponFamily::LightBlade && unit.attackVariant<2));
        if(crewCut){
            const auto& def=HumanoidMeleeActionDefinitionFor(actionMeleeFamily,unit.attackVariant);
            attackPose=neutralPose;
            GullhookArt::CrewCut(attackPose,actorRole,unit.attackVariant,attackProgress,def.gameplayImpact,1.f);
            actionBlend=1.f;
        }
        else if (armed && !monster && !neutralPose.nativeFrames && actionMeleeFamily==WeaponFamily::Cutlass)
        {
            const auto& definition=HumanoidMeleeActionDefinitionFor(actionMeleeFamily,unit.attackVariant);
            attackPose=neutralPose;
            VoyageMotion::Cut(attackPose,VoyageMotion::Rhythm(unit.attackVariant,attackProgress,definition.gameplayImpact,1.f));
            actionBlend=1.f;
        }
        else if (armed && !monster)
        {
            HumanoidMeleePoseSample actionSample;
            if (!SampleHumanoidNormalMeleeActionOriginalCpu(sources,
                actionMeleeFamily,
                unit.attackVariant,
                attackProgress,
                actionSample))
            {
                return false;
            }
            attackPose = actionSample.localPose;
            actionBlend = actionSample.blendWeight;
        }
        else
        {
            const char* attackPath = monster
                ? ((unit.specialState == 24 || unit.specialState == 34)
                    ? monsterAnimations.special
                    : (unit.attackVariant % 3 == 2
                        ? monsterAnimations.attackC
                        : (unit.attackVariant % 3 == 1
                            ? monsterAnimations.attackB
                            : monsterAnimations.attackA)))
                : (unit.attackVariant == 2
                    ? "assets/animations/piratedx/clips/unarmed/punch_hook_fast.cuberigclip"
                    : ((unit.attackVariant & 1)
                        ? "assets/animations/piratedx/clips/unarmed/punch_cross.cuberigclip"
                        : "assets/animations/piratedx/clips/unarmed/punch_jab.cuberigclip"));
            const CubeRigClip* attackClip = sources.ReadClip(attackPath);
            if (!attackClip) return false;
            constexpr float gameplayImpactProgress = 0.34f;
            const float monsterImpact = unit.attackVariant % 3 == 2
                ? monsterAnimations.impactC
                : (unit.attackVariant % 3 == 1
                    ? monsterAnimations.impactB
                    : monsterAnimations.impactA);
            const float clipImpact = std::clamp(
                CubeRigMarkerTime(
                    *attackClip,
                    "Impact",
                    attackClip->duration * (monster ? monsterImpact : 0.35f)),
                0.001f,
                attackClip->duration - 0.001f);
            const float clipTime = attackProgress <= gameplayImpactProgress
                ? attackProgress / gameplayImpactProgress * clipImpact
                : clipImpact + (attackProgress - gameplayImpactProgress) /
                    (1.0f - gameplayImpactProgress) *
                    (attackClip->duration - clipImpact);
            if (!sources.Sample(*attackClip, clipTime, attackPose))
                return false;
            const size_t root = static_cast<size_t>(CubeRigNodeId::Root);
            attackPose.positions[root].x = kCubeRigNodeSpecs[root].restPosition.x;
            attackPose.positions[root].z = kCubeRigNodeSpecs[root].restPosition.z;
            const float blendIn = SmoothStep01(Clamp01(attackProgress / 0.08f));
            const float blendOut = SmoothStep01(Clamp01(
                (1.0f - attackProgress) / 0.10f));
            actionBlend = std::min(blendIn, blendOut);
        }
        localPose = BlendCubeRigPose(neutralPose, attackPose, actionBlend);
        if(crewAction && !crewCut && !localPose.nativeFrames)
            GullhookArt::CrewAccent(localPose,actorRole,attackProgress,
                armed?HumanoidMeleeActionDefinitionFor(actionMeleeFamily,unit.attackVariant).gameplayImpact:.34f);
    }
    else if (staggerAction)
    {
        CubeRigPose staggerPose;
        const float heldProgress = unit.executionAvailable
            ? (unit.postureBreakPose == 2 ? 0.92f : 0.72f)
            : 0.58f;
        if (!SampleCubeRigFullBodyActionOriginalCpu(sources,
                "assets/animations/piratedx/clips/common/hit_knockback.cuberigclip",
                heldProgress,
                staggerPose))
        {
            return false;
        }
        localPose = BlendCubeRigPose(neutralPose, staggerPose, 0.92f);
    }

    if(actorRole!=GullhookArt::Count)GullhookArt::Adapt(localPose,actorRole);
    if(ActionPlayback::Enabled() && !deathAction){
        if(hitAction)ActionPlayback::Hit(localPose,unit.hitReactionTimer,unit.hitReactionDuration);
        else if(attackAction){
            if(armed && (actionMeleeFamily==WeaponFamily::Cutlass ||
               (actionMeleeFamily==WeaponFamily::LightBlade && unit.attackVariant<2)))
                ActionPlayback::Strike(localPose,unit.attackVariant,attackProgress);
        }else if(!staggerAction)ActionPlayback::UnitTravel(localPose,unit,armed,timeSeconds);
    }
    if(unit.gullhookFlagCaptain && !deathAction && !hitAction)GullhookArt::Command(localPose);
    const CubeRigModelPose modelPose = EvaluateCubeRigModelPose(localPose);
    constexpr float kRigToPirateScale = 0.66f;
    const float rootY = visualRoot.y - CharacterVisualRootLift(scale.y) - 0.03f * scale.y;
    XMMATRIX actorWorld =
        XMMatrixScaling(
            scale.x * kRigToPirateScale,
            scale.y * kRigToPirateScale,
            scale.z * kRigToPirateScale) *
        XMMatrixRotationY(deathAction ? unit.deathYaw : yaw) *
        XMMatrixTranslation(visualRoot.x, rootY, visualRoot.z);
    if (parentWorld)
    {
        actorWorld *= *parentWorld;
    }
    output.monster = monster;
    output.deathAction = deathAction; output.hitAction = hitAction;
    output.attackAction = attackAction; output.staggerAction = staggerAction;
    output.attackProgress = attackProgress; output.actionMeleeFamily = actionMeleeFamily;
    output.modelPose = modelPose; output.actorWorld = actorWorld;
    return true;
}

bool EvaluateFootUnitMeleePoseCpu(
    const FootUnit& unit, const XMFLOAT3& visualRoot, float yaw,
    const XMFLOAT3& scale, float timeSeconds, bool hasMeleeWeapon,
    bool hasRangedWeapon, int meleeItemIndex, FootUnitMeleePoseCpu& output,
    const XMMATRIX* parentWorld = nullptr)
{
    FootUnitPoseOriginalSourcesCpu sources;
    ActionPlayback::Actor lab(PiratePrologue::Active() && ActionPlayback::Data().enabled ?
        GullhookArt::CombatRole(unit):GullhookArt::Count);
    return EvaluateFootUnitMeleePoseOriginalCpu(sources,unit,visualRoot,yaw,scale,
        timeSeconds,hasMeleeWeapon,hasRangedWeapon,meleeItemIndex,output,parentWorld);
}

PirateRender::WorldMapFootActorWeaponPlacementCpu BuildFootUnitMeleeWeaponPlacementCpu(
    const FootUnit& unit, bool hasMeleeWeapon, int meleeItemIndex,
    const XMMATRIX& grip, const XMMATRIX& humanoidHand, const XMMATRIX& actorWorld)
{
    using Kind = PirateRender::WorldMapFootActorWeaponKindCpu;
    PirateRender::WorldMapFootActorWeaponPlacementCpu result;
    const bool armed = hasMeleeWeapon && IsValidItemIndex(meleeItemIndex) &&
        Item(meleeItemIndex).kind == ItemKind::Melee;
    if (armed && !IsMonsterKind(unit.kind))
    {
        result.kind = Kind::MeleeItem;
        result.itemIndex = meleeItemIndex;
        const auto family = MeleeWeaponFamily(Item(meleeItemIndex), true);
        const float weaponScale = family == WeaponFamily::Long ? 1.28f :
            (family == WeaponFamily::Heavy ? 1.08f : (family == WeaponFamily::LightBlade ? 0.92f : 1.18f));
        XMStoreFloat4x4(&result.world, XMMatrixScaling(weaponScale, weaponScale, weaponScale) *
            HumanoidSocketAdjustedGrip(grip, humanoidHand) * actorWorld);
    }
    else if (unit.kind == FootUnitKind::AnchorOgre)
    {
        result.kind = Kind::Anchor;
        XMStoreFloat4x4(&result.world, XMMatrixScaling(0.76f, 0.76f, 0.76f) * grip * actorWorld);
    }
    return result;
}

PirateRender::WorldMapFootActorWeaponPlacementCpu BuildFootUnitRangedWeaponPlacementCpu(
    int rangedItemIndex, RangedWeaponFamily family,
    const XMMATRIX& grip, const XMMATRIX& humanoidHand, const XMMATRIX& actorWorld)
{
    PirateRender::WorldMapFootActorWeaponPlacementCpu result;
    result.kind = PirateRender::WorldMapFootActorWeaponKindCpu::RangedItem;
    result.itemIndex = rangedItemIndex;
    const float weaponScale = family == RangedWeaponFamily::Pistol ? 0.72f :
        (family == RangedWeaponFamily::Bow ? 0.86f : (family == RangedWeaponFamily::DragonGun ? 0.66f : 0.78f));
    XMStoreFloat4x4(&result.world, CubeRigRangedWeaponLocalMount(family, weaponScale) *
        HumanoidSocketAdjustedGrip(grip, humanoidHand) * actorWorld);
    return result;
}

bool FootUnitOriginalBladeFireAffixFromEquipmentCpu(const FootUnit& unit, bool armed,
    int activeCrewCount,const std::array<Equipment,10>& equipment)
{
    return armed && unit.team == UnitTeam::Ally &&
        unit.crewIndex >= 0 && unit.crewIndex < activeCrewCount &&
        EquipmentWeaponHasAffix(
            equipment[static_cast<size_t>(unit.crewIndex)],
            ItemKind::Melee,
            WeaponAffix::Fire);
}

bool FootUnitOriginalBladeFireAffixCpu(const FootUnit& unit, bool armed)
{
    return FootUnitOriginalBladeFireAffixFromEquipmentCpu(unit,armed,ActiveCrewCount(),g_game.crewEquipment);
}

void CaptureFootUnitRenderedBladeFromWorldCpu(FootUnit& unit,const XMMATRIX& world,
    float maxY,WeaponFamily family,int itemIndex)
{
    const auto points=CaptureBladeWeaponAttachmentPointsCpu(world,maxY,family,itemIndex);
    unit.meleeRenderedBlade.root=points.worldRoot;
    unit.meleeRenderedBlade.tip=points.worldTip;
    if(unit.crewIndex>=0 && static_cast<size_t>(unit.crewIndex)<g_game.crewEquipment.size())
        g_game.bladeFireVisualTips[static_cast<size_t>(unit.crewIndex)+1]=points.worldFireTip;
    unit.meleeRenderedBlade.radius=0.055f;
    unit.meleeRenderedBlade.valid=true;
}

void CaptureFootUnitBladeTrailFromWorldCpu(FootUnit& unit,const XMMATRIX& world,
    float maxY,WeaponFamily family,int itemIndex,bool active,bool critical,bool fireAffix)
{
    CaptureBladeTrailFromWorldCpu(unit.weaponTrail,world,maxY,false,family,itemIndex,active,critical,-1);
    // Original NPC fire overrides run after the capture call, INCLUDING an
    // inactive call. They must not be folded into the active-only kernel.
    if(fireAffix)
    {
        unit.weaponTrail.element = WeaponTrailElement::Fire;
        unit.weaponTrail.maxSegmentLength = std::min(unit.weaponTrail.maxSegmentLength, 0.042f);
        unit.weaponTrail.lifetime = std::max(unit.weaponTrail.lifetime, 0.22f);
        unit.weaponTrail.intensity *= 1.42f;
        unit.weaponTrail.rootColor = Color(1.0f, 0.16f, 0.015f);
        unit.weaponTrail.tipColor = Color(1.0f, 0.88f, 0.12f);
    }
}

void TagPredatorGeometryObjects(std::size_t first,bool hostile)
{
    // Call only around body/held-weapon/ship geometry, never a whole actor or
    // WorldShips phase: those phases also append cues, ropes and water effects.
    for(std::size_t i=first;i<g_dynamicObjects.size();++i) {
        auto& object=g_dynamicObjects[i];
        object.predatorTarget=hostile && !object.collisionOnly && !object.firstPersonViewmodel &&
            !object.waterSpray && !object.softWaterParticle && !object.explosionTransparent &&
            !object.additiveBlended && !object.renderAfterWeather && object.stylizedEffectKind==0;
    }
}

bool AddCubeRigFootUnitObjects(
    FootUnit& unit,
    const XMFLOAT3& visualRoot,
    float yaw,
    const XMFLOAT3& scale,
    float timeSeconds,
    bool hasMeleeWeapon,
    bool hasRangedWeapon,
    int meleeItemIndex,
    const XMMATRIX* parentWorld = nullptr)
{
    const bool armed = hasMeleeWeapon && IsValidItemIndex(meleeItemIndex) &&
        Item(meleeItemIndex).kind == ItemKind::Melee;
    const bool fireAffix = FootUnitOriginalBladeFireAffixCpu(unit,armed);
    const WeaponFamily meleeFamily = armed
        ? MeleeWeaponFamily(Item(meleeItemIndex), true)
        : WeaponFamily::Unarmed;
    const bool unarmed = !hasMeleeWeapon;
    if (!CubeRigFootUnitBaseCandidate(unit) ||
        hasRangedWeapon || (!armed && !unarmed))
    {
        return false;
    }
    unit.meleeRenderedBlade.valid = false;

    const HumanVisualMeshes* humanRigMeshes = &g_enemyCubeRigMeshes;
    const std::array<RenderMesh, 10>* monsterRigMeshes = nullptr;
    if (unit.team == UnitTeam::Ally)
    {
        humanRigMeshes = &g_crewCubeRigMeshes[static_cast<size_t>(unit.crewIndex)];
    }
    else if (IsMonsterKind(unit.kind))
    {
        monsterRigMeshes = &g_monsterCubeRigMeshes[MonsterVisualIndex(unit.kind)];
    }

    FootUnitMeleePoseCpu sampled;
    if (!EvaluateFootUnitMeleePoseCpu(unit, visualRoot, yaw, scale, timeSeconds,
            hasMeleeWeapon, hasRangedWeapon, meleeItemIndex, sampled, parentWorld))
        return false;
    const bool monster = sampled.monster;
    const bool deathAction = sampled.deathAction, hitAction = sampled.hitAction;
    const bool attackAction = sampled.attackAction, staggerAction = sampled.staggerAction;
    const float attackProgress = sampled.attackProgress;
    const WeaponFamily actionMeleeFamily = sampled.actionMeleeFamily;
    const CubeRigModelPose& modelPose = sampled.modelPose;
    const XMMATRIX& actorWorld = sampled.actorWorld;
    XMMATRIX humanoidRightHand =
        modelPose.nodes[static_cast<size_t>(CubeRigNodeId::WeaponGrip)];

    const bool predatorTarget=IsHostileToCrew(unit) && unit.health>0;
    const auto predatorBodyStart=g_dynamicObjects.size();
    if (monsterRigMeshes)
        AddMonsterCubeRigRigidBodyObjects(*monsterRigMeshes, modelPose, actorWorld);
    else
    {
        HumanBakedClip bakedClip = unit.moving
            ? HumanBakedClip::Run
            : HumanBakedClip::Idle;
        float bakedSampleTime = unit.moving
            ? unit.moveAnim / (2.0f * kPi) * HumanBakedAnimationSpec(bakedClip).duration
            : timeSeconds;
        if (deathAction)
        {
            bakedClip = HumanBakedClip::Death;
            bakedSampleTime = std::min(
                std::max(unit.deathAnimationTimer, unit.downedAnimationTimer),
                HumanBakedAnimationSpec(bakedClip).duration);
        }
        else if (hitAction || staggerAction)
        {
            bakedClip = HumanBakedClip::Hit;
            const float duration = std::max(0.001f, unit.hitReactionDuration);
            const float elapsed = hitAction
                ? std::clamp(duration - unit.hitReactionTimer, 0.0f, duration)
                : duration * 0.58f;
            bakedSampleTime = elapsed / duration * HumanBakedAnimationSpec(bakedClip).duration;
        }
        else if (attackAction)
        {
            bakedClip = armed ? HumanBakedClip::SwordSlash : HumanBakedClip::Punch;
            bakedSampleTime = Clamp01(attackProgress) *
                HumanBakedAnimationSpec(bakedClip).duration;
        }
        const HumanBakedClip lowerClip = unit.moving
            ? HumanBakedClip::Run
            : HumanBakedClip::Idle;
        const float lowerTime = unit.moving
            ? unit.moveAnim / (2.0f * kPi) * HumanBakedAnimationSpec(lowerClip).duration
            : timeSeconds;
        const char* nativeOverride = nullptr;
        if (attackAction && armed)
        {
            const int variant = ((unit.attackVariant % 4) + 4) % 4;
            if (actionMeleeFamily == WeaponFamily::Heavy || actionMeleeFamily == WeaponFamily::Long)
                nativeOverride = variant == 3 ? "melee_dash" : "melee_heavy";
            else if (actionMeleeFamily == WeaponFamily::LightBlade)
                nativeOverride = variant & 1 ? "melee_light_b" : "melee_light_a";
            else
            {
                constexpr std::array<const char*, 4> attacks{
                    "melee_regular_a", "melee_regular_b", "melee_regular_c", "melee_combo"};
                nativeOverride = attacks[static_cast<size_t>(variant)];
            }
            bakedSampleTime = RemapHumanoidActionProgressToImpact(
                nativeOverride, attackProgress, 0.34f);
        }
        else if (attackAction)
        {
            const int variant = ((unit.attackVariant % 3) + 3) % 3;
            nativeOverride = variant == 2
                ? "kick_left"
                : (variant == 1 ? "punch_left" : "punch_right");
            bakedSampleTime = RemapHumanoidActionProgressToImpact(
                nativeOverride, attackProgress, 0.34f);
        }
        const bool navalRecovery = NavalRuntimeActive() && !deathAction && unit.navalRecovery != NavalRecoveryPhase::None;
        if (navalRecovery)
        {
            nativeOverride = unit.navalRecovery == NavalRecoveryPhase::Climbing ? "climb_up" :
                (unit.navalRecovery == NavalRecoveryPhase::Falling ? "jump_loop" : (unit.moving ? "swim_forward" : "swim_idle"));
            bakedSampleTime = unit.navalRecovery == NavalRecoveryPhase::Climbing ?
                unit.navalRecoveryTimer : timeSeconds;
        }
        if(!(PiratePrologue::Active() && unit.gullhookFlagCaptain && GullhookArt::Body(GullhookArt::Rex,modelPose,actorWorld,g_dynamicObjects,armed?meleeItemIndex:-1)))
        AddCubeRigRigidBodyObjects(
            *humanRigMeshes,
            modelPose,
            actorWorld,
            bakedClip,
            bakedSampleTime,
            nativeOverride,
            lowerClip,
            lowerTime,
            1.0f,
            &humanoidRightHand,
            !navalRecovery && !attackAction && armed &&
                (actionMeleeFamily == WeaponFamily::Heavy || actionMeleeFamily == WeaponFamily::Long)
                ? HumanoidIkMode::TwoHandedMelee
                : HumanoidIkMode::None,
            0.78f,
            attackAction,nullptr,g_dynamicObjects,armed?meleeItemIndex:-1);
    }

    TagPredatorGeometryObjects(predatorBodyStart,predatorTarget);
    // Keep the stage clear for the two open-hand inserts. Both the
    // director and the deck performance use the same voyage clocks.
    if(PiratePrologue::Active() && unit.team==UnitTeam::Enemy && unit.navalFrameShip>0){
        if(PiratePrologue::Stage()==7){
            const float t=PiratePrologue::Crest();
            if((t>=10.067f && t<13.31f) ||
               (!unit.gullhookFlagCaptain && t>1.14f && t<6.09f))return true;
        }
        if(PiratePrologue::Stage()==6 && PiratePrologue::Auto() && PiratePrologue::story.broadside){
            const float t=PiratePrologue::Elapsed()-PiratePrologue::story.victoryAt;
            if(t>5.72f && t<9.01f)return true;
        }
    }
    MaterializeFootActorCuePlacements(FootUnitRigWarningPlacementsCpu(unit,monster,visualRoot,scale,timeSeconds));

    auto weaponPlacement = BuildFootUnitMeleeWeaponPlacementCpu(unit, hasMeleeWeapon,
        meleeItemIndex, modelPose.nodes[static_cast<size_t>(CubeRigNodeId::WeaponGrip)],
        humanoidRightHand, actorWorld);
    if (weaponPlacement.kind == PirateRender::WorldMapFootActorWeaponKindCpu::MeleeItem)
    {
        const auto carrier=GullhookArt::CombatRole(unit);
        if(GullhookArt::CarriesProp(carrier,meleeItemIndex))
            XMStoreFloat4x4(&weaponPlacement.world,GullhookArt::CarriedProp(carrier,meleeItemIndex,modelPose)*actorWorld);
        Object weapon;
        weapon.mesh = MeleeDisplayMeshForItem(meleeItemIndex);
        weapon=PirateRender::MaterializeOriginalObjectCpu41(std::move(weapon),
            PirateRender::CaptureWorldFootActorFreshOverrideCpu79j(XMLoadFloat4x4(&weaponPlacement.world)));
        CaptureFootUnitRenderedBladeFromWorldCpu(unit,ObjectWorld(weapon),weapon.mesh.localBoundsMaxY,
            meleeFamily,meleeItemIndex);
        weapon.predatorTarget=predatorTarget;
        g_dynamicObjects.push_back(weapon);
        if (attackAction)
        {
            CaptureFootUnitBladeTrailFromWorldCpu(unit,ObjectWorld(weapon),weapon.mesh.localBoundsMaxY,
                meleeFamily,meleeItemIndex,attackProgress >= 0.34f && attackProgress < 0.76f,
                unit.meleeCrit,fireAffix);
        }
    }
    else if (weaponPlacement.kind == PirateRender::WorldMapFootActorWeaponKindCpu::Anchor)
    {
        Object anchor;
        anchor.mesh = g_anchorBladeMesh;
        anchor=PirateRender::MaterializeOriginalObjectCpu41(std::move(anchor),
            PirateRender::CaptureWorldFootActorFreshOverrideCpu79j(XMLoadFloat4x4(&weaponPlacement.world)));
        anchor.predatorTarget=predatorTarget;
        g_dynamicObjects.push_back(anchor);
        if (attackAction)
        {
            CaptureBladeTrailFromWeapon(
                unit.weaponTrail,
                anchor,
                WeaponFamily::Heavy,
                4,
                attackProgress >= 0.32f && attackProgress < 0.78f,
                true);
        }
    }
    return true;
}

struct FootUnitRangedPoseCpu
{
    bool admitted = false;
    bool deathAction = false, hitAction = false, shootAction = false;
    bool reloadAction = false, staggerAction = false;
    RangedWeaponFamily family = RangedWeaponFamily::Pistol;
    CubeRigModelPose modelPose{};
    XMMATRIX actorWorld = XMMatrixIdentity();
};

template<class OriginalSources>
bool EvaluateFootUnitRangedPoseOriginalCpu(OriginalSources& sources,
    const FootUnit& unit, const XMFLOAT3& visualRoot, float yaw,
    const XMFLOAT3& scale, float timeSeconds, bool hasRangedWeapon,
    int rangedItemIndex, FootUnitRangedPoseCpu& output,
    const XMMATRIX* parentWorld)
{
    output = {};
    if (!sources.BaseCandidate(unit) ||
        !hasRangedWeapon || !IsValidItemIndex(rangedItemIndex) ||
        Item(rangedItemIndex).kind != ItemKind::Ranged)
    {
        return false;
    }
    output.admitted = true;
    const RangedWeaponFamily family = RangedFamily(Item(rangedItemIndex));

    const bool deathAction = !unit.alive;
    const bool hitAction = !deathAction && unit.hitReactionTimer > 0.0f;
    const bool shootAction = !deathAction && !hitAction &&
        unit.rangedAnim > 0.0f && unit.reload > 0.26f &&
        unit.rangedReloadDuration > 0.0f;
    const bool reloadAction = family != RangedWeaponFamily::Bow &&
        !deathAction && !hitAction && !shootAction &&
        unit.reload > 0.26f && unit.rangedReloadDuration > 0.0f;
    const bool staggerAction = !deathAction && !hitAction &&
        (unit.staggerTimer > 0.0f || unit.executionAvailable);

    const CubeRigClip* idleClip = sources.ReadClip(
        "assets/animations/piratedx/clips/ranged/pistol_idle.cuberigclip");
    const CubeRigClip* aimClip = sources.ReadClip(
        "assets/animations/piratedx/clips/ranged/pistol_aim.cuberigclip");
    CubeRigPose idlePose;
    CubeRigPose aimPose;
    if (!idleClip || !aimClip ||
        !sources.Sample(*idleClip, timeSeconds, idlePose) ||
        !sources.Sample(*aimClip, aimClip->duration, aimPose))
    {
        return false;
    }
    CubeRigPose readyPose = BlendCubeRigPose(
        idlePose,
        aimPose,
        SmoothStep01(Clamp01(sources.RangedAimBlend(unit))));
    if (family == RangedWeaponFamily::Bow)
    {
        AddCubeRigLocalRotation(readyPose, CubeRigNodeId::Chest, 0.02f, -0.18f, 0.0f);
        AddCubeRigLocalRotation(readyPose, CubeRigNodeId::LeftShoulder, -0.42f, 0.22f, 0.18f);
        AddCubeRigLocalRotation(readyPose, CubeRigNodeId::LeftElbow, 0.48f, 0.0f, 0.0f);
        AddCubeRigLocalRotation(readyPose, CubeRigNodeId::RightShoulder, -0.20f, -0.32f, -0.18f);
        AddCubeRigLocalRotation(readyPose, CubeRigNodeId::RightElbow, 0.72f, 0.0f, 0.0f);
    }
    else if (family != RangedWeaponFamily::Pistol)
    {
        AddCubeRigLocalRotation(readyPose, CubeRigNodeId::Chest, -0.08f, -0.10f, 0.0f);
        AddCubeRigLocalRotation(readyPose, CubeRigNodeId::LeftShoulder, -0.46f, 0.18f, 0.24f);
        AddCubeRigLocalRotation(readyPose, CubeRigNodeId::LeftElbow, 0.66f, 0.0f, 0.0f);
    }
    const bool stridePose=PiratePrologue::Active() && unit.team==UnitTeam::Enemy && !IsMonsterKind(unit.kind) &&
        unit.gullhookGait.tracked && GullhookArt::Has(unit.gullhookFlagCaptain?GullhookArt::Rex:GullhookArt::Raider);
    if(stridePose)
        GullhookArt::EnemySteps(readyPose,unit.gullhookFlagCaptain?GullhookArt::Rex:GullhookArt::Raider,
            unit.gullhookGait,scale.y,true,true);
    else if (unit.moving)
    {
        const CubeRigClip* walkClip = sources.ReadClip(
            "assets/animations/piratedx/clips/common/walk.cuberigclip");
        CubeRigPose walkPose;
        if (!walkClip || !sources.Sample(
                *walkClip,
                unit.moveAnim * walkClip->duration / (2.0f * kPi),
                walkPose))
        {
            return false;
        }
        for (CubeRigNodeId node : {
            CubeRigNodeId::Spine, CubeRigNodeId::Chest, CubeRigNodeId::Neck,
            CubeRigNodeId::Head, CubeRigNodeId::LeftClavicle,
            CubeRigNodeId::LeftShoulder, CubeRigNodeId::LeftElbow,
            CubeRigNodeId::LeftWrist, CubeRigNodeId::LeftHandSocket,
            CubeRigNodeId::RightClavicle, CubeRigNodeId::RightShoulder,
            CubeRigNodeId::RightElbow, CubeRigNodeId::RightWrist,
            CubeRigNodeId::RightHandSocket, CubeRigNodeId::WeaponGrip,
            CubeRigNodeId::WeaponTip})
        {
            const size_t index = static_cast<size_t>(node);
            walkPose.positions[index] = readyPose.positions[index];
            walkPose.rotations[index] = readyPose.rotations[index];
        }
        readyPose = walkPose;
    }

    const auto actorRole=GullhookArt::CombatRole(unit);
    CubeRigPose localPose = readyPose;
    if (deathAction)
    {
        const CubeRigClip* deathClip = sources.ReadClip(
            "assets/animations/piratedx/clips/common/death_01.cuberigclip");
        CubeRigPose deathPose;
        if (!deathClip) return false; // Do not read duration from a missing clip.
        const float deathProgress = unit.team == UnitTeam::Ally && unit.crewLifeState == CrewCombatLifeState::Dead
            ? 0.68f + Clamp01(unit.deathAnimationTimer / 1.10f) * 0.32f
            : Clamp01(unit.deathAnimationTimer / std::max(0.001f, deathClip->duration));
        if (!deathClip || !SampleCubeRigFullBodyActionOriginalCpu(sources,
                "assets/animations/piratedx/clips/common/death_01.cuberigclip",
                deathProgress,
                deathPose))
        {
            return false;
        }
        const float actionTimer = unit.team == UnitTeam::Ally && unit.crewLifeState == CrewCombatLifeState::Dead
            ? 0.08f + unit.deathAnimationTimer : unit.deathAnimationTimer;
        localPose = BlendCubeRigPose(
            readyPose, deathPose, SmoothStep01(Clamp01(actionTimer / 0.08f)));
    }
    else if (hitAction)
    {
        const float duration = std::max(0.001f, unit.hitReactionDuration);
        const float elapsed = std::clamp(duration - unit.hitReactionTimer, 0.0f, duration);
        CubeRigPose hitPose;
        const char* hitPath = std::abs(unit.hitReactionYawOffset) > 0.42f
            ? "assets/animations/piratedx/clips/common/hit_head.cuberigclip"
            : "assets/animations/piratedx/clips/common/hit_chest.cuberigclip";
        if (!SampleCubeRigFullBodyActionOriginalCpu(sources,
                hitPath,
                elapsed / duration,
                hitPose))
        {
            return false;
        }
        const float blendIn = SmoothStep01(Clamp01(elapsed / 0.045f));
        const float blendOut = SmoothStep01(Clamp01(unit.hitReactionTimer / 0.065f));
        localPose = BlendCubeRigPose(readyPose, hitPose, std::min(blendIn, blendOut));
        if(actorRole!=GullhookArt::Count && !localPose.nativeFrames)
            GullhookArt::CrewHit(localPose,actorRole,elapsed/duration,unit.hitReactionYawOffset);
    }
    else if (staggerAction)
    {
        CubeRigPose staggerPose;
        const float heldProgress = unit.executionAvailable
            ? (unit.postureBreakPose == 2 ? 0.92f : 0.72f)
            : 0.58f;
        if (!SampleCubeRigFullBodyActionOriginalCpu(sources,
                "assets/animations/piratedx/clips/common/hit_knockback.cuberigclip",
                heldProgress,
                staggerPose))
        {
            return false;
        }
        localPose = BlendCubeRigPose(readyPose, staggerPose, 0.92f);
    }
    else if (shootAction)
    {
        constexpr float kShootSeconds = 0.28f;
        const float progress = Clamp01(1.0f - unit.rangedAnim / kShootSeconds);
        CubeRigPose shootPose;
        if (!SampleCubeRigFullBodyActionOriginalCpu(sources,
                "assets/animations/piratedx/clips/ranged/pistol_shoot.cuberigclip",
                progress,
                shootPose))
        {
            return false;
        }
        localPose = BlendCubeRigPose(
            readyPose,
            shootPose,
            SmoothStep01(Clamp01((1.0f - progress) / 0.14f)));
        const float kick = std::sin(Clamp01(progress) * kPi);
        if (family == RangedWeaponFamily::DragonGun)
            AddCubeRigLocalRotation(localPose, CubeRigNodeId::Chest, 0.16f * kick, 0.0f, 0.0f);
        else if (family == RangedWeaponFamily::Bow)
            AddCubeRigLocalRotation(localPose, CubeRigNodeId::RightElbow, -0.58f * kick, 0.0f, 0.0f);
    }
    else if (reloadAction)
    {
        constexpr float kShootSeconds = 0.28f;
        constexpr float kAimTelegraphSeconds = 0.26f;
        const float duration = std::max(0.001f, unit.rangedReloadDuration);
        const float elapsed = std::clamp(duration - unit.reload, 0.0f, duration);
        const float visualProgress = Clamp01(
            (elapsed - kShootSeconds) /
            std::max(0.001f, duration - kShootSeconds - kAimTelegraphSeconds));
        CubeRigPose reloadPose;
        if (!SampleCubeRigFullBodyActionOriginalCpu(sources,
                "assets/animations/piratedx/clips/ranged/pistol_reload.cuberigclip",
                visualProgress,
                reloadPose))
        {
            return false;
        }
        const float blendIn = SmoothStep01(Clamp01(visualProgress / 0.10f));
        const float blendOut = SmoothStep01(Clamp01((1.0f - visualProgress) / 0.10f));
        localPose = BlendCubeRigPose(
            readyPose,
            reloadPose,
            std::min(blendIn, blendOut));
    }

    if(actorRole!=GullhookArt::Count)GullhookArt::Adapt(localPose,actorRole);
    if(ActionPlayback::Enabled() && !deathAction){
        if(hitAction)ActionPlayback::Hit(localPose,unit.hitReactionTimer,unit.hitReactionDuration);
        else if(!shootAction && !reloadAction && !staggerAction)
            ActionPlayback::UnitTravel(localPose,unit,true,timeSeconds);
    }
    if(actorRole!=GullhookArt::Count && !deathAction && !hitAction && !staggerAction && family!=RangedWeaponFamily::Bow)
        GullhookArt::FramePropArms(localPose,actorRole,
            family==RangedWeaponFamily::Pistol?GullhookArt::PropShort:GullhookArt::PropLong);
    if(unit.gullhookFlagCaptain && !deathAction && !hitAction)GullhookArt::Command(localPose);
    const CubeRigModelPose modelPose = EvaluateCubeRigModelPose(localPose);
    constexpr float kRigToPirateScale = 0.66f;
    const float rootY = visualRoot.y - CharacterVisualRootLift(scale.y) - 0.03f * scale.y;
    XMMATRIX actorWorld =
        XMMatrixScaling(
            scale.x * kRigToPirateScale,
            scale.y * kRigToPirateScale,
            scale.z * kRigToPirateScale) *
        XMMatrixRotationY(deathAction ? unit.deathYaw : yaw) *
        XMMatrixTranslation(visualRoot.x, rootY, visualRoot.z);
    if (parentWorld) actorWorld *= *parentWorld;

    output.family = family;
    output.deathAction = deathAction; output.hitAction = hitAction;
    output.shootAction = shootAction; output.reloadAction = reloadAction;
    output.staggerAction = staggerAction;
    output.modelPose = modelPose; output.actorWorld = actorWorld;
    return true;
}

bool EvaluateFootUnitRangedPoseCpu(
    const FootUnit& unit, const XMFLOAT3& visualRoot, float yaw,
    const XMFLOAT3& scale, float timeSeconds, bool hasRangedWeapon,
    int rangedItemIndex, FootUnitRangedPoseCpu& output,
    const XMMATRIX* parentWorld = nullptr)
{
    FootUnitPoseOriginalSourcesCpu sources;
    ActionPlayback::Actor lab(PiratePrologue::Active() && ActionPlayback::Data().enabled ?
        GullhookArt::CombatRole(unit):GullhookArt::Count);
    return EvaluateFootUnitRangedPoseOriginalCpu(sources,unit,visualRoot,yaw,scale,
        timeSeconds,hasRangedWeapon,rangedItemIndex,output,parentWorld);
}

bool AddCubeRigRangedFootUnitObjects(
    FootUnit& unit,
    const XMFLOAT3& visualRoot,
    float yaw,
    const XMFLOAT3& scale,
    float timeSeconds,
    bool hasRangedWeapon,
    int rangedItemIndex,
    const XMMATRIX* parentWorld = nullptr)
{
    FootUnitRangedPoseCpu sampled;
    if (!EvaluateFootUnitRangedPoseCpu(unit, visualRoot, yaw, scale, timeSeconds,
            hasRangedWeapon, rangedItemIndex, sampled, parentWorld))
        return false;
    const RangedWeaponFamily family = sampled.family;
    const bool deathAction = sampled.deathAction, hitAction = sampled.hitAction;
    const bool shootAction = sampled.shootAction, staggerAction = sampled.staggerAction;
    const CubeRigModelPose& modelPose = sampled.modelPose;
    const XMMATRIX& actorWorld = sampled.actorWorld;

    const HumanVisualMeshes* rigMeshes = &g_enemyCubeRigMeshes;
    if (unit.team == UnitTeam::Ally)
        rigMeshes = &g_crewCubeRigMeshes[static_cast<size_t>(unit.crewIndex)];
    HumanBakedClip bakedClip = unit.moving
        ? HumanBakedClip::Walk
        : HumanBakedClip::Idle;
    float bakedSampleTime = unit.moving
        ? unit.moveAnim / (2.0f * kPi) * HumanBakedAnimationSpec(bakedClip).duration
        : timeSeconds;
    if (deathAction)
    {
        bakedClip = HumanBakedClip::Death;
        bakedSampleTime = std::min(
            std::max(unit.deathAnimationTimer, unit.downedAnimationTimer),
            HumanBakedAnimationSpec(bakedClip).duration);
    }
    else if (hitAction || staggerAction)
    {
        bakedClip = HumanBakedClip::Hit;
        const float duration = std::max(0.001f, unit.hitReactionDuration);
        const float elapsed = hitAction
            ? std::clamp(duration - unit.hitReactionTimer, 0.0f, duration)
            : duration * 0.58f;
        bakedSampleTime = elapsed / duration * HumanBakedAnimationSpec(bakedClip).duration;
    }
    else if (shootAction)
    {
        bakedClip = HumanBakedClip::GunShoot;
        bakedSampleTime = Clamp01(1.0f - unit.rangedAnim / 0.28f) *
            HumanBakedAnimationSpec(bakedClip).duration;
    }
    const HumanBakedClip lowerClip = unit.moving
        ? HumanBakedClip::Walk
        : HumanBakedClip::Idle;
    const float lowerTime = unit.moving
        ? unit.moveAnim / (2.0f * kPi) * HumanBakedAnimationSpec(lowerClip).duration
        : timeSeconds;
    XMMATRIX humanoidRightHand =
        modelPose.nodes[static_cast<size_t>(CubeRigNodeId::WeaponGrip)];
    const char* nativeRangedClip = nullptr;
    if (shootAction)
    {
        nativeRangedClip = family == RangedWeaponFamily::Bow
            ? "bow_idle"
            : (family == RangedWeaponFamily::Pistol ? "pistol_shoot" : "rifle_shoot");
        bakedSampleTime = Clamp01(1.0f - unit.rangedAnim / 0.28f);
    }
    else if (!deathAction && !hitAction && !staggerAction)
    {
        nativeRangedClip = family == RangedWeaponFamily::Bow
            ? "bow_idle"
            : (family == RangedWeaponFamily::Pistol ? "pistol_idle" : "rifle_idle");
    }
    const bool navalRecovery = NavalRuntimeActive() && !deathAction && unit.navalRecovery != NavalRecoveryPhase::None;
    if (navalRecovery)
    {
        nativeRangedClip = unit.navalRecovery == NavalRecoveryPhase::Climbing ? "climb_up" :
            (unit.navalRecovery == NavalRecoveryPhase::Falling ? "jump_loop" : (unit.moving ? "swim_forward" : "swim_idle"));
        bakedSampleTime = unit.navalRecovery == NavalRecoveryPhase::Climbing ? unit.navalRecoveryTimer : timeSeconds;
    }
    const bool predatorTarget=IsHostileToCrew(unit) && unit.health>0;
    const auto predatorBodyStart=g_dynamicObjects.size();
    const auto carrier=GullhookArt::CombatRole(unit);
    const int displayProp=carrier==GullhookArt::Count || family==RangedWeaponFamily::Bow || navalRecovery ? -1 :
        family==RangedWeaponFamily::Pistol?GullhookArt::PropShort:GullhookArt::PropLong;
    if(!(PiratePrologue::Active() && unit.gullhookFlagCaptain && GullhookArt::Body(GullhookArt::Rex,modelPose,actorWorld,g_dynamicObjects,displayProp)))
    AddCubeRigRigidBodyObjects(
        *rigMeshes,
        modelPose,
        actorWorld,
        bakedClip,
        bakedSampleTime,
        nativeRangedClip,
        lowerClip,
        lowerTime,
        1.0f,
        &humanoidRightHand,
        navalRecovery ? HumanoidIkMode::None : family == RangedWeaponFamily::Bow
            ? HumanoidIkMode::Bow
            : (family == RangedWeaponFamily::Pistol
                ? HumanoidIkMode::None
                : HumanoidIkMode::LongGun),
        0.80f,
        shootAction,nullptr,g_dynamicObjects,displayProp);
    TagPredatorGeometryObjects(predatorBodyStart,predatorTarget);
    // Keep the stage clear for the two open-hand inserts. Both the
    // director and the deck performance use the same voyage clocks.
    if(PiratePrologue::Active() && unit.team==UnitTeam::Enemy && unit.navalFrameShip>0){
        if(PiratePrologue::Stage()==7){
            const float t=PiratePrologue::Crest();
            if((t>=10.067f && t<13.31f) ||
               (!unit.gullhookFlagCaptain && t>1.14f && t<6.09f))return true;
        }
        if(PiratePrologue::Stage()==6 && PiratePrologue::Auto() && PiratePrologue::story.broadside){
            const float t=PiratePrologue::Elapsed()-PiratePrologue::story.victoryAt;
            if(t>5.72f && t<9.01f)return true;
        }
    }

    Object weapon;
    weapon.mesh = RangedDisplayMeshForItem(rangedItemIndex);
    auto weaponPlacement = BuildFootUnitRangedWeaponPlacementCpu(rangedItemIndex, family,
        modelPose.nodes[static_cast<size_t>(CubeRigNodeId::WeaponGrip)], humanoidRightHand, actorWorld);
    if(displayProp!=-1)
        XMStoreFloat4x4(&weaponPlacement.world,GullhookArt::CarriedProp(carrier,displayProp,modelPose)*actorWorld);
    weapon=PirateRender::MaterializeOriginalObjectCpu41(std::move(weapon),
        PirateRender::CaptureWorldFootActorFreshOverrideCpu79j(XMLoadFloat4x4(&weaponPlacement.world)));
    weapon.predatorTarget=predatorTarget;
    g_dynamicObjects.push_back(weapon);
    return true;
}

std::shared_ptr<const PirateRender::SceneHumanVisualGeometryCpu>
ResolveFootActorBodyGeometryCpu(const FootUnit& unit, bool meleeRoute,
    PirateRender::WorldMapFootActorBodyCpu& actor)
{
    using Profile = PirateRender::WorldMapFootActorBodyProfileCpu;
    static_assert(g_crewCubeRigMeshes.size() == 10 && kMonsterVisualKindCount == 6);
    const auto human = [](const CharacterAppearance& appearance,
        std::shared_ptr<const PirateRender::SceneHumanVisualGeometryCpu>& selected) {
        if (!selected || selected->appearance != SceneHumanAppearanceKeyCpu(appearance))
        {
            if (g_renderer.device)
                throw std::runtime_error("FootActor human body differs from its actual DX11 producer.");
            selected = BuildSceneHumanVisualGeometryCpu(appearance);
        }
        return selected;
    };
    // Ranged producer deliberately selects enemy human shapes even for a
    // monster kind. Preserve that actual branch rather than infer from kind.
    if (unit.team == UnitTeam::Ally)
    {
        actor.profile = Profile::Crew;
        actor.profileIndex = unit.crewIndex;
        if (unit.crewIndex < 0 || static_cast<std::size_t>(unit.crewIndex) >= g_crewFootActorBodyGeometryCpu.size())
            throw std::runtime_error("FootActor crew body index is invalid.");
        return human(g_game.crewMembers[static_cast<std::size_t>(unit.crewIndex)].appearance,
            g_crewFootActorBodyGeometryCpu[static_cast<std::size_t>(unit.crewIndex)]);
    }
    if (meleeRoute && IsMonsterKind(unit.kind))
    {
        actor.profile = Profile::Monster;
        actor.profileIndex = static_cast<int>(MonsterVisualIndex(unit.kind));
        if (actor.profileIndex < 0 ||
            static_cast<std::size_t>(actor.profileIndex) >= g_monsterFootActorBodyGeometryCpu.size())
            throw std::runtime_error("FootActor monster body index is invalid.");
        auto& selected = g_monsterFootActorBodyGeometryCpu[static_cast<std::size_t>(actor.profileIndex)];
        if (!selected)
        {
            if (g_renderer.device)
                throw std::runtime_error("FootActor monster body lacks its actual DX11 producer.");
            auto source = std::make_shared<PirateRender::SceneHumanVisualGeometryCpu>();
            for (std::size_t part = 0; part < source->parts.size(); ++part)
                source->parts[part] = PirateRender::CaptureSceneHumanPartGeometryCpu(
                    PirateRender::PrepareRenderMeshCpu(MakeMonsterCubeRigPartMesh(unit.kind, static_cast<int>(part))));
            selected = std::move(source);
        }
        return selected;
    }
    actor.profile = Profile::Enemy;
    actor.profileIndex = -1;
    return human(CharacterAppearance{1,1,1,0}, g_enemyFootActorBodyGeometryCpu);
}

PirateRender::WorldFootShotPlacementCpu EvaluateFootShotPlacementCpu(
    const FootShot& shotData, float timeSeconds, float routeSalt)
{
    const bool arrow = shotData.family == RangedWeaponFamily::Bow;
    PirateRender::WorldFootShotPlacementCpu result;
    PirateRender::WorldFootActorNonOverrideCpu shot;
    result.kind = arrow ? (shotData.team == UnitTeam::Enemy ? PirateRender::WorldFootShotMeshCpu::EnemyArrow
        : PirateRender::WorldFootShotMeshCpu::PlayerArrow) : PirateRender::WorldFootShotMeshCpu::Firearm;
    shot.position = shotData.position;
    const float flatSpeed = std::sqrt(
        shotData.velocity.x * shotData.velocity.x +
        shotData.velocity.z * shotData.velocity.z);
    const float yaw = std::atan2(shotData.velocity.x, shotData.velocity.z);
    const float pitch = -std::atan2(shotData.velocity.y, std::max(0.001f, flatSpeed));
    shot.rotation = {pitch, yaw, shotData.age * 18.0f};
    if (arrow)
    {
        shot.rotation.z = timeSeconds * 8.0f;
        ApplyEditorRouteMotionCpu(shot, EditorTarget::Projectile, timeSeconds, shotData.age * 3.1f + routeSalt);
        shot.scale = ApplyEditorScale({0.055f, 0.055f, 1.75f}, EditorTarget::Projectile);
    }
    else
    {
        // Keep the projectile round and centered on its simulated position;
        // stretched boxes, pulsing size and editor orbit motion hid the ball.
        const float caliber = shotData.family == RangedWeaponFamily::DragonGun ? 1.35f :
            (shotData.family == RangedWeaponFamily::Musket ? 1.15f :
            (shotData.family == RangedWeaponFamily::Carbine ? 0.90f : 1.0f));
        shot.scale = {caliber, caliber, caliber};
    }
    result.shot = shot;
    if (shotData.explosiveArrow)
    {
        PirateRender::WorldFootActorNonOverrideCpu ember;
        const float velocityLength = std::sqrt(
            shotData.velocity.x * shotData.velocity.x +
            shotData.velocity.y * shotData.velocity.y +
            shotData.velocity.z * shotData.velocity.z);
        const XMFLOAT3 direction = velocityLength > 0.001f
            ? XMFLOAT3{shotData.velocity.x / velocityLength, shotData.velocity.y / velocityLength, shotData.velocity.z / velocityLength}
            : XMFLOAT3{0.0f, 0.0f, 1.0f};
        ember.position = {
            shotData.position.x + direction.x * 0.28f,
            shotData.position.y + direction.y * 0.28f,
            shotData.position.z + direction.z * 0.28f};
        ember.rotation = {pitch, yaw, timeSeconds * 11.0f};
        const float emberPulse = 0.11f + std::sin(timeSeconds * 24.0f + routeSalt) * 0.025f;
        ember.scale = {emberPulse, emberPulse, emberPulse};
        result.ember = ember;
    }
    PirateRender::CaptureWorldFootShotObjectsCpu79h(result);
    return result;
}

std::uint64_t FootUnitOriginalBladeSourceSignatureCpu(const FootUnit& unit)
{
    // Only field-wise inputs read by the original selection/melee/Troll/
    // legacy producers. Exclude rendered blade, trail, padding, pointers and
    // contact outputs so the receipt remains valid after its own commit.
    std::uint64_t hash=14695981039346656037ull;
    const auto add=[&hash](const auto& value) { PirateRender::SceneHumanHashBytesCpu(hash,&value,sizeof(value)); };
    for(int value:{static_cast<int>(unit.team),static_cast<int>(unit.kind),unit.tier,unit.crewIndex,
        unit.health,unit.maxHealth,unit.specialState,unit.attackVariant,unit.attackChainStep,
        static_cast<int>(unit.meleeActionFamily),unit.meleeAttackSerial,static_cast<int>(unit.crewLifeState),
        unit.navalHomeShip,unit.navalFrameShip,static_cast<int>(unit.navalRecovery),
        unit.postureBreakPose,unit.ammunition}) add(value);
    for(bool value:{unit.alive,unit.moving,unit.meleeCrit,unit.executionAvailable,
        unit.meleeActionBasisValid,unit.hostile,unit.followGrappleActive,unit.navalWindMage,unit.navalGangwayCrossing}) add(value);
    for(float value:{unit.position.x,unit.position.y,unit.position.z,unit.yaw,
        unit.moveAnim,unit.meleeAnim,unit.rangedAnim,unit.reload,unit.rangedReloadDuration,
        unit.panicTimer,unit.windupTimer,unit.windupDuration,unit.actionStateTimer,
        unit.hitReactionTimer,unit.hitReactionDuration,unit.hitReactionYawOffset,unit.hitReactionLean,
        unit.staggerTimer,unit.deathYaw,unit.deathAnimationTimer,unit.downedAnimationTimer,
        unit.followGrappleStart.x,unit.followGrappleStart.y,unit.followGrappleStart.z,
        unit.navalWindCharge,unit.navalWindRemaining,unit.navalRecoveryTimer,
        FootUnitBasicAttackProgress(unit),TrollSpecialProgress(unit),FootUnitRangedAimBlend(unit)}) add(value);
    add(ActiveCrewCount());
    if(unit.crewIndex>=0 && static_cast<size_t>(unit.crewIndex)<g_game.crewEquipment.size())
    {
        const auto& equipment=g_game.crewEquipment[static_cast<size_t>(unit.crewIndex)];
        add(equipment.melee);add(equipment.ranged);
    }
    add(FootUnitOriginalBladeFireAffixCpu(unit,true));
    const auto weaponEditorScale=ApplyEditorScale({1.0f,1.0f,1.0f},EditorTarget::MeleeWeapon);
    add(weaponEditorScale.x);add(weaponEditorScale.y);add(weaponEditorScale.z);
    return hash ? hash : 1;
}

#include "gameplay/prologue/crew_motion.h"

bool AddCubeRigAmbientCrewObjects(
    int crewIndex,
    const XMFLOAT3& visualRoot,
    float yaw,
    const XMFLOAT3& scale,
    float timeSeconds,
    bool moving,
    float moveAnim, bool assist=false, float swing=-1.f, float inspect=0.f, float hail=-1.f, float pace=-1.f)
{
    if (crewIndex < 0 ||
        crewIndex >= static_cast<int>(g_crewCubeRigMeshes.size()))
    {
        return false;
    }

    const auto labActor=GullhookArt::Role(g_crewCubeRigMeshes[size_t(crewIndex)]);
    ActionPlayback::Actor lab(labActor);
    const char* locomotionPath = moving
        ? "assets/animations/piratedx/clips/common/walk.cuberigclip"
        : "assets/animations/piratedx/clips/common/idle.cuberigclip";
    const CubeRigClip* locomotionClip = GetCubeRigClip(locomotionPath);
    CubeRigPose localPose;
    const float locomotionTime = moving && locomotionClip
        ? moveAnim * locomotionClip->duration / (2.0f * kPi)
        : timeSeconds;
    if (!locomotionClip ||
        !SampleCubeRigClip(*locomotionClip, locomotionTime, localPose))
    {
        return false;
    }

    GullhookArt::FollowPose(localPose,pace,moveAnim,timeSeconds);
    Equipment equipment =
        g_game.crewEquipment[static_cast<size_t>(crewIndex)];
    if(assist){equipment={};equipment.melee=1;}
    const bool hasRanged = IsValidItemIndex(equipment.ranged) &&
        Item(equipment.ranged).kind == ItemKind::Ranged;
    const bool hasMelee = IsValidItemIndex(equipment.melee) &&
        Item(equipment.melee).kind == ItemKind::Melee;
    if (hasRanged || hasMelee)
    {
        const char* readyPath = hasRanged
            ? "assets/animations/piratedx/clips/ranged/pistol_idle.cuberigclip"
            : "assets/animations/piratedx/clips/cutlass/idle.cuberigclip";
        const CubeRigClip* readyClip = GetCubeRigClip(readyPath);
        CubeRigPose readyPose;
        if (!readyClip || !SampleCubeRigClip(*readyClip, timeSeconds, readyPose))
            return false;
        CopyCubeRigUpperBody(readyPose, localPose);

        if (hasRanged)
        {
            const RangedWeaponFamily family = RangedFamily(Item(equipment.ranged));
            if (family == RangedWeaponFamily::Bow)
            {
                AddCubeRigLocalRotation(localPose, CubeRigNodeId::LeftShoulder, -0.30f, 0.18f, 0.14f);
                AddCubeRigLocalRotation(localPose, CubeRigNodeId::RightElbow, 0.44f, 0.0f, 0.0f);
            }
            else if (family != RangedWeaponFamily::Pistol)
            {
                AddCubeRigLocalRotation(localPose, CubeRigNodeId::LeftShoulder, -0.34f, 0.12f, 0.20f);
                AddCubeRigLocalRotation(localPose, CubeRigNodeId::LeftElbow, 0.54f, 0.0f, 0.0f);
            }
        }
    }


    if(pace>=0){
        GullhookArt::Gesture(localPose,timeSeconds,inspect,hail,assist,swing,pace);
        const auto role=GullhookArt::Role(g_crewCubeRigMeshes[size_t(crewIndex)]);
        if(PiratePrologue::Stage()==6)GullhookArt::Gale(localPose,role);
        if(PiratePrologue::Stage()<=3){
            const auto cue=PiratePrologue::DeckClock();
            GullhookArt::OnDeck(localPose,role,cue.chapter,cue.seconds,PiratePrologue::Auto());
        }
        if(role==GullhookArt::Joe && IsWorldIslandWalk() && PiratePrologue::Stage()>=3 && PiratePrologue::Stage()<=5 && !localPose.nativeFrames)
            GullhookArt::StepPose(localPose,pace,moveAnim,assist,swing,inspect,hasMelee,hasRanged);
    }
    GullhookArt::Adapt(localPose,labActor);
    if(PiratePrologue::Active() && (labActor==GullhookArt::Lola || labActor==GullhookArt::Joe) &&
       !assist && !hasMelee && !hasRanged && GullhookArt::Has(labActor)){
        const float rest=1.f-GullhookArt::Ramp(pace,.02f,.87f);
        GullhookArt::PlantRest(localPose,labActor,timeSeconds*.5f,rest*(1.f-inspect));
    }
    if(ActionPlayback::Enabled()){
        if(assist && swing>=0.f)ActionPlayback::Strike(localPose,0,swing/.62f);
        else {
            const auto& g=GullhookArt::mateTravel;
            const bool escort=labActor==GullhookArt::Joe && pace>=0.f && IsWorldIslandWalk();
            ActionPlayback::Travel(localPose,moving,hasMelee || hasRanged,timeSeconds,moveAnim/XM_2PI,
                pace,escort?g.lateral:0.f,escort?g.forward:1.f);
        }
    }
    const CubeRigModelPose modelPose = EvaluateCubeRigModelPose(localPose);
    constexpr float kRigToPirateScale = 0.66f;
    const float rootY = visualRoot.y - CharacterVisualRootLift(scale.y) - 0.03f * scale.y;
    const XMMATRIX actorWorld =
        XMMatrixScaling(
            scale.x * kRigToPirateScale,
            scale.y * kRigToPirateScale,
            scale.z * kRigToPirateScale) *
        XMMatrixRotationY(yaw) *
        XMMatrixTranslation(visualRoot.x, rootY, visualRoot.z);
    const HumanBakedClip lowerClip = moving
        ? HumanBakedClip::Walk
        : HumanBakedClip::Idle;
    const float lowerTime = moving
        ? moveAnim / (2.0f * kPi) * HumanBakedAnimationSpec(lowerClip).duration
        : timeSeconds;
    XMMATRIX humanoidRightHand =
        modelPose.nodes[static_cast<size_t>(CubeRigNodeId::WeaponGrip)];
    const char* nativeEquipmentIdle = nullptr;
    if (hasRanged)
    {
        const RangedWeaponFamily family = RangedFamily(Item(equipment.ranged));
        nativeEquipmentIdle = family == RangedWeaponFamily::Bow
            ? "bow_idle"
            : (family == RangedWeaponFamily::Pistol ? "pistol_idle" : "rifle_idle");
    }
    else if (hasMelee) nativeEquipmentIdle = "idle_sword";
    AddCubeRigRigidBodyObjects(
        g_crewCubeRigMeshes[static_cast<size_t>(crewIndex)],
        modelPose,
        actorWorld,
        lowerClip,
        lowerTime,
        nativeEquipmentIdle,
        lowerClip,
        lowerTime,
        1.0f,
        &humanoidRightHand,
        hasRanged
            ? (RangedFamily(Item(equipment.ranged)) == RangedWeaponFamily::Bow
                ? HumanoidIkMode::Bow
                : (RangedFamily(Item(equipment.ranged)) == RangedWeaponFamily::Pistol
                    ? HumanoidIkMode::None
                    : HumanoidIkMode::LongGun))
            : (hasMelee && (
                MeleeWeaponFamily(Item(equipment.melee), true) == WeaponFamily::Heavy ||
                MeleeWeaponFamily(Item(equipment.melee), true) == WeaponFamily::Long)
                ? HumanoidIkMode::TwoHandedMelee
                : HumanoidIkMode::None),
        0.72f,false,nullptr,g_dynamicObjects,hasMelee && !hasRanged?equipment.melee:-1);

    if (hasRanged || hasMelee)
    {
        Object weapon;
        float weaponScale = 1.18f;
        if (hasRanged)
        {
            const RangedWeaponFamily family = RangedFamily(Item(equipment.ranged));
            weapon.mesh = RangedDisplayMeshForItem(equipment.ranged);
            weaponScale = family == RangedWeaponFamily::Pistol
                ? 0.72f
                : (family == RangedWeaponFamily::Bow ? 0.86f : 0.78f);
        }
        else
        {
            const WeaponFamily family = MeleeWeaponFamily(Item(equipment.melee), true);
            weapon.mesh = MeleeDisplayMeshForItem(equipment.melee);
            weaponScale = family == WeaponFamily::Long ? 1.28f :
                (family == WeaponFamily::Heavy ? 1.08f :
                    (family == WeaponFamily::LightBlade ? 0.92f : 1.18f));
        }
        if(PiratePrologue::Active() && !hasRanged && GullhookArt::Role(g_crewCubeRigMeshes[size_t(crewIndex)])==GullhookArt::Joe &&
           GullhookArt::CarriesProp(GullhookArt::Joe,equipment.melee) && GullhookArt::Has(GullhookArt::Joe))
            SetObjectWorldOverride(weapon,GullhookArt::CarriedProp(GullhookArt::Joe,equipment.melee,modelPose)*actorWorld);
        else SetObjectWorldOverride(
            weapon,
            (hasRanged
                ? CubeRigRangedWeaponLocalMount(
                    RangedFamily(Item(equipment.ranged)),
                    weaponScale)
                : XMMatrixScaling(weaponScale, weaponScale, weaponScale)) *
                HumanoidSocketAdjustedGrip(
                    modelPose.nodes[static_cast<size_t>(CubeRigNodeId::WeaponGrip)],
                    humanoidRightHand) * actorWorld);
        g_dynamicObjects.push_back(weapon);
    }
    return true;
}

struct SceneHumanPoseCpu
{
    CubeRigModelPose modelPose{};
    XMMATRIX actorWorld = XMMatrixIdentity();
    const char* nativeGesture = nullptr;
    float sampleTime = 0.0f;
    float lowerBodySampleTime = 0.0f;
};

bool EvaluateSceneHumanPoseCpu(
    const XMFLOAT3& groundPosition,
    float yaw,
    const XMFLOAT3& scale,
    float timeSeconds,
    bool playAttentionGesture,
    float phase,
    bool moving,
    SceneHumanPoseCpu& result)
{
    const char* nativeGesture = nullptr;
    float nativeGestureTime = timeSeconds + phase;
    const CubeRigClip* idleClip = GetCubeRigClip(moving
        ? "assets/animations/piratedx/clips/common/walk.cuberigclip"
        : "assets/animations/piratedx/clips/common/idle.cuberigclip");
    CubeRigPose localPose;
    if (!idleClip || !SampleCubeRigClip(*idleClip, timeSeconds + phase, localPose))
        return false;

    if (playAttentionGesture && !moving)
    {
        const CubeRigClip* interactClip = GetCubeRigClip(
            "assets/animations/piratedx/clips/common/interact.cuberigclip");
        if (!interactClip || interactClip->duration <= 0.0f)
            return false;

        constexpr float kGestureRestSeconds = 4.6f;
        const float cycleDuration = interactClip->duration + kGestureRestSeconds;
        float gestureTime = std::fmod(timeSeconds + phase, cycleDuration);
        if (gestureTime < 0.0f) gestureTime += cycleDuration;
        if (gestureTime < interactClip->duration)
        {
            nativeGesture = "wave";
            nativeGestureTime = gestureTime;
            CubeRigPose interactPose;
            if (!SampleCubeRigClip(*interactClip, gestureTime, interactPose))
                return false;
            CubeRigPose upperBodyPose = localPose;
            CopyCubeRigUpperBody(interactPose, upperBodyPose);
            const float blendIn = SmoothStep01(Clamp01(gestureTime / 0.22f));
            const float blendOut = SmoothStep01(
                Clamp01((interactClip->duration - gestureTime) / 0.32f));
            localPose = BlendCubeRigPose(
                localPose,
                upperBodyPose,
                0.72f * std::min(blendIn, blendOut));
        }
    }

    const CubeRigModelPose modelPose = EvaluateCubeRigModelPose(localPose);
    constexpr float kRigToPirateScale = 0.66f;
    const XMMATRIX actorWorld =
        XMMatrixScaling(
            scale.x * kRigToPirateScale,
            scale.y * kRigToPirateScale,
            scale.z * kRigToPirateScale) *
        XMMatrixRotationY(yaw) *
        XMMatrixTranslation(
            groundPosition.x,
            groundPosition.y - 0.03f * scale.y,
            groundPosition.z);
    result.modelPose = modelPose;
    result.actorWorld = actorWorld;
    result.nativeGesture = nativeGesture;
    result.sampleTime = nativeGesture ? nativeGestureTime : timeSeconds + phase;
    result.lowerBodySampleTime = timeSeconds + phase;
    return true;
}

bool AddCubeRigSceneHumanObjects(
    const HumanVisualMeshes& rigMeshes,
    const XMFLOAT3& groundPosition,
    float yaw,
    const XMFLOAT3& scale,
    float timeSeconds,
    bool playAttentionGesture,
    float phase,
    bool moving = false)
{
    SceneHumanPoseCpu pose;
    if (!EvaluateSceneHumanPoseCpu(groundPosition, yaw, scale, timeSeconds,
        playAttentionGesture, phase, moving, pose)) return false;
    AddCubeRigRigidBodyObjects(rigMeshes, pose.modelPose, pose.actorWorld,
        moving ? HumanBakedClip::Walk : HumanBakedClip::Idle,
        pose.sampleTime, pose.nativeGesture,
        moving ? HumanBakedClip::Walk : HumanBakedClip::Idle,
        pose.lowerBodySampleTime, 0.90f);
    return true;
}

struct WorldSceneHumanInputsCpu
{
    XMFLOAT3 groundPosition{};
    float yaw = 0.0f;
    XMFLOAT3 scale{};
    bool attention = false;
    float phase = 0.0f;
};

WorldSceneHumanInputsCpu WorldMerchantHumanInputsCpu(int index, float timeSeconds)
{
    XMFLOAT3 position = ShopMerchantPosition(index);
    position.y = TownGroundTriangleCache::StationaryGroundY(position);
    return {position,
        g_game.sceneShopYaws[static_cast<std::size_t>(index)] + kPi +
            std::sin(timeSeconds * 1.5f + static_cast<float>(index)) * 0.12f,
        {0.38f, 0.38f, 0.38f}, true, static_cast<float>(index) * 1.37f};
}

WorldSceneHumanInputsCpu WorldRecruitHumanInputsCpu(int index, float timeSeconds)
{
    const auto& recruit = g_game.sceneRecruits[static_cast<std::size_t>(index)];
    const float dance = std::sin(timeSeconds * (4.2f + static_cast<float>(recruit.level) * 0.25f) +
        static_cast<float>(index) * 1.7f);
    const float size = 0.42f + static_cast<float>(recruit.level) * 0.035f;
    return {{recruit.position.x, TownGroundTriangleCache::StationaryGroundY(recruit.position),
        recruit.position.z}, recruit.yaw + dance * 0.08f, {size, size, size},
        index == g_game.pendingRecruitIndex, static_cast<float>(index) * 1.71f};
}

PirateRender::WorldSceneHumanMarkerOriginalCpu WorldMerchantMarkerInputsCpu(
    int index, float timeSeconds, const WorldSceneHumanInputsCpu& human)
{
    PirateRender::WorldSceneHumanMarkerOriginalCpu marker;
    marker.selectedKind = std::clamp(
        static_cast<int>(g_game.sceneShopKinds[static_cast<std::size_t>(index)]),
        0, static_cast<int>(kMerchantShopMarkerCount) - 1);
    marker.position = {human.groundPosition.x, human.groundPosition.y + 1.38f +
        std::sin(timeSeconds * 3.0f + static_cast<float>(index)) * 0.08f, human.groundPosition.z};
    marker.yaw = timeSeconds * 1.8f;
    marker.uniformScale = 0.32f;
    return marker;
}

PirateRender::WorldSceneHumanMarkerOriginalCpu WorldRecruitMarkerInputsCpu(
    int index, float timeSeconds, const WorldSceneHumanInputsCpu& human)
{
    PirateRender::WorldSceneHumanMarkerOriginalCpu marker;
    marker.position = {human.groundPosition.x, human.groundPosition.y + 1.36f +
        std::sin(timeSeconds * 3.0f + static_cast<float>(index)) * 0.07f, human.groundPosition.z};
    marker.yaw = timeSeconds * 2.0f;
    marker.uniformScale = 0.28f;
    return marker;
}

// Capture only this real producer group. No planned counts, DX11 buffer
// inference, weighted conversion, guide actors or full CSM sealing.
enum class WorldSceneNpcKindCpu { Guide, HarborDispatcher, TownCourier, PriorityCourier };

struct WorldSceneNpcInputsCpu
{
    WorldSceneHumanInputsCpu human{};
    bool moving = false;
    PirateRender::WorldSceneHumanMarkerOriginalCpu marker{};
};

struct WorldSceneNoticeBoardInputsCpu
{
    PirateRender::WorldSceneHumanMarkerOriginalCpu board{};
    std::optional<PirateRender::WorldSceneHumanMarkerOriginalCpu> marker;
};

std::optional<WorldSceneNpcInputsCpu> MakeWorldSceneNpcInputsCpu(
    WorldSceneNpcKindCpu kind, float timeSeconds);
std::optional<WorldSceneNoticeBoardInputsCpu> MakeWorldSceneNoticeBoardInputsCpu(float timeSeconds);

PirateRender::WorldPickupLootPlacementFrameCpu CaptureWorldPickupLootPlacementsCpu(
    bool interactionGate, float timeSeconds)
{
    using namespace PirateRender;
    WorldPickupLootPlacementFrameCpu frame;
    frame.captured = true;
    frame.interactionGate = interactionGate;
    frame.worldSeed = g_game.worldSeed;
    frame.islandIndex = g_loadedWorldIslandInteractions;
    frame.simulationTimeSeconds = timeSeconds;
    frame.gameClockSeconds = GameClockSeconds();
    if (frame.islandIndex >= 0 &&
        static_cast<std::size_t>(frame.islandIndex) < g_game.islands.size())
    {
        frame.islandSeed = g_game.islands[static_cast<std::size_t>(frame.islandIndex)].seed;
    }
    if (!interactionGate) return frame;
    frame.visitedPickupCount = g_game.scenePickups.size();
    frame.visitedLootCount = g_game.lootContainers.size();
    for (std::size_t ordinal = 0; ordinal < frame.visitedPickupCount; ++ordinal)
    {
        const ScenePickup& pickup = g_game.scenePickups[ordinal];
        // Preserve the old short-circuit: do not query harvest binding once
        // collection already excludes the pickup.
        if (pickup.collected)
        {
            frame.collectedPickupOrdinals.push_back(ordinal);
            continue;
        }
        if (PirateHarvest::IsBoundPickup(pickup))
        {
            frame.boundPickupOrdinals.push_back(ordinal);
            continue;
        }
        WorldPickupLootMeshCpu selected = WorldPickupLootMeshCpu::ItemPickup;
        if (pickup.kind == PickupKind::QuestItem)
            selected = WorldPickupLootMeshCpu::QuestMarker;
        else if (pickup.kind == PickupKind::Coin)
            selected = WorldPickupLootMeshCpu::CoinMarker;
        else selected = SelectWorldItemPickupMeshOriginalCpu(
            pickup.itemIndex >= 0 && Item(pickup.itemIndex).kind == ItemKind::TradeGood,
            pickup.itemIndex >= 0 && Item(pickup.itemIndex).kind == ItemKind::Consumable,
            pickup.itemIndex == kLanternItemIndex,
            pickup.itemIndex >= 0 && (Item(pickup.itemIndex).kind == ItemKind::Melee ||
                Item(pickup.itemIndex).kind == ItemKind::Ranged));
        const float coinScale = pickup.coinSize == CoinSize::Large ? 0.42f :
            (pickup.coinSize == CoinSize::Medium ? 0.32f : 0.24f);
        auto placement = MakeWorldPickupPlacementCpu(selected, ordinal,
            pickup.itemIndex, pickup.position, SceneVisualGroundY(pickup.position),
            timeSeconds, pickup.age, coinScale, pickup.kind == PickupKind::Coin,
            pickup.kind == PickupKind::QuestItem,
            pickup.kind != PickupKind::Coin && pickup.kind != PickupKind::QuestItem &&
                pickup.itemIndex >= 0 && Item(pickup.itemIndex).kind == ItemKind::Consumable,
            kIslandHumanScaleMetric);
        placement.sourceIslandIndex = pickup.sourceIslandIndex;
        placement.sourceResourceIndex = pickup.sourceResourceIndex;
        placement.resourceEpoch = pickup.resourceEpoch;
        frame.objects.push_back(std::move(placement));
    }
    for (std::size_t ordinal = 0; ordinal < frame.visitedLootCount; ++ordinal)
    {
        const LootContainer& container = g_game.lootContainers[ordinal];
        if (container.emptied)
        {
            frame.emptiedLootOrdinals.push_back(ordinal);
            continue;
        }
        const auto pair = MakeWorldLootPlacementsCpu(ordinal, container.position,
            SceneVisualGroundY(container.position),
            RandomFromPosition(container.position, 19.37f),
            std::clamp(container.tier, 1, 4), container.crewCorpse,
            timeSeconds, kIslandHumanScaleMetric);
        frame.objects.insert(frame.objects.end(), pair.begin(), pair.end());
    }
    return frame;
}

// Actual predicates and pose/marker inputs for the DX11 scene.
std::optional<WorldSceneNpcInputsCpu> MakeWorldSceneNpcInputsCpu(
    WorldSceneNpcKindCpu kind, float timeSeconds)
{
    WorldSceneNpcInputsCpu input;
    if (kind == WorldSceneNpcKindCpu::TownCourier || kind == WorldSceneNpcKindCpu::PriorityCourier)
    {
        const auto courierId = kind == WorldSceneNpcKindCpu::PriorityCourier ?
            SideQuestId::PriorityCourier : SideQuestId::TownCourier;
        if (!QuestCourierContactIsAvailable(courierId)) return std::nullopt;
        XMFLOAT3 position = QuestCourierContactWorldPosition(courierId);
        position.y = SceneVisualGroundY(position);
        const float phase = courierId == SideQuestId::PriorityCourier ? 6.17f : 4.83f;
        input.human = {position, kPi + std::sin(timeSeconds * 0.65f + phase) * 0.05f,
            {0.42f, 0.42f, 0.42f}, true, phase};
        input.marker.selectedKind = courierId == SideQuestId::PriorityCourier ? -1 : -2;
        input.marker.position = {position.x, position.y + 1.55f +
            std::sin(timeSeconds * 2.5f + phase) * 0.05f, position.z};
        input.marker.yaw = timeSeconds * 1.25f;
        input.marker.uniformScale = 0.24f;
    }
    else if (kind == WorldSceneNpcKindCpu::HarborDispatcher)
    {
        if (!HarborCourierDispatcherIsAvailable()) return std::nullopt;
        XMFLOAT3 position = HarborCourierDispatcherWorldPosition();
        position.y = SceneVisualGroundY(position);
        input.human = {position, 0.18f + std::sin(timeSeconds * 0.70f) * 0.04f,
            {0.43f, 0.43f, 0.43f}, true, 8.24f};
        const SideQuestRuntime& standard = g_game.questBoard.sideQuests[
            static_cast<std::size_t>(SideQuestId::TownCourier)];
        const SideQuestRuntime& priority = g_game.questBoard.sideQuests[
            static_cast<std::size_t>(SideQuestId::PriorityCourier)];
        const bool hasWork = standard.status == SideQuestStatus::Available ||
            priority.status == SideQuestStatus::Available;
        input.marker.selectedKind = hasWork ? -1 : -2;
        input.marker.position = {position.x, position.y + 1.58f +
            std::sin(timeSeconds * 2.4f) * 0.05f, position.z};
        input.marker.yaw = timeSeconds * 1.18f;
        input.marker.uniformScale = hasWork ? 0.30f : 0.22f;
    }
    else throw std::runtime_error("World scene NPC input kind is invalid.");
    return input;
}

void AddWorldSceneNpcDynamicObjects(WorldSceneNpcKindCpu kind, float timeSeconds)
{
    const auto input = MakeWorldSceneNpcInputsCpu(kind, timeSeconds);
    if (!input) return;
    const auto& human = input->human;
    AddCubeRigSceneHumanObjects(g_merchantCubeRigMeshes, human.groundPosition,
        human.yaw, human.scale, timeSeconds, human.attention, human.phase, input->moving);
    Object marker;
    marker.mesh = input->marker.selectedKind == -1 ? g_coinMarkerMesh : g_landingMarkerMesh;
    marker=PirateRender::MaterializeOriginalObjectCpu41(std::move(marker),
        PirateRender::CaptureWorldSceneHumanMarkerObjectCpu79o(input->marker));
    g_dynamicObjects.push_back(marker);
}

void AddQuestCourierContactDynamicObjects(float timeSeconds)
{
    // Retain the actual TownCourier then PriorityCourier insertion order.
    AddWorldSceneNpcDynamicObjects(WorldSceneNpcKindCpu::TownCourier, timeSeconds);
    AddWorldSceneNpcDynamicObjects(WorldSceneNpcKindCpu::PriorityCourier, timeSeconds);
}

void AddHarborCourierDispatcherDynamicObjects(float timeSeconds)
{
    AddWorldSceneNpcDynamicObjects(WorldSceneNpcKindCpu::HarborDispatcher, timeSeconds);
}

struct FirstPersonRangedPoseProfile
{
    float readyForward = 0.74f;
    float readyRight = 0.27f;
    float readyUp = -0.20f;
    float modelScale = 0.32f;
    float recoilStrength = 0.78f;
    float reloadBack = 0.18f;
    float reloadRight = 0.20f;
    float reloadDown = 0.18f;
};

FirstPersonRangedPoseProfile FirstPersonRangedPose(RangedWeaponFamily family)
{
    switch (family)
    {
    case RangedWeaponFamily::Musket:
        return {0.80f, 0.11f, -0.145f, 0.36f, 1.00f, 0.14f, 0.20f, 0.18f};
    case RangedWeaponFamily::Carbine:
        return {0.78f, 0.13f, -0.155f, 0.36f, 0.66f, 0.14f, 0.18f, 0.16f};
    case RangedWeaponFamily::DragonGun:
        return {0.79f, 0.11f, -0.15f, 0.38f, 1.18f, 0.15f, 0.20f, 0.19f};
    case RangedWeaponFamily::Bow:
        // The dedicated FPS bow is long and narrow like a real recurve. Keep
        // its grip just right of the reticle instead of pinning it to an edge.
        return {0.70f, 0.08f, -0.12f, 0.58f, 0.0f, 0.0f, 0.0f, 0.0f};
    case RangedWeaponFamily::Pistol:
    default:
        return {};
    }
}

float FirstPersonMeleeModelScale(WeaponFamily family, int itemIndex)
{
    // Imported meshes share axes and grip origins, but their authored lengths
    // are intentionally different. Family-wide scaling made the pike, axe and
    // long blades fill the whole view, so the viewmodel gets a per-item size.
    switch (itemIndex)
    {
    case 0: return 0.34f;  // stick
    case 1: return 0.38f;  // cutlass
    case 4: return 0.30f;  // boarding axe
    case 10: return 0.35f; // saber
    case 13: return 0.34f; // king's blade
    case 38: return 0.42f; // dagger
    case 39: return 1.00f; // boarding pike intentionally full-size in first person
    case 40: return 0.40f; // dueling dagger
    case 41: return 0.27f; // whaler harpoon
    default: break;
    }
    switch (family)
    {
    case WeaponFamily::Long: return 0.32f;
    case WeaponFamily::LightBlade: return 0.41f;
    case WeaponFamily::Heavy: return 0.36f;
    case WeaponFamily::Cutlass:
    default: return 0.37f;
    }
}

// A deliberately small, original first-person animation set for the block
// arms. Each clip is four authored poses instead of a skinned animation:
// ready -> anticipation -> contact -> follow-through -> ready. Keeping the
// weapon and both arms on the same sampled curve gives us readable FPP melee
// without importing a licensed rig or retargeting the block hands.
struct FirstPersonBlockPose
{
    float forward = 0.0f;
    float right = 0.0f;
    float up = 0.0f;
    float pitch = 0.0f;
    float yaw = 0.0f;
    float roll = 0.0f;
};

enum class FirstPersonBlockMotion
{
    Cut,
    Thrust,
    DownwardThrust,
    ReverseCut,
    ReverseThrust,
    ShaftSweep,
};

struct FirstPersonBlockClip
{
    float windupEnd = 0.34f;
    float contactEnd = 0.59f;
    float followEnd = 0.78f;
    FirstPersonBlockPose ready{};
    FirstPersonBlockPose windup{};
    FirstPersonBlockPose contact{};
    FirstPersonBlockPose follow{};
    bool twoHanded = false;
    FirstPersonBlockMotion motion = FirstPersonBlockMotion::Cut;
};

float FirstPersonPoseLerp(float a, float b, float t)
{
    return a + (b - a) * SmoothMeleeProgress(t);
}

FirstPersonBlockPose BlendFirstPersonBlockPose(
    const FirstPersonBlockPose& a,
    const FirstPersonBlockPose& b,
    float t)
{
    return {
        FirstPersonPoseLerp(a.forward, b.forward, t),
        FirstPersonPoseLerp(a.right, b.right, t),
        FirstPersonPoseLerp(a.up, b.up, t),
        FirstPersonPoseLerp(a.pitch, b.pitch, t),
        FirstPersonPoseLerp(a.yaw, b.yaw, t),
        FirstPersonPoseLerp(a.roll, b.roll, t)};
}

FirstPersonBlockPose SampleFirstPersonBlockClip(
    const FirstPersonBlockClip& clip,
    float progress)
{
    progress = Clamp01(progress);
    if (progress < clip.windupEnd)
    {
        return BlendFirstPersonBlockPose(
            clip.ready,
            clip.windup,
            progress / std::max(clip.windupEnd, 0.001f));
    }
    if (progress < clip.contactEnd)
    {
        return BlendFirstPersonBlockPose(
            clip.windup,
            clip.contact,
            (progress - clip.windupEnd) /
                std::max(clip.contactEnd - clip.windupEnd, 0.001f));
    }
    if (progress < clip.followEnd)
    {
        return BlendFirstPersonBlockPose(
            clip.contact,
            clip.follow,
            (progress - clip.contactEnd) /
                std::max(clip.followEnd - clip.contactEnd, 0.001f));
    }
    // Finish the visible recovery slightly before the gameplay action ends.
    // This trims the sluggish tail without changing damage, stamina or combo
    // timing, and leaves a short stable ready pose before the next input.
    constexpr float recoveryEnd = 0.92f;
    return BlendFirstPersonBlockPose(
        clip.follow,
        clip.ready,
        Clamp01((progress - clip.followEnd) /
            std::max(recoveryEnd - clip.followEnd, 0.001f)));
}

float FirstPersonMeleeProgressFromHumanoidAction(
    const HumanoidMeleeActionDefinition& definition,
    const FirstPersonBlockClip& clip,
    float actionProgress)
{
    // Camera-space poses may exaggerate distance and rotation, but their four
    // visible beats must cross at the same semantic moments as the authoritative
    // world action. In particular, contact is reached on gameplay Impact rather
    // than the historical hard-coded 0.62 progress.
    actionProgress = Clamp01(actionProgress);
    if (actionProgress <= definition.contactOpen)
    {
        return actionProgress / std::max(0.001f, definition.contactOpen) *
            clip.windupEnd;
    }
    if (actionProgress <= definition.gameplayImpact)
    {
        const float t = (actionProgress - definition.contactOpen) /
            std::max(0.001f, definition.gameplayImpact - definition.contactOpen);
        return clip.windupEnd + t * (clip.contactEnd - clip.windupEnd);
    }
    if (actionProgress <= definition.followThroughEnd)
    {
        const float t = (actionProgress - definition.gameplayImpact) /
            std::max(0.001f,
                definition.followThroughEnd - definition.gameplayImpact);
        return clip.contactEnd + t * (clip.followEnd - clip.contactEnd);
    }
    const float t = (actionProgress - definition.followThroughEnd) /
        std::max(0.001f, 1.0f - definition.followThroughEnd);
    return clip.followEnd + t * (1.0f - clip.followEnd);
}

FirstPersonBlockClip FirstPersonMeleeBlockClip(WeaponFamily family, int combo)
{
    const int variant = std::clamp(combo, 0, 3);
    switch (family)
    {
    case WeaponFamily::Heavy:
        if (variant == 1) // shoulder-led side cleave
            return {0.44f, 0.62f, 0.87f,
                {0.58f, 0.30f, -0.34f, -1.02f, 0.02f, -0.12f},
                {0.38f, -0.46f, -0.10f, -0.58f, -0.70f, -0.88f},
                {1.02f, 0.34f, -0.46f, -0.28f, 0.54f, 0.70f},
                {0.74f, 0.46f, -0.55f, -0.18f, 0.70f, 0.86f}, true};
        if (variant == 2) // rising hook with the axe or hammer head
            return {0.42f, 0.62f, 0.85f,
                {0.58f, 0.30f, -0.34f, -1.02f, 0.02f, -0.12f},
                {0.37f, -0.18f, -0.64f, 0.18f, -0.25f, -0.46f},
                {0.98f, 0.25f, 0.03f, -1.18f, 0.24f, 0.38f},
                {0.72f, 0.38f, 0.09f, -1.30f, 0.36f, 0.52f}, true};
        if (variant == 3) // committed diagonal finisher
            return {0.46f, 0.62f, 0.88f,
                {0.58f, 0.30f, -0.34f, -1.02f, 0.02f, -0.12f},
                {0.36f, 0.49f, 0.14f, -1.28f, 0.40f, 0.62f},
                {1.05f, -0.28f, -0.58f, 0.20f, -0.45f, -0.58f},
                {0.75f, -0.43f, -0.68f, 0.36f, -0.62f, -0.74f}, true};
        // Vertical breaker: long anticipation, sharp contact, heavy settle.
        return {0.44f, 0.62f, 0.86f,
            {0.58f, 0.30f, -0.34f, -1.02f, 0.02f, -0.12f},
            {0.37f, 0.28f, 0.18f, -1.48f, 0.08f, -0.22f},
            {1.04f, 0.00f, -0.64f, 0.38f, -0.06f, 0.20f},
            {0.75f, -0.16f, -0.72f, 0.50f, -0.14f, 0.30f}, true};
    case WeaponFamily::Long:
        if (variant == 1) // low-line thrust
            return {0.34f, 0.62f, 0.78f,
                {0.64f, 0.18f, -0.30f, -1.34f, 0.03f, -0.08f},
                {0.52f, 0.25f, -0.35f, -1.24f, 0.12f, -0.02f},
                {0.91f, 0.12f, -0.39f, -1.47f, -0.04f, -0.04f},
                {0.76f, 0.15f, -0.40f, -1.42f, -0.08f, -0.07f}, true,
                FirstPersonBlockMotion::Thrust};
        if (variant == 2) // shaft sweep
            return {0.39f, 0.62f, 0.82f,
                {0.64f, 0.18f, -0.30f, -1.34f, 0.03f, -0.08f},
                {0.54f, -0.21f, -0.25f, -1.02f, -0.56f, -0.62f},
                {0.83f, 0.23f, -0.33f, -1.00f, 0.48f, 0.58f},
                {0.70f, 0.31f, -0.37f, -1.08f, 0.62f, 0.72f}, true,
                FirstPersonBlockMotion::ShaftSweep};
        if (variant == 3) // braced power thrust
            return {0.46f, 0.62f, 0.86f,
                {0.64f, 0.18f, -0.30f, -1.34f, 0.03f, -0.08f},
                {0.49f, 0.28f, -0.22f, -1.18f, 0.18f, 0.06f},
                {0.96f, 0.08f, -0.28f, -1.51f, -0.08f, -0.06f},
                {0.78f, 0.12f, -0.34f, -1.46f, -0.12f, -0.10f}, true,
                FirstPersonBlockMotion::Thrust};
        // Quick high-line thrust.
        return {0.32f, 0.62f, 0.77f,
            {0.64f, 0.18f, -0.30f, -1.34f, 0.03f, -0.08f},
            {0.53f, 0.24f, -0.22f, -1.20f, 0.10f, -0.03f},
            {0.90f, 0.12f, -0.25f, -1.48f, -0.04f, -0.03f},
            {0.75f, 0.15f, -0.30f, -1.43f, -0.08f, -0.07f}, true,
            FirstPersonBlockMotion::Thrust};
    case WeaponFamily::LightBlade:
        if (variant == 1) // left-to-right return cut
            return {0.27f, 0.56f, 0.74f,
                {0.52f, 0.27f, -0.30f, 0.0f, 0.0f, 0.0f},
                {0.44f, -0.31f, -0.13f, 0.0f, 0.0f, 0.0f},
                {0.92f, 0.34f, -0.29f, 0.0f, 0.0f, 0.0f},
                {0.70f, 0.42f, -0.35f, 0.0f, 0.0f, 0.0f}, false,
                FirstPersonBlockMotion::Cut};
        if (variant >= 2) // third beat: raise the point, then stab down through the reticle
            return {0.34f, 0.59f, 0.77f,
                {0.52f, 0.27f, -0.30f, 0.0f, 0.0f, 0.0f},
                {0.40f, 0.08f, 0.20f, 0.0f, 0.0f, 0.0f},
                {0.98f, 0.02f, -0.13f, 0.0f, 0.0f, 0.0f},
                {0.72f, 0.03f, -0.40f, 0.0f, 0.0f, 0.0f}, false,
                FirstPersonBlockMotion::DownwardThrust};
        // First beat: right-to-left forehand cut.
        return {0.25f, 0.54f, 0.72f,
            {0.52f, 0.27f, -0.30f, 0.0f, 0.0f, 0.0f},
            {0.43f, 0.42f, -0.12f, 0.0f, 0.0f, 0.0f},
            {0.91f, -0.30f, -0.28f, 0.0f, 0.0f, 0.0f},
            {0.69f, -0.39f, -0.34f, 0.0f, 0.0f, 0.0f}, false,
            FirstPersonBlockMotion::Cut};
    case WeaponFamily::Cutlass:
    default:
        if (variant == 1) // left-to-right return cut
            return {0.31f, 0.57f, 0.75f,
                {0.52f, 0.22f, -0.31f, 0.0f, 0.0f, 0.0f},
                {0.45f, -0.38f, -0.17f, 0.0f, 0.0f, 0.0f},
                {0.98f, 0.31f, -0.38f, 0.0f, 0.0f, 0.0f},
                {0.73f, 0.40f, -0.43f, 0.0f, 0.0f, 0.0f}, false};
        if (variant == 2) // third beat only: committed two-handed overhead chop
            return {0.38f, 0.59f, 0.77f,
                {0.50f, 0.22f, -0.31f, 0.0f, 0.0f, 0.0f},
                {0.33f, 0.06f, 0.27f, 0.0f, 0.0f, 0.0f},
                {1.08f, 0.00f, -0.61f, 0.0f, 0.0f, 0.0f},
                {0.72f, 0.05f, -0.69f, 0.0f, 0.0f, 0.0f}, true};
        if (variant == 3) // strongest overhead finisher; keep special chains coherent
            return {0.41f, 0.60f, 0.78f,
                {0.50f, 0.22f, -0.31f, 0.0f, 0.0f, 0.0f},
                {0.30f, 0.00f, 0.31f, 0.0f, 0.0f, 0.0f},
                {1.12f, 0.00f, -0.66f, 0.0f, 0.0f, 0.0f},
                {0.73f, 0.04f, -0.72f, 0.0f, 0.0f, 0.0f}, true};
        // First beat: right-to-left forehand cut.
        return {0.30f, 0.56f, 0.74f,
            {0.52f, 0.22f, -0.31f, 0.0f, 0.0f, 0.0f},
            {0.44f, 0.43f, -0.13f, 0.0f, 0.0f, 0.0f},
            {0.97f, -0.32f, -0.39f, 0.0f, 0.0f, 0.0f},
            {0.72f, -0.42f, -0.44f, 0.0f, 0.0f, 0.0f}, false};
    }
}

FirstPersonBlockPose FirstPersonMeleeGuardPose(WeaponFamily family)
{
    switch (family)
    {
    case WeaponFamily::Heavy:
        return {0.43f, 0.04f, -0.03f, -1.30f, -0.12f, -0.28f};
    case WeaponFamily::Long:
        return {0.50f, 0.00f, -0.06f, -0.92f, 0.18f, -0.86f};
    case WeaponFamily::LightBlade:
        return {0.48f, 0.10f, -0.08f, -1.18f, 0.12f, -0.46f};
    case WeaponFamily::Cutlass:
    default:
        return {0.46f, 0.08f, -0.08f, -1.42f, 0.05f, -0.58f};
    }
}

struct FirstPersonMeleeAxes
{
    // Camera-space directions. The imported melee meshes extend from grip to
    // tip on local +Y and the sharpened edge of cutlass/axe meshes is local -X.
    XMFLOAT3 tip{0.0f, 1.0f, 0.0f};
    XMFLOAT3 sharp{-1.0f, 0.0f, 0.0f};
};

XMFLOAT3 NormalizeFirstPersonAxis(const XMFLOAT3& value, const XMFLOAT3& fallback)
{
    const float lengthSquared = value.x * value.x + value.y * value.y + value.z * value.z;
    if (lengthSquared < 0.000001f)
    {
        return fallback;
    }
    const float inverseLength = 1.0f / std::sqrt(lengthSquared);
    return {value.x * inverseLength, value.y * inverseLength, value.z * inverseLength};
}

XMFLOAT3 BlendFirstPersonAxis(const XMFLOAT3& a, const XMFLOAT3& b, float t)
{
    t = SmoothMeleeProgress(Clamp01(t));
    return NormalizeFirstPersonAxis(
        {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t},
        a);
}

FirstPersonMeleeAxes FirstPersonMeleeReadyAxes(WeaponFamily family)
{
    switch (family)
    {
    case WeaponFamily::Heavy:
        return {{-0.10f, 0.84f, 0.54f}, {-0.92f, -0.18f, 0.34f}};
    case WeaponFamily::Long:
        return {{-0.08f, 0.17f, 0.98f}, {-0.96f, 0.24f, 0.08f}};
    case WeaponFamily::LightBlade:
        // Point-forward dagger stance. Keeping the blade plane nearly level
        // removes the old rolled-wrist silhouette without needing a wrist rig.
        return {{0.04f, 0.55f, 0.83f}, {-0.99f, 0.0f, 0.08f}};
    case WeaponFamily::Cutlass:
    default:
        // Stable right-side hero pose: point visible above the reticle while
        // the broad face of the blade remains readable to the camera.
        return {{-0.12f, 0.94f, 0.32f}, {-0.90f, -0.20f, 0.38f}};
    }
}

FirstPersonMeleeAxes FirstPersonMeleeActionAxes(
    const FirstPersonBlockClip& clip,
    WeaponFamily family,
    float progress)
{
    const FirstPersonMeleeAxes ready = FirstPersonMeleeReadyAxes(family);
    const float deltaForward = clip.contact.forward - clip.windup.forward;
    const float deltaRight = clip.contact.right - clip.windup.right;
    const float deltaUp = clip.contact.up - clip.windup.up;
    const XMFLOAT3 handTravel = NormalizeFirstPersonAxis(
        {deltaRight, deltaUp, deltaForward},
        {0.0f, -0.35f, 0.94f});
    const bool downwardThrust = clip.motion == FirstPersonBlockMotion::DownwardThrust;
    const bool thrust = clip.motion == FirstPersonBlockMotion::Thrust ||
        clip.motion == FirstPersonBlockMotion::ReverseThrust;

    FirstPersonMeleeAxes windup = ready;
    FirstPersonMeleeAxes contact = ready;
    FirstPersonMeleeAxes follow = ready;
    if (downwardThrust)
    {
        windup.tip = NormalizeFirstPersonAxis({0.0f, -0.91f, 0.42f}, ready.tip);
        contact.tip = NormalizeFirstPersonAxis({0.0f, -0.38f, 0.93f}, ready.tip);
        follow.tip = NormalizeFirstPersonAxis({0.0f, -0.60f, 0.80f}, ready.tip);
        windup.sharp = contact.sharp = follow.sharp = {-1.0f, 0.0f, 0.0f};
    }
    else if (thrust)
    {
        const float reverse = clip.motion == FirstPersonBlockMotion::ReverseThrust ? -1.0f : 1.0f;
        windup.tip = NormalizeFirstPersonAxis({0.10f * reverse, 0.18f * reverse, 0.98f}, ready.tip);
        contact.tip = NormalizeFirstPersonAxis({0.0f, 0.0f, 1.0f}, ready.tip);
        follow.tip = NormalizeFirstPersonAxis({-0.05f * reverse, -0.04f * reverse, 1.0f}, ready.tip);
        windup.sharp = contact.sharp = follow.sharp = {-1.0f, 0.0f, 0.0f};
    }
    else if (family == WeaponFamily::Cutlass && clip.twoHanded)
    {
        // Only the cutlass finisher is a committed two-handed overhead chop:
        // lift behind the head, drive through the reticle, finish low.
        windup.tip = NormalizeFirstPersonAxis({0.0f, 0.87f, -0.50f}, ready.tip);
        contact.tip = NormalizeFirstPersonAxis({0.0f, -0.16f, 0.99f}, ready.tip);
        follow.tip = NormalizeFirstPersonAxis({0.0f, -0.72f, 0.69f}, ready.tip);
        windup.sharp = contact.sharp = follow.sharp = handTravel;
    }
    else
    {
        // The edge follows the authored grip travel. Since the actual sharpened
        // side is local -X, `sharp` is used directly and local +X is built as
        // its negative below. This makes a cutlass and an axe lead with their
        // edge instead of their spine for every combo direction.
        const float side = deltaRight < 0.0f ? -1.0f : 1.0f;
        const float reverse = clip.motion == FirstPersonBlockMotion::ReverseCut ? -1.0f : 1.0f;
        windup.tip = NormalizeFirstPersonAxis({0.46f * side, 0.86f * reverse, 0.20f}, ready.tip);
        contact.tip = NormalizeFirstPersonAxis({-0.38f * side, 0.83f * reverse, 0.41f}, ready.tip);
        follow.tip = NormalizeFirstPersonAxis({-0.52f * side, 0.70f * reverse, 0.49f}, ready.tip);
        windup.sharp = contact.sharp = follow.sharp = handTravel;
    }

    auto blendAxes = [](const FirstPersonMeleeAxes& a, const FirstPersonMeleeAxes& b, float t)
    {
        return FirstPersonMeleeAxes{
            BlendFirstPersonAxis(a.tip, b.tip, t),
            BlendFirstPersonAxis(a.sharp, b.sharp, t)};
    };
    progress = Clamp01(progress);
    if (progress < clip.windupEnd)
    {
        return blendAxes(ready, windup, progress / std::max(clip.windupEnd, 0.001f));
    }
    if (progress < clip.contactEnd)
    {
        return blendAxes(windup, contact,
            (progress - clip.windupEnd) / std::max(clip.contactEnd - clip.windupEnd, 0.001f));
    }
    if (progress < clip.followEnd)
    {
        return blendAxes(contact, follow,
            (progress - clip.contactEnd) / std::max(clip.followEnd - clip.contactEnd, 0.001f));
    }
    constexpr float recoveryEnd = 0.92f;
    return blendAxes(follow, ready,
        Clamp01((progress - clip.followEnd) /
            std::max(recoveryEnd - clip.followEnd, 0.001f)));
}

#include "rendering/scene/pirate_first_person_viewmodel_sinks.h"
#include "rendering/scene/pirate_first_person_viewmodel_original_source.h"

void AddFirstPersonWeapon()
{
    if (PirateControlledCreature::OwnsPlayer()) return;
    if (PlayerCannonActive()) return;
    FirstPersonViewmodelDx11Sink sink;
    AddFirstPersonWeapon(sink);
}

std::optional<WorldSceneNoticeBoardInputsCpu> MakeWorldSceneNoticeBoardInputsCpu(float)
{
    // Only the freestanding plaza prop is retired. Tavern originals remain.
    return std::nullopt;
}

#include "rendering/scene/pirate_hit_effect_original_source.h"

uint32_t ExplosionVisualHash(uint32_t seed, int index, uint32_t channel)
{
    uint32_t value = seed ^ (static_cast<uint32_t>(index + 1) * 0x9E3779B9u) ^ (channel * 0x85EBCA6Bu);
    value ^= value >> 16;
    value *= 0x7FEB352Du;
    value ^= value >> 15;
    value *= 0x846CA68Bu;
    value ^= value >> 16;
    return value;
}

float ExplosionVisualRandom(const ExplosionEffect& explosion, int index, uint32_t channel)
{
    return static_cast<float>(ExplosionVisualHash(explosion.seed, index, channel) & 0x00FFFFFFu) / 16777216.0f;
}

void AlignExplosionObjectToSurface(Object& object, const XMFLOAT3& sourceNormal)
{
    const XMVECTOR normalVector = XMVector3Normalize(XMLoadFloat3(&sourceNormal));
    XMFLOAT3 normal{};
    XMStoreFloat3(&normal, normalVector);
    if (normal.y > 0.985f) return;
    const XMVECTOR reference = std::abs(normal.y) < 0.92f
        ? XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f)
        : XMVectorSet(1.0f, 0.0f, 0.0f, 0.0f);
    const XMVECTOR tangent = XMVector3Normalize(XMVector3Cross(reference, normalVector));
    const XMVECTOR bitangent = XMVector3Normalize(XMVector3Cross(normalVector, tangent));
    const XMMATRIX surfaceBasis(
        tangent,
        normalVector,
        bitangent,
        XMVectorSet(0.0f, 0.0f, 0.0f, 1.0f));
    const XMMATRIX world =
        XMMatrixScaling(object.scale.x, object.scale.y, object.scale.z) *
        XMMatrixRotationY(object.rotation.y) *
        surfaceBasis *
        XMMatrixTranslation(object.position.x, object.position.y, object.position.z);
    SetObjectWorldOverride(object, world);
}

void FaceExplosionObjectToCameraCpu(Object& object, const XMFLOAT3& gameplayEye, float roll)
{
    const XMFLOAT3 facing = Normalize3D(Sub3D(gameplayEye, object.position), {0.0f, 0.0f, 1.0f});
    const XMVECTOR forward = XMLoadFloat3(&facing);
    const XMVECTOR reference = std::abs(facing.y) > 0.98f ? XMVectorSet(1, 0, 0, 0) : XMVectorSet(0, 1, 0, 0);
    const XMVECTOR right = XMVector3Normalize(XMVector3Cross(reference, forward));
    const XMMATRIX basis(right, XMVector3Cross(forward, right), forward, XMVectorSet(0, 0, 0, 1));
    SetObjectWorldOverride(object, XMMatrixScaling(object.scale.x, object.scale.y, object.scale.z) *
        XMMatrixRotationZ(roll) * basis * XMMatrixTranslation(object.position.x, object.position.y, object.position.z));
}

void FaceExplosionObjectToCamera(Object& object, float roll)
{
    const auto eye=PirateControlledCreature::OwnsPlayer()?ResolveGameplayRenderEyePosition():g_game.camera.position;
    FaceExplosionObjectToCameraCpu(object,eye,roll);
}

#include "rendering/effects/pirate_explosion_render.h"

template<class Append,class Water>
void EmitOriginalExplosionEffectObjectsCpu(const ExplosionEffect& explosion,float timeSeconds,
    const Append& append,const Water& waterAppend)
{
    using Kind=PirateRender::ExplosionMeshKindCpu;
    using Stage=PirateRender::ExplosionMeshStageCpu;
    const bool highExplosive = explosion.style == ExplosionStyle::HighExplosive;
    const bool incendiary = explosion.style == ExplosionStyle::Incendiary;
    const bool electrical = explosion.style == ExplosionStyle::Electrical;
    const bool blackPowder = explosion.style == ExplosionStyle::BlackPowder;
    const bool rockImpact = explosion.style == ExplosionStyle::RockImpact;
    const bool rockBurst = blackPowder || rockImpact;
    const bool water = explosion.surface == ExplosionSurfaceKind::Water;

    if (explosion.residueRadius>0.0f && explosion.age>0.12f)
    {
        Object residue;
        residue.mesh=explosion.surface==ExplosionSurfaceKind::Mud ? g_explosionMudTraceMesh :
            (explosion.surface==ExplosionSurfaceKind::Grass ? g_explosionGrassTraceMesh : g_explosionStoneTraceMesh);
        residue.position=explosion.residuePosition;
        residue.rotation={0,explosion.yaw+static_cast<float>(explosion.seed%4096u)*0.001534f,0};
        const float reveal=SmoothStep01(Clamp01((explosion.age-0.12f)/0.35f));
        const float lifeFade=1.0f-SmoothStep01(Clamp01((explosion.age-explosion.duration*0.42f)/
            std::max(explosion.duration*0.58f,0.001f)));
        const bool dustOnly=explosion.style==ExplosionStyle::GroundImpact || explosion.style==ExplosionStyle::RockImpact;
        residue.scale={explosion.residueRadius,1,explosion.residueRadius};
        residue.effectOpacity=reveal*lifeFade*(dustOnly ? 0.50f : 0.85f);
        // Always transparent and depth-read-only, including the first frame.
        residue.alphaBlended=true;
        residue.explosionTransparent=true;
        AlignExplosionObjectToSurface(residue,explosion.residueNormal);
        append(residue,explosion.surface==ExplosionSurfaceKind::Mud ? Kind::MudTrace :
            (explosion.surface==ExplosionSurfaceKind::Grass ? Kind::GrassTrace : Kind::StoneTrace),Stage::Residue);
    }

    if (water) waterAppend(explosion, timeSeconds);
    if (water && !explosion.EmitsBlastLight()) return;
    const ExplosionTiming timing = ExplosionTimingFor(explosion.style);
    const float flashWindow = timing.flash;
    const float flashLife = Clamp01(explosion.age / std::max(flashWindow, 0.001f));
    const float flashFade = electrical ? ExplosionDischargePulse(explosion.age) : 1.0f - SmoothMeleeProgress(flashLife);
    if (flashFade > 0.01f)
    {
        Object flash;
        flash.mesh = g_explosionFlashMesh;
        const float normalOffset = rockBurst ? 0.52f : 0.20f;
        flash.position = {
            explosion.position.x + explosion.surfaceNormal.x * normalOffset,
            explosion.position.y + explosion.surfaceNormal.y * normalOffset,
            explosion.position.z + explosion.surfaceNormal.z * normalOffset};
        flash.effectSeed = electrical ? -1.0f : 0.0f;
        const float flashScale = electrical ? 1.18f : (highExplosive ? 1.08f : (incendiary ? 0.88f : 1.0f));
        const float size = explosion.radius * (0.34f + flashLife * 0.72f) * flashFade * flashScale;
        flash.scale = {size, size, size};
        FaceExplosionObjectToCamera(flash, 0.0f);
        flash.effectOpacity = flashFade;
        flash.additiveBlended = true;
        flash.renderAfterWeather = true;
        append(flash,Kind::Flash,Stage::Flash);
    }

    // The volume lobes and simulated particles own fire, smoke, sparks and
    // debris. Only the pressure shell remains a time-parametrized mesh.
    const float shockT = (explosion.age - timing.shockDelay) / timing.shockDuration;
    // Water has its own signed wave/foam and spray. A complete generic
    // pressure-ring decal made every water burst look like a perfect target.
    if (!water && shockT >= 0.0f && shockT < 1.0f)
    {
        Object ring;
        ring.mesh = electrical ? g_explosionElectricRingMesh : g_trollShockwaveMesh;
        ring.position = Add3D(explosion.position, Scale3D(explosion.surfaceNormal, 0.035f));
        ring.rotation = {0.0f, explosion.yaw, 0.0f};
        const float radius = explosion.radius * ExplosionShockExpansion(shockT, explosion.pressure);
        ring.scale = {radius, 1.0f, radius};
        ring.effectOpacity = (1.0f - SmoothStep01(shockT)) * (electrical ? 0.80f : 0.32f);
        ring.explosionTransparent = true;
        ring.alphaBlended = true;
        AlignExplosionObjectToSurface(ring, explosion.surfaceNormal);
        append(ring,electrical ? Kind::ElectricRing : Kind::Shockwave,Stage::Pressure);
    }
}

void AddExplosionEffectObjects(const ExplosionEffect& explosion,float timeSeconds)
{
    EmitOriginalExplosionEffectObjectsCpu(explosion,timeSeconds,
        [](const Object& object,auto,auto){g_dynamicObjects.push_back(PirateRender::MaterializeOriginalObjectCpu41(
            object,PirateRender::CaptureOriginalObjectMaterializationCpu41(object)));},
        [](const ExplosionEffect& source,float time){AddWaterExplosionObjects(source,time);});
}

#include "rendering/effects/pirate_explosion_air_splash_render.h"

template<class Append,class Visit>
void EmitOriginalExplosionParticleObjectsCpu(float timeSeconds,const XMFLOAT3& gameplayEye,
    PirateRender::ExplosionParticleSelectionCpu selection,Append&& append,Visit&& visit)
{
    (void)timeSeconds;
    using Kind=PirateRender::ExplosionWaterMeshCpu;
    using MeshKind=PirateRender::ExplosionMeshKindCpu;
    using Selection=PirateRender::ExplosionParticleSelectionCpu;
    size_t ordinal=0;
    for (const ExplosionParticle& particle : g_game.explosionParticles)
    {
        const size_t sourceOrdinal=ordinal++;
        visit(sourceOrdinal,particle);
        const bool waterParticle=particle.kind==ExplosionParticleKind::WaterDrop || particle.kind==ExplosionParticleKind::WaterMist ||
            particle.kind==ExplosionParticleKind::WaterBubble;
        if((selection==Selection::WaterOnly && !waterParticle) || (selection==Selection::MeshOnly && waterParticle))continue;
        if (particle.age < 0.0f) continue;
        const float lifeT = Clamp01(particle.age / std::max(particle.lifetime, 0.001f));
        const float fade = 1.0f - SmoothStep01(Clamp01((lifeT - 0.52f) / 0.48f));
        const bool cannonSmoke = particle.cannonSmoke.phase != PirateCannonSmoke::Phase::None;
        const auto cannonAppearance = cannonSmoke
            ? PirateCannonSmoke::Evaluate(particle.cannonSmoke, particle.age, particle.lifetime, particle.size)
            : PirateCannonSmoke::Appearance{};
        const bool airSplash = particle.airSplash.kind != ExplosionAirSplash::Class::None;
        const bool releasedSegment = particle.kind == ExplosionParticleKind::WaterDrop && particle.waterReleaseLength > 0.0f;
        const auto airAppearance = airSplash ? ExplosionAirSplashRender::Evaluate(particle.airSplash,
            particle.age, particle.lifetime, particle.size, particle.velocity, particle.seed, releasedSegment)
            : ExplosionAirSplashRender::Appearance{};
        // The age-zero jet is already visible; its short dense phase must not
        // acquire the generic explosion smoke's slow fade-in or extra fade.
        if ((cannonSmoke ? cannonAppearance.opacity : airSplash ? airAppearance.opacity : fade) <= 0.002f) continue;
        Object object;
        Kind selectedKind=Kind::Count;
        MeshKind selectedMeshKind=MeshKind::Count;
        object.position = particle.position;
        object.effectOpacity = fade;
        object.effectAge = particle.age;
        object.effectSeed = particle.seed;
        object.rotation = {particle.rotation * 0.73f, particle.rotation, particle.rotation * 1.17f};
        if (particle.kind == ExplosionParticleKind::Debris)
        {
            switch (particle.surface)
            {
            case ExplosionSurfaceKind::Mud: object.mesh = g_explosionMudDebrisMesh; selectedMeshKind=MeshKind::MudDebris; break;
            case ExplosionSurfaceKind::Grass: object.mesh = g_explosionGrassDebrisMesh; selectedMeshKind=MeshKind::GrassDebris; break;
            case ExplosionSurfaceKind::Wood: object.mesh = g_explosionWoodDebrisMesh; selectedMeshKind=MeshKind::WoodDebris; break;
            case ExplosionSurfaceKind::Metal: object.mesh = g_explosionMetalDebrisMesh; selectedMeshKind=MeshKind::MetalDebris; break;
            default: object.mesh = g_explosionStoneDebrisMesh; selectedMeshKind=MeshKind::StoneDebris; break;
            }
            object.scale = Scale3D(particle.shape, particle.size);
            // Keep real chunk size throughout flight and settling, then dissolve.
            object.effectOpacity = 1.0f - SmoothStep01(Clamp01((lifeT - 0.82f) / 0.18f));
            object.alphaBlended = lifeT > 0.82f;
            object.explosionTransparent = object.alphaBlended;
        }
        else if (airSplash && !releasedSegment)
        {
            selectedKind = Kind::AirSplash;
            object.mesh = g_explosionSmokeOuterMesh;
            SetObjectWorldOverride(object, ExplosionAirSplashRender::World(particle.airSplash,
                particle.position, particle.velocity, gameplayEye, airAppearance, particle.age, particle.seed));
            object.softWaterParticle = true;
            object.softParticleAge = lifeT;
            object.softParticleKind = ExplosionAirSplash::kAppearanceTag +
                static_cast<float>(ExplosionAirSplash::MaterialClass(particle.airSplash) * 8 +
                    static_cast<int>(particle.seed) % 8);
            object.softParticleStrength = particle.airSplash.kind == ExplosionAirSplash::Class::Mist ? 0.88f : 1.12f;
            object.softParticleLayer = particle.airSplash.aeration;
            object.softParticleLodFade = airAppearance.opacity;
        }
        else if (particle.kind == ExplosionParticleKind::WaterDrop)
        {
            const bool jet = particle.shape.y > 1.5f;
            selectedKind=jet ? Kind::ImpactStream : Kind::Droplet;
            object.mesh = jet ? g_shipImpactStreamMesh : g_shipSprayDropletMesh;
            const float speed = Length3D(particle.velocity);
            XMFLOAT3 direction = Normalize3D(particle.velocity, {0.0f, 1.0f, 0.0f});
            // Main water-body releases retain their original closed geometry.
            if (releasedSegment)
            {
                const float turn = SmoothStep01(Clamp01(particle.age / 0.16f));
                direction = Normalize3D(Add3D(Scale3D(particle.waterReleaseDirection, 1.0f - turn),
                    Scale3D(direction, turn)), direction);
            }
            const XMVECTOR along = XMLoadFloat3(&direction);
            const XMVECTOR reference = releasedSegment ?
                XMVectorSet(std::cos(particle.rotation), 0, -std::sin(particle.rotation), 0) : jet ?
                (std::abs(direction.y) < 0.95f ? XMVectorSet(0, 1, 0, 0) : XMVectorSet(1, 0, 0, 0)) :
                XMLoadFloat3(&gameplayEye) - XMLoadFloat3(&particle.position);
            XMVECTOR right = XMVector3Cross(along, reference);
            if (XMVectorGetX(XMVector3LengthSq(right)) < 0.00001f)
                right = XMVector3Cross(along, std::abs(direction.y) < 0.95f ? XMVectorSet(0, 1, 0, 0) : XMVectorSet(1, 0, 0, 0));
            right = XMVector3Normalize(right);
            const XMMATRIX basis(right, along, XMVector3Cross(right, along), XMVectorSet(0, 0, 0, 1));
            const float initialStretch = particle.shape.y * (1.4f + std::min(speed, 14.0f) * 0.18f);
            // A detached water ligament contracts into a bead; keeping its
            // launch aspect for the whole flight produces rigid flying rods.
            const float stretch = jet ? 1.0f + (initialStretch - 1.0f) *
                (1.0f - SmoothStep01(Clamp01(particle.age / 0.22f))) : initialStretch;
            const float fragmentLength = releasedSegment
                ? particle.waterReleaseLength + (particle.size - particle.waterReleaseLength) *
                    SmoothStep01(Clamp01(particle.age / 0.22f)) : particle.size * stretch;
            // The simulation point is the outgoing tip, not the root of a
            // newly extruded rod. At release this is the former last segment.
            const XMFLOAT3 drawRoot = releasedSegment
                ? Sub3D(particle.position, Scale3D(direction, fragmentLength)) : particle.position;
            SetObjectWorldOverride(object, XMMatrixScaling(particle.size, fragmentLength, particle.size) *
                basis * XMMatrixTranslation(drawRoot.x, drawRoot.y, drawRoot.z));
            object.waterSpray = true;
            object.softWaterParticle = true;
            object.softParticleAge = std::min(lifeT, 0.75f);
            object.softParticleKind = ExplosionWhitewater::kAppearanceTag + static_cast<float>(static_cast<int>(ShipSprayKind::Droplet) +
                (static_cast<int>(particle.seed) % 8) * 4);
            object.softParticleStrength = particle.waterAeration > 0.0f ? particle.waterAeration : 1.05f;
            // The detached tip is already opaque water when it leaves the
            // sheet; another birth fade would open a gap at that handoff.
            object.softParticleLodFade = airSplash ? airAppearance.opacity :
                fade * (jet ? 1.0f : SmoothStep01(particle.age / 0.045f));
        }
        else if (particle.kind == ExplosionParticleKind::WaterBubble)
        {
            const float water = ShipPhysicsWaveHeightAt(particle.position.x, particle.position.z, g_game.timeSeconds);
            const auto appearance = ExplosionWaterBubbles::Evaluate(particle.waterBubble, particle.age,
                particle.lifetime, particle.size, water - particle.position.y);
            if (appearance.opacity <= 0.002f || appearance.depth <= 0.0f) continue;
            selectedKind = Kind::Bubble;
            object.mesh = g_explosionSmokeOuterMesh;
            object.scale = {appearance.radius, appearance.radius * appearance.verticalStretch, appearance.radius};
            FaceExplosionObjectToCameraCpu(object, gameplayEye, particle.rotation);
            object.softWaterParticle = true;
            object.softParticleAge = lifeT;
            object.softParticleKind = 256.0f + static_cast<float>(static_cast<int>(particle.seed) % 8);
            object.softParticleStrength = appearance.depth;
            object.softParticleLayer = 1.0f;
            object.softParticleLodFade = appearance.opacity;
        }
        else if (particle.kind == ExplosionParticleKind::WaterMist)
        {
            // Water atlas + soft depth contact instead of a tinted smoke card.
            selectedKind=Kind::Mist;
            object.mesh = g_shipSprayMistMesh;
            const float grow = 0.75f + 1.6f * (1.0f - std::exp(-particle.age * 0.75f));
            object.scale = Scale3D(particle.shape, particle.size * grow);
            FaceExplosionObjectToCameraCpu(object, gameplayEye, particle.rotation);
            object.softWaterParticle = true;
            object.softParticleAge = lifeT;
            object.softParticleKind = static_cast<float>(static_cast<int>(ShipSprayKind::Mist) +
                (static_cast<int>(particle.seed) % 8) * 4);
            object.softParticleStrength = 0.85f;
            object.softParticleLayer = 1.0f;
            object.softParticleLodFade = fade * SmoothStep01(particle.age / 0.18f) * 0.72f;
        }
        else if (particle.kind == ExplosionParticleKind::Ember)
        {
            object.mesh = g_explosionSparkTrailMesh;
            selectedMeshKind=MeshKind::SparkTrail;
            const float speed = Length3D(particle.velocity);
            const XMFLOAT3 traveled = Sub3D(particle.position, particle.previousPosition);
            const XMFLOAT3 heading = Normalize3D(traveled, Normalize3D(particle.velocity, {0.0f, 1.0f, 0.0f}));
            const XMVECTOR direction = XMLoadFloat3(&heading);
            const XMFLOAT3 toCamera = Normalize3D(Sub3D(gameplayEye, particle.position), {0.0f, 0.0f, 1.0f});
            XMVECTOR side = XMVector3Cross(direction, XMLoadFloat3(&toCamera));
            if (XMVectorGetX(XMVector3LengthSq(side)) < 0.0001f)
                side = XMVector3Cross(direction, std::abs(particle.velocity.y) < speed * 0.9f ? XMVectorSet(0, 1, 0, 0) : XMVectorSet(1, 0, 0, 0));
            side = XMVector3Normalize(side);
            const float length = std::clamp(speed * 0.032f, particle.size * 2.0f, 0.85f);
            const XMMATRIX basis(direction, side, XMVector3Cross(direction, side), XMVectorSet(0, 0, 0, 1));
            SetObjectWorldOverride(object, XMMatrixScaling(length, particle.size * 2.0f, 1.0f) * basis *
                XMMatrixTranslation(particle.position.x, particle.position.y, particle.position.z));
            object.effectSeed = particle.style == ExplosionStyle::Electrical ? -1.0f : particle.seed;
            object.additiveBlended = true;
            object.renderAfterWeather = true;
        }
        else if (cannonSmoke)
        {
            const bool outer = particle.kind == ExplosionParticleKind::SmokeOuter;
            object.mesh = outer ? g_explosionSmokeOuterMesh : g_explosionSmokeCoreMesh;
            selectedMeshKind = outer ? MeshKind::SmokeOuter : MeshKind::SmokeCore;
            auto plume = cannonAppearance;
            if (Tidebreak::Playable()){
                // A spray-soaked wake disperses around the initial flash.
                // Preserve the volume shader, lighting and particle budget.
                const float spread = SmoothStep01(Clamp01(particle.age * 2.6f));
                plume.radius *= 1.f + .32f * spread;
                plume.opacity *= (Tidebreak::storm ? .57f : .77f) * (1.f - .36f * spread);
            }
            object.effectOpacity = plume.opacity;
            SetObjectWorldOverride(object, PirateCannonSmoke::BillboardWorld(particle.cannonSmoke,
                particle.position, gameplayEye, plume, particle.age));
            object.stylizedEffectKind = PirateCannonSmoke::kMaterialKind;
            object.explosionTransparent = true;
            object.alphaBlended = true;
        }
        else
        {
            const bool dust = particle.kind == ExplosionParticleKind::Dust;
            const bool impactDust = particle.style == ExplosionStyle::GroundImpact || particle.style == ExplosionStyle::RockImpact;
            object.mesh = dust || impactDust ? g_explosionDustMesh :
                (particle.kind == ExplosionParticleKind::SmokeOuter ? g_explosionSmokeOuterMesh : g_explosionSmokeCoreMesh);
            selectedMeshKind=dust || impactDust ? MeshKind::Dust :
                (particle.kind==ExplosionParticleKind::SmokeOuter ? MeshKind::SmokeOuter : MeshKind::SmokeCore);
            const float grow = 0.65f + (dust ? 1.8f : 2.1f) * (1.0f - std::exp(-particle.age * 0.55f));
            object.scale = Scale3D(particle.shape, particle.size * grow);
            object.effectOpacity *= SmoothStep01(Clamp01(particle.age / (dust ? 0.12f : 0.28f)));
            if (particle.kind == ExplosionParticleKind::SmokeOuter) object.effectOpacity *= 0.62f;
            // One camera-facing density patch per lobe, no intersecting cards.
            FaceExplosionObjectToCameraCpu(object, gameplayEye, dust ? particle.rotation * 0.1f : particle.rotation);
            object.stylizedEffectKind = 2.0f;
            object.explosionTransparent = true;
            object.alphaBlended = true;
        }
        append(object,selectedKind,sourceOrdinal,selectedMeshKind);
    }
}

void AddExplosionParticleObjects(float timeSeconds)
{
    AddExplosionDischargeObjects();
    const auto eye=PirateControlledCreature::OwnsPlayer()?ResolveGameplayRenderEyePosition():g_game.camera.position;
    EmitOriginalExplosionParticleObjectsCpu(timeSeconds,eye,PirateRender::ExplosionParticleSelectionCpu::All,
        [](const Object& object,auto,size_t,auto){g_dynamicObjects.push_back(PirateRender::MaterializeOriginalObjectCpu41(
            object,PirateRender::CaptureOriginalObjectMaterializationCpu41(object)));},
        [](size_t,const ExplosionParticle&){});
}

template<class Append,class Visit>
void EmitOriginalTrollRockProjectileObjectsCpu(float timeSeconds,const Append& append,const Visit& visit)
{
    size_t ordinal=0;
    for (const TrollRockProjectile& rockData : g_game.trollRocks)
    {
        const size_t sourceOrdinal=ordinal++;visit(sourceOrdinal,rockData);
        Object rock;
        rock.mesh = g_explosionStoneDebrisMesh;
        rock.position = rockData.position;
        rock.rotation = {timeSeconds * 4.8f, rockData.yaw + timeSeconds * 3.2f, timeSeconds * 4.1f};
        rock.scale = {0.92f, 0.78f, 0.92f};
        append(rock,PirateRender::CombatProjectileMeshCpu::Stone,0u,sourceOrdinal,0u);

        const float speedT = Clamp01(rockData.age / std::max(rockData.duration, 0.001f));
        for (int i = 1; i <= 3; ++i)
        {
            const float previousT = Clamp01(speedT - static_cast<float>(i) * 0.035f);
            const float travel = previousT * previousT * (3.0f - 2.0f * previousT);
            Object trail;
            trail.mesh = g_trollSweepTrailMesh;
            trail.position = {
                rockData.start.x + (rockData.target.x - rockData.start.x) * travel,
                rockData.start.y + (rockData.target.y - rockData.start.y) * travel,
                rockData.start.z + (rockData.target.z - rockData.start.z) * travel};
            trail.position.y += std::sin(previousT * kPi) * (2.4f + Length2D(rockData.start, rockData.target) * 0.12f);
            trail.rotation = {0.0f, CharacterRenderYaw(rockData.yaw), 0.0f};
            const float fade = 0.58f - static_cast<float>(i) * 0.12f;
            trail.scale = {0.42f + fade, 0.48f, 0.42f + fade};
            trail.alphaBlended = true;
            append(trail,PirateRender::CombatProjectileMeshCpu::TrollTrail,0u,sourceOrdinal,static_cast<size_t>(i));
        }
    }
}

void AddTrollRockProjectileObjects(float timeSeconds)
{
    EmitOriginalTrollRockProjectileObjectsCpu(timeSeconds,
        [](const Object& object,auto,auto,size_t,size_t){g_dynamicObjects.push_back(PirateRender::MaterializeOriginalObjectCpu41(
            object,PirateRender::CaptureOriginalObjectMaterializationCpu41(object)));},
        [](size_t,const TrollRockProjectile&){});
}

template<class Append,class VisitSpell,class VisitPool>
void EmitOriginalMonsterSpellObjectsCpu(float timeSeconds,const Append& append,const VisitSpell& visitSpell,const VisitPool& visitPool)
{
    size_t ordinal=0;
    for (const MonsterSpellProjectile& spellData : g_game.monsterSpells)
    {
        const size_t sourceOrdinal=ordinal++;visitSpell(sourceOrdinal,spellData);
        Object spell;
        spell.mesh = g_monsterSpellMesh;
        spell.position = spellData.position;
        spell.rotation = {timeSeconds * 2.8f, timeSeconds * 5.4f, timeSeconds * 3.6f};
        const float pulse = 0.82f + std::sin(timeSeconds * 18.0f) * 0.12f;
        spell.scale = {pulse, pulse, pulse};
        spell.additiveBlended = true;
        append(spell,PirateRender::CombatProjectileMeshCpu::MonsterSpell,1u,sourceOrdinal,0u);
    }
    ordinal=0;
    for (const MonsterTidePool& poolData : g_game.monsterTidePools)
    {
        const size_t sourceOrdinal=ordinal++;visitPool(sourceOrdinal,poolData);
        Object pool;
        pool.mesh = g_monsterTidePoolMesh;
        pool.position = poolData.position;
        pool.rotation = {0.0f, timeSeconds * 0.12f, 0.0f};
        const float warning = poolData.age < 0.72f ? 0.45f + poolData.age / 0.72f * 0.55f : 1.0f;
        const float pulse = warning * (0.94f + std::sin(timeSeconds * 5.0f) * 0.06f);
        pool.scale = {poolData.radius * pulse, 1.0f, poolData.radius * pulse};
        pool.alphaBlended = true;
        append(pool,PirateRender::CombatProjectileMeshCpu::MonsterPool,2u,sourceOrdinal,0u);
    }
}

void AddMonsterSpellObjects(float timeSeconds)
{
    EmitOriginalMonsterSpellObjectsCpu(timeSeconds,
        [](const Object& object,auto,auto,size_t,size_t){g_dynamicObjects.push_back(PirateRender::MaterializeOriginalObjectCpu41(
            object,PirateRender::CaptureOriginalObjectMaterializationCpu41(object)));},
        [](size_t,const MonsterSpellProjectile&){},[](size_t,const MonsterTidePool&){});
}

template<class Append,class Visit>
void EmitOriginalPlayerThrowableObjectsCpu(float timeSeconds,const Append& append,const Visit& visit)
{
    size_t ordinal=0;
    for (const PlayerThrowableProjectile& projectile : g_game.playerThrowables)
    {
        const size_t sourceOrdinal=ordinal++;
        Object object;
        const int itemIndex = ThrowableItemForKind(projectile.kind);
        visit(sourceOrdinal,projectile,itemIndex);
        object.mesh = ThrowableMeshForItem(itemIndex);
        object.position = projectile.position;
        object.rotation = {timeSeconds * 5.2f, timeSeconds * 3.8f, timeSeconds * 4.4f};
        const float scale = IsAuthoredThrowableModel(itemIndex) ? 0.80f :
            (projectile.kind == PlayerThrowableKind::FirePot ? 0.76f : 0.58f);
        object.scale = {scale, scale, scale};
        append(object,CombatThrowableMeshKindForItemCpu(itemIndex),3u,sourceOrdinal,0u);

        Object fuse;
        auto fuseKind=PirateRender::CombatProjectileMeshCpu::ImpactCore;
        fuse.mesh = g_combatImpactCoreMesh;
        fuse.position = {projectile.position.x, projectile.position.y + 0.18f, projectile.position.z};
        if (IsAuthoredThrowableModel(itemIndex))
        {
            const XMFLOAT3 localTip = ThrowableFuseTip(itemIndex);
            const XMMATRIX bottleWorld = XMMatrixScaling(scale, scale, scale) *
                XMMatrixRotationRollPitchYaw(object.rotation.x, object.rotation.y, object.rotation.z) *
                XMMatrixTranslation(object.position.x, object.position.y, object.position.z);
            XMStoreFloat3(&fuse.position, XMVector3TransformCoord(XMLoadFloat3(&localTip), bottleWorld));
            if (itemIndex == kLightningBottleItemIndex) fuse.mesh = g_explosionElectricRingMesh;
            if (itemIndex == kLightningBottleItemIndex) fuseKind=PirateRender::CombatProjectileMeshCpu::ElectricRing;
        }
        const float pulse = 0.07f + std::sin(timeSeconds * 28.0f) * 0.018f;
        fuse.scale = {pulse, pulse, pulse};
        fuse.additiveBlended = true;
        append(fuse,fuseKind,3u,sourceOrdinal,1u);
    }
    // Sustained fire is submitted by AppendResidualExplosionFireVolumes.

}

void AddPlayerThrowableObjects(float timeSeconds)
{
    EmitOriginalPlayerThrowableObjectsCpu(timeSeconds,
        [](const Object& object,auto,auto,size_t,size_t){g_dynamicObjects.push_back(PirateRender::MaterializeOriginalObjectCpu41(
            object,PirateRender::CaptureOriginalObjectMaterializationCpu41(object)));},
        [](size_t,const PlayerThrowableProjectile&,int){});
}

bool AddElementalHitEffectObjects(const HitEffect& effect, float timeSeconds)
{
    return EmitOriginalElementalHitEffectObjectsCpu(effect,timeSeconds,MaterializeWorldHitEffectOriginalCpu);
}

bool AddGeneralCombatEffectObjects(const HitEffect& effect, float timeSeconds)
{
    return EmitOriginalGeneralCombatEffectObjectsCpu(effect,timeSeconds,MaterializeWorldHitEffectOriginalCpu);
}

bool AddCombatHitEffectObjects(const HitEffect& effect, float timeSeconds)
{
    return EmitOriginalCombatHitEffectObjectsCpu(effect,timeSeconds,MaterializeWorldHitEffectOriginalCpu);
}

bool AddTrollImpactEffectObjects(const HitEffect& effect, float timeSeconds)
{
    return EmitOriginalTrollImpactEffectObjectsCpu(effect,timeSeconds,MaterializeWorldHitEffectOriginalCpu);
}

void AddFootShotVisual(const FootShot& shotData, float timeSeconds, float routeSalt)
{
    const auto placement = EvaluateFootShotPlacementCpu(shotData,timeSeconds,routeSalt);
    Object shot;
    using Kind = PirateRender::WorldFootShotMeshCpu;
    shot.mesh = placement.kind == Kind::Firearm ? g_firearmShotMesh
        : placement.kind == Kind::EnemyArrow ? g_enemyShotMesh : g_playerShotMesh;
    shot=PirateRender::MaterializeOriginalObjectCpu41(std::move(shot),placement.shotObject79h);
    g_dynamicObjects.push_back(shot);
    if (placement.ember)
    {
        Object ember;
        ember.mesh = g_hitEffectMesh;
        ember=PirateRender::MaterializeOriginalObjectCpu41(std::move(ember),placement.emberObject79h.value());
        g_dynamicObjects.push_back(ember);
    }
}

bool PlayerUsesFirstPersonLanternGeometryCpu()
{
    return g_game.firstPerson &&
        (g_game.scene == SceneKind::ShipDeck || IsWorldDeckWalk() || g_game.mode == PlayerMode::IslandWalk || g_game.mode == PlayerMode::DeckWalk || g_game.mode == PlayerMode::Swimming);
}
PirateRender::PlayerLanternOriginalFrameCpu EvaluatePlayerLanternOriginalsCpu(float timeSeconds)
{
    if (!PlayerHasLantern()) return {};
    auto& originalGeometry =
        PirateRender::PlayerLanternOriginalGeometryStorageCpu<CpuMesh>();
    if (!originalGeometry)
    {
        if (g_renderer.device) throw std::runtime_error("Player lantern CPU source was not rebuilt.");
        originalGeometry = MakeSceneLanternOriginalGeometryCpu(MakeLanternMesh());
    }
    const bool firstPersonLantern = PlayerUsesFirstPersonLanternGeometryCpu();
    return PirateRender::EmitPlayerLanternOriginalObjectsCpu(
        *originalGeometry, g_game.firstPerson, firstPersonLantern, timeSeconds,
        g_game.camera.yaw, g_game.camera.pitch,
        [timeSeconds](bool shadow)
        {
            const XMFLOAT3 position = shadow
                ? PlayerLanternThirdPersonPosition(timeSeconds)
                : PlayerLanternWorldPosition(timeSeconds);
            return std::array<float, 3>{position.x, position.y, position.z};
        },
        [] { return PlayerLanternYaw(); },
        [](float yaw) { return CharacterRenderYaw(yaw); },
        [](float scale)
        {
            const XMFLOAT3 applied = ApplyEditorScale(
                {scale, scale, scale}, EditorTarget::Lantern);
            return std::array<float, 3>{applied.x, applied.y, applied.z};
        });
}
void AddPlayerLanternObject(float timeSeconds)
{
    if(PirateControlledCreature::OwnsPlayer())return;
    const auto originals = EvaluatePlayerLanternOriginalsCpu(timeSeconds);
    if (!originals.visible) return;
    const auto toObject = [](const PirateRender::PlayerLanternOriginalObjectCpu& original)
    {
        Object lantern;
        lantern.mesh = g_lanternMesh;
        return PirateRender::MaterializeOriginalObjectCpu41(std::move(lantern),original.originalObject79n);
    };
    g_dynamicObjects.push_back(toObject(*originals.visible));
    if (originals.thirdPersonShadow)
        g_playerShadowObjects.push_back(toObject(*originals.thirdPersonShadow));
}

void AddGrappleLineObjects(const XMFLOAT3& start, const XMFLOAT3& end, float arcHeight)
{
    static_assert(kPi == PirateRender::kWorldFootActorPrimitivePiCpu);
    for (const auto& placement : PirateRender::BuildWorldFootActorGrapplePlacementsCpu(start,end,arcHeight))
    {
        Object line;
        line.mesh = g_grappleLineMesh;
        line=PirateRender::MaterializeOriginalObjectCpu41(std::move(line),
            PirateRender::CaptureWorldFootActorPlainObjectCpu79j(placement));
        g_dynamicObjects.push_back(line);
    }
}

XMFLOAT3 PlayerGrappleRenderStart()
{
    return PlayerGrappleMuzzlePosition();
}

XMFLOAT3 PlayerGrappleRenderEnd()
{
    if (g_game.playerGrappleFiring)
    {
        return g_game.playerGrappleTip;
    }
    if (g_game.playerGrappleRetracting)
    {
        const float t = Clamp01(g_game.playerGrappleRetractTimer / std::max(g_game.playerGrappleRetractDuration, 0.001f));
        const XMFLOAT3 start = g_game.playerGrappleTip;
        const XMFLOAT3 end = PlayerGrappleRenderStart();
        return {
            start.x + (end.x - start.x) * t,
            start.y + (end.y - start.y) * t,
            start.z + (end.z - start.z) * t};
    }
    return g_game.playerGrappleAnchor;
}

float PlayerGrappleRenderArcHeight()
{
    if (g_game.playerGrappleFiring || g_game.playerGrappleRetracting)
    {
        return 0.22f;
    }
    return g_game.playerGrappleStyle == GrappleStyle::SpiderSwing ? 0.16f : 0.06f;
}

std::optional<PirateRender::WorldPlayerGrappleHookPlacementCpu> EvaluatePlayerGrappleHookPlacementCpu(
    const XMFLOAT3& start, const XMFLOAT3& end, int itemIndex)
{
    if (!IsValidItemIndex(itemIndex) || Length3D(Sub3D(end, start)) < 0.20f) return std::nullopt;
    // The authored hook points along +Y. Keep its tip on the actual hit point.
    const XMFLOAT3 direction = Normalize3D(Sub3D(end, start));
    const XMVECTOR y = XMLoadFloat3(&direction);
    const XMVECTOR reference = std::abs(direction.y) > 0.95f
        ? XMVectorSet(0.0f, 0.0f, 1.0f, 0.0f) : XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);
    const XMVECTOR x = XMVector3Normalize(XMVector3Cross(y, reference));
    const XMVECTOR z = XMVector3Cross(x, y);
    const XMFLOAT3 root = Sub3D(end, Scale3D(direction, 0.30f));
    PirateRender::WorldPlayerGrappleHookPlacementCpu hook;
    hook.itemIndex = itemIndex;
    hook.position = root;
    XMStoreFloat4x4(&hook.world, XMMatrixScaling(0.30f, 0.30f, 0.30f) *
        XMMATRIX(x, y, z, XMVectorSet(0.0f, 0.0f, 0.0f, 1.0f)) *
        XMMatrixTranslation(root.x, root.y, root.z));
    hook.originalObject79n=PirateRender::CaptureWorldFootActorFreshOverrideCpu79j(XMLoadFloat4x4(&hook.world));
    return hook;
}
void AddPlayerGrappleObjects()
{
    if(PirateControlledCreature::OwnsPlayer())return;
    const XMFLOAT3 start = PlayerGrappleRenderStart();
    const XMFLOAT3 end = PlayerGrappleRenderEnd();
    AddGrappleLineObjects(start, end, PlayerGrappleRenderArcHeight());
    const int itemIndex = PlayerRenderGrappleItemIndex();
    if (!IsValidItemIndex(itemIndex) || Length3D(Sub3D(end, start)) < 0.20f) return;
    const RenderMesh& mesh = g_itemDisplayMeshes[static_cast<size_t>(itemIndex)];
    if (mesh.indexCount == 0) return;
    const auto placement = EvaluatePlayerGrappleHookPlacementCpu(start,end,itemIndex);
    Object hook;
    hook.mesh = mesh;
    hook=PirateRender::MaterializeOriginalObjectCpu41(std::move(hook),placement->originalObject79n);
    g_dynamicObjects.push_back(hook);
}

#include "rendering/scene/pirate_naval_connection_render.h"
#include "rendering/scene/pirate_render_naval_deck_object_materialization_cpu.h"

void AddWorldShipBattleDeckUnits(float timeSeconds, const XMMATRIX& shipWorldMatrix)
{
    PirateGraphicsDX11::GroupScope showcaseActors(g_dynamicObjects,PirateGraphics::RenderGroup::Actors);
    NavalPerformanceTimer navalTimer(g_navalPerformance.actorsMs);
    if (!IsShipBattleActive() || g_game.scene != SceneKind::WorldMap) return;
    const auto firstOriginal51=g_dynamicObjects.size();
    for (std::size_t ordinal=0;ordinal<g_game.footUnits.size();++ordinal)
    {
        FootUnit& unit=g_game.footUnits[ordinal];
        if(unit.skyIslandIndex>=0)continue;
        if(PiratePrologue::WreckAge()>=0.f && unit.navalFrameShip==0)continue;
        const bool runtime=NavalRuntimeActive();
        if (WorldNavalDeckActorDeadExcludedCpu(unit,runtime) || WorldNavalDeckActorOffDeckExcludedCpu(unit,runtime)) continue;
        const auto selected=ResolveWorldMapFootActorSelectionCpu(unit,ordinal,timeSeconds,true);
        if (unit.followGrappleActive && !runtime)
        {
            AddGrappleLineObjects(
                ShipVisualLocalToWorld({unit.followGrappleStart.x, DeckGroundY() + 0.72f, unit.followGrappleStart.z}, g_game.shipPosition, g_game.shipYaw),
                ShipVisualLocalToWorld({unit.position.x, DeckGroundY() + 0.72f, unit.position.z}, g_game.shipPosition, g_game.shipYaw),
                0.18f);
        }
        for (const auto& placement:PirateRender::WorldNavalWindMagePlacementsCpu(selected,runtime,timeSeconds,g_game.camera.yaw))
        {
            Object sigil;
            sigil.mesh=g_parryRingMesh;
            sigil.position=placement.position;sigil.rotation=placement.rotation;sigil.scale=placement.scale;
            sigil.alphaBlended=placement.alphaBlended;
            g_dynamicObjects.push_back(sigil);
        }
        Object unitObject;
        unitObject.mesh=selected.legacyShape==PirateRender::WorldMapFootActorLegacyShapeCpu::Troll ? g_trollMesh : g_primitiveHostileMesh;
        unitObject=PirateRender::MaterializeOriginalObjectCpu41(std::move(unitObject),
            PirateRender::MakeOriginalFreshOrdinaryObjectCpu43(selected.position,selected.rotation,selected.scale));
        const RenderMesh* armMesh=&g_trollArmMesh;
        const RenderMesh* legMesh=&g_trollLegMesh;
        const bool unitHasMelee=selected.hasMelee,unitHasRanged=selected.hasRanged;
        const int unitMeleeItemIndex=selected.meleeItemIndex,unitRangedItemIndex=selected.rangedItemIndex;
        if (AddCubeRigFootUnitObjects(unit,unitObject.position,unit.yaw,unitObject.scale,timeSeconds,
                unitHasMelee,unitHasRanged,unitMeleeItemIndex,runtime ? nullptr : &shipWorldMatrix) ||
            AddCubeRigRangedFootUnitObjects(unit,unitObject.position,unit.yaw,unitObject.scale,timeSeconds,
                unitHasRanged,unitRangedItemIndex,runtime ? nullptr : &shipWorldMatrix)) continue;
        // Preserve the original missing-CubeRig behavior, never substitute a body.
        if (CubeRigFootUnitBaseCandidate(unit)) continue;
        if (!runtime) SetObjectWorldOverride(unitObject,ShipVisualObjectWorldMatrix(unitObject,shipWorldMatrix));
        const bool predatorTarget=IsHostileToCrew(unit) && unit.health>0;
        const auto predatorBodyStart=g_dynamicObjects.size();
        g_dynamicObjects.push_back(unitObject);
        AddAnimatedCharacterLimbs(*armMesh,*legMesh,unitObject.position,(runtime ? 0.0f : g_game.shipYaw)+unit.yaw,
            unitObject.scale,unit.moving ? unit.moveAnim : 0.0f,unit.meleeAnim,unit.rangedAnim,
            unitHasMelee,unitHasRanged,unit.meleeCrit,unit.attackVariant,
            MeleeWeaponFamily(unitHasMelee && IsValidItemIndex(unitMeleeItemIndex) ? Item(unitMeleeItemIndex) : kItems[0],unitHasMelee),
            0.34f,-1.0f,unitMeleeItemIndex,unitRangedItemIndex,false,0.0f,0.0f,0.0f,
            FootUnitRangedAimBlend(unit)>0.0f,FootUnitRangedAimBlend(unit),0.0f,-1.0f,
            PlayerWeaponAction::Normal,&unit.weaponTrail);
        TagPredatorGeometryObjects(predatorBodyStart,predatorTarget);
    }
    for(auto ordinal=firstOriginal51;ordinal<g_dynamicObjects.size();++ordinal)
        g_dynamicObjects[ordinal]=PirateRender::MaterializeWorldNavalDeckActualObjectCpu51(g_dynamicObjects[ordinal]);
}

Object MakeWorldShipBowWaterObjectCpu(const PirateRender::WorldShipBowWaterOriginalCpu& original)
{
    Object bowSheet;
    // The actual selected mesh is assigned by AppendWorldShipBowWaterOriginals.
    // Captured water b0 still passes this same complete Object to the original adapter.
    return PirateRender::MaterializeOriginalObjectCpu41(bowSheet,original.materialization49);
}
PirateRender::WorldShipBowWaterSourceCpu CaptureWorldShipBowWaterSourceCpu(
    const ShipBattleEnemyShip& enemy,bool sprayEnabled,float simulationTimeSeconds,
    float rebuildTimeSeconds,const XMFLOAT3& rebuildRenderEye)
{
    static_assert(static_cast<int>(ShipSprayKind::Sheet)==0);
    PirateRender::WorldShipBowWaterSourceCpu source;
    auto& input=source.input;
    input.sprayEnabled=sprayEnabled;input.support=enemy.role==EnemyShipRole::Support;
    input.hull=enemy.hull;input.tier=enemy.tier;input.sinkingTimer=enemy.sinkingTimer;
    input.yaw=enemy.yaw;input.bobSeed=enemy.bobSeed;
    input.simulationTimeSeconds=simulationTimeSeconds;input.rebuildTimeSeconds=rebuildTimeSeconds;
    input.worldPosition=enemy.worldPosition;input.velocity=enemy.velocity;input.rebuildRenderEye=rebuildRenderEye;
    // The two bow sheets request the same point. Reuse only an exact match
    // within this capture; preserve every generic producer/signature visit.
    bool waveSampled=false;
    float waveX=0,waveZ=0,waveTime=0,waveHeight=0;
    source.objects=PirateRender::EmitWorldShipBowWaterOriginalsCpu(input,[&](float x,float z,float time) {
        if(!waveSampled || waveX!=x || waveZ!=z || waveTime!=time) {
            waveHeight=ShipPhysicsWaveHeightAt(x,z,time);
            waveX=x;waveZ=z;waveTime=time;waveSampled=true;
        }
        return waveHeight;
    });
    for(auto& object:source.objects) {
        object.geometry=ResolveWorldShipBowWaterGeometryCpu(object.variant);
        object.meshObjectInputs=CaptureOriginalWaterMeshObjectInputsCpu(MakeWorldShipBowWaterObjectCpu(object));
    }
    PirateRender::WorldShipBowWaterSourceSignatureCpu(source,input);
    return source;
}
void AppendWorldShipBowWaterOriginals(const PirateRender::WorldShipBowWaterSourceCpu& source)
{
    for(const auto& original:source.objects) {
        if(original.variant>=PirateRender::kWorldShipBowWaterVariantCountCpu ||
            original.geometry!=PirateRender::WorldShipBowWaterGeometryStorageCpu()[original.variant])
            throw std::runtime_error("WorldShip bow water lost its actual selected DX11 upload source.");
        Object bowSheet=MakeWorldShipBowWaterObjectCpu(original);
        bowSheet.mesh=g_shipImpactWaterMeshes[original.variant];
        g_dynamicObjects.push_back(bowSheet);
    }
}

PirateRender::WorldShipEnemyInputCpu WorldShipEnemyInputFromLiveCpu(const ShipBattleEnemyShip& enemy)
{
    PirateRender::WorldShipEnemyInputCpu input;
    input.worldPosition=enemy.worldPosition;input.velocity=enemy.velocity;input.worldVelocity=enemy.worldVelocity;
    input.yaw=enemy.yaw;input.bobSeed=enemy.bobSeed;input.sinkingTimer=enemy.sinkingTimer;
    input.faction=static_cast<int>(enemy.faction);input.role=static_cast<int>(enemy.role);input.side=static_cast<int>(enemy.side);
    input.hull=enemy.hull;input.tier=enemy.tier;input.cannons=enemy.cannons;
    input.hullKind=enemy.hullKind;
    input.pirate=enemy.faction==ShipEncounterFaction::Pirate;
    input.merchant=enemy.faction==ShipEncounterFaction::Merchant;
    input.support=enemy.role==EnemyShipRole::Support;
    return input;
}
ShipBattleEnemyShip WorldShipVisualFromInputCpu(const PirateRender::WorldShipEnemyInputCpu& input)
{
    ShipBattleEnemyShip enemy;
    enemy.worldPosition=input.worldPosition;enemy.velocity=input.velocity;enemy.worldVelocity=input.worldVelocity;
    enemy.yaw=input.yaw;enemy.bobSeed=input.bobSeed;enemy.sinkingTimer=input.sinkingTimer;
    enemy.faction=static_cast<ShipEncounterFaction>(input.faction);enemy.role=static_cast<EnemyShipRole>(input.role);
    enemy.side=static_cast<BroadsideSide>(input.side);enemy.hull=input.hull;enemy.tier=input.tier;enemy.cannons=input.cannons;
    enemy.hullKind=input.hullKind;
    return enemy;
}
std::shared_ptr<const PirateRender::WorldShipSelectionFrameCpu> CaptureWorldMapWorldShipSelectionCpu(
    float timeSeconds,const XMFLOAT3& rebuildRenderEye,std::uint64_t renderOwnerSerial=0)
{
    using namespace PirateRender;
    static_assert(kNavalSinkingDuration==12.0f);
    auto frame=std::make_shared<WorldShipSelectionFrameCpu>();
    frame->captured=true;frame->worldSeed=g_game.worldSeed;
    frame->shipSteering=g_game.mode==PlayerMode::ShipSteering;frame->battleActive=IsShipBattleActive();
    frame->sprayEnabled=g_game.debugShipSprayEnabled;
    frame->activePirateGridIndex=g_game.activePirateGridIndex;frame->renderOwnerSerial=renderOwnerSerial;
    frame->simulationTimeSeconds=g_game.timeSeconds;frame->rebuildTimeSeconds=timeSeconds;
    frame->gameClockSeconds=GameClockSeconds();frame->rebuildRenderEye=rebuildRenderEye;
    frame->captainCount=g_game.captains.size();frame->pirateGridCount=g_game.pirateGrids.size();
    frame->battleSlotCount=frame->battleActive ? kMaxShipBattleEnemyShips : 0;
    if(frame->pirateGridCount>static_cast<std::size_t>((std::numeric_limits<int>::max)()))
        throw std::runtime_error("WorldShip pirate-grid traversal exceeds its original signed index.");
    const auto captureEnemy=[&](WorldShipSelectionVisitCpu& visit,const ShipBattleEnemyShip& enemy) {
        visit.enemy=WorldShipEnemyInputFromLiveCpu(enemy);
        const float distance=Length2D(enemy.worldPosition,rebuildRenderEye);
        visit.model=enemy.faction==ShipEncounterFaction::Pirate ? WorldShipModelCpu::AuthoredPirate :
            (enemy.faction==ShipEncounterFaction::Merchant ? WorldShipModelCpu::Merchant :
                (distance>85.0f ? WorldShipModelCpu::LegacyDistant : WorldShipModelCpu::LegacyCaptain));
        if(NavalEnemyFullySubmerged(enemy))visit.exclusion=WorldShipExclusionCpu::Submerged;
        visit.waterFxCallRequested=visit.scope==WorldShipScopeCpu::BattleSlot &&
            (visit.enemy->pirate || visit.exclusion==WorldShipExclusionCpu::None);
        const auto captureWater=[&] {
            if(visit.waterFxCallRequested)visit.bowWater=CaptureWorldShipBowWaterSourceCpu(enemy,frame->sprayEnabled,
                frame->simulationTimeSeconds,frame->rebuildTimeSeconds,frame->rebuildRenderEye);
        };
        if(visit.exclusion!=WorldShipExclusionCpu::None) {captureWater();return;}
        const auto rotation=NavalEnemyRenderRotation(enemy),position=NavalEnemyRenderPosition(enemy);
        const float supportScale=enemy.role==EnemyShipRole::Support ? 1.42f : 1.65f;
        if(visit.enemy->pirate) {
            // The original authored helper loads its meshes before querying
            // cannon seats; retain the actual uploaded originals on DX11.
            if(g_renderer.device)LoadEnemyShipAsset(enemy.hullKind);
            visit.authored=ResolveWorldShipAuthoredPoseCpu(position,rotation,kFixedShipAssetScale,g_game.timeSeconds,enemy.bobSeed,enemy.hullKind);
            EnemyShipAttachmentSourceCpu attachments;
            attachments.owner=visit.scope==WorldShipScopeCpu::BattleSlot ? static_cast<int>(visit.sourceOrdinal) : -2;
            attachments.authoredArmament=enemy.hullKind==ShipHullKind::Warship;
            attachments.cannonCount=attachments.authoredArmament ? 0 : std::clamp(enemy.cannons,0,4);
            if(!attachments.authoredArmament)
                attachments.geometry[0]=ResolveEnemyShipAttachmentGeometryCpu(EnemyShipAttachmentMeshCpu::Ornaments);
            if(attachments.cannonCount>0) {
                attachments.geometry[1]=ResolveEnemyShipAttachmentGeometryCpu(EnemyShipAttachmentMeshCpu::Carriage);
                attachments.geometry[2]=ResolveEnemyShipAttachmentGeometryCpu(EnemyShipAttachmentMeshCpu::Barrel);
            }
            for(int gun=0;gun<attachments.cannonCount;++gun)for(int side:{-1,1}) {
                EnemyShipCannonMountInputCpu input;
                input.gun=static_cast<std::uint64_t>(gun);input.side=static_cast<float>(side);
                input.base=NavalEnemyCannonBase(enemy,gun,input.side);
                input.discharge=CaptureNavalCannonMountDischargeCpu(attachments.owner,input.gun,input.side);
                attachments.mounts.push_back(input);
            }
            attachments.objects=EmitEnemyShipAttachmentOriginalsCpu(attachments,visit.authored->assetScale,
                visit.authored->ownerWorld,visit.authored->hullWorld);
            visit.attachments=std::move(attachments);
        }
        else {
            WorldFootActorNonOverrideCpu simple;
            simple.position=position;simple.position.y-=1.36f;simple.rotation=rotation;
            simple.scale=ApplyEditorScale({supportScale,supportScale,supportScale},EditorTarget::EnemyShip);
            visit.simple=simple;
        }
        if(distance>46.0f && !IsShipBattleEnemySinking(enemy)) {
            WorldFootActorNonOverrideCpu contact;
            contact.position={enemy.worldPosition.x,
                ShipPhysicsWaveHeightAt(enemy.worldPosition.x,enemy.worldPosition.z,
                    visit.enemy->pirate ? g_game.timeSeconds : timeSeconds)+0.012f,enemy.worldPosition.z};
            contact.rotation={0,visit.enemy->pirate ? enemy.yaw : rotation.y,0};
            contact.scale=visit.enemy->pirate ?
                (enemy.hullKind==ShipHullKind::Warship ? XMFLOAT3{ShipHullWaterlineHalfWidth(enemy.hullKind),1,
                    (ShipHullBow(enemy.hullKind)-ShipHullStern(enemy.hullKind))*.5f} :
                    XMFLOAT3{2.3f*kFixedShipAssetScale,1,6.7f*kFixedShipAssetScale}) :
                XMFLOAT3{2.30f*supportScale,1,4.65f*supportScale};
            visit.contact=contact;
        }
        if(visit.simple) {
            using Kind=WorldShipSimpleMeshCpu;
            if(visit.model==WorldShipModelCpu::Merchant) {
                const auto hull=ResolveWorldShipSimpleGeometryCpu(Kind::MerchantHull);
                const auto flag=ResolveWorldShipSimpleGeometryCpu(Kind::MerchantFlag);
                const auto& original=WorldMapMerchantShipOriginalGeometryStorageCpu<CpuMesh>();
                if(!original)throw std::runtime_error("Selected merchant ship has no original Prepare source.");
                const auto& p=*visit.simple;
                const auto parts=EmitWorldMapMerchantShipOriginalObjectsCpu(*original,
                    {p.position.x,p.position.y,p.position.z},{p.rotation.x,p.rotation.y,p.rotation.z},
                    {p.scale.x,p.scale.y,p.scale.z});
                for(const auto& part:parts) {
                    WorldFootActorNonOverrideCpu placement;
                    placement.position={part.position[0],part.position[1],part.position[2]};
                    placement.rotation={part.rotation[0],part.rotation[1],part.rotation[2]};
                    placement.scale={part.scale[0],part.scale[1],part.scale[2]};
                    const bool isHull=part.part==WorldMapMerchantShipPartCpu::Hull;
                    const auto& selected=isHull ? hull : flag;
                    if(std::memcmp(&selected->localBounds,&part.localBounds,sizeof(part.localBounds)))
                        throw std::runtime_error("Merchant original mesh no longer matches its actual Prepare bounds.");
                    visit.simpleOriginals.push_back({isHull ? Kind::MerchantHull : Kind::MerchantFlag,placement,selected,
                        part.materialization48});
                }
            } else {
                const auto hullKind=visit.model==WorldShipModelCpu::LegacyDistant ? Kind::LegacyDistant : Kind::LegacyCaptain;
                visit.simpleOriginals.push_back(EmitWorldShipSimpleOriginalCpu48(hullKind,*visit.simple,
                    ResolveWorldShipSimpleGeometryCpu(hullKind)));
                visit.simpleOriginals.push_back(EmitWorldShipSimpleOriginalCpu48(Kind::PirateFlag,*visit.simple,
                    ResolveWorldShipSimpleGeometryCpu(Kind::PirateFlag)));
            }
        }
        if(visit.contact)visit.simpleOriginals.push_back(EmitWorldShipSimpleOriginalCpu48(
            WorldShipSimpleMeshCpu::Contact,*visit.contact,ResolveWorldShipSimpleGeometryCpu(WorldShipSimpleMeshCpu::Contact)));
        captureWater();
    };
    for(std::size_t i=0;i<g_game.captains.size();++i) {
        const auto& captain=g_game.captains[i];WorldShipSelectionVisitCpu visit;
        visit.scope=WorldShipScopeCpu::Captain;visit.sourceOrdinal=i;visit.defeated=captain.defeated;
        visit.gridKnownObserved=true;
        visit.gridKnown=IsGridKnown(static_cast<int>(std::round(captain.position.x/kWorldGridStep)),
            static_cast<int>(std::round(captain.position.z/kWorldGridStep)));
        visit.exclusion=WorldShipOriginalExclusionCpu(*frame,visit);
        if(visit.exclusion==WorldShipExclusionCpu::None) {
            ShipBattleEnemyShip visual;visual.worldPosition=captain.position;visual.yaw=captain.yaw;
            visual.bobSeed=static_cast<float>(i)*1.3f;captureEnemy(visit,visual);
        }
        frame->visits.push_back(std::move(visit));
    }
    for(std::size_t i=0;i<g_game.pirateGrids.size();++i) {
        const auto& pirate=g_game.pirateGrids[i];WorldShipSelectionVisitCpu visit;
        visit.scope=WorldShipScopeCpu::PirateGrid;visit.sourceOrdinal=i;visit.defeated=pirate.defeated;
        const bool duplicate=frame->battleActive && frame->activePirateGridIndex==static_cast<int>(i);
        if(!visit.defeated && !duplicate && frame->shipSteering) {
            visit.gridKnownObserved=true;visit.gridKnown=IsGridKnown(pirate.gridX,pirate.gridZ);
        }
        visit.exclusion=WorldShipOriginalExclusionCpu(*frame,visit);
        if(visit.exclusion==WorldShipExclusionCpu::None) {
            const auto position=PirateGridWorldPosition(pirate),toPlayer=Direction2D(position,g_game.shipPosition);
            ShipBattleEnemyShip visual;visual.worldPosition=position;visual.yaw=std::atan2(toPlayer.x,toPlayer.z);
            visual.bobSeed=static_cast<float>(pirate.seed&0xffu)*0.037f;captureEnemy(visit,visual);
        }
        frame->visits.push_back(std::move(visit));
    }
    if(frame->battleActive)for(int i=0;i<kMaxShipBattleEnemyShips;++i) {
        WorldShipSelectionVisitCpu visit;visit.scope=WorldShipScopeCpu::BattleSlot;visit.sourceOrdinal=static_cast<std::size_t>(i);
        const auto* enemy=ActiveShipBattleEnemy(i,g_game);visit.activeSlot=enemy!=nullptr;
        if(enemy)captureEnemy(visit,*enemy);else visit.exclusion=WorldShipExclusionCpu::InactiveSlot;
        frame->visits.push_back(std::move(visit));
    }
    WorldShipSelectionFrameSignatureCpu(*frame);
    return frame;
}

// Shared exact legacy water emission. Only the supplied DX11 materializer
// updates GPU ribbons/appends Objects; the native capture retains CPU originals.
template<class Append,class UpdateRibbon,class VisitParticle>
void EmitOriginalLegacyShipWaterObjectsCpu(float timeSeconds,const XMFLOAT3& rebuildRenderEye,
    Append&& append,UpdateRibbon&& updateRibbon,VisitParticle&& visit)
{
    using MeshKind=PirateRender::LegacyShipWaterMeshCpu;
    using Origin=PirateRender::LegacyShipWaterOriginCpu;
    using Visit=PirateRender::LegacyShipWaterVisitCpu;
    if (!g_game.debugRebuiltShipSplashEnabled && g_game.debugShipSprayEnabled && g_game.shipWaterInteraction.valid && g_game.scene == SceneKind::WorldMap)
    {
        const XMFLOAT3 forward = ShipForward(g_game.shipYaw);
        const XMFLOAT3 right = ShipRight(g_game.shipYaw);
        const float speed01 = Clamp01(std::abs(g_game.shipWaterInteraction.forwardSpeed) / std::max(kShipManualMaxSpeed, 0.001f));
        const float cruise = SmoothStep01((speed01 - 0.055f) / 0.52f);
        for (int sideIndex = 0; sideIndex < 2; ++sideIndex)
        {
            const float side = sideIndex == 0 ? -1.0f : 1.0f;
            CpuMesh ribbon;
            std::array<XMFLOAT3, 16> roots{};
            std::array<XMFLOAT3, 16> shoulders{};
            std::array<XMFLOAT3, 16> crests{};
            std::array<XMFLOAT3, 16> curls{};
            std::array<float, 16> energy{};
            std::array<float, 16> envelope{};
            for (int node = 0; node < 16; ++node)
            {
                const float along = static_cast<float>(node) / 15.0f;
                const float samplePosition = along * 3.0f;
                const int sample0 = std::clamp(static_cast<int>(samplePosition), 0, 3);
                const int sample1 = std::min(sample0 + 1, 3);
                const float blend = samplePosition - static_cast<float>(sample0);
                const ShipWaterContactSample& a = side < 0.0f ? g_game.shipWaterInteraction.sideLeft[static_cast<size_t>(sample0)] : g_game.shipWaterInteraction.sideRight[static_cast<size_t>(sample0)];
                const ShipWaterContactSample& b = side < 0.0f ? g_game.shipWaterInteraction.sideLeft[static_cast<size_t>(sample1)] : g_game.shipWaterInteraction.sideRight[static_cast<size_t>(sample1)];
                XMFLOAT3 contact{
                    a.worldPosition.x + (b.worldPosition.x - a.worldPosition.x) * blend,
                    a.worldPosition.y + (b.worldPosition.y - a.worldPosition.y) * blend,
                    a.worldPosition.z + (b.worldPosition.z - a.worldPosition.z) * blend};
                const float immersion = Clamp01(((a.immersion + (b.immersion - a.immersion) * blend) + 0.10f) / 0.58f);
                const float impact = Clamp01((a.normalImpact + (b.normalImpact - a.normalImpact) * blend) / 1.45f);
                const float phase = timeSeconds * (3.1f + speed01 * 1.6f) + along * 13.7f + side * 1.7f;
                const float pulseA = std::pow(std::max(0.0f, std::sin(phase)), 2.4f);
                const float pulseB = std::pow(std::max(0.0f, std::sin(phase * 0.53f + 1.9f)), 3.0f);
                const float endTaper = std::pow(std::max(0.0f, std::sin(along * XM_PI)), 0.72f);
                // Preserve small breaks without allowing the whole contact
                // ribbon to blink out between pulses at full cruise.
                const float segmentBreak = 0.84f + 0.16f * std::sin(along * 31.0f + side * 2.6f + timeSeconds * 0.37f);
                envelope[static_cast<size_t>(node)] = endTaper * Clamp01(segmentBreak + cruise * 0.30f);
                energy[static_cast<size_t>(node)] = Clamp01(
                    (cruise * (0.42f + pulseA * 0.26f + pulseB * 0.14f) + immersion * cruise * 0.20f + impact * 0.62f) *
                    envelope[static_cast<size_t>(node)]);
                const float water = ShipPhysicsWaveHeightAt(contact.x, contact.z, g_game.timeSeconds);
                const float baseOutward = (0.14f + cruise * 0.20f) * envelope[static_cast<size_t>(node)];
                // Ribbon is only the thin, water-bound contact carrier.  Raised
                // spray is handled by simulated flipbook particles, which can
                // detach from the ship and retain history in world space.
                const float shoulderOutward = (0.16f + cruise * 0.22f + energy[static_cast<size_t>(node)] * 0.12f) * envelope[static_cast<size_t>(node)];
                const float crestOutward = shoulderOutward + energy[static_cast<size_t>(node)] * 0.14f;
                const float backward = (0.10f + speed01 * 0.30f + energy[static_cast<size_t>(node)] * 0.10f) * envelope[static_cast<size_t>(node)];
                roots[static_cast<size_t>(node)] = {
                    contact.x + right.x * side * (0.25f + baseOutward),
                    water - 0.025f,
                    contact.z + right.z * side * (0.25f + baseOutward)};
                shoulders[static_cast<size_t>(node)] = {
                    roots[static_cast<size_t>(node)].x + right.x * side * shoulderOutward - forward.x * backward * 0.55f,
                    water + (0.024f + cruise * 0.032f + energy[static_cast<size_t>(node)] * 0.052f) * envelope[static_cast<size_t>(node)],
                    roots[static_cast<size_t>(node)].z + right.z * side * shoulderOutward - forward.z * backward * 0.55f};
                crests[static_cast<size_t>(node)] = {
                    roots[static_cast<size_t>(node)].x + right.x * side * crestOutward - forward.x * backward,
                    water + (0.042f + cruise * 0.048f + energy[static_cast<size_t>(node)] * 0.090f) * envelope[static_cast<size_t>(node)],
                    roots[static_cast<size_t>(node)].z + right.z * side * crestOutward - forward.z * backward};
                curls[static_cast<size_t>(node)] = {
                    crests[static_cast<size_t>(node)].x + right.x * side * energy[static_cast<size_t>(node)] * 0.20f,
                    crests[static_cast<size_t>(node)].y - energy[static_cast<size_t>(node)] * 0.018f,
                    crests[static_cast<size_t>(node)].z + right.z * side * energy[static_cast<size_t>(node)] * 0.20f};
            }
            for (int node = 0; node < 15; ++node)
            {
                const float e = (energy[static_cast<size_t>(node)] + energy[static_cast<size_t>(node + 1)]) * 0.5f;
                const float segmentEnvelope = (envelope[static_cast<size_t>(node)] + envelope[static_cast<size_t>(node + 1)]) * 0.5f;
                AddQuad(ribbon,
                    roots[static_cast<size_t>(node)],
                    roots[static_cast<size_t>(node + 1)],
                    shoulders[static_cast<size_t>(node + 1)],
                    shoulders[static_cast<size_t>(node)],
                    {0.13f + e * 0.11f, 0.37f + e * 0.19f, 0.45f + e * 0.19f},
                    segmentEnvelope * (0.22f + e * 0.16f));
                AddQuad(ribbon,
                    shoulders[static_cast<size_t>(node)],
                    shoulders[static_cast<size_t>(node + 1)],
                    crests[static_cast<size_t>(node + 1)],
                    crests[static_cast<size_t>(node)],
                    {0.37f + e * 0.23f, 0.64f + e * 0.18f, 0.67f + e * 0.16f},
                    segmentEnvelope * (0.14f + e * 0.15f));
                AddQuad(ribbon,
                    crests[static_cast<size_t>(node)],
                    crests[static_cast<size_t>(node + 1)],
                    curls[static_cast<size_t>(node + 1)],
                    curls[static_cast<size_t>(node)],
                    {0.76f, 0.86f, 0.82f},
                    segmentEnvelope * e * 0.105f);
            }
            ribbon.collisionBoxes.clear();
            updateRibbon(static_cast<size_t>(sideIndex), ribbon);
            Object waterRibbon;
            waterRibbon.mesh = g_shipSideRibbonMeshes[static_cast<size_t>(sideIndex)];
            waterRibbon.position = {0.0f, 0.0f, 0.0f};
            waterRibbon.waterSpray = true;
            append(waterRibbon, sideIndex==0 ? MeshKind::SideLeft : MeshKind::SideRight, Origin::Ribbon, static_cast<size_t>(sideIndex));
        }

        // A continuously-authored bow root guarantees that the water tongue
        // is readable between world-space particle emissions. It owns only the
        // first short peel at the stem; detached sheets, threads and droplets
        // remain simulated particles and therefore retain motion history.
        const float bowRootVisibility = SmoothStep01((speed01 - 0.08f) / 0.46f);
        if (bowRootVisibility > 0.01f)
        {
            const float cameraDx = rebuildRenderEye.x - g_game.shipPosition.x;
            const float cameraDy = rebuildRenderEye.y - g_game.shipPosition.y;
            const float cameraDz = rebuildRenderEye.z - g_game.shipPosition.z;
            const float cameraDistance = std::sqrt(
                cameraDx * cameraDx + cameraDy * cameraDy + cameraDz * cameraDz);
            const float bowDetailFade = 1.0f - SmoothStep01((cameraDistance - 42.0f) / 30.0f);
            const int bowRootSideCount = bowDetailFade > 0.01f ? 2 : 0;
            for (int sideIndex = 0; sideIndex < bowRootSideCount; ++sideIndex)
            {
                const float side = sideIndex == 0 ? -1.0f : 1.0f;
                const ShipWaterContactSample& contact = side < 0.0f
                    ? g_game.shipWaterInteraction.bowLeft
                    : g_game.shipWaterInteraction.bowRight;
                const float impact = Clamp01(
                    contact.normalImpact / 1.55f + contact.crest * 0.26f);
                Object bowRoot;
                bowRoot.mesh = g_shipSpraySheetMesh;
                bowRoot.position = {
                    contact.worldPosition.x + right.x * side * (0.13f + speed01 * 0.06f) - forward.x * 0.12f,
                    ShipPhysicsWaveHeightAt(contact.worldPosition.x, contact.worldPosition.z, g_game.timeSeconds) + 0.018f,
                    contact.worldPosition.z + right.z * side * (0.13f + speed01 * 0.06f) - forward.z * 0.12f};
                bowRoot.rotation = {
                    -0.16f - impact * 0.08f,
                    g_game.shipYaw - side * XM_PIDIV2 - side * 0.08f,
                    side * -0.055f};
                bowRoot.scale = {
                    0.72f + speed01 * 0.34f + impact * 0.28f,
                    0.56f + speed01 * 0.42f + impact * 0.46f,
                    0.94f + speed01 * 0.40f};
                bowRoot.softWaterParticle = true;
                bowRoot.effectAge = kHullWaterContactEffectAge;
                bowRoot.effectSeed = 81.f + sideIndex;
                // Stay inside the atlas' full-bodied middle frames. The phase
                // still evolves, but never enters the almost-empty birth/death
                // frames that made the root blink out.
                bowRoot.softParticleAge = 0.24f + std::fmod(
                    timeSeconds * (0.23f + speed01 * 0.08f) + sideIndex * 0.17f,
                    0.32f);
                const int rootVariant = (sideIndex + static_cast<int>(timeSeconds * 0.46f)) % 3;
                bowRoot.softParticleKind = static_cast<float>(
                    static_cast<int>(ShipSprayKind::Sheet) + rootVariant * 4 + (side > 0.0f ? 32 : 0));
                bowRoot.softParticleStrength = 1.48f + impact * 0.16f;
                bowRoot.softParticleLayer = 1.02f * bowRootVisibility;
                bowRoot.softParticleLodFade = bowDetailFade;
                append(bowRoot, MeshKind::Sheet, Origin::BowRoot, static_cast<size_t>(sideIndex));

                if (bowDetailFade > 0.05f)
                {
                    Object bowRootCross = bowRoot;
                    bowRootCross.rotation.y += side * 0.68f;
                    bowRootCross.position.y += bowRoot.scale.y * 0.055f;
                    bowRootCross.scale.x *= 0.70f;
                    bowRootCross.scale.y *= 0.82f;
                    bowRootCross.scale.z *= 0.76f;
                    bowRootCross.softParticleAge = Clamp01(bowRoot.softParticleAge + 0.07f);
                    bowRootCross.softParticleStrength *= 0.90f;
                    bowRootCross.softParticleLayer = 0.64f * bowRootVisibility;
                    append(bowRootCross, MeshKind::Sheet, Origin::BowRoot, static_cast<size_t>(sideIndex));
                }
            }
        }
    }

    size_t nextSourceOrdinal=0;
    for (const ShipSprayParticle& spray : g_game.shipSprayParticles)
    {
        const size_t sourceOrdinal=nextSourceOrdinal++;
        if (spray.rebuilt) { visit(sourceOrdinal, Visit::Rebuilt); continue; }
        const float sprayDx = rebuildRenderEye.x - spray.position.x;
        const float sprayDy = rebuildRenderEye.y - spray.position.y;
        const float sprayDz = rebuildRenderEye.z - spray.position.z;
        const float sprayDistance = std::sqrt(sprayDx * sprayDx + sprayDy * sprayDy + sprayDz * sprayDz);
        const int renderLod = sprayDistance < 30.0f ? 0 : (sprayDistance < 72.0f ? 1 : 2);
        const float nearDetailFade = 1.0f - SmoothStep01((sprayDistance - 24.0f) / 6.0f);
        const float mediumDetailFade = 1.0f - SmoothStep01((sprayDistance - 60.0f) / 12.0f);
        if ((renderLod >= 1 && (spray.kind == ShipSprayKind::Droplet || spray.kind == ShipSprayKind::Mist)) ||
            (renderLod >= 2 && spray.kind == ShipSprayKind::Stream))
        {
            visit(sourceOrdinal, Visit::DistanceLod);
            continue;
        }
        visit(sourceOrdinal, Visit::Emitted);
        const float airborneT = Clamp01(spray.age / std::max(spray.duration, 0.001f));
        const float landedT = spray.landed
            ? Clamp01(spray.landedAge / std::max(spray.landedDuration, 0.001f))
            : 0.0f;
        const float t = spray.landed ? (0.72f + landedT * 0.28f) : airborneT;
        const float grow = SmoothStep01(t / 0.16f);
        const float hold = 1.0f - SmoothStep01((t - 0.76f) / 0.24f);
        const float lipBreak = 1.0f - SmoothStep01((t - 0.86f) / 0.14f);
        const float flutter = std::sin(spray.phase + t * (5.0f + spray.curl * 3.2f));
        const float rootBlend = SmoothStep01(t / 0.10f);
        const float curlDown = SmoothStep01((t - 0.38f) / 0.50f);
        const bool bowBreakSheet =
            spray.kind == ShipSprayKind::Sheet &&
            spray.origin == ShipSprayOrigin::BowBreak;
        const bool hullSideSheet =
            spray.kind == ShipSprayKind::Sheet &&
            spray.origin == ShipSprayOrigin::HullSide;
        const float detailSelector = std::abs(std::sin(
            spray.phase * 1.618f + static_cast<float>(spray.atlasVariant) * 0.73f));
        const bool strongDetailSheet =
            bowBreakSheet || spray.intensity > 0.84f || detailSelector > 0.72f;
        const auto selectedMeshKind = spray.kind == ShipSprayKind::Stream ? MeshKind::Stream :
            spray.kind == ShipSprayKind::Droplet ? MeshKind::Droplet :
            spray.kind == ShipSprayKind::Mist ? MeshKind::Mist : MeshKind::Sheet;
        Object sheet;
        sheet.mesh = spray.kind == ShipSprayKind::Stream ? g_shipSprayStreamMesh :
            spray.kind == ShipSprayKind::Droplet ? g_shipSprayDropletMesh :
            spray.kind == ShipSprayKind::Mist ? g_shipSprayMistMesh :
            g_shipSpraySheetMesh;
        sheet.position = spray.position;
        if (renderLod <= 1 && spray.kind == ShipSprayKind::Sheet && spray.bowRoot && !spray.landed)
        {
            const float bowLift = SmoothStep01((spray.bowLiftEnergy - 0.24f) / 0.58f);
            const float attachedLift = std::sin(Clamp01(spray.age / 0.52f) * XM_PI) *
                spray.height * (0.07f + bowLift * 0.29f);
            sheet.position.y += attachedLift;
        }
        sheet.softWaterParticle = true;
        sheet.softParticleAge = t;
        sheet.effectSeed = spray.phase + static_cast<float>(spray.eventId & 65535u);
        sheet.effectAge = spray.age;
        const int sprayAtlasVariant = std::clamp(spray.atlasVariant, 0, 7);
        sheet.softParticleKind = static_cast<float>(
            static_cast<int>(spray.kind) + sprayAtlasVariant * 4 + (spray.side > 0.0f ? 32 : 0));
        // Bow-impact sheets need more optical thickness than low side spray.
        // Keep this separate from debug alpha so normal gameplay remains
        // readable without sacrificing soft depth intersections.
        sheet.softParticleStrength = bowBreakSheet
            ? 1.32f + spray.impactClass * 0.48f + spray.intensity * 0.18f
            : hullSideSheet
                ? 1.25f + spray.impactClass * 0.58f + spray.intensity * 0.18f
                : 1.12f + spray.impactClass * 0.58f + spray.intensity * 0.14f;
        sheet.softParticleLodFade =
            (spray.kind == ShipSprayKind::Droplet || spray.kind == ShipSprayKind::Mist) ? nearDetailFade :
            spray.kind == ShipSprayKind::Stream ? mediumDetailFade :
            1.0f;
        sheet.rotation = {
            -0.08f + spray.curl * t * 0.30f + curlDown * 0.42f + flutter * 0.025f * t,
            spray.yaw + flutter * 0.035f * t,
            spray.side * (-0.06f + t * 0.10f) + flutter * 0.014f};
        sheet.scale = {
            spray.width * spray.taper * (0.22f + grow * 0.78f) * hold,
            spray.height * (0.12f + grow * 0.88f) * lipBreak,
            spray.length * (0.30f + grow * 0.70f) * hold};
        if (spray.landed)
        {
            const float settle = SmoothStep01(landedT);
            const float fade = 1.0f - settle;
            sheet.position.y += 0.012f;
            sheet.rotation.x += spray.side * 0.10f * settle;
            sheet.scale.x *= (1.0f + settle * 0.62f) * fade;
            sheet.scale.y *= (1.0f - settle * 0.88f) * fade;
            sheet.scale.z *= (1.0f + settle * 0.38f) * fade;
        }
        if (spray.kind == ShipSprayKind::Droplet)
        {
            sheet.rotation = {spray.age * 5.0f + spray.phase, spray.age * 7.0f, spray.phase};
            sheet.scale = {spray.width * hold, spray.height * hold, spray.width * hold};
        }
        else if (spray.kind == ShipSprayKind::Mist)
        {
            const float windYaw = std::atan2(g_game.windDirection.x, g_game.windDirection.y);
            const float windBlend = Clamp01(g_game.windStrength * 0.58f + g_game.windGust * 0.34f);
            const float yawDelta = std::atan2(std::sin(windYaw - spray.yaw), std::cos(windYaw - spray.yaw));
            sheet.rotation.y = spray.yaw + yawDelta * windBlend * t + flutter * 0.18f;
            sheet.rotation.z += std::sin(spray.phase + t * 9.0f) * g_game.windTurbulence * 0.14f;
            sheet.scale.x *= 1.0f + t * (0.85f + windBlend * 0.42f);
            sheet.scale.y *= 0.82f + t * 0.35f;
            sheet.scale.z *= 1.0f + t * (0.65f + windBlend * 0.54f);
        }
        else if (spray.kind == ShipSprayKind::Sheet)
        {
            const float arch = std::sin(t * XM_PI);
            const float asymmetricBreak = std::sin(spray.phase * 1.37f + t * 7.2f) * 0.5f + 0.5f;
            sheet.rotation.x += arch * spray.curl * (0.34f + spray.impactClass * 0.12f);
            sheet.rotation.y += (asymmetricBreak - 0.5f) * 0.10f * arch;
            sheet.rotation.z += spray.side * arch * (0.055f + asymmetricBreak * 0.065f);
            sheet.scale.x *= 0.66f + arch * (0.28f + asymmetricBreak * 0.12f + spray.impactClass * 0.10f);
            sheet.scale.y *= 0.72f + arch * (0.38f + spray.impactClass * 0.17f);
            sheet.scale.z *= 0.70f + arch * (0.25f + (1.0f - asymmetricBreak) * 0.14f + spray.impactClass * 0.10f);
        }
        else if (spray.kind == ShipSprayKind::Stream)
        {
            sheet.rotation.x += t * 0.52f;
            sheet.scale.x *= 0.20f;
            sheet.scale.y *= 0.48f;
            sheet.scale.z *= 0.56f + t * 0.16f;
        }
        sheet.position.y -= (1.0f - rootBlend) * spray.height * 0.34f;
        sheet.softParticleLayer = 1.0f;
        append(sheet, selectedMeshKind, Origin::Particle, sourceOrdinal);

        if (hullSideSheet && !spray.landed &&
            (renderLod == 0 || (renderLod == 1 && strongDetailSheet)))
        {
            // The airborne side card needs a low, wet root at the waterline or
            // it reads as an unrelated translucent ribbon. Keep this layer
            // short and flat: it is the hull peeling water outward, not foam
            // stamped onto the persistent wake map.
            const float contactLife = 1.0f - SmoothStep01((t - 0.24f) / 0.58f);
            if (contactLife > 0.01f)
            {
                Object contactLip = sheet;
                contactLip.position.y = ShipPhysicsWaveHeightAt(
                    contactLip.position.x,
                    contactLip.position.z,
                    g_game.timeSeconds) + 0.010f;
                contactLip.rotation = {
                    -0.20f + spray.curl * 0.07f,
                    spray.yaw,
                    spray.side * -0.055f};
                contactLip.scale = {
                    spray.width * spray.taper * (0.72f + grow * 0.28f) * contactLife,
                    spray.height * (0.18f + grow * 0.16f) * contactLife,
                    spray.length * (0.52f + grow * 0.24f) * contactLife};
                contactLip.softParticleAge = Clamp01(0.025f + t * 0.34f);
                contactLip.softParticleStrength = 1.22f + spray.intensity * 0.16f;
                contactLip.softParticleLayer = 0.96f;
                append(contactLip, selectedMeshKind, Origin::Particle, sourceOrdinal);
            }
        }

        if (spray.kind == ShipSprayKind::Sheet && spray.bowRoot && !spray.landed)
        {
            const float bowLift = SmoothStep01((spray.bowLiftEnergy - 0.24f) / 0.58f);
            // The waterline root and the airborne lip have different jobs.
            // Keep a short, low root attached to the current bow pose while
            // the main sheet moves into world space and breaks into filaments.
            // This produces continuity without making the entire spray follow
            // the ship after emission.
            const float rootLife = 1.0f - SmoothStep01(
                (spray.age - (bowBreakSheet ? 0.075f : 0.18f)) /
                (bowBreakSheet ? 0.42f : 0.62f));
            if (rootLife > 0.01f)
            {
                Object waterlineRoot = sheet;
                waterlineRoot.effectAge = kHullWaterContactEffectAge;
                waterlineRoot.position = ShipVisualLocalToWorld(
                    spray.rootLocalPosition,
                    g_game.shipPosition,
                    g_game.shipYaw);
                waterlineRoot.position.y = ShipPhysicsWaveHeightAt(
                    waterlineRoot.position.x,
                    waterlineRoot.position.z,
                    g_game.timeSeconds) - 0.025f;
                waterlineRoot.rotation = {
                    -0.18f + spray.curl * 0.08f,
                    g_game.shipYaw - spray.side * XM_PIDIV2,
                    spray.side * -0.045f};
                waterlineRoot.scale = {
                    spray.width * spray.taper * (0.72f + grow * 0.28f) * rootLife,
                    spray.height * (0.20f + bowLift * 0.22f + grow * (0.16f + bowLift * 0.20f)) * rootLife,
                    spray.length * (0.64f + grow * 0.24f) * rootLife};
                waterlineRoot.softParticleAge = Clamp01(0.02f + t * 0.28f);
                waterlineRoot.softParticleStrength = 1.16f + spray.impactClass * 0.18f;
                waterlineRoot.softParticleLayer = 0.82f;
                append(waterlineRoot, selectedMeshKind, Origin::Particle, sourceOrdinal);

                // A second, shorter cross-facing root makes the attachment
                // legible from bow, side and elevated gameplay cameras.
                Object rootVolume = waterlineRoot;
                rootVolume.rotation.y += spray.side * 0.72f;
                rootVolume.position.y += spray.height * 0.055f;
                rootVolume.scale.x *= 0.68f;
                rootVolume.scale.y *= 0.76f + bowLift * 0.16f;
                rootVolume.scale.z *= 0.72f;
                rootVolume.softParticleAge = Clamp01(waterlineRoot.softParticleAge + 0.055f);
                rootVolume.softParticleStrength *= 0.88f;
                rootVolume.softParticleLayer = 0.48f;
                rootVolume.softParticleLodFade *= nearDetailFade;
                if (renderLod == 0)
                {
                    append(rootVolume, selectedMeshKind, Origin::Particle, sourceOrdinal);
                }
            }
        }

        if (spray.kind == ShipSprayKind::Sheet)
        {
            // Dense inner volume: smaller, darker and slightly behind the lip.
            // A shifted flipbook phase prevents its silhouette from matching
            // the bright surface layer exactly.
            if (renderLod == 0 && strongDetailSheet)
            {
                Object denseCore = sheet;
                denseCore.softParticleAge = Clamp01(t * 0.91f + 0.035f);
                denseCore.position.x -= std::sin(spray.yaw) * spray.length * 0.055f;
                denseCore.position.y -= spray.height * 0.055f;
                denseCore.position.z -= std::cos(spray.yaw) * spray.length * 0.055f;
                denseCore.rotation.y -= spray.side * 0.16f;
                denseCore.scale.x *= 0.66f;
                denseCore.scale.y *= 0.76f;
                denseCore.scale.z *= 0.72f;
                denseCore.softParticleLayer = 1.34f;
                append(denseCore, selectedMeshKind, Origin::Particle, sourceOrdinal);
            }

            if (renderLod == 0 && strongDetailSheet)
            {
                Object crossLayer = sheet;
                crossLayer.rotation.y += spray.side * (0.78f + spray.impactClass * 0.10f);
                crossLayer.rotation.z -= spray.side * 0.10f;
                crossLayer.scale.x *= 0.72f;
                crossLayer.scale.y *= 0.88f;
                crossLayer.scale.z *= 0.82f;
                crossLayer.softParticleLayer = 0.68f;
                crossLayer.softParticleLodFade *= mediumDetailFade;
                append(crossLayer, selectedMeshKind, Origin::Particle, sourceOrdinal);
            }

            const float cameraYaw = std::atan2(
                rebuildRenderEye.x - sheet.position.x,
                rebuildRenderEye.z - sheet.position.z);
            Object foamFacing = sheet;
            foamFacing.rotation.y = cameraYaw;
            foamFacing.rotation.x *= 0.52f;
            foamFacing.rotation.z += flutter * 0.08f;
            foamFacing.position.y += spray.height * 0.10f;
            foamFacing.scale.x *= 0.66f;
            foamFacing.scale.y *= 0.72f;
            foamFacing.scale.z *= 0.58f;
            foamFacing.softParticleLayer = 0.52f;
            foamFacing.softParticleLodFade *= nearDetailFade;
            if (renderLod == 0 && !bowBreakSheet && strongDetailSheet && detailSelector > 0.46f)
            {
                append(foamFacing, selectedMeshKind, Origin::Particle, sourceOrdinal);
            }

            // Low-density aerated shell grows around the sheet near its apex.
            // It is intentionally broader and phase-delayed, so the effect has
            // depth without reading as three coincident cards.
            const float shellLife = SmoothStep01((t - 0.12f) / 0.26f) *
                (1.0f - SmoothStep01((t - 0.82f) / 0.18f));
            const bool stormShell =
                g_game.stormOcean.stormIntensity > 0.48f && spray.intensity > 0.78f;
            if (renderLod == 0 && !bowBreakSheet && shellLife > 0.02f &&
                (stormShell || (spray.intensity > 0.94f && detailSelector > 0.70f)))
            {
                Object mistShell = foamFacing;
                mistShell.softParticleAge = Clamp01(t * 0.82f + 0.11f);
                mistShell.softParticleKind = static_cast<float>(
                    static_cast<int>(ShipSprayKind::Mist) + sprayAtlasVariant * 4 + (spray.side > 0.0f ? 32 : 0));
                mistShell.position.y += spray.height * (0.12f + t * 0.08f);
                mistShell.rotation.y += spray.side * 0.24f;
                mistShell.rotation.z -= spray.side * 0.06f;
                mistShell.scale.x *= 1.34f + t * 0.18f;
                mistShell.scale.y *= 1.16f + t * 0.22f;
                mistShell.scale.z *= 1.18f;
                mistShell.softParticleLayer = 0.18f + shellLife * 0.10f;
                mistShell.softParticleLodFade *= nearDetailFade;
                append(mistShell, selectedMeshKind, Origin::Particle, sourceOrdinal);
            }
        }
        else if (renderLod == 0 && spray.kind == ShipSprayKind::Stream && spray.intensity > 0.72f)
        {
            Object crossThread = sheet;
            crossThread.rotation.y += XM_PIDIV2;
            crossThread.scale.x *= 0.62f;
            crossThread.scale.y *= 0.86f;
            crossThread.scale.z *= 0.78f;
            crossThread.softParticleLayer = 0.54f;
            crossThread.softParticleLodFade *= nearDetailFade;
            append(crossThread, selectedMeshKind, Origin::Particle, sourceOrdinal);
        }
        else if (renderLod == 0 && spray.kind == ShipSprayKind::Mist && spray.intensity > 0.82f)
        {
            Object mistCross = sheet;
            mistCross.rotation.y += XM_PIDIV2;
            mistCross.scale.x *= 0.84f;
            mistCross.softParticleLayer = 0.40f;
            mistCross.softParticleLodFade *= nearDetailFade;
            append(mistCross, selectedMeshKind, Origin::Particle, sourceOrdinal);
        }
    }
}

// Shared original OwnShip station traversal, including skipped visits. The
// caller owns materialization; this never installs, fires or repairs anything.
template<class Visit,class Chest,class Cannon>
inline void EmitWorldMapOwnShipStationVisitsCpu(Visit&& visit,Chest&& chest,Cannon&& cannon)
{
    for(size_t ordinal=0;ordinal<g_game.shipStations.size();++ordinal) {
        const auto& station=g_game.shipStations[ordinal];
        const bool available=station.area==ShipArea::Deck && IsShipStationAvailableForCurrentHull(station);
        visit(ordinal,station,available);
        if(!available)continue;
        chest(ordinal,station);
        if(station.kind==ShipStationKind::Cannon)cannon(ordinal,station);
    }
}
#include "rendering/ships/pirate_ship_storm_rig_local.h"
void RebuildDynamicScene(float timeSeconds)
{
    // First-person/menu branches may skip actor drawing entirely. Never leave
    // a previous frame's visual attachment marked as currently submitted.
    InvalidatePolygonRenderedAttachments();
    TownRebuildPhaseTimer rebuildTimer(g_townPerfEnabled);
    TownGroundTriangleCache::BeginRebuild(
        TownGroundTriangleCache::Requested() && (TownPerformanceFeatureScope() || TownDirectCpuVisualScope()),
        g_goldenwakeRawHeightGeneration);
    g_dynamicObjects.clear(); g_playerShadowObjects.clear();
    g_game.playerRenderedBladeValid = false;
    BeginHumanoidSkinningFrame();
    Nightwatch::Begin();
    if(PiratePrologue::Active())GullhookArt::Begin();
    g_waterObjects.clear();
    g_shorelineDecalObjects.clear();
    g_staticObjects.clear();
    size_t dynamicReserve = 192 + g_game.shipStations.size() * 3 + g_game.footUnits.size() * 5;
    if (g_game.scene == SceneKind::WorldMap)
    {
        dynamicReserve += g_shipDeckObjects.size() +
            g_game.captains.size() +
            g_game.pirateGrids.size() +
            g_game.projectiles.size() +
            g_game.effects.size();
        for (const WorldIslandInstance& instance : g_worldIslandInstances)
        {
            dynamicReserve += instance.previewObjects.size();
        }
    }
    g_dynamicObjects.reserve(dynamicReserve);
    g_waterObjects.reserve(4);
    g_shorelineDecalObjects.reserve(g_game.scene == SceneKind::WorldMap ? 32 : 16);
    g_game.nearbyIslandIndex = -1;

    rebuildTimer.Next(TownRebuildPhase::LocalScene);
    if (IsLocalCombatScene())
    {
        const bool physicalShipScene = g_game.scene == SceneKind::ShipDeck;
        if (physicalShipScene)
        {
            NormalizeSailRuntimeState();
            ShipStormRig::RefreshLocalShip(CurrentSailVisualFill(),g_game.fixedShipSailOpen);
        }
        const bool deckArea = g_game.shipArea == ShipArea::Deck;

        if (physicalShipScene && deckArea)
        {

            Object sea;
            sea.mesh = g_seaMesh;
            sea.position = {0.0f, -0.18f, -1.0f};
            sea.scale = {0.42f, 1.0f, 0.42f};
            AddOuterSeaObject(sea.position, -0.28f);
            g_waterObjects.push_back(sea);

            if (IsShipBattleActive())
            {
                for (int i = 0; i < kMaxShipBattleEnemyShips; ++i)
                {
                    const ShipBattleEnemyShip* enemy = ActiveShipBattleEnemy(i, g_game);
                    if (!enemy || NavalEnemyFullySubmerged(*enemy))
                    {
                        continue;
                    }

                    PirateGraphicsDX11::GroupScope showcaseEnemy(g_dynamicObjects,PirateGraphics::RenderGroup::OtherShip);
                    Object enemyShip;
                    enemyShip.mesh = enemy->faction == ShipEncounterFaction::Merchant ? g_merchantShipMesh : g_captainShipMesh;
                    const float bob = ShipBattleWaveBob(enemy->bobSeed, timeSeconds);
                    const float sink = NavalSinkingDepth(*enemy);
                    enemyShip.position = {enemy->position.x, -1.36f + bob - sink, enemy->position.z};
                    const float faceYaw = enemy->side == BroadsideSide::Port ? XM_PIDIV2 : -XM_PIDIV2;
                    enemyShip.rotation = NavalEnemyRenderRotation(*enemy);
                    enemyShip.rotation.y = faceYaw;
                    const float supportScale = enemy->role == EnemyShipRole::Support ? 1.42f : 1.65f;
                    enemyShip.scale = ApplyEditorScale({supportScale, supportScale, supportScale}, EditorTarget::EnemyShip);
                    g_dynamicObjects.push_back(enemyShip);
            for (int gun=0;gun<std::clamp(enemy->cannons,0,4);++gun)
                for (int side : {-1,1})
                    AddNavalCannonMount(NavalEnemyCannonBase(*enemy,gun,static_cast<float>(side)),
                        static_cast<float>(side)*XM_PIDIV2,i,static_cast<uint64_t>(gun),
                        static_cast<float>(side),NavalCannonEnemyWorldMatrix(*enemy));
                    Object factionFlag = enemyShip;
                    factionFlag.mesh = enemy->faction == ShipEncounterFaction::Merchant
                        ? g_merchantShipFlagMesh
                        : g_pirateShipFlagMesh;
                    g_dynamicObjects.push_back(factionFlag);

                }
            }
        }

        const auto showcaseAttachmentsStart=g_dynamicObjects.size();
        for (size_t stationIndex = 0; stationIndex < g_game.shipStations.size(); ++stationIndex)
        {
            if (!physicalShipScene)
            {
                break;
            }
            const ShipStation& station = g_game.shipStations[stationIndex];
            if (station.area != g_game.shipArea || !IsShipStationAvailableForCurrentHull(station))
            {
                continue;
            }
            AddAuthoredShipChest(station);
            if (station.kind == ShipStationKind::Cannon)
            {
                AddNavalCannonMount(station.position,station.yaw,-1,station.stableId,
                    station.position.x < 0 ? -1.0f : 1.0f,XMMatrixIdentity());
            }
        }

        if (physicalShipScene && deckArea)
        {
            AddShipBreachVisuals(false);
            PirateGraphicsDX11::TagRange(g_dynamicObjects,showcaseAttachmentsStart,PirateGraphics::RenderGroup::OwnShip);

            for (const DeckHazard& hazard : g_game.deckHazards)
            {
                const float life = 1.0f - Clamp01(hazard.age / std::max(hazard.duration, 0.001f));
                if (life <= 0.0f)
                {
                    continue;
                }

                // Fire hazards are rendered by the depth-aware volume pass.
                // Keep the legacy card/box path only for smoke until the
                // separate smoke field is promoted in a later phase.
                if (hazard.kind == DeckHazardKind::Fire)
                {
                    continue;
                }

                Object hazardObject;
                hazardObject.mesh = g_deckSmokeMesh;
                hazardObject.position = hazard.position;
                hazardObject.position.y = DeckGroundY() + 0.18f;
                hazardObject.rotation = {
                    0.0f,
                    timeSeconds * 0.45f + hazard.position.x,
                    0.0f};
                const float flicker = 0.88f + std::sin(timeSeconds * 7.0f + hazard.position.x * 1.7f) * 0.12f;
                const float size = hazard.radius * 0.82f * (0.45f + life * 0.55f);
                const EditorTarget hazardTarget = EditorTarget::Smoke;
                ApplyEditorRouteMotion(hazardObject, hazardTarget, timeSeconds, hazard.position.x * 0.71f + hazard.position.z * 0.37f);
                hazardObject.scale = ApplyEditorScale({
                    size * flicker,
                    size * 1.35f,
                    size}, hazardTarget);
                g_dynamicObjects.push_back(hazardObject);
            }

            if (g_game.shipBattleArrowWarning > 0.0f)
            {
                Object warning;
                warning.mesh = g_attackWarningMesh;
                warning.position = g_game.shipBattleArrowWarningPosition;
                warning.position.y = DeckGroundY() + 0.12f;
                warning.rotation = {0.0f, timeSeconds * 8.0f, 0.0f};
                const float pulse = 0.70f + std::sin(timeSeconds * 18.0f) * 0.18f;
                warning.scale = {pulse * 0.72f, pulse * 0.72f, pulse * 0.72f};
                warning.alphaBlended = true;
                g_dynamicObjects.push_back(warning);
            }
        }

        const auto showcaseCrewStart=g_dynamicObjects.size();
        const int visibleCrew = physicalShipScene
            ? std::min(g_game.crew.sailors, static_cast<int>(g_game.deckCrewPositions.size()))
            : 0;
        for (int i = 0; i < visibleCrew; ++i)
        {
            const CrewMember& member = g_game.crewMembers[static_cast<size_t>(i)];
            if (!member.aboardShip || member.returningToShip ||
                (IsShipBattleActive() && (member.health <= 0 || HasAliveAllyFootUnitForCrew(i))))
            {
                continue;
            }
            XMFLOAT3 crewPosition = g_game.deckCrewPositions[static_cast<size_t>(i)];
            const float crewYaw = member.deckMoving ? member.deckYaw : std::sin(timeSeconds + static_cast<float>(i)) * 0.4f;
            const float weakScale = member.health <= 0 ? 0.55f : (member.hunger < 0.18f ? 0.82f : 1.0f);
            const float crewSize=PiratePrologue::Active() && i<2?GullhookArt::CrewSize(i):kCrewVisualScale;
            const XMFLOAT3 crewScale{crewSize, crewSize * weakScale, crewSize};
            crewPosition.y += CharacterVisualRootLift(crewScale.y);
            AddCubeRigAmbientCrewObjects(
                i,
                crewPosition,
                crewYaw,
                crewScale,
                timeSeconds,
                member.deckMoving,
                member.deckMoveAnim);
        }

        if(!PirateControlledCreature::OwnsPlayer()) {
            const XMFLOAT3 captainPosition = CaptainVisualBasePosition();
            const float actionYaw = PlayerRenderActionYaw();
            const XMFLOAT3 captainScale{kCaptainVisualScale, kCaptainVisualScale, kCaptainVisualScale};
            AddCubeRigCaptainObjects(
                captainPosition,
                actionYaw,
                captainScale,
                timeSeconds,
                g_game.playerMoving,
                g_game.firstPerson);
        }
        PirateGraphicsDX11::TagRange(g_dynamicObjects,showcaseCrewStart,PirateGraphics::RenderGroup::Actors);
        AddPlayerLanternObject(timeSeconds);

        if (g_game.playerGrappleActive || g_game.playerGrappleFiring || g_game.playerGrappleRetracting)
        {
            AddPlayerGrappleObjects();
        }

        if (deckArea)
        {
            for (FootUnit& unit : g_game.footUnits)
            {
                PirateGraphicsDX11::GroupScope showcaseUnit(g_dynamicObjects,PirateGraphics::RenderGroup::Actors);
                if (!unit.alive && !CubeRigFootUnitDeathVisible(unit))
                {
                    continue;
                }
                if (unit.team == UnitTeam::Ally && unit.followGrappleActive)
                {
                    AddGrappleLineObjects(
                        {unit.followGrappleStart.x, DeckGroundY() + 0.72f, unit.followGrappleStart.z},
                        {unit.position.x, DeckGroundY() + 0.72f, unit.position.z},
                        0.18f);
                }

                Object unitObject;
                unitObject.mesh = g_primitiveHostileMesh;
                const RenderMesh* armMesh = &g_trollArmMesh;
                const RenderMesh* legMesh = &g_trollLegMesh;
                bool unitHasMelee = true;
                bool unitHasRanged = FootUnitHasRenderableRangedWeapon(unit);
                int unitMeleeItemIndex = FootUnitMeleeDisplayItemIndex(unit.kind, unit.tier);
                int unitRangedItemIndex = unitHasRanged ? FootUnitRangedDisplayItemIndex(unit.kind, unit.tier) : -1;
                if (unit.kind == FootUnitKind::TrainingDummy)
                {
                    unitObject.mesh = g_trainingDummyMesh;
                    unitObject.position = unit.position;
                    unitObject.position.y = DeckGroundY() + 0.96f;
                    unitObject.rotation = {FootUnitRenderLean(unit), CharacterRenderYaw(FootUnitRenderYaw(unit)), 0.0f};
                    unitObject.scale = {1.0f, 1.0f, 1.0f};
                    g_dynamicObjects.push_back(unitObject);
                    continue;
                }
                if (unit.team == UnitTeam::Ally && unit.crewIndex >= 0 && unit.crewIndex < static_cast<int>(g_crewCubeRigMeshes.size()))
                {
                    const Equipment& eq = g_game.crewEquipment[static_cast<size_t>(unit.crewIndex)];
                    unitHasMelee = eq.melee >= 0 && Item(eq.melee).kind == ItemKind::Melee;
                    unitHasRanged = eq.ranged >= 0 && Item(eq.ranged).kind == ItemKind::Ranged;
                    unitMeleeItemIndex = eq.melee;
                    unitRangedItemIndex = eq.ranged;
                }
                else if (unit.kind == FootUnitKind::Troll)
                {
                    unitObject.mesh = g_trollMesh;
                    armMesh = &g_trollArmMesh;
                    legMesh = &g_trollLegMesh;
                    unitHasRanged = false;
                    unitMeleeItemIndex = FootUnitMeleeDisplayItemIndex(unit.kind, unit.tier);
                    unitRangedItemIndex = -1;
                }
                unitObject.position = unit.position;
                unitObject.position.y = DeckGroundY();
                unitObject.rotation = {FootUnitRenderLean(unit), CharacterRenderYaw(FootUnitRenderYaw(unit)), 0.0f};
                float unitScale = IsMonsterKind(unit.kind) ? MonsterProfile(unit.kind).renderScale :
                    (unit.kind == FootUnitKind::Troll ? 1.02f : (unit.kind == FootUnitKind::PirateBrute ? 0.57f : 0.48f));
                if (unit.kind == FootUnitKind::PirateRaider)
                {
                    unitScale = 0.44f;
                }
                else if (unit.kind == FootUnitKind::PirateSaboteur)
                {
                    unitScale = 0.51f;
                }
                unitObject.scale = ApplyEditorScale({unitScale, unitScale, unitScale}, EditorTarget::Crew);
                unitObject.position.y += FootUnitPostureBreakGroundOffset(unit, unitScale);
                if (unit.kind != FootUnitKind::Troll)
                {
                    unitObject.position.y += CharacterVisualRootLift(unitObject.scale.y);
                }
                if (AddCubeRigFootUnitObjects(
                        unit,
                        unitObject.position,
                        unit.yaw,
                        unitObject.scale,
                        timeSeconds,
                        unitHasMelee,
                        unitHasRanged,
                        unitMeleeItemIndex) ||
                    AddCubeRigRangedFootUnitObjects(
                        unit,
                        unitObject.position,
                        unit.yaw,
                        unitObject.scale,
                        timeSeconds,
                        unitHasRanged,
                        unitRangedItemIndex))
                {
                    continue;
                }
                if (CubeRigFootUnitBaseCandidate(unit))
                {
                    continue;
                }
                g_dynamicObjects.push_back(unitObject);
                AddTrollCueObjects(unit, unitObject.position, unitScale, timeSeconds);
                if (unit.kind == FootUnitKind::Troll)
                {
                    AddTrollAnimatedLimbs(unit, unitObject.position, unitObject.scale, timeSeconds, unitMeleeItemIndex);
                    continue;
                }
                AddAnimatedCharacterLimbs(
                    *armMesh,
                    *legMesh,
                    unitObject.position,
                    unit.yaw,
                    unitObject.scale,
                    unit.moving ? unit.moveAnim : 0.0f,
                    unit.meleeAnim,
                    unit.rangedAnim,
                    unitHasMelee,
                    unitHasRanged,
                    unit.meleeCrit,
                    unit.attackVariant,
                    MeleeWeaponFamily(unitHasMelee && IsValidItemIndex(unitMeleeItemIndex) ? Item(unitMeleeItemIndex) : kItems[0], unitHasMelee),
                    0.34f,
                    FootUnitBasicAttackProgress(unit),
                    unitMeleeItemIndex,
                    unitRangedItemIndex,
                    false,
                    0.0f,
                    0.0f,
                    0.0f,
                    FootUnitRangedAimBlend(unit) > 0.0f,
                    FootUnitRangedAimBlend(unit),
                    0.0f,
                    -1.0f,
                    PlayerWeaponAction::Normal,
                    &unit.weaponTrail);
            }

            for (const FootShot& shotData : g_game.footShots)
            {
                AddFootShotVisual(shotData, timeSeconds, 0.0f);
            }
        }

        for (const HitEffect& effect : g_game.effects)
        {
            if (AddTrollImpactEffectObjects(effect, timeSeconds))
            {
                continue;
            }
            if (AddRangedEffectObjects(effect, timeSeconds))
            {
                continue;
            }
            if (AddElementalHitEffectObjects(effect, timeSeconds))
            {
                continue;
            }
            if (AddCombatHitEffectObjects(effect, timeSeconds))
            {
                continue;
            }
            if (AddGeneralCombatEffectObjects(effect, timeSeconds))
            {
                continue;
            }
            const float t = Clamp01(effect.age / std::max(effect.duration, 0.001f));
            Object spark;
            spark.mesh = effect.style == HitEffectStyle::Parry ? g_parryFlashMesh : g_combatImpactCoreMesh;
            spark.position = effect.position;
            spark.rotation = effect.style == HitEffectStyle::Parry
                ? XMFLOAT3{0.0f, CharacterRenderYaw(g_game.camera.yaw), t * 0.35f}
                : XMFLOAT3{timeSeconds * 4.0f, timeSeconds * 8.0f, 0.0f};
            const float size = effect.scale * (effect.style == HitEffectStyle::Parry
                ? (0.70f + t * 0.55f) * (1.0f - SmoothStep01(t))
                : (1.0f - t));
            ApplyEditorRouteMotion(spark, EditorTarget::HitSpark, timeSeconds, effect.position.x * 0.41f + effect.position.z * 0.23f + effect.age * 2.0f);
            spark.scale = ApplyEditorScale({size, size, size}, EditorTarget::HitSpark);
            g_dynamicObjects.push_back(spark);
            if (effect.style == HitEffectStyle::Parry)
            {
                Object ring = spark;
                ring.mesh = g_parryRingMesh;
                ring.rotation.z = -t * 0.52f;
                const float ringSize = effect.scale * (0.55f + t * 1.30f) * (1.0f - t);
                ring.scale = {ringSize, ringSize, ringSize};
                g_dynamicObjects.push_back(ring);
            }
        }
        for (const ExplosionEffect& explosion : g_game.explosions)
        {
            AddExplosionEffectObjects(explosion, timeSeconds);
        }
        AddExplosionParticleObjects(timeSeconds);
        AddTrollRockProjectileObjects(timeSeconds);
        AddMonsterSpellObjects(timeSeconds);
        AddPlayerThrowableObjects(timeSeconds);
        AddFirstPersonWeapon();
        AddWeaponTrailRenderObjects();
        return;
    }

    rebuildTimer.Next(TownRebuildPhase::Islands);
    const auto originalSea25t=PirateRender::EmitOriginalWorldMapSeaObject25t(
        PirateControlledCreature::OwnsPlayer()?PirateControlledCreature::FocusPosition():g_game.shipPosition);
    Object sea;
    sea.mesh = g_worldSeaMesh;
    sea.position = originalSea25t.object.position;
    // Both use the actual shared Object scalar declarations/initializers.
    if(!PirateRender::SameOriginalObjectMaterializationCpu41(
        PirateRender::CaptureOriginalObjectMaterializationCpu41(sea),originalSea25t.object))
        throw std::runtime_error("Original WorldMap sea scalar materialization changed.");
    if (!PirateColossusTest::active || !PirateColossusTest::inspectSeabed)
        g_waterObjects.push_back(sea);
    AddColossusTestSceneObjects();
    AddSkyRavagerSceneObjects();

    XMFLOAT3 streamFocus = g_game.shipPosition;
    if (g_game.mode == PlayerMode::IslandWalk || g_game.mode == PlayerMode::DeckWalk || g_game.mode == PlayerMode::Swimming)
    {
        streamFocus = CaptainWorldPosition();
    }
    if (PirateControlledCreature::OwnsPlayer()) streamFocus=PirateControlledCreature::FocusPosition();
    SceneRebuildObservation::DetailScope islandLoop(SceneRebuildObservation::DetailStage::IslandLoop);
    float nearestIslandDistanceSq = 99999.0f * 99999.0f;
    for (WorldIslandInstance& instance : g_worldIslandInstances)
    {
        if (instance.islandIndex < 0 || instance.islandIndex >= static_cast<int>(g_game.islands.size()))
        {
            continue;
        }
        const Island& island = g_game.islands[static_cast<size_t>(instance.islandIndex)];
        if (IslandOmittedForOceanInspection(island))
        {
            if (g_townPreview.worldInstance && g_townPreview.islandIndex == instance.islandIndex)
                DeactivateGoldenwakeWorldTavernCpuState();
            instance.streamed = false;
            continue;
        }
        const float shipDistanceSq = WorldIslandStreamDistanceSq(island,g_game.shipPosition);
        const float focusDistanceSq = WorldIslandStreamDistanceSq(island,streamFocus);
        const float distanceSq = PirateControlledCreature::OwnsPlayer()?focusDistanceSq:std::min(shipDistanceSq, focusDistanceSq);
        const float streamRadius = instance.streamed ? kWorldIslandUnloadRadius : kWorldIslandLoadRadius;
        instance.streamed = instance.assetsBuilt && distanceSq <= streamRadius * streamRadius;
        if (IsRebuiltGoldenwake(island))
        {
            if (instance.streamed) ActivateGoldenwakeWorldTavern(island,instance.islandIndex);
            else if (g_townPreview.worldInstance)
            {
                g_townPreview.enabled=false;g_townPreview.worldInstance=false;g_townLighting.active=false;
                DeactivateTownWorldLighting();
            }
        }
        if (!instance.streamed)
        {
            continue;
        }
        if (PirateRender::WorldIslandPreviewLoopEnabledCpu(
            instance.islandIndex, g_loadedWorldIslandInteractions,
            IsFormalExplorationIsland(island)))
        {
            std::size_t hostileSlot=0;
            for (size_t previewIndex = 0; previewIndex < instance.previewObjects.size(); ++previewIndex)
            {
                if(instance.skyHostilesActivated && hostileSlot<instance.skyHostilePreviews.size() &&
                    instance.skyHostilePreviews[hostileSlot].objectIndex==previewIndex)
                {
                    const auto slot=int(hostileSlot++);
                    const auto unit=std::find_if(g_game.footUnits.begin(),g_game.footUnits.end(),[&](const FootUnit& actor) {
                        return actor.skyIslandIndex==instance.islandIndex && actor.skyIslandPreviewSlot==slot;
                    });
                    if(unit!=g_game.footUnits.end()) {
                        if(unit->alive && unit->health>0) {
                            auto object=instance.previewObjects[previewIndex];
                            object.position=unit->position;
                            object.predatorTarget=IsHostileToCrew(*unit);
                            g_dynamicObjects.push_back(std::move(object));
                        }
                        continue;
                    }
                }
                const int resourceIndex = previewIndex < instance.previewResourceIndices.size()
                    ? instance.previewResourceIndices[previewIndex]
                    : -1;
                if (!PirateRender::WorldIslandPreviewObjectEnabledCpu(
                    resourceIndex, island.resources.size(),
                    [&](std::size_t index) { return island.resources[index].collected; }))
                {
                    continue;
                }
                g_dynamicObjects.push_back(instance.previewObjects[previewIndex]);
            }
        }
        const float nearbyRadius = island.radius + 14.0f;
        if (shipDistanceSq < nearbyRadius * nearbyRadius && shipDistanceSq < nearestIslandDistanceSq)
        {
            nearestIslandDistanceSq = shipDistanceSq;
            g_game.nearbyIslandIndex = instance.islandIndex;
        }
        const float shorelineRadius = island.radius + kWorldIslandShorelineApproachPadding;
        if ((PirateControlledCreature::OwnsPlayer()?focusDistanceSq:shipDistanceSq) < shorelineRadius * shorelineRadius)
        {
            AddIslandShorelineDecals(instance);
        }
    }
    islandLoop.Finish();
    if(PiratePrologue::Active()){
        PiratePrologue::AddCompanions();
        PiratePrologue::AddTalisman();
        PiratePrologue::AddAbyss();
        PiratePrologue::DrawRiders();
    }
    rebuildTimer.Next(TownRebuildPhase::PrepareInteractions);
    const int prepareRequest = PirateRender::WorldMapRebuildInteractionRequestCpu(
        g_game.autoLoadedWorldIslandIndex, g_loadedWorldIslandInteractions,
        g_game.islands.size(), IsWorldIslandWalk());
    if (prepareRequest != -2) PrepareWorldIslandInteractions(prepareRequest);

    const float wreckAge=PiratePrologue::WreckAge();

    const XMMATRIX shipWorldMatrix = WreckRenderWorld(ShipVisualWorldMatrix(g_game.shipPosition, g_game.shipYaw));

    rebuildTimer.Next(TownRebuildPhase::TownNotices);
    AddTownAssetPreview();

    rebuildTimer.Next(TownRebuildPhase::SoftLadders);
    const float fixedRigFill = CurrentSailVisualFill();
    const XMFLOAT3 rigVelocity{g_game.shipVelocity.x,0,g_game.shipVelocity.y};
    const auto ownRigWind=ShipStormRig::Resolve(g_game.shipPosition,rigVelocity,shipWorldMatrix,
        g_game.fixedShipSailOpen,fixedRigFill,.314159f);
    TownLadderDeferredUpdate::Schedule();
    rebuildTimer.Next(TownRebuildPhase::OwnShip);
    const auto showcaseOwnStart=g_dynamicObjects.size();
    const auto displayHull=XMMatrixScaling(kFixedShipAssetScale,kFixedShipAssetScale,kFixedShipAssetScale)*shipWorldMatrix;
    if(wreckAge<4.f && !Nightwatch::Ship(Tidebreak::Active()?Nightwatch::Asset::Rex:Nightwatch::Asset::Bell,displayHull,0,.31f))
    {
        for (const Object& deckObject : g_shipDeckObjects)
        {
            if (!ShipBoardingMeshVisible(deckObject.mesh)) continue;
            const PirateRender::FixedShipRigInputs rig{fixedRigFill,g_game.shipRudder,
                g_game.fixedShipSailOpen,g_game.timeSeconds,g_game.windGust,ShipBoardingRenderState(0),g_ownShipHullKind};
            const auto full=PirateRender::BuildFixedShipRenderOriginalObjectCpu45(
                PirateRender::CaptureOriginalObjectMaterializationCpu41(deckObject),
                deckObject.mesh.authoredSurface ? std::string_view(deckObject.mesh.authoredSurface->sourceName) : std::string_view{},
                rig,shipWorldMatrix);
            auto shipObject=PirateRender::MaterializeOriginalObjectCpu41(deckObject,full);
            shipObject.mesh.stormRig=ownRigWind;
            if(Tidebreak::Active())Tidebreak::Cloth::Apply(shipObject.mesh,0);
            g_dynamicObjects.push_back(std::move(shipObject));
        }

        EmitWorldMapOwnShipStationVisitsCpu([](size_t,const ShipStation&,bool){},
            [&](size_t,const ShipStation& station){AddAuthoredShipChest(station,&shipWorldMatrix);},
            [&](size_t,const ShipStation& station) {
                if (!OwnShipIsWarship()) AddNavalCannonMount(station.position,station.yaw,-1,station.stableId,
                    station.position.x < 0 ? -1.0f : 1.0f,shipWorldMatrix);
            });

        if(wreckAge<0.f)AddShipBreachVisuals(true);
    }

    PirateGraphicsDX11::TagRange(g_dynamicObjects,showcaseOwnStart,PirateGraphics::RenderGroup::OwnShip);
    rebuildTimer.Next(TownRebuildPhase::PickupsLoot);
    const auto& deathDropGeometry =
        PirateRender::WorldMapDeathDropOriginalGeometryStorageCpu<CpuMesh>();
    if (!deathDropGeometry)
        throw std::runtime_error("WorldMap death-drop CPU source was not rebuilt.");
    const XMFLOAT3 deathDropPlayerPosition = ProgressionPlayerWorldPosition();
    const auto deathDropOriginals = PirateRender::EmitWorldMapDeathDropOriginalObjectsCpu(
        *deathDropGeometry, g_game.deathDropBags, g_game.worldSeed,
        {deathDropPlayerPosition.x, deathDropPlayerPosition.y, deathDropPlayerPosition.z},
        timeSeconds,
        [](std::size_t index) {
            const XMFLOAT3 position = DeathDropVisualPosition(static_cast<int>(index));
            return std::array<float, 3>{position.x, position.y, position.z};
        });
    for (const auto& original : deathDropOriginals)
    {
        Object object;
        object.mesh = original.part == PirateRender::WorldMapDeathDropPartCpu::Chest
            ? g_lootChestMesh : g_islandMarkerMesh;
        if(!original.materialization43)throw std::runtime_error("Original death-drop full Object producer is Missing.");
        object=PirateRender::MaterializeOriginalObjectCpu41(std::move(object),*original.materialization43);
        g_dynamicObjects.push_back(object);
    }
    const bool showWorldIslandInteractions =
        g_loadedWorldIslandInteractions >= 0 &&
        g_loadedWorldIslandInteractions < static_cast<int>(g_game.islands.size()) &&
        (IsWorldIslandWalk() || g_game.autoLoadedWorldIslandIndex == g_loadedWorldIslandInteractions);
    if (showWorldIslandInteractions)
    {
        for (const SceneBreakableBarrel& barrel : g_game.sceneBreakableBarrels)
        {
            if (!barrel.destroyed)
            {
                g_dynamicObjects.push_back(MakeSceneBreakableBarrelObject(barrel));
            }
        }
        const auto pickupLootPlacements = CaptureWorldPickupLootPlacementsCpu(true, timeSeconds);
        for (const auto& placement : pickupLootPlacements.objects)
        {
            Object object;
            using Kind = PirateRender::WorldPickupLootMeshCpu;
            switch (placement.selectedMesh)
            {
            case Kind::QuestMarker:
                if (PiratePrologue::Active() && placement.itemIndex==kGangTokenItemIndex &&
                    PiratePrologue::Stage()==4) continue;
                object.mesh = g_islandMarkerMesh; break;
            case Kind::CoinMarker: object.mesh = g_coinMarkerMesh; break;
            case Kind::TradeGood: object.mesh = g_tradeGoodPickupMesh; break;
            case Kind::Food: object.mesh = g_foodPickupMesh; break;
            case Kind::Lantern: object.mesh = g_lanternMesh; break;
            case Kind::ItemDisplay: object.mesh = ItemDisplayMesh(placement.itemIndex); break;
            case Kind::ItemPickup: object.mesh = g_itemPickupMesh; break;
            case Kind::LootChest:
                if(PiratePrologue::Active() && PiratePrologue::Auto() && PiratePrologue::Stage()==4)continue;
                object.mesh = g_lootChestMesh; break;
            case Kind::LootTierMarker:
                if(PiratePrologue::Active() && PiratePrologue::Auto() && PiratePrologue::Stage()==4)continue;
                object.mesh = g_lootTierMarkerMeshes[static_cast<std::size_t>(placement.tier - 1)];
                break;
            }
            if(!placement.materialization43)throw std::runtime_error("Original pickup/loot full Object producer is Missing.");
            object=PirateRender::MaterializeOriginalObjectCpu41(std::move(object),*placement.materialization43);
            g_dynamicObjects.push_back(object);
        }

        rebuildTimer.Next(TownRebuildPhase::ShopsGuides);
        for (int i = 0; i < g_game.sceneShopCount; ++i)
        {
            const float shopScale = g_game.sceneShopScales[static_cast<size_t>(i)];
            const auto& shopDoorGeometry =
                PirateRender::WorldMapShopDoorOriginalGeometryStorageCpu<CpuMesh>();
            if (!shopDoorGeometry)
                throw std::runtime_error("WorldMap shop-door CPU source was not rebuilt.");
            const auto doorOriginal = PirateRender::EmitWorldMapShopDoorOriginalCpu(
                *shopDoorGeometry, i, shopScale,
                g_game.sceneShopYaws[static_cast<size_t>(i)],
                [](int index) { return IsShopDoorOpen(index); },
                []() { return SceneUsesRebuiltGoldenwakeShops(); },
                [](int index) {
                    const XMFLOAT3 position = ShopDoorPosition(index);
                    return std::array<float, 3>{position.x, position.y, position.z};
                },
                [](const std::array<float, 3>& position) {
                    return SceneVisualGroundY(
                        XMFLOAT3{position[0], position[1], position[2]});
                });
            if (doorOriginal)
            {
                Object door;
                door.mesh = g_shopDoorMesh;
                door=PirateRender::MaterializeOriginalObjectCpu41(std::move(door),doorOriginal->originalObject79o);
                g_dynamicObjects.push_back(door);
            }

            const auto merchantInput = WorldMerchantHumanInputsCpu(i, timeSeconds);
            const XMFLOAT3 merchantPosition = merchantInput.groundPosition;
            AddCubeRigSceneHumanObjects(
                g_merchantCubeRigMeshes,
                merchantPosition,
                merchantInput.yaw,
                merchantInput.scale,
                timeSeconds,
                merchantInput.attention,
                merchantInput.phase);

            Object merchantMarker;
            const auto merchantMarkerInput = WorldMerchantMarkerInputsCpu(i, timeSeconds, merchantInput);
            merchantMarker.mesh = g_merchantShopMarkerMeshes[static_cast<std::size_t>(merchantMarkerInput.selectedKind)];
            merchantMarker=PirateRender::MaterializeOriginalObjectCpu41(std::move(merchantMarker),
                PirateRender::CaptureWorldSceneHumanMarkerObjectCpu79o(merchantMarkerInput));
            g_dynamicObjects.push_back(merchantMarker);
        }

        AddHarborCourierDispatcherDynamicObjects(timeSeconds);
        AddQuestCourierContactDynamicObjects(timeSeconds);

        rebuildTimer.Next(TownRebuildPhase::Recruits);
        for (int i = 0; i < static_cast<int>(g_game.sceneRecruits.size()); ++i)
        {
            const SceneRecruit& recruit = g_game.sceneRecruits[static_cast<size_t>(i)];
            if (recruit.hired)
            {
                continue;
            }
            const size_t recruitMeshIndex = static_cast<size_t>(i % static_cast<int>(g_recruitCubeRigMeshes.size()));
            const auto recruitInput = WorldRecruitHumanInputsCpu(i, timeSeconds);
            const XMFLOAT3 recruitGroundPosition = recruitInput.groundPosition;
            AddCubeRigSceneHumanObjects(
                    g_recruitCubeRigMeshes[recruitMeshIndex],
                    recruitGroundPosition,
                    recruitInput.yaw,
                    recruitInput.scale,
                    timeSeconds,
                    recruitInput.attention,
                    recruitInput.phase);

            Object hireMarker;
            hireMarker.mesh = g_coinMarkerMesh;
            const auto hireMarkerInput = WorldRecruitMarkerInputsCpu(i, timeSeconds, recruitInput);
            hireMarker=PirateRender::MaterializeOriginalObjectCpu41(std::move(hireMarker),
                PirateRender::CaptureWorldSceneHumanMarkerObjectCpu79o(hireMarkerInput));
            g_dynamicObjects.push_back(hireMarker);
        }

        rebuildTimer.Next(TownRebuildPhase::FootActors);
        for (std::size_t footOrdinal = 0; footOrdinal < g_game.footUnits.size(); ++footOrdinal)
        {
            FootUnit& unit = g_game.footUnits[footOrdinal];
            if (!WorldMapFootActorSelectedCpu(unit))
            {
                continue;
            }
            AddPlayerMeleeSoftLockMarker(unit, timeSeconds);
            if (unit.team == UnitTeam::Ally && unit.followGrappleActive)
            {
                AddGrappleLineObjects(
                    {unit.followGrappleStart.x, SceneVisualGroundY(unit.followGrappleStart) + 0.72f, unit.followGrappleStart.z},
                    {unit.position.x, unit.position.y + 0.72f, unit.position.z},
                    0.18f);
            }
            const auto selected = ResolveWorldMapFootActorSelectionCpu(unit, footOrdinal, timeSeconds);
            using FootShape = PirateRender::WorldMapFootActorLegacyShapeCpu;
            Object unitObject;
            switch (selected.legacyShape)
            {
            case FootShape::Troll: unitObject.mesh = g_trollMesh; break;
            case FootShape::Crab: unitObject.mesh = g_crabMesh; break;
            case FootShape::Seabird: unitObject.mesh = g_seabirdMesh; break;
            default: unitObject.mesh = g_primitiveHostileMesh; break;
            }
            unitObject=PirateRender::MaterializeOriginalObjectCpu41(std::move(unitObject),
                PirateRender::MakeOriginalFreshOrdinaryObjectCpu43(selected.position,selected.rotation,selected.scale));
            unitObject.predatorTarget=IsHostileToCrew(unit) && unit.health>0;
            const RenderMesh* armMesh = &g_trollArmMesh;
            const RenderMesh* legMesh = &g_trollLegMesh;
            const bool unitHasMelee = selected.hasMelee;
            const bool unitHasRanged = selected.hasRanged;
            const int unitMeleeItemIndex = selected.meleeItemIndex;
            const int unitRangedItemIndex = selected.rangedItemIndex;
            const float unitScale = selected.uneditedScale;
            if (selected.legacyShape == FootShape::Crab || selected.legacyShape == FootShape::Seabird)
            {
                g_dynamicObjects.push_back(unitObject);
                continue;
            }
            if (AddCubeRigFootUnitObjects(
                    unit,
                    unitObject.position,
                    unit.yaw,
                    unitObject.scale,
                    timeSeconds,
                    unitHasMelee,
                    unitHasRanged,
                    unitMeleeItemIndex) ||
                AddCubeRigRangedFootUnitObjects(
                    unit,
                    unitObject.position,
                    unit.yaw,
                    unitObject.scale,
                    timeSeconds,
                    unitHasRanged,
                    unitRangedItemIndex))
            {
                continue;
            }
            if (CubeRigFootUnitBaseCandidate(unit))
            {
                continue;
            }
            g_dynamicObjects.push_back(unitObject);
            AddTrollCueObjects(unit, unitObject.position, unitScale, timeSeconds);
            const auto predatorLimbStart=g_dynamicObjects.size();
            if (unit.kind == FootUnitKind::Troll)
            {
                AddTrollAnimatedLimbs(unit, unitObject.position, unitObject.scale, timeSeconds, unitMeleeItemIndex);
                TagPredatorGeometryObjects(predatorLimbStart,unitObject.predatorTarget);
                continue;
            }
            AddAnimatedCharacterLimbs(
                *armMesh,
                *legMesh,
                unitObject.position,
                unit.yaw,
                unitObject.scale,
                unit.moving ? unit.moveAnim : 0.0f,
                unit.meleeAnim,
                unit.rangedAnim,
                unitHasMelee,
                unitHasRanged,
                unit.meleeCrit,
                unit.attackVariant,
                MeleeWeaponFamily(unitHasMelee && IsValidItemIndex(unitMeleeItemIndex) ? Item(unitMeleeItemIndex) : kItems[0], unitHasMelee),
                0.34f,
                -1.0f,
                unitMeleeItemIndex,
                unitRangedItemIndex,
                false,
                0.0f,
                0.0f,
                0.0f,
                FootUnitRangedAimBlend(unit) > 0.0f,
                FootUnitRangedAimBlend(unit),
                0.0f,
                -1.0f,
                PlayerWeaponAction::Normal,
                &unit.weaponTrail);
            TagPredatorGeometryObjects(predatorLimbStart,unitObject.predatorTarget);
        }

        for (const FootShot& shotData : g_game.footShots)
        {
            AddFootShotVisual(shotData, timeSeconds, 1.17f);
        }
    }

    rebuildTimer.Next(TownRebuildPhase::Player);
    const auto showcasePlayerStart=g_dynamicObjects.size();
    if(wreckAge<0.f && !(PiratePrologue::Active() && PiratePrologue::Stage()==5 && PiratePrologue::PickupAge()<2.4f) && !PirateControlledCreature::OwnsPlayer()) {
        const XMFLOAT3 captainPosition = CaptainVisualBasePosition();
        const float captainYaw = g_game.mode == PlayerMode::ShipSteering ? g_game.shipYaw : PlayerRenderActionYaw();
        const XMFLOAT3 captainScale{kCaptainVisualScale, kCaptainVisualScale, kCaptainVisualScale};
        const bool cubeRigMoving = g_game.mode != PlayerMode::ShipSteering && g_game.playerMoving;
        AddCubeRigCaptainObjects(
            captainPosition,
            captainYaw,
            captainScale,
            timeSeconds,
            cubeRigMoving,
            g_game.firstPerson);
    }

    PirateGraphicsDX11::TagRange(g_dynamicObjects,showcasePlayerStart,PirateGraphics::RenderGroup::Actors);
    if(wreckAge<0.f)AddPlayerLanternObject(timeSeconds);
    if (wreckAge<0.f && (g_game.playerGrappleActive || g_game.playerGrappleFiring || g_game.playerGrappleRetracting))
    {
        AddPlayerGrappleObjects();
    }

    rebuildTimer.Next(TownRebuildPhase::WorldShips);
    const auto worldShips=CaptureWorldMapWorldShipSelectionCpu(timeSeconds,g_renderCameraPosition);
    for (const auto& visit:worldShips->visits)
    {
        PirateGraphicsDX11::GroupScope showcaseShipScope(g_dynamicObjects,PirateGraphics::RenderGroup::OtherShip);
        using Scope=PirateRender::WorldShipScopeCpu;
        using Model=PirateRender::WorldShipModelCpu;
        const ShipBattleEnemyShip* enemy=nullptr;
        ShipBattleEnemyShip visual;
        if(visit.scope==Scope::BattleSlot && visit.activeSlot)
            enemy=ActiveShipBattleEnemy(static_cast<int>(visit.sourceOrdinal),g_game);
        else if(visit.enemy) {visual=WorldShipVisualFromInputCpu(*visit.enemy);enemy=&visual;}
        if(visit.exclusion!=PirateRender::WorldShipExclusionCpu::None)
        {
            // The pirate branch originally calls water FX even after the
            // authored helper's submerged early return; retain that call.
            if(visit.bowWater && enemy)AppendWorldShipBowWaterOriginals(*visit.bowWater);
            continue;
        }
        if(!enemy)throw std::runtime_error("Selected WorldShip lost its original live enemy.");
        bool predatorTarget=enemy->faction==ShipEncounterFaction::Pirate && enemy->hull>0 &&
            !enemy->surrendered && !IsShipBattleEnemySinking(*enemy);
        if(visit.scope==Scope::BattleSlot)predatorTarget=predatorTarget && enemy->active;
        else if(visit.scope==Scope::Captain)
            predatorTarget=predatorTarget && !g_game.captains[visit.sourceOrdinal].defeated &&
                g_game.captains[visit.sourceOrdinal].hull>0;
        else predatorTarget=predatorTarget && !g_game.pirateGrids[visit.sourceOrdinal].defeated;
        if(visit.model==Model::AuthoredPirate) {
            const auto predatorShipStart=g_dynamicObjects.size();
            AddEnemyAuthoredShip(*enemy,*visit.authored,*visit.attachments);
            TagPredatorGeometryObjects(predatorShipStart,predatorTarget);
        }
        for(const auto& original:visit.simpleOriginals) {
            using Kind=PirateRender::WorldShipSimpleMeshCpu;
            Object object;
            switch(original.kind) {
                case Kind::MerchantHull:object.mesh=g_merchantShipMesh;break;
                case Kind::MerchantFlag:object.mesh=g_merchantShipFlagMesh;break;
                case Kind::LegacyCaptain:object.mesh=g_captainShipMesh;break;
                case Kind::LegacyDistant:object.mesh=g_distantEnemyShipMesh;break;
                case Kind::PirateFlag:object.mesh=g_pirateShipFlagMesh;break;
                case Kind::Contact:object.mesh=g_distantShipContactMesh;break;
                default:throw std::runtime_error("Selected WorldShip simple mesh kind is invalid.");
            }
            if(original.geometry!=PirateRender::WorldShipSimpleGeometryStorageCpu()[std::size_t(original.kind)])
                throw std::runtime_error("Selected WorldShip simple mesh lost its actual DX11 upload source.");
            object.predatorTarget=predatorTarget && original.kind!=Kind::Contact;
            g_dynamicObjects.push_back(PirateRender::MaterializeOriginalObjectCpu41(object,original.materialization48));
        }
        if(visit.bowWater)AppendWorldShipBowWaterOriginals(*visit.bowWater);
    }
    if (worldShips->battleActive)
    {
        if(wreckAge<0.f)AddNavalConnectionObjects();
        AddWorldShipBattleDeckUnits(timeSeconds, shipWorldMatrix);
    }

    rebuildTimer.Next(TownRebuildPhase::CombatEffects);
    for (const Projectile& projectile : g_game.projectiles)
    {
        const auto input = PirateRender::WorldProjectileInputFromLiveCpu(projectile,WorldProjectileNavalKindCpu);
        if (PirateRender::WorldProjectileExclusionForCpu(input) != PirateRender::WorldProjectileExclusionCpu::None) continue;
        const auto original = PirateRender::WorldProjectilePlacementCpu(input);
        Object shot;
        using Kind = PirateRender::WorldProjectileMeshCpu;
        shot.mesh = input.kind == Kind::Firearm ? g_firearmShotMesh :
            (input.kind == Kind::NavalChain ? g_navalChainShotMesh :
            (input.kind == Kind::NavalGrape ? g_navalGrapeShotMesh : g_navalRoundShotMesh));
        shot=PirateRender::MaterializeOriginalObjectCpu41(std::move(shot),
            PirateRender::CaptureWorldFootActorPlainObjectCpu79j(original));
        g_dynamicObjects.push_back(shot);
    }

    AddNavalCannonDischargeObjects();
    if(Tidebreak::Running()) Tidebreak::DrawDamage();

    for (const HitEffect& effect : g_game.effects)
    {
        EmitOriginalWorldHitEffectVisitCpu(effect,timeSeconds,shipWorldMatrix,MaterializeWorldHitEffectOriginalCpu);
    }
    for (const ExplosionEffect& explosion : g_game.explosions)
    {
        AddExplosionEffectObjects(explosion, timeSeconds);
    }
    AddExplosionParticleObjects(timeSeconds);
    AddTrollRockProjectileObjects(timeSeconds);
    AddMonsterSpellObjects(timeSeconds);
    AddPlayerThrowableObjects(timeSeconds);

    rebuildTimer.Next(TownRebuildPhase::WaterEffects);
    SceneRebuildObservation::WaterEffectsScope waterQueryObserver;
    if(wreckAge<0.f)AddRebuiltShipSplashObjects();
    {SceneRebuildObservation::DetailScope observer(SceneRebuildObservation::DetailStage::WaterSwimmer);
        const auto before=g_dynamicObjects.size();SwimmerWater::AddObjects();
        if(SceneRebuildObservation::active)SceneRebuildObservation::current.waterSwimmerObjects+=g_dynamicObjects.size()-before;}
    if(wreckAge<0.f)
    {SceneRebuildObservation::DetailScope observer(SceneRebuildObservation::DetailStage::WaterLegacy);
    EmitOriginalLegacyShipWaterObjectsCpu(timeSeconds,g_renderCameraPosition,
        [](const Object& object,auto,auto origin,size_t){
            if(origin==PirateRender::LegacyShipWaterOriginCpu::Ribbon)return;
            if(SceneRebuildObservation::active)++SceneRebuildObservation::current.waterLegacyObjects;
            g_dynamicObjects.push_back(object);},
        [](size_t side,const CpuMesh& ribbon){
            // Each contact interval supplies root, shoulder and lip quads.
            // Sample its wet lip so the spray follows the real curved hull.
            constexpr size_t verticesPerInterval=3*4;
            for(size_t first=0;first+verticesPerInterval<=ribbon.vertices.size();first+=verticesPerInterval) {
                const auto& lip=ribbon.vertices[first+8];
                const auto& next=ribbon.vertices[first+9];
                if(lip.color.w<.002f)continue;
                const auto a=XMLoadFloat3(&lip.position),b=XMLoadFloat3(&next.position);
                Object parcel;parcel.mesh=g_shipImpactWaterMeshes[0];
                XMStoreFloat3(&parcel.position,(a+b)*.5f);
                const float dx=next.position.x-lip.position.x,dz=next.position.z-lip.position.z;
                parcel.rotation.y=std::atan2(-dz,dx);
                parcel.scale={std::max(.012f,std::hypot(dx,dz)),.05f+lip.color.w,.095f};
                parcel.softWaterParticle=true;parcel.softParticleKind=64;
                parcel.effectSeed=static_cast<float>(side*30+first/verticesPerInterval);
                parcel.effectAge=kHullWaterContactEffectAge;parcel.softParticleLodFade=std::min(1.f,lip.color.w*5);
                g_dynamicObjects.push_back(std::move(parcel));
            }},
        [](size_t,auto){});}
    waterQueryObserver.Finish();

    rebuildTimer.Next(TownRebuildPhase::FirstPerson);
    if(wreckAge<0.f){
        AddFirstPersonWeapon();
        AddWeaponTrailRenderObjects();
    }

}

float WeatherCycle(float timeSeconds)
{
    return std::fmod(timeSeconds / kWeatherDayCycleSeconds, 1.0f);
}

const char* DebugWeatherPresetName(int preset)
{
    switch (preset)
    {
    case 1: return "CLEAR";
    case 2: return "SUNSET";
    case 3: return "NIGHT";
    case 4: return "RAIN";
    case 5: return "FOG";
    case 6: return "STORM";
    case 7: return "NIGHTSTORM";
    case 8: return "CLOUDY DAY";
    case 9: return "OVERCAST";
    case 10: return "LIGHT RAIN / CALM SEA";
    case 11: return "HEAVY RAIN / CALM SEA";
    case 12: return "RAINSTORM / CALM SEA";
    default: return "AUTO";
    }
}

float DebugWeatherPresetCycle(int preset)
{
    switch (preset)
    {
    case 1: return 0.50f; // noon
    case 2: return 0.72f; // low evening sun, still above the horizon
    case 3: return 0.00f; // midnight
    case 4: return 0.50f; // noon rain
    case 5: return 0.31f; // about 07:30, after the strongest dawn glare
    case 6: return 0.50f; // noon storm
    case 7: return 0.00f; // midnight storm
    case 8: return 0.50f; // bright midday cumulus field
    case 9: return 0.50f; // true daytime overcast, independent of the old sunset preset
    case 10: case 11: case 12: return 0.50f; // independent daytime rain inspection
    default: return 0.50f;
    }
}

float DebugWeatherBlendedCycleDefaultCpu(float automaticCycle);
float DebugWeatherBlendedCycle(float automaticCycle)
{
    return DebugWeatherBlendedCycleDefaultCpu(automaticCycle);
}

float WeatherSunAngle(float timeSeconds)
{
    return WeatherCycle(timeSeconds) * XM_2PI - XM_PIDIV2;
}

float WeatherSunHeight(float timeSeconds)
{
    return std::sin(WeatherSunAngle(timeSeconds));
}

float WeatherHash01(int index, int salt)
{
    uint32_t seed = 0x9E3779B9u ^
        (static_cast<uint32_t>(index + 1) * 0x85EBCA6Bu) ^
        (static_cast<uint32_t>(salt + 1) * 0xC2B2AE35u);
    seed ^= seed >> 16;
    seed *= 0x7FEB352Du;
    seed ^= seed >> 15;
    seed *= 0x846CA68Bu;
    seed ^= seed >> 16;
    return static_cast<float>(seed & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
}

float WeatherNoise1DDefaultCpu(float coordinate, int salt);
float WeatherNoise1D(float coordinate, int salt)
{
    return WeatherNoise1DDefaultCpu(coordinate, salt);
}

float WeatherFbm1DDefaultCpu(float coordinate, int salt);
float WeatherFbm1D(float coordinate, int salt)
{
    return WeatherFbm1DDefaultCpu(coordinate, salt);
}

struct NaturalClimateSample
{
    float lowPressure = 0.0f;
    float humidity = 0.0f;
    float activity = 0.0f;
    float windNoise = 0.0f;
    float front = 0.0f;
};

NaturalClimateSample SampleNaturalClimateDefaultCpu(float weatherSeconds);
NaturalClimateSample SampleNaturalClimate(float weatherSeconds)
{
    return SampleNaturalClimateDefaultCpu(weatherSeconds);
}

float WeatherWrapNear(float value, float center, float span)
{
    const float halfSpan = span * 0.5f;
    float wrapped = std::fmod(value - center + halfSpan, span);
    if (wrapped < 0.0f)
    {
        wrapped += span;
    }
    return center + wrapped - halfSpan;
}

#include "gameplay/environment/pirate_captain_water_weather_original_cpu.h"
WeatherState ComputeWeatherStateAtTimeDefaultCpu(float timeSeconds);
WeatherState ComputeWeatherStateAtTime(float timeSeconds)
{
    return ComputeWeatherStateAtTimeDefaultCpu(timeSeconds);
}

std::shared_ptr<const WeatherCacheGenerationOriginalCpu>
WeatherGenerationAtTimeOriginalCpu(float timeSeconds)
{
    return QueryWeatherGenerationOriginalCpu(WeatherDefaultQuerySourcesOriginalCpu{},timeSeconds);
}
namespace CloudMaterial { inline bool TowerCumulus(); }
WeatherState WeatherStateAtTime(float timeSeconds)
{
    auto weather=WeatherGenerationAtTimeOriginalCpu(timeSeconds)->weather;
    if (FeatherWeather::Active())
    {
        if (FeatherWeather::Sunlit()) {
            weather.skyColor = {0.31f, 0.51f, 0.73f};
            weather.hazeColor = {0.77f, 0.80f, 0.83f};
            weather.sunHeight = 0.30875526f;
        } else {
            weather.skyColor = {0.18f, 0.29f, 0.41f};
            weather.hazeColor = {0.76f, 0.69f, 0.56f};
        }
        weather.cloudCover = FeatherWeather::Volume() ? .46f : 0.0f;
        weather.stars = 0.0f;
    }
    else if(CloudMaterial::TowerCumulus())
        weather=MaritimeSky::Apply(weather,WeatherSunWorldDirection(timeSeconds).y);
    // On the climb the rain deck stays below the passengers. Only the
    // incident sky and aerial perspective should clear above its ceiling.
    // Leave the spatial field, wave clock and sun direction intact.
    if(PiratePrologue::Active() && PiratePrologue::Stage()>=8 && PirateSkyRavager::OwnsPlayer()){
        const float lift=PiratePrologue::UpperAir();
        weather.rain*=1.f-lift;
        weather.fog*=1.f-.94f*lift;
        weather.storm*=1.f-lift;
        weather.lightning*=1.f-lift;
        weather.cloudCover+=(.34f-weather.cloudCover)*lift;
        const auto mix=[&](XMFLOAT3 a,XMFLOAT3 b){
            return XMFLOAT3{a.x+(b.x-a.x)*lift,a.y+(b.y-a.y)*lift,a.z+(b.z-a.z)*lift};
        };
        weather.skyColor=mix(weather.skyColor,{.225f,.473f,.79f});
        weather.hazeColor=mix(weather.hazeColor,{.89f,.808f,.667f});
        weather.cloudColor=mix(weather.cloudColor,{1.f,.954f,.862f});
    }
    if(PiratePrologue::Active() && !g_game.debugWeatherManual && PiratePrologue::Anchorage::weight()>0.f){
        const auto focus=WeatherSampleFocusPosition();
        const float weight=PiratePrologue::Anchorage::local(focus.x,focus.z);
        const float haze=PiratePrologue::Anchorage::mist(),shower=PiratePrologue::Anchorage::rain();
        const auto control=[&](float& v,float target){v+=(target-v)*weight;};
        const auto wash=[&](XMFLOAT3& v,const XMFLOAT3& dry,const XMFLOAT3& wet){
            const float u=.43f*haze+.57f*shower;
            control(v.x,dry.x+u*(wet.x-dry.x));control(v.y,dry.y+u*(wet.y-dry.y));control(v.z,dry.z+u*(wet.z-dry.z));
        };
        control(weather.rain,.416f*shower);
        control(weather.fog,.019f+.20f*haze+.048f*shower);
        control(weather.storm,.078f*shower);
        control(weather.lightning,0.f);
        control(weather.cloudCover,.756f+.138f*shower);
        wash(weather.skyColor,{.34f,.415f,.51f},{.22f,.273f,.346f});
        wash(weather.hazeColor,{.61f,.663f,.72f},{.435f,.50f,.581f});
        wash(weather.cloudColor,{.606f,.657f,.727f},{.308f,.357f,.422f});
    }
    return EnvironmentPalette::ApplyWeather(weather);
}

XMFLOAT3 WeatherSkyColor(float timeSeconds)
{
    return EnvironmentStyle::SkyWeather(WeatherStateAtTime(timeSeconds)).skyColor;
}

float WeatherOvercastPressure(const WeatherState& weather)
{
    return Clamp01(
        (weather.cloudCover - 0.42f) * 0.86f +
        weather.rain * 0.30f +
        weather.storm * 0.54f +
        weather.fog * 0.10f);
}

float WeatherVolumeFogStrength(const WeatherState& weather)
{
    const bool heavyFogProfile = DebugHeavyFogProfile();
    const bool thinFogProfile = DebugThinFogProfile();
    const LocalEnvironmentState& local = g_game.localEnvironment;
    const float resolvedFog = local.initialized ? local.fog.nearSurfaceDensity : weather.fog;
    const float resolvedRain = local.initialized ? local.rain.precipitation : weather.rain;
    const float resolvedStorm = local.initialized
        ? Clamp01(local.field.convection * local.field.instability)
        : weather.storm;
    const float pressure = local.initialized
        ? local.lighting.ambientSuppression
        : WeatherOvercastPressure(weather);
    if (thinFogProfile)
    {
        float thinStrength = Clamp01((resolvedFog - 0.10f) * 1.18f);
        thinStrength = Clamp01(std::max(thinStrength, pressure * 0.10f + resolvedRain * 0.025f + resolvedStorm * 0.018f));
        // Preserve the gentler thin-fog response while allowing its optical
        // ceiling to use the renderer's full 0..1 range.
        return Clamp01(thinStrength * 0.72f);
    }
    float strength = Clamp01((resolvedFog - 0.05f) * (heavyFogProfile ? 3.55f : 2.90f));
    strength = Clamp01(std::max(strength, pressure * 0.28f + resolvedRain * 0.08f + resolvedStorm * 0.06f));
    if (heavyFogProfile)
    {
        strength = Clamp01(strength * 1.16f + weather.twilight * 0.04f + weather.night * 0.035f);
    }
    return strength;
}

float WeatherCelestialCycle(float timeSeconds)
{
    const float automaticCycle = WeatherCycle(g_game.debugWeatherManual
        ? Clamp01(g_game.debugWeatherTimeOfDay) * kWeatherDayCycleSeconds
        : timeSeconds + g_game.debugWeatherTimeOffset);
    return DebugWeatherBlendedCycle(automaticCycle);
}

XMFLOAT3 WeatherSunOffset(float timeSeconds)
{
    const float cycle = WeatherCelestialCycle(timeSeconds);

    // This is the highest point of the celestial equator for the shared pole.
    // Rotating it puts midnight below the sea, noon high in the sky and both
    // horizon crossings on the exact same tilted great circle as the stars.
    constexpr XMFLOAT3 kSolarNoonDirection{-0.0820f, 0.9135f, -0.3986f};
    return WeatherRotateCelestialDirection(kSolarNoonDirection, (cycle - 0.5f) * XM_2PI);
}

XMFLOAT3 NormalizeSkyDirection(const XMFLOAT3& direction)
{
    XMVECTOR vector = XMLoadFloat3(&direction);
    vector = XMVector3Normalize(vector);
    XMFLOAT3 normalized{};
    XMStoreFloat3(&normalized, vector);
    return normalized;
}

XMFLOAT3 WeatherRotateCelestialDirection(const XMFLOAT3& direction, float angle)
{
    // A low-mid-latitude pole suits the tropical sailing world: the pole stays
    // above the northern horizon while most stars, the Sun and the Moon trace
    // convincing rising and setting arcs instead of circling the zenith.
    constexpr XMFLOAT3 kCelestialPole{0.1841f, 0.4070f, 0.8947f};
    return WeatherRotateDirectionAroundAxis(direction, kCelestialPole, angle);
}

XMFLOAT3 WeatherRotateDirectionAroundAxis(const XMFLOAT3& direction, const XMFLOAT3& axis, float angle)
{
    const XMFLOAT3 normalizedDirection = NormalizeSkyDirection(direction);
    const XMFLOAT3 normalizedAxis = NormalizeSkyDirection(axis);
    const float sine = std::sin(angle);
    const float cosine = std::cos(angle);
    const float oneMinusCosine = 1.0f - cosine;
    const float dot =
        normalizedAxis.x * normalizedDirection.x +
        normalizedAxis.y * normalizedDirection.y +
        normalizedAxis.z * normalizedDirection.z;
    const XMFLOAT3 cross{
        normalizedAxis.y * normalizedDirection.z - normalizedAxis.z * normalizedDirection.y,
        normalizedAxis.z * normalizedDirection.x - normalizedAxis.x * normalizedDirection.z,
        normalizedAxis.x * normalizedDirection.y - normalizedAxis.y * normalizedDirection.x};
    return NormalizeSkyDirection({
        normalizedDirection.x * cosine + cross.x * sine + normalizedAxis.x * dot * oneMinusCosine,
        normalizedDirection.y * cosine + cross.y * sine + normalizedAxis.y * dot * oneMinusCosine,
        normalizedDirection.z * cosine + cross.z * sine + normalizedAxis.z * dot * oneMinusCosine});
}

XMFLOAT3 WeatherSunWorldDirection(float timeSeconds)
{
    if (FeatherWeather::Active())
        return NormalizeSkyDirection({FeatherWeather::sunX,
            FeatherWeather::Sunlit() ? 0.32461548f : 0.06f, FeatherWeather::sunZ});
    static bool cacheValid = false;
    static float cachedTimeSeconds = 0.0f;
    static float cachedTimeOffset = 0.0f;
    static int cachedPreset = -1;
    static uint32_t cachedWeatherRevision = 0;
    static XMFLOAT3 cachedDirection{0.0f, 1.0f, 0.0f};

    if (cacheValid &&
        cachedTimeSeconds == timeSeconds &&
        cachedTimeOffset == g_game.debugWeatherTimeOffset &&
        cachedPreset == g_game.debugWeatherPreset &&
        cachedWeatherRevision == g_game.weatherRevision)
    {
        return cachedDirection;
    }

    cachedDirection = NormalizeSkyDirection(WeatherSunOffset(timeSeconds));
    cachedTimeSeconds = timeSeconds;
    cachedTimeOffset = g_game.debugWeatherTimeOffset;
    cachedPreset = g_game.debugWeatherPreset;
    cachedWeatherRevision = g_game.weatherRevision;
    cacheValid = true;
    return cachedDirection;
}

XMFLOAT3 WeatherMoonWorldDirection(float timeSeconds)
{
    constexpr XMFLOAT3 kSolarCatalogDirection{-0.0820f, 0.9135f, -0.3986f};
    // The ecliptic pole is the celestial pole tilted by Earth's 23.44-degree
    // obliquity. Its orientation also puts the ecliptic and galactic planes at
    // roughly their real 60-degree mutual inclination.
    constexpr XMFLOAT3 kEclipticPole{-0.2208f, 0.3734f, 0.9011f};
    const float phase = WeatherMoonPhase(timeSeconds);
    XMFLOAT3 catalogDirection = WeatherRotateDirectionAroundAxis(
        kSolarCatalogDirection,
        kEclipticPole,
        -phase * XM_2PI);

    // The lunar orbit is inclined about five degrees to the ecliptic. A gentle
    // latitude oscillation stops every phase from following one perfect line.
    const XMFLOAT3 latitudeAxis = NormalizeSkyDirection({
        kEclipticPole.y * catalogDirection.z - kEclipticPole.z * catalogDirection.y,
        kEclipticPole.z * catalogDirection.x - kEclipticPole.x * catalogDirection.z,
        kEclipticPole.x * catalogDirection.y - kEclipticPole.y * catalogDirection.x});
    const float lunarLatitude = std::sin(phase * XM_2PI + 0.72f) * XMConvertToRadians(5.1f);
    catalogDirection = WeatherRotateDirectionAroundAxis(catalogDirection, latitudeAxis, lunarLatitude);

    // Daily sky motion remains shared with the stars; orbital elongation makes
    // the Moon slightly slower and lets it cross the Milky Way only near nodes.
    const XMFLOAT3 physicalDirection = WeatherRotateCelestialDirection(
        catalogDirection,
        (WeatherCelestialCycle(timeSeconds) - 0.5f) * XM_2PI);

    // AUTO keeps the phase-correct orbit, where the Moon can legitimately be
    // rising or setting at midnight. Named night presets are curated readable
    // scenes, so gently move their Moon above the horizon while the same preset
    // weights that drive time and weather are blending. Lighting and the visible
    // billboard both call this function and therefore remain aligned.
    const float nightWeight = DebugWeatherPresetWeight(3);
    const float nightStormWeight = DebugWeatherPresetWeight(7);
    const float authoredWeight = Clamp01(nightWeight + nightStormWeight);
    if (authoredWeight <= 0.0001f)
    {
        return physicalDirection;
    }
    const XMFLOAT3 nightDirection = NormalizeSkyDirection({-0.36f, 0.78f, 0.51f});
    const XMFLOAT3 nightStormDirection = NormalizeSkyDirection({0.42f, 0.60f, 0.68f});
    const XMFLOAT3 authoredDirection = NormalizeSkyDirection({
        nightDirection.x * nightWeight + nightStormDirection.x * nightStormWeight,
        nightDirection.y * nightWeight + nightStormDirection.y * nightStormWeight,
        nightDirection.z * nightWeight + nightStormDirection.z * nightStormWeight});
    return NormalizeSkyDirection({
        physicalDirection.x * (1.0f - authoredWeight) + authoredDirection.x * authoredWeight,
        physicalDirection.y * (1.0f - authoredWeight) + authoredDirection.y * authoredWeight,
        physicalDirection.z * (1.0f - authoredWeight) + authoredDirection.z * authoredWeight});
}

XMFLOAT3 WeatherSkyDirectionToWorldPosition(const XMFLOAT3& direction, const XMFLOAT3& origin, float radius)
{
    const XMFLOAT3 normalized = NormalizeSkyDirection(direction);
    return {
        origin.x + normalized.x * radius,
        origin.y + normalized.y * radius,
        origin.z + normalized.z * radius};
}

struct SkyBasis
{
    XMVECTOR right = XMVectorSet(1.0f, 0.0f, 0.0f, 0.0f);
    XMVECTOR up = XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);
    XMVECTOR forward = XMVectorSet(0.0f, 0.0f, 1.0f, 0.0f);
    XMFLOAT3 forwardFloat{0.0f, 0.0f, 1.0f};
};

SkyBasis MakeSkyBasis(const XMMATRIX& view)
{
    XMVECTOR determinant{};
    const XMMATRIX inverseView = XMMatrixInverse(&determinant, view);
    SkyBasis basis;
    basis.right = XMVector3Normalize(inverseView.r[0]);
    basis.up = XMVector3Normalize(inverseView.r[1]);
    basis.forward = XMVector3Normalize(inverseView.r[2]);
    XMStoreFloat3(&basis.forwardFloat, basis.forward);
    return basis;
}

XMMATRIX SkyBillboardWorld(const XMFLOAT3& position, float scale, const SkyBasis& basis)
{
    const XMVECTOR translation = XMVectorSet(position.x, position.y, position.z, 1.0f);

    XMMATRIX world = XMMatrixIdentity();
    world.r[0] = XMVectorSetW(XMVectorScale(basis.right, scale), 0.0f);
    world.r[1] = XMVectorSetW(XMVectorScale(basis.up, scale), 0.0f);
    world.r[2] = XMVectorSetW(XMVectorScale(basis.forward, scale), 0.0f);
    world.r[3] = translation;
    return world;
}

void DrawSkyBillboard(const RenderMesh& mesh, const XMFLOAT3& position, float scale, const SkyBasis& basis, const XMMATRIX& view, const XMMATRIX& projection)
{
    DrawMeshWithWorld(mesh, SkyBillboardWorld(position, scale, basis), view, projection, false);
}

void DrawVisibleSkyBillboard(
    const RenderMesh& mesh,
    const XMFLOAT3& position,
    float scale,
    const SkyBasis& basis,
    const XMMATRIX& view,
    const XMMATRIX& projection,
    const RenderFrustum& frustum)
{
    const float radius = mesh.localBoundsRadius * std::max(0.0f, scale) + 0.25f;
    if (!IsSphereVisibleInFrustum(frustum, position, radius))
    {
        return;
    }

    DrawSkyBillboard(mesh, position, scale, basis, view, projection);
}

XMMATRIX WeatherLightningBillboardWorld80x(const XMFLOAT3& position,float scale,bool horizontal,const SkyBasis& basis)
{
    if(!horizontal)return SkyBillboardWorld(position,scale,basis);
    XMMATRIX world=XMMatrixIdentity();
    world.r[0]=XMVectorSetW(XMVectorScale(basis.up,scale*0.64f),0.0f);
    world.r[1]=XMVectorSetW(XMVectorScale(basis.right,scale*1.48f),0.0f);
    world.r[2]=XMVectorSetW(XMVectorScale(basis.forward,scale),0.0f);
    world.r[3]=XMVectorSet(position.x,position.y,position.z,1.0f);
    return world;
}

float WeatherSunVisible(const WeatherState& weather)
{
    const LocalEnvironmentState& local = g_game.localEnvironment;
    const float cloudCover = local.initialized ? local.cloud.cloudMass : weather.cloudCover;
    const float storm = local.initialized
        ? Clamp01(local.field.convection * local.field.instability)
        : weather.storm;
    const float pressure = local.initialized
        ? local.lighting.ambientSuppression
        : WeatherOvercastPressure(weather);
    const float overcastDeck = SmoothStep01((cloudCover - 0.62f) / 0.32f);
    return std::pow(weather.day, 1.18f) * (1.0f - storm * 0.18f) *
        (1.0f - cloudCover * 0.42f) * (1.0f - pressure * 0.42f) *
        (1.0f - overcastDeck * 0.38f);
}

float WeatherDirectSunStrength(const WeatherState& weather, const XMFLOAT3& sunDirection)
{
    // Direct sunlight stays strong while the disk is visibly above the sea,
    // then falls rapidly through the last few degrees around the horizon. The
    // previous ramp suppressed low-sun lighting twice and left only an orange
    // ambient grade at the exact moment directional contrast should be clearest.
    const float elevationVisibility = SmoothStep01((sunDirection.y + 0.035f) / 0.155f);
    return WeatherSunVisible(weather) * elevationVisibility;
}

float WeatherMoonVisible(const WeatherState& weather)
{
    return std::pow(weather.night, 1.18f) * (1.0f - weather.cloudCover * 0.22f);
}

float WeatherMoonPhase(float timeSeconds)
{
    (void)timeSeconds;
    const float currentDayStart = std::floor(g_game.gameTimeSeconds / kGameDaySeconds) * kGameDaySeconds;
    const float lunarTime = g_game.debugWeatherManual
        ? currentDayStart + Clamp01(g_game.debugWeatherTimeOfDay) * kWeatherDayCycleSeconds
        : g_game.gameTimeSeconds + g_game.debugWeatherTimeOffset;
    float phase = std::fmod(lunarTime / (kGameDaySeconds * 8.0f) + 0.18f, 1.0f);
    if (phase < 0.0f)
    {
        phase += 1.0f;
    }
    return phase;
}

int WeatherMoonPhaseIndex(float phase)
{
    int index = static_cast<int>(std::floor(phase * 8.0f + 0.5f)) % 8;
    if (index < 0)
    {
        index += 8;
    }
    return index;
}

float WeatherMoonPhaseIllumination(float phase)
{
    return 0.5f - 0.5f * std::cos(phase * XM_2PI);
}

float WeatherMilkyWayVisibility(const WeatherState& weather, float timeSeconds)
{
    // The Milky Way needs a darker, cleaner sky than the brighter navigation
    // stars.  Moonlight also washes out its low-contrast dust structure long
    // before it makes the individual stars disappear.
    const float deepNight = SmoothStep01((weather.night - 0.30f) / 0.62f);
    const float clearAir =
        std::pow(Clamp01(1.0f - weather.cloudCover), 1.75f) *
        (1.0f - weather.rain * 0.92f) *
        (1.0f - weather.storm * 0.86f) *
        (1.0f - weather.fog * 0.48f);
    const float moonIllumination = WeatherMoonPhaseIllumination(WeatherMoonPhase(timeSeconds));
    const float moonWashout = 1.0f - moonIllumination * WeatherMoonVisible(weather) * 0.58f;

    const float dayIndex = timeSeconds / std::max(kGameDaySeconds, 1.0f);
    const float nightClarity = 0.82f + 0.18f * (0.5f + 0.5f * std::sin(dayIndex * 1.73f + 0.84f));
    return Clamp01(deepNight * clearAir * moonWashout * nightClarity * (0.62f + weather.stars * 0.48f));
}

float WeatherNightSkyRotation(const WeatherState& weather, float timeSeconds)
{
    (void)timeSeconds;
    // Sidereal time advances about 0.986 degrees relative to solar time per
    // day.  Use the unwrapped persisted clock for that small nightly drift;
    // GameClockSeconds wraps at midnight and previously made it always zero.
    const float dayIndex = (g_game.debugWeatherManual || g_game.debugWeatherPreset != 0)
        ? 0.0f
        : std::floor(g_game.gameTimeSeconds / std::max(kGameDaySeconds, 1.0f));
    constexpr float kSiderealAdvancePerDay = XM_2PI / 365.2422f;
    return (weather.cycle - 0.5f) * XM_2PI + dayIndex * kSiderealAdvancePerDay;
}

XMFLOAT3 WeatherSunColor(const WeatherState& weather)
{
    const float warmLowSun = weather.twilight * Clamp01(1.0f - weather.sunHeight * 0.55f);
    XMFLOAT3 color = LerpColor(Color(1.00f, 0.94f, 0.78f), Color(1.00f, 0.56f, 0.26f), warmLowSun);
    color = LerpColor(color, Color(0.82f, 0.86f, 0.92f), weather.cloudCover * 0.18f + weather.storm * 0.32f);
    color = EnvironmentPalette::Apply(color,EnvironmentPalette::settings.sun);
    if (weather.lightning > 0.0f)
    {
        color = LerpColor(color, Color(0.90f, 0.94f, 1.00f), Clamp01(weather.lightning * 0.38f));
    }
    return color;
}

XMFLOAT3 WeatherSkyToWorld(
    const XMFLOAT3& local,
    const XMFLOAT3& origin,
    const XMFLOAT3& right,
    const XMFLOAT3& up,
    const XMFLOAT3& forward)
{
    return {
        origin.x + right.x * local.x + up.x * local.y + forward.x * local.z,
        origin.y + right.y * local.x + up.y * local.y + forward.y * local.z,
        origin.z + right.z * local.x + up.z * local.y + forward.z * local.z};
}

template<class SetBlend,class Visit>
void ForEachOriginalWeatherBackgroundBillboard(float timeSeconds, const XMFLOAT3& eyePosition,
    const XMMATRIX& view, const XMMATRIX& projection, SetBlend&& setBlend, Visit&& visit)
{
    const float gameClock = GameClockSeconds();
    const WeatherState weather = WeatherStateAtTime(gameClock);
    const SkyBasis skyBasis = MakeSkyBasis(view);
    const float inkSky=EnvironmentStyle::active[EnvironmentStyle::Sky];
    const float haloWidth=1.0f-.32f*inkSky;
    const XMFLOAT3 viewForward = skyBasis.forwardFloat;
    const RenderFrustum frustum = BuildRenderFrustum(view, projection);

    setBlend(PirateRender::WeatherSkyBlendCpu::Opaque);

    if (weather.stars > 0.01f)
    {
        setBlend(PirateRender::WeatherSkyBlendCpu::Alpha);
        const float celestialRotation = WeatherNightSkyRotation(weather, gameClock);
        const int starCandidateCount = 96 + static_cast<int>(weather.stars * 104.0f);
        for (int i = 0; i < starCandidateCount; ++i)
        {
            const float azimuth = WeatherHash01(i, 12) * XM_2PI;
            const float vertical = WeatherHash01(i, 23) * 2.0f - 1.0f;
            const float horiz = std::sqrt(std::max(0.0f, 1.0f - vertical * vertical));
            const XMFLOAT3 catalogDirection{
                std::cos(azimuth) * horiz,
                vertical,
                std::sin(azimuth) * horiz};
            const XMFLOAT3 starDirection = WeatherRotateCelestialDirection(catalogDirection, celestialRotation);
            if (starDirection.y <= 0.025f)
            {
                continue;
            }
            const XMFLOAT3 starPosition = WeatherSkyDirectionToWorldPosition(starDirection, eyePosition, 260.0f);
            const float twinkle = 0.66f + 0.34f * std::sin(timeSeconds * (1.8f + WeatherHash01(i, 48) * 1.4f) + WeatherHash01(i, 5) * XM_2PI);
            const float starScale = (0.48f + WeatherHash01(i, 64) * 0.72f) * (0.55f + weather.stars * 0.45f) * twinkle * (1.0f-.18f*inkSky);
            visit(PirateRender::WeatherSkyMeshCpu::Star, starPosition, starScale, skyBasis, view, projection, frustum);
        }
        setBlend(PirateRender::WeatherSkyBlendCpu::Opaque);
    }

    const XMFLOAT3 sunDirection = WeatherSunWorldDirection(gameClock);
    const XMFLOAT3 moonDirection = WeatherMoonWorldDirection(gameClock);
    const XMFLOAT3 sunPosition = WeatherSkyDirectionToWorldPosition(sunDirection, eyePosition, 244.0f);
    const XMFLOAT3 moonPosition = WeatherSkyDirectionToWorldPosition(moonDirection, eyePosition, 244.0f);
    const float sunVisible = WeatherSunVisible(weather);
    const float moonVisible = WeatherMoonVisible(weather);
    constexpr float kCelestialScale = 1.5f;

    if (moonVisible > 0.015f)
    {
        const float moonPhase = WeatherMoonPhase(gameClock);
        const int moonPhaseIndex = WeatherMoonPhaseIndex(moonPhase);
        const float phaseLight = WeatherMoonPhaseIllumination(moonPhase);
        const float cloudDim = 1.0f - Clamp01(weather.cloudCover * 0.44f + weather.storm * 0.34f);

        setBlend(PirateRender::WeatherSkyBlendCpu::Alpha);
        const float moonHaloScale = moonVisible * phaseLight * cloudDim;
        if (moonHaloScale > 0.025f)
        {
            const float scale = 17.0f * moonHaloScale * kCelestialScale * haloWidth;
            visit(PirateRender::WeatherSkyMeshCpu::MoonHalo, moonPosition, scale, skyBasis, view, projection, frustum);
        }

        if (phaseLight > 0.04f)
        {
            const float scale = 8.5f * moonVisible * (0.36f + phaseLight * 0.64f) * cloudDim * kCelestialScale * haloWidth;
            visit(PirateRender::WeatherSkyMeshCpu::MoonGlow, moonPosition, scale, skyBasis, view, projection, frustum);
        }

        setBlend(PirateRender::WeatherSkyBlendCpu::Opaque);
        const float moonScale = 5.9f * moonVisible * (0.82f + phaseLight * 0.18f) * kCelestialScale;
        visit(PirateRender::WeatherSkyMeshCpu(unsigned(PirateRender::WeatherSkyMeshCpu::Moon0)+unsigned(moonPhaseIndex)), moonPosition, moonScale, skyBasis, view, projection, frustum);
    }

    if (sunVisible > 0.015f)
    {
        const XMVECTOR sunVector = XMLoadFloat3(&sunDirection);
        const XMVECTOR forwardVector = XMLoadFloat3(&viewForward);
        const float sunFacing = XMVectorGetX(XMVector3Dot(sunVector, forwardVector));
        // Keep the corona as a quiet atmospheric cue in peripheral vision.
        // The legacy response started ramping roughly thirty degrees away and
        // drove four translucent layers together, making the sun dominate most
        // forward views. Only a genuinely sunward camera now receives glare.
        const float directView = SmoothStep01((sunFacing - 0.94f) / 0.055f);
        const float cloudDim = 1.0f - Clamp01(weather.cloudCover * 0.55f + weather.storm * 0.45f);
        const float aerosolLoad = Clamp01(0.20f + weather.fog * 0.62f + weather.cloudCover * 0.28f + weather.twilight * 0.34f);
        const float haloScale = sunVisible * (0.52f + directView * 0.30f + aerosolLoad * 0.18f) * cloudDim;
        const float warmLowSun = Clamp01(weather.twilight * (1.0f - weather.sunHeight * 0.45f));
        const float thinCloudHalo = Clamp01(0.34f + weather.cloudCover * 0.95f - weather.storm * 0.72f);
        const float atmosphereHaloScale = sunVisible * cloudDim *
            (0.34f + directView * 0.14f + warmLowSun * 0.30f + aerosolLoad * 0.22f) * thinCloudHalo;

        // Solar scatter only adds radiance. Standard alpha blending let the
        // warm halo layers replace blue sky channels and created a dark ring.
        setBlend(PirateRender::WeatherSkyBlendCpu::Additive);
        if (atmosphereHaloScale > 0.015f)
        {
            const float scale = 62.0f * atmosphereHaloScale * kCelestialScale * haloWidth;
            visit(PirateRender::WeatherSkyMeshCpu::SunAtmosphereHalo, sunPosition, scale, skyBasis, view, projection, frustum);
        }

        if (haloScale > 0.02f)
        {
            const float scale = 30.0f * haloScale * kCelestialScale * haloWidth;
            visit(PirateRender::WeatherSkyMeshCpu::SunHalo, sunPosition, scale, skyBasis, view, projection, frustum);
        }

        const float glowScale = 13.5f * sunVisible * (0.70f + directView * 0.20f + aerosolLoad * 0.10f) * cloudDim * kCelestialScale * haloWidth;
        visit(PirateRender::WeatherSkyMeshCpu::SunGlow, sunPosition, glowScale, skyBasis, view, projection, frustum);

        if (directView > 0.02f)
        {
            const float glareScale = 9.0f * sunVisible * directView * (0.45f + cloudDim * 0.55f) * kCelestialScale * haloWidth;
            visit(PirateRender::WeatherSkyMeshCpu::SunGlare, sunPosition, glareScale, skyBasis, view, projection, frustum);
        }

        setBlend(PirateRender::WeatherSkyBlendCpu::Opaque);
        const float sunDiscScale = 5.4f * sunVisible * (0.88f + cloudDim * 0.12f) * kCelestialScale;
        visit(PirateRender::WeatherSkyMeshCpu::SunDisc, sunPosition, sunDiscScale, skyBasis, view, projection, frustum);
    }

    setBlend(PirateRender::WeatherSkyBlendCpu::Opaque);
}

void DrawWeatherBackground(float timeSeconds, const XMFLOAT3& eyePosition,
    const XMMATRIX& view, const XMMATRIX& projection)
{
    // Celestial discs describe directions at infinity. Keep them aligned with
    // sun/moon lighting; real lightning, rain and world effects still bend.
    struct RestoreCelestialVertexFrame
    {
        ID3D11DeviceContext* context;
        ComPtr<ID3D11Buffer> previous;
        explicit RestoreCelestialVertexFrame(ID3D11DeviceContext* c):context(c)
        {
            context->VSGetConstantBuffers(8,1,&previous);
            ID3D11Buffer* empty=nullptr;
            context->VSSetConstantBuffers(8,1,&empty);
        }
        ~RestoreCelestialVertexFrame()
        {
            auto* binding=previous.Get();context->VSSetConstantBuffers(8,1,&binding);
        }
    } celestialFrame(g_renderer.context.Get());
    // State transitions and all original candidates remain literal and ordered.
    g_renderer.context->OMSetDepthStencilState(g_renderer.hudDepthState.Get(),0);
    const auto setBlend=[](PirateRender::WeatherSkyBlendCpu blend) {
        ID3D11BlendState* state=blend==PirateRender::WeatherSkyBlendCpu::Alpha ? g_renderer.alphaBlendState.Get() :
            blend==PirateRender::WeatherSkyBlendCpu::Additive ? g_renderer.additiveBlendState.Get() : nullptr;
        g_renderer.context->OMSetBlendState(state,nullptr,0xffffffff);
    };
    const std::array<const RenderMesh*,PirateRender::kWeatherSkyMeshCountCpu> meshes{
        &g_weatherStarMesh,&g_sunMesh,&g_sunGlowMesh,&g_sunHaloMesh,&g_sunAtmosphereHaloMesh,&g_sunGlareMesh,
        &g_moonPhaseMeshes[0],&g_moonPhaseMeshes[1],&g_moonPhaseMeshes[2],&g_moonPhaseMeshes[3],
        &g_moonPhaseMeshes[4],&g_moonPhaseMeshes[5],&g_moonPhaseMeshes[6],&g_moonPhaseMeshes[7],
        &g_moonGlowMesh,&g_moonHaloMesh};
    const auto visit=[&](PirateRender::WeatherSkyMeshCpu slot,const XMFLOAT3& position,float scale,
        const SkyBasis& basis,const XMMATRIX& candidateView,const XMMATRIX& candidateProjection,const RenderFrustum& frustum) {
        DrawVisibleSkyBillboard(*meshes.at(std::size_t(slot)),position,scale,basis,candidateView,candidateProjection,frustum);
    };
    ForEachOriginalWeatherBackgroundBillboard(timeSeconds,eyePosition,view,projection,setBlend,visit);
}

XMFLOAT3 ProjectDistantWeatherPoint(
    const XMFLOAT3& worldPoint,
    const XMFLOAT3& eyePosition,
    float safeHorizontalRadius,
    float& projectionScale)
{
    const float dx = worldPoint.x - eyePosition.x;
    const float dz = worldPoint.z - eyePosition.z;
    const float horizontalDistance = std::sqrt(dx * dx + dz * dz);
    const float projectedDistance = std::min(horizontalDistance, std::max(safeHorizontalRadius, 1.0f));
    projectionScale = projectedDistance / std::max(horizontalDistance, 0.001f);
    return {
        eyePosition.x + dx * projectionScale,
        eyePosition.y + (worldPoint.y - eyePosition.y) * projectionScale,
        eyePosition.z + dz * projectionScale};
}

template<class Billboard,class Impact>
void ForEachOriginalWeatherLightningDraw80x(const XMFLOAT3& eyePosition, const XMMATRIX& view, const XMMATRIX& projection,Billboard&& billboard,Impact&& impact)
{
    const SkyBasis skyBasis = MakeSkyBasis(view);
    const RenderFrustum frustum = BuildRenderFrustum(view, projection);

    for (const LightningEvent& event : g_game.lightningEvents)
    {
        const float pulse = LightningPulseEnvelope(event);
        const float leader = LightningLeaderEnvelope(event);
        const float afterglow = LightningAfterglowEnvelope(event);
        if (!event.active || std::max(std::max(pulse, leader), afterglow) <= 0.008f)
        {
            continue;
        }
        const XMFLOAT3 sceneStrike = LightningEventScenePosition(event, eyePosition);
        const float dx = sceneStrike.x - eyePosition.x;
        const float dz = sceneStrike.z - eyePosition.z;
        const XMFLOAT2 delta{dx, dz};
        const float distance = std::sqrt(delta.x * delta.x + delta.y * delta.y);
        const float farFade = 1.0f - SmoothStep01((distance - 2600.0f) / 1200.0f);
        if (farFade <= 0.01f)
        {
            continue;
        }

        const XMFLOAT3 physicalStrikePosition{
            sceneStrike.x,
            event.cloudToGround ? event.strikeHeight : event.strikeHeight + event.cloudBaseHeight * 0.20f,
            sceneStrike.z};
        float skyProjectionScale = 1.0f;
        const XMFLOAT3 strikePosition = ProjectDistantWeatherPoint(
            physicalStrikePosition,
            eyePosition,
            390.0f,
            skyProjectionScale);
        const float physicalBoltHeight = event.cloudToGround
            ? std::max(34.0f, event.cloudBaseHeight - event.strikeHeight)
            : 24.0f + event.cloudBaseHeight * 0.18f;
        const float boltHeight = physicalBoltHeight * skyProjectionScale;
        const XMFLOAT3 boltPosition{
            strikePosition.x,
            strikePosition.y + boltHeight * 0.5f,
            strikePosition.z};
        const int variant = static_cast<int>(event.seed % g_weatherLightningBoltMeshes.size());
        const float scale = boltHeight * (0.92f + pulse * 0.12f) * farFade;
        const bool horizontalBolt = !event.cloudToGround;

        const XMFLOAT3 chargePosition{
            boltPosition.x,
            event.cloudToGround ? strikePosition.y + boltHeight * 0.92f : boltPosition.y + boltHeight * 0.12f,
            boltPosition.z};
        const float chargeStrength = Clamp01(leader * 1.35f + pulse * 0.72f + afterglow * 0.18f);
        if (chargeStrength > 0.08f)
        {
            billboard(
                PirateRender::WeatherSkyMeshCpu::MoonGlow,
                chargePosition,
                scale * (0.32f + chargeStrength * 0.22f),
                false,false,
                skyBasis,
                view,
                projection,
                frustum);
        }

        if (leader > 0.012f)
        {
            billboard(
                static_cast<PirateRender::WeatherSkyMeshCpu>(24+variant),
                boltPosition,
                scale * (0.98f + leader * 0.05f),
                horizontalBolt,true,
                skyBasis,
                view,
                projection,
                frustum);
        }

        const float glowStrength = Clamp01(pulse * 1.18f + afterglow * 0.26f);
        if (glowStrength > 0.018f)
        {
            billboard(
                static_cast<PirateRender::WeatherSkyMeshCpu>(20+variant),
                boltPosition,
                scale * (1.05f + glowStrength * 0.16f),
                horizontalBolt,true,
                skyBasis,
                view,
                projection,
                frustum);
        }

        if (pulse > 0.045f)
        {
            billboard(
                static_cast<PirateRender::WeatherSkyMeshCpu>(16+variant),
                boltPosition,
                scale * (0.985f + pulse * 0.045f),
                horizontalBolt,true,
                skyBasis,
                view,
                projection,
                frustum);
            if (pulse > 0.72f)
            {
                const XMFLOAT3 hotCorePosition{
                    boltPosition.x + skyBasis.forwardFloat.x * 0.025f,
                    boltPosition.y + skyBasis.forwardFloat.y * 0.025f,
                    boltPosition.z + skyBasis.forwardFloat.z * 0.025f};
                billboard(
                    static_cast<PirateRender::WeatherSkyMeshCpu>(16+variant),
                    hotCorePosition,
                    scale * 0.992f,
                    horizontalBolt,true,
                    skyBasis,
                    view,
                    projection,
                    frustum);
            }
        }

        if (event.cloudToGround && event.impactTriggered)
        {
            const float impactAge = std::max(0.0f, event.age - 0.095f);
            const float impactLife = 1.0f - SmoothStep01(impactAge / 0.42f);
            if (impactLife > 0.01f)
            {
                Object ring;
                ring.mesh = g_shipRippleMesh;
                ring.position = {strikePosition.x, strikePosition.y + 0.025f, strikePosition.z};
                const float ringScale = event.impactRadius * (0.12f + SmoothStep01(impactAge / 0.42f) * 0.88f);
                ring.scale = {ringScale, 1.0f, ringScale};
                ring.alphaBlended = true;
                impact(PirateRender::WeatherSkyMeshCpu::LightningImpactRing,ring,view,projection,frustum,event.impactRadius);

                Object glow;
                glow.mesh = g_combatImpactCoreMesh;
                glow.position = {strikePosition.x, strikePosition.y + 0.18f, strikePosition.z};
                const float glowScale = event.impactRadius * (0.20f + impactLife * 0.18f);
                glow.scale = {glowScale, glowScale, glowScale};
                glow.rotation = {event.age * 3.0f, event.age * 5.0f, 0.0f};
                glow.alphaBlended = true;
                impact(PirateRender::WeatherSkyMeshCpu::LightningImpactCore,glow,view,projection,frustum,event.impactRadius);
            }
        }
    }

}

#include "rendering/effects/pirate_rain_airborne.h"

template<class State,class Enter,class Visit>
void ForEachOriginalWeatherRainImpactDraw80z(float timeSeconds,const XMFLOAT3& eyePosition,
    const XMMATRIX& view,const XMMATRIX& projection,State& state,Enter&& enter,Visit&& visit)
{
    if (state.rainImpactLastTime < 0.0f || state.rainImpactScene != g_game.scene ||
        timeSeconds < state.rainImpactLastTime || timeSeconds - state.rainImpactLastTime > 0.5f)
        state.rainImpactAnchors = {};
    state.rainImpactScene = g_game.scene;
    state.rainImpactLastTime = timeSeconds;
    const WeatherState weather = WeatherStateAtTime(GameClockSeconds());
    const XMFLOAT3 weatherFocus = WeatherSampleFocusPosition();
    const WeatherFieldSample focusField = SampleWeatherFieldCpu({weatherFocus.x, weatherFocus.z});
    const CloudState focusCloud = ResolveCloudState(focusField);
    const RainState focusRain = ResolveRainState(focusField, focusCloud);
    const float stormStrength = Clamp01(focusField.convection * 0.72f + focusField.instability * 0.28f);
    const float localWind = LocalWeatherWind(weather);
    const float rainExposure = Clamp01(g_game.rainExposure);
    if (focusRain.precipitation <= 0.08f || rainExposure <= 0.04f)
    {
        state.rainImpactAnchors = {};
        return;
    }

    const RenderFrustum frustum = BuildRenderFrustum(view, projection);
    enter();

    // Overlapping near/mid/far sectors cover the water rather than one small
    // ellipse ahead of the camera. Only newly born impacts use these sectors.
    // Each band has its own pool so near impacts cannot consume the far budget.
    // Existing impacts
    // retain their world-space anchor until their cycle ends, including when
    // the camera orbits, translates, or renders the same time again.
    constexpr int kMaxWaterImpacts = 22;
    constexpr int kMaxSolidImpacts = 10;
    const float rainStrength = Clamp01((focusRain.precipitation * 0.82f + stormStrength * 0.30f) * rainExposure);
    const float cycleDuration = 0.52f - rainStrength * 0.20f;
    const float visibleDuration = 0.20f + rainStrength * 0.08f;
    const float windYaw = std::atan2(g_game.windDirection.x, g_game.windDirection.y);
    const float impactViewYaw=PirateControlledCreature::OwnsPlayer()?PirateGraphics::flyCamera.pose.yaw:g_game.camera.yaw;
    const XMFLOAT3 viewForward = CameraForward(impactViewYaw, 0.0f);
    const XMFLOAT3 viewRight = ShipRight(impactViewYaw);
    std::array<int, kWeatherRainImpactBands> waterImpactCount{};
    std::array<int, kWeatherRainImpactBands> solidImpactCount{};
    constexpr std::array<float, kWeatherRainImpactBands> minRadius{2.0f, 16.0f, 34.0f};
    constexpr std::array<float, kWeatherRainImpactBands> maxRadius{20.0f, 40.0f, 72.0f};

    for (int i = 0; i < kWeatherRainImpactCandidates; ++i)
    {
        const int band = i % kWeatherRainImpactBands;
        const int bandSlot = i / kWeatherRainImpactBands;
        const float streamTime = timeSeconds + WeatherHash01(i, 811) * cycleDuration;
        const int cycle = static_cast<int>(std::floor(streamTime / cycleDuration));
        const float age = streamTime - static_cast<float>(cycle) * cycleDuration;
        if (age < 0.0f || age > visibleDuration)
        {
            continue;
        }

        const int cycleSeed = i + cycle * 23;
        auto& anchor = state.rainImpactAnchors[i];
        if (!anchor.valid || anchor.cycle != cycle)
        {
            const float radiusSample = WeatherHash01(cycleSeed, 812);
            const float areaRadius = std::sqrt(minRadius[band] * minRadius[band] + radiusSample *
                (maxRadius[band] * maxRadius[band] - minRadius[band] * minRadius[band]));
            // Jittered angular strata avoid random clumps, without drawing a
            // regular grid. The 150-degree sector includes peripheral water.
            const float angleSample = (static_cast<float>(bandSlot) + WeatherHash01(cycleSeed, 813)) /
                static_cast<float>(kWeatherRainImpactsPerBand);
            const float areaAngle = (angleSample - 0.5f) * (XM_PI * 5.0f / 6.0f);
            const float forwardDistance = std::cos(areaAngle) * areaRadius;
            const float lateralDistance = std::sin(areaAngle) * areaRadius;
            anchor.position = {
                eyePosition.x + viewForward.x * forwardDistance + viewRight.x * lateralDistance,
                0.0f,
                eyePosition.z + viewForward.z * forwardDistance + viewRight.z * lateralDistance};
            anchor.weatherPosition = {
                weatherFocus.x + (anchor.position.x - eyePosition.x),
                weatherFocus.z + (anchor.position.z - eyePosition.z)};
            anchor.windYaw = windYaw;
            anchor.cycle = cycle;
            anchor.valid = true;
        }
        XMFLOAT3 impactPosition = anchor.position;
        const float impactAngle = anchor.windYaw + (WeatherHash01(cycleSeed, 817) - 0.5f) * 0.42f;
        const WeatherFieldSample impactField = SampleWeatherFieldCpu(anchor.weatherPosition);
        const CloudState impactCloud = ResolveCloudState(impactField);
        const RainState impactRain = ResolveRainState(impactField, impactCloud);
        if (WeatherHash01(cycleSeed, 816) > Clamp01(impactRain.precipitation * rainExposure))
        {
            continue;
        }

        bool solidSurface = g_game.scene != SceneKind::WorldMap;
        float surfaceY = SceneVisualGroundY(impactPosition);
        if (g_game.scene == SceneKind::WorldMap)
        {
            const XMFLOAT3 deckLocal = ShipVisualWorldToLocal(impactPosition, g_game.shipPosition, g_game.shipYaw);
            if (IsInsideWorldShipDeckLocal(deckLocal, 0.05f))
            {
                solidSurface = true;
                impactPosition = ShipVisualLocalToWorld(
                    {deckLocal.x, kDeckGroundY + 0.025f, deckLocal.z},
                    g_game.shipPosition,
                    g_game.shipYaw);
                surfaceY = impactPosition.y;
            }
            else
            {
                const int islandIndex = ActiveWorldTerrainIslandAt(impactPosition, 0.15f);
                solidSurface = islandIndex >= 0;
                surfaceY = solidSurface
                    ? IslandWorldHeightAt(g_game.islands[static_cast<size_t>(islandIndex)], impactPosition.x, impactPosition.z) + 0.025f
                    : ShipPhysicsWaveHeightAt(impactPosition.x, impactPosition.z, timeSeconds) + 0.018f;
            }
        }
        impactPosition.y = surfaceY;
        if (TownPreviewHasRainCover(impactPosition)) continue;

        const float lifeT = Clamp01(age / visibleDuration);
        const float appear = SmoothStep01(std::min(1.0f, lifeT * 7.0f));
        const float fade = 1.0f - SmoothStep01(lifeT);
        const float seedSize = 0.78f + WeatherHash01(cycleSeed, 814) * 0.44f;

        if (!solidSurface && waterImpactCount[band] < kMaxWaterImpacts)
        {
            Object ring;
            ring.mesh = g_weatherRainRippleMesh;
            ring.position = impactPosition;
            ring.rotation = {
                0.0f,
                impactAngle,
                0.0f};
            const float ringScale = (0.12f + lifeT * (0.90f + rainStrength * 0.28f)) * seedSize * appear *
                (0.62f + fade * 0.38f);
            const float windStretch = 1.04f + localWind * 0.22f + WeatherHash01(cycleSeed, 818) * 0.08f;
            ring.scale = {
                ringScale * windStretch,
                1.0f,
                ringScale * (0.88f - localWind * 0.08f)};
            ring.alphaBlended = true;
            visit(1u,ring,view,projection,frustum,1.10f);

            // The short rebound remains subordinate to the fragmented surface
            // arc; it supplies contact without recreating a perfect double ring.
            for (int crownIndex = 0; crownIndex < 2; ++crownIndex)
            {
                const float side = crownIndex == 0 ? -1.0f : 1.0f;
                Object crown;
                crown.mesh = g_weatherRainMesh;
                crown.position = impactPosition;
                crown.position.y += 0.025f + fade * 0.030f;
                crown.rotation = {0.0f, impactAngle + side * 0.72f, side * (0.74f + localWind * 0.08f)};
                const float crownScale = appear * fade * seedSize * (0.74f + rainStrength * 0.34f);
                crown.scale = {0.25f * crownScale, 0.15f * crownScale, 1.0f};
                crown.alphaBlended = true;
                visit(0u,crown,view,projection,frustum,0.36f);
            }
            ++waterImpactCount[band];
            continue;
        }

        if (!solidSurface || solidImpactCount[band] >= kMaxSolidImpacts)
        {
            continue;
        }

        Object groundRing;
        groundRing.mesh = g_weatherRainRippleMesh;
        groundRing.position = impactPosition;
        groundRing.position.y += 0.008f;
        const float groundRingScale = (0.055f + lifeT * 0.28f) * seedSize * appear * (0.42f + fade * 0.58f);
        groundRing.scale = {groundRingScale, 1.0f, groundRingScale};
        groundRing.alphaBlended = true;
        visit(1u,groundRing,view,projection,frustum,0.36f);

        // Crossed, collapsing rain cards read as a tiny crown-like rebound on
        // wood, sand and rock without adding another dedicated mesh.
        for (int spikeIndex = 0; spikeIndex < 2; ++spikeIndex)
        {
            const float side = spikeIndex == 0 ? -1.0f : 1.0f;
            Object rebound;
            rebound.mesh = g_weatherRainMesh;
            rebound.position = impactPosition;
            rebound.position.y += 0.035f + fade * 0.035f;
            rebound.rotation = {
                0.0f,
                anchor.windYaw + side * (0.58f + WeatherHash01(cycleSeed, 815) * 0.20f),
                side * (0.52f + localWind * 0.12f)};
            const float reboundScale = fade * appear * seedSize;
            rebound.scale = {0.34f * reboundScale, (0.13f + rainStrength * 0.07f) * reboundScale, 1.0f};
            rebound.alphaBlended = true;
            visit(0u,rebound,view,projection,frustum,0.30f);
        }
        ++solidImpactCount[band];
    }
}

#include "rendering/atmosphere/pirate_rain_impacts.h"

void UpdateTransientEffectLightingAndFog(float timeSeconds)
{
    struct Source
    {
        auto ExplosionTimingFor(ExplosionStyle style) const { return ::ExplosionTimingFor(style); }
        float ExplosionDischargePulse(float t) const { return ::ExplosionDischargePulse(t); }
    } source;
    const auto result = PirateRender::BuildOriginalTransientEffectLightingAndFogCpu(
        g_game,timeSeconds,kPi,source);
    g_transientEffectLightPositionRadius = result.transientEffectLightPositionRadius;
    g_transientEffectLightColorIntensity = result.transientEffectLightColorIntensity;
    g_localFogPositionRadius = result.localFogPositionRadius;
    g_localFogColorDensity = result.localFogColorDensity;
    g_localFogShapeParams = result.localFogShapeParams;
    g_localFogControl = result.localFogControl;
}
