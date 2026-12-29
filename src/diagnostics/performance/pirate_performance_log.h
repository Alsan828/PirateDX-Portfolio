#pragma once
#include "rendering/water/pirate_ocean_interaction_v2_controls.h"
#include <bcrypt.h>
#include <dxgi1_2.h>
#include "rendering/dx11/pirate_dx11_presentation.h"
#include "rendering/scene/pirate_render_sampling.h"
#include "rendering/pirate_visual_equivalent_candidates.h"
#include <intrin.h>
#include <filesystem>
#include <future>
#include <locale>
#pragma comment(lib, "bcrypt.lib")

// User-operated DX11 recording. Reuses the nonblocking renderer query ring;
// neither the writer nor the capture owns a D3D object or changes scene quality.
namespace PerformanceLog
{
using Clock=std::chrono::steady_clock;
inline constexpr size_t kMaxFrames=36000,kMaxConditions=1024,kNoRow=size_t(-1);
// Long audit captures may change real camera FOV every frame. CaptureSettings
// has one call per recorded Render, so this covers every bounded frame.
inline constexpr size_t ConditionLimit(double seconds){return seconds>120?kMaxFrames:kMaxConditions;}
inline constexpr const char* kPassNames[]{"reflection","wake","opaque","ocean","shoreline","water_particles",
    "wind_visual","atmosphere_raymarch","atmosphere_composite","transparent_effects","water_probe",
    "ocean_copy","ocean_far","ocean_near","crest_spray_update","crest_spray_draw","cloud_density_sun",
    "cloud_temporal","shadow","ladder_deform","cloud_pipeline","frame_total","water_depth_copy","water_ordered_draw",
    "wake_buffer_upload","wake_map_draw","wake_near_map_draw","wake_far_map_draw","wake_swimmer_map_draw","rain_airborne","rain_impacts","ocean_interaction_v2",
    "planar_sky","planar_geometry","main_sky","sea_sky_probe_trace","sea_sky_probe_mips","near_cloud_shadow_map","far_cloud_shadow_map","ocean_color_copy","ocean_depth_copy"};
static_assert(std::size(kPassNames)==kOceanGpuPassCount,"Update performance export stage names");

// Names and values share one list. Snapshots are compared by value, never struct
// padding. Weather transitions and camera motion belong to the per-frame CSV.
#define PIRATE_PERF_SETTINGS(X) \
    X(output_width,g_renderer.width) X(output_height,g_renderer.height) \
    X(scene_width,SceneRenderWidth()) X(scene_height,SceneRenderHeight()) \
    X(present_sync_interval,PirateGraphics::dx11PresentSyncInterval) \
    X(application_fps_cap_hz,g_townWorldLightLab.enabled?30:0) \
    X(cloud_shared_native_requested,PirateGraphics::workbench.cloudSharedNativeTrace) \
    X(cloud_shared_native_available,CloudVolume::sharedNativeCompositeShader.Get()!=nullptr) \
    X(ocean_quality,g_game.debugOceanQuality) X(cloud_quality,g_game.debugCloudQuality) \
    X(ocean_interaction_v2,OceanInteractionV2Controls::enabled) X(ocean_interaction_hz,OceanInteractionV2Controls::hz) \
    X(ocean_interaction_ship,OceanInteractionV2Controls::shipSources) \
    X(water_render_look,g_game.debugWaterRenderLook) \
    X(town_quality,g_game.townQuality) X(town_cloud_precision,g_game.townCloudPrecision) \
    X(town_reflection_precision,g_game.townReflectionPrecision) X(town_water_quality,g_game.townWaterQuality) \
    X(cloud_divisor_requested,CloudVolume::RequestedDivisor()) X(cloud_resolution_override,CloudComparison::resolutionOverride) \
    X(clouds,g_game.debugVolumetricCloudsEnabled) X(cloud_temporal,g_game.debugCloudTemporalEnabled) \
    X(cloud_development,g_game.debugCloudDevelopment) X(cloud_continuous_distance,g_game.debugCloudContinuousDistance) \
    X(cloud_contour_aa,g_game.debugCloudEdgeAA) X(cloud_lobe_detail,g_game.debugCloudLobeDetail) \
    X(cloud_cut_reconstruction_candidate,g_game.debugCloudCutReconstructionCandidate) \
    X(cloud_single_native_sample,g_game.debugCloudSingleNativeSample) \
    X(cloud_beam_reconstruction,g_game.debugCloudBeamReconstruction) \
    X(cloud_layout_empty_skip,g_game.debugCloudLayoutEmptySkip) \
    X(cloud_cirrus,g_game.debugCloudCirrusRework) X(cloud_storm,g_game.debugCloudStormRework) \
    X(cloud_storm_top_trim,g_game.debugCloudStormTopTrim) \
    X(cloud_storm_depth_limit,g_game.debugCloudStormDepthLimit) \
    X(cloud_bank_altitude,g_game.debugCloudBankAltitude) \
    X(cloud_bank_height_spread,g_game.debugCloudBankHeightSpread) \
    X(cloud_algorithm,CloudMaterial::settings.variant.x) \
    X(cloud_height_erosion,CloudMaterial::settings.variant.y) \
    X(cloud_thin_wisps,CloudMaterial::settings.variant.z) \
    X(cloud_bottom_occlusion,CloudMaterial::settings.variant.w) \
    X(cloud_mat_shape_bias,CloudMaterial::settings.shape0.x) \
    X(cloud_mat_shape_contrast,CloudMaterial::settings.shape0.y) \
    X(cloud_mat_wisp_speed,CloudMaterial::settings.shape0.z) X(cloud_mat_curl,CloudMaterial::settings.shape0.w) \
    X(cloud_mat_erosion_bias,CloudMaterial::settings.shape1.x) \
    X(cloud_mat_erosion_strength,CloudMaterial::settings.shape1.y) X(cloud_mat_density,CloudMaterial::settings.shape1.z) \
    X(cloud_mat_detail_size,CloudMaterial::settings.shape1.w) \
    X(cloud_mat_medium_groups,CloudMaterial::settings.lightning.z) \
    X(cloud_unifiedGeometry_x,CloudMaterial::settings.unifiedGeometry.x) \
    X(cloud_unifiedGeometry_y,CloudMaterial::settings.unifiedGeometry.y) \
    X(cloud_unifiedGeometry_z,CloudMaterial::settings.unifiedGeometry.z) \
    X(cloud_unifiedGeometry_w,CloudMaterial::settings.unifiedGeometry.w) \
    X(cloud_unifiedHumidity_x,CloudMaterial::settings.unifiedHumidity.x) \
    X(cloud_unifiedHumidity_y,CloudMaterial::settings.unifiedHumidity.y) \
    X(cloud_unifiedHumidity_z,CloudMaterial::settings.unifiedHumidity.z) \
    X(cloud_unifiedHumidity_w,CloudMaterial::settings.unifiedHumidity.w) \
    X(cloud_unifiedShape_x,CloudMaterial::settings.unifiedShape.x) \
    X(cloud_unifiedShape_y,CloudMaterial::settings.unifiedShape.y) \
    X(cloud_unifiedShape_z,CloudMaterial::settings.unifiedShape.z) \
    X(cloud_unifiedShape_w,CloudMaterial::settings.unifiedShape.w) \
    X(cloud_mat_shadow,CloudMaterial::settings.lighting.x) X(cloud_mat_ambient,CloudMaterial::settings.lighting.y) \
    X(cloud_mat_multiscatter,CloudMaterial::settings.lighting.z) X(cloud_mat_rim_focus,CloudMaterial::settings.lighting.w) \
    X(cloud_mat_tint_r,CloudMaterial::settings.tint.x) X(cloud_mat_tint_g,CloudMaterial::settings.tint.y) X(cloud_mat_tint_b,CloudMaterial::settings.tint.z) \
    X(cloud_mat_storm_tint_r,CloudMaterial::settings.stormTint.x) X(cloud_mat_storm_tint_g,CloudMaterial::settings.stormTint.y) X(cloud_mat_storm_tint_b,CloudMaterial::settings.stormTint.z) \
    X(cloud_mat_lightning_core,CloudMaterial::settings.lightning.x) X(cloud_mat_lightning_fill,CloudMaterial::settings.lightning.y) \
    X(cloud_lightning_enabled,g_game.debugCloudLightningEnabled) \
    X(cloud_lightning_density,g_game.debugCloudLightningDensity) \
    X(cloud_raw,g_game.debugCloudRawAtmosphere) X(cloud_uneroded,g_game.debugCloudUnErodedBody) \
    X(cloud_diagnostic,g_game.debugCloudDiagnosticView) X(cloud_morphology,g_game.debugCloudMorphologyView) \
    X(weather_field_view,g_game.debugWeatherFieldView) X(fog_profile,g_game.debugFogProfile) \
    X(volumetric_light,g_game.debugVolumetricLightEnabled) X(scene_lighting,g_game.debugSceneLightingEnabled) \
    X(scene_shadows,g_game.debugSceneShadowsEnabled) X(pbr,g_game.debugPbrMaterialsEnabled) \
    X(material_wear,g_game.debugMaterialWearEnabled) X(shoreline,g_game.debugShorelineEnabled) \
    X(wind_visuals,g_game.debugWindVisualsEnabled) X(wind_simulation_paused,g_game.debugWindSimulationPaused) \
    X(wind_visuals_paused,g_game.debugWindVisualAnimationPaused) X(wake_emission,g_game.debugShipWakeEmissionEnabled) \
    X(wake_waves,g_game.debugShipWakeWaveFieldEnabled) X(wake_frozen,g_game.debugShipWakeMapFrozen) \
    X(storm_wake_disabled,g_game.debugStormWakeDisabled) X(storm_ship_trails_suppressed,ShipWake::StormTrailsSuppressed(g_game)) \
    X(wake_far_core_cull,ShipWakeRender::cullFarCoveredByNear) \
    X(water_patch_culling,g_game.debugWaterPatchCullingEnabled) \
    X(water_giant_high_camera_lod,g_game.debugGiantHighCameraWaterLod) \
    X(water_sea_opaque_cull,SeaWaterOcclusionRequested()) \
    X(nw_ab_state,NearWaterOpt::abState) \
    X(time_scale,g_game.debugTimeScale) X(freeze_daylight,PirateGraphics::workbench.freezeDaylight) \
    X(free_camera,PirateGraphics::flyCamera.enabled) X(free_camera_fov,PirateGraphics::flyCamera.pose.fov) \
    X(free_camera_near,PirateGraphics::flyCamera.nearClip) X(free_camera_far,PirateGraphics::flyCamera.farClip) \
    X(showcase_own_ship,s.ownShip) X(showcase_other_ships,s.otherShips) X(showcase_actors,s.actors) \
    X(showcase_foliage,s.foliage) X(showcase_buildings,s.authoredBuildings) \
    X(showcase_static,s.staticScene) X(showcase_dynamic,s.dynamicScene) X(showcase_water,s.water) \
    X(showcase_particles,s.particles) X(showcase_glass,s.glass) X(showcase_shadows,s.shadows) \
    X(showcase_reflections,s.reflections) X(showcase_wake,s.wakeMaps) X(showcase_shoreline,s.shoreline) \
    X(showcase_atmosphere,s.atmosphere) X(showcase_fog,s.fog) X(showcase_clouds,s.clouds) \
    X(showcase_wind,s.wind) X(showcase_fire,s.fire) X(showcase_hud,s.hud) X(showcase_viewmodel,s.viewmodel) \
    X(showcase_direct,s.directLight) X(showcase_ambient,s.ambientLight) X(showcase_local,s.localLights) \
    X(showcase_baked,s.bakedLighting) X(showcase_wireframe,s.wireframe) X(showcase_water_wireframe,s.waterWireframe) \
    X(showcase_cull,s.cullBackFaces) X(showcase_water_shading,s.waterShading) \
    X(showcase_mesh_view,s.meshView) X(showcase_screen_view,s.screenView) X(showcase_tessellation,s.tessellation) \
    X(showcase_tess_factor,s.tessFactor) X(showcase_displacement,s.displacement) \
    X(showcase_exposure,s.exposure) X(showcase_gamma,s.gamma) X(showcase_saturation,s.saturation) \
    X(crest_foam,s.oceanCrestFoam) X(residual_foam,s.oceanResidualFoam) X(crest_lace,s.oceanCrestLace) \
    X(crest_alignment,s.crestAlignment) X(crest_appearance,s.crestUnifiedAppearance) X(crest_diagnostic,s.crestDiagnostic) \
    X(crest_spray,s.oceanCrestSpray) X(spindrift,s.oceanSpindrift) X(spray_density,s.crestSprayDensity) \
    X(spray_size,s.crestSpraySize) X(spray_lifetime,s.crestSprayLifetime) X(spray_wind,s.crestSprayWind) \
    X(spray_sensitivity,s.crestSpraySensitivity) X(spray_opacity,s.crestSprayOpacity) \
    X(foam_zero_work_enabled,(PirateGraphics::NaturalSeaSurfaceFlags(s)&PirateGraphics::FoamZeroWorkFlag)!=0) \
    X(cloud_sun_zero_work_enabled,PirateGraphics::cloudSunZeroWorkEnabled) \
    X(wake_island_interaction_ignored,ShipWakeRender::ignoreIslandInteraction) \
    X(wake_mrt_split_enabled,ShipWakeRender::mrtSplitEnabled) \
    X(wake_mrt_append_masks_enabled,ShipWakeRender::mrtAppendMasksEnabled) \
    X(candidate_reuse_main_sea,PirateVisualEquivalentCandidates::reusePreparedMainSea) \
    X(candidate_omit_cloud_upload,PirateVisualEquivalentCandidates::omitOverwrittenCloudConstants) \
    X(candidate_omit_crest_noise,PirateVisualEquivalentCandidates::omitOverwrittenCrestNoise) \
    X(candidate_wake_small_tiles,ShipWakeRender::smallTileDedupEnabled) \
    X(cloud_view_step_percent,std::clamp(RenderSampling::settings.cloudViewPercent,50,200)) \
    X(cloud_light_step_percent,std::clamp(RenderSampling::settings.cloudLightPercent,50,200)) \
    X(cloud_lod_near_middle_distance,cloudDistanceLod.x) X(cloud_lod_middle_far_distance,cloudLodDistance.z) \
    X(cloud_lod_transition_width,cloudDistanceLod.y) X(cloud_noise_lod_bias,cloudLodDistance.w) \
    X(cloud_volume_max_distance,cloudLodDistance.x) X(cloud_volume_fade_start,cloudLodDistance.y)
#define PIRATE_PERF_NAME(name,value) #name,
inline constexpr const char* kSettingNames[]{PIRATE_PERF_SETTINGS(PIRATE_PERF_NAME)};
#undef PIRATE_PERF_NAME
#define PIRATE_PERF_INDEX(name,value) name,
enum class SettingIndex:size_t { PIRATE_PERF_SETTINGS(PIRATE_PERF_INDEX) };
#undef PIRATE_PERF_INDEX
inline constexpr SettingIndex kCloudSamplingSettings[]{
    SettingIndex::cloud_view_step_percent,SettingIndex::cloud_light_step_percent,
    SettingIndex::cloud_lod_near_middle_distance,SettingIndex::cloud_lod_middle_far_distance,
    SettingIndex::cloud_lod_transition_width,SettingIndex::cloud_noise_lod_bias,
    SettingIndex::cloud_volume_max_distance,SettingIndex::cloud_volume_fade_start};
inline constexpr SettingIndex kUnifiedCloudSettings[]{
    SettingIndex::cloud_height_erosion,SettingIndex::cloud_thin_wisps,SettingIndex::cloud_bottom_occlusion,
    SettingIndex::cloud_unifiedGeometry_x,    SettingIndex::cloud_unifiedGeometry_y,    SettingIndex::cloud_unifiedGeometry_z,    SettingIndex::cloud_unifiedGeometry_w,    SettingIndex::cloud_unifiedHumidity_x,    SettingIndex::cloud_unifiedHumidity_y,    SettingIndex::cloud_unifiedHumidity_z,    SettingIndex::cloud_unifiedHumidity_w,    SettingIndex::cloud_unifiedShape_x,    SettingIndex::cloud_unifiedShape_y,    SettingIndex::cloud_unifiedShape_z,    SettingIndex::cloud_unifiedShape_w};
using Settings=std::array<double,std::size(kSettingNames)>;
inline Settings ReadSettings()
{
    const auto& s=PirateGraphics::showcase;
    const auto cloudDistanceLod=RenderSampling::CloudDistanceLodConstants();
    const auto cloudLodDistance=RenderSampling::CloudLodDistanceConstants();
#define PIRATE_PERF_VALUE(name,value) double(value),
    return {{PIRATE_PERF_SETTINGS(PIRATE_PERF_VALUE)}};
#undef PIRATE_PERF_VALUE
}
#undef PIRATE_PERF_SETTINGS

enum class Phase { Idle,Warmup,Recording,Draining,Writing,Ready,Failed };
enum class CpuStage:size_t { Messages,EntryInput,ClockWeather,Simulation,Progression,Audio,Streaming,RenderPresent,PreviousTail,Count };
inline constexpr const char* kCpuNames[]{"messages","entry_input","clock_weather","simulation","progression","audio","streaming","render_present","previous_tail"};
enum class RenderStage:size_t { Rebuild,Shadow,Reflection,Wake,Opaque,Ocean,Shoreline,WaterParticles,Post,ParticleCollect,ParticleSort,DepthCopySubmit,CrestDraw,
    Wind,WindPrepare,WindSubmit,WindOrder,WindMap,WindPackUnmap,WindConstantsBuild,WindConstantsUpload,WindBind,WindDraw,WindRestore,WindTail,
    ShadowPrepare,RainAirborne,RainPrepare,RainSort,RainSubmit,RainImpacts,Count };
inline constexpr const char* kRenderCpuNames[]{"rebuild","shadow","reflection","wake","opaque","ocean","shoreline","water_particles","post","particle_collect","particle_sort","depth_copy_submit","crest_draw",
    "wind","wind_prepare","wind_submit","wind_order","wind_map","wind_pack_unmap","wind_constants_build","wind_constants_upload","wind_bind","wind_draw","wind_restore","wind_tail",
    "shadow_prepare","rain_airborne","rain_prepare","rain_sort","rain_submit","rain_impacts"};
inline constexpr size_t kCpuCount=size_t(CpuStage::Count),kRenderCpuCount=size_t(RenderStage::Count);
static_assert(std::size(kCpuNames)==kCpuCount&&std::size(kRenderCpuNames)==kRenderCpuCount,"Update CPU log names");
inline constexpr const char* kCloudPaths[]{"not_observed","layer_composite","native","native_diagnostic","native_resource_fallback","native_shader_fallback","atmosphere_bypass","clouds_bypass","other_native_fallback","layer_composite_shared_native"};
struct WakeCounters
{
    bool observed=false,enabled=false,visibleWater=false,updated=false,cacheActive=false;
    uint64_t sourceRevision=0,cacheRevision=0,sourceParticles=0,sourceWaves=0,cachedParticles=0,cachedInstances=0,cachedTiles=0;
    uint64_t submittedInstances=0,drawCalls=0,uploads=0,uploadedBytes=0,indexLeafChecks=0;
    uint64_t tileCandidateVisits=0,tileDuplicateVisits=0;
    double indexCpuMs=0;
    ShipWakeRender::FrameDetails details;
};
inline constexpr const char* kWakeDetailNames[]{"visited","expired","suppressed","zero_contribution","foam","wave","sweep","radial","explosion"};
inline auto WakeDetailValues(const ShipWakeRender::FrameDetails& d)
{
    return std::array<uint64_t,std::size(kWakeDetailNames)>{{d.visited,d.expired,d.suppressed,d.zeroContribution,d.foam,d.wave,d.sweep,d.radial,d.explosion}};
}
inline constexpr const char* kWakeDetailCpuNames[]{"particles","maps","indices","buffer_upload","map_draw","spatial_index","mrt_group"};
inline auto WakeDetailCpuValues(const ShipWakeRender::FrameDetails& d)
{
    return std::array<double,std::size(kWakeDetailCpuNames)>{{d.particlesMs,d.mapsMs,d.indicesMs,d.uploadMs,d.drawMs,d.spatialIndexMs,d.mrtGroupMs}};
}
inline constexpr const char* kWakeMapDetailNames[]{"near_submitted_instances","far_submitted_instances","swimmer_submitted_instances",
    "far_core_culled_instances","far_core_skipped_submissions","far_core_cull_enabled"};
inline auto WakeMapDetailValues(const ShipWakeRender::FrameDetails& d)
{
    return std::array<uint64_t,std::size(kWakeMapDetailNames)>{{d.nearSubmitted,d.farSubmitted,d.swimmerSubmitted,
        d.farCoreCulledInstances,d.farCoreSkippedSubmissions,d.farCoreCullEnabled}};
}
struct WaterCounters
{
    bool observed=false,enabled=false,hasDepthConsumers=false;
    uint64_t sourceObjects=0,visibleObjects=0,objectSubmitCalls=0,genericSubmitCalls=0,shaderSwitches=0,depthCopies=0;
    uint64_t frameInputCaptures=0,frameInputReuses=0;
    uint64_t batchDrawCalls=0,batchedObjects=0,batchUploads=0,batchUploadedBytes=0,batchFallbackObjects=0;
};
struct WindCounters
{
    bool observed=false,called=false,enabled=false,postAtmosphere=false,resourcesReady=false,submissionCalled=false,mapObserved=false;
    bool foregroundBegin=false,foregroundEnd=false;
    uint64_t activeStrokes=0,visibleItems=0,orderedItems=0,drawCalls=0,meshSwitches=0,constantUpdates=0,uploadedBytes=0,vertices=0,triangles=0;
    int32_t mapResult=0;
};
inline constexpr const char* kWindCounterNames[]{"observed","called","enabled","post_atmosphere","resources_ready","submission_called","map_observed",
    "foreground_begin","foreground_end","active_strokes","visible_items","ordered_items","draw_calls","mesh_switches","constant_updates","uploaded_bytes","vertices","triangles"};
inline auto WindValues(const WindCounters& w)
{
    return std::array<uint64_t,std::size(kWindCounterNames)>{{w.observed,w.called,w.enabled,w.postAtmosphere,w.resourcesReady,w.submissionCalled,w.mapObserved,
        w.foregroundBegin,w.foregroundEnd,w.activeStrokes,w.visibleItems,w.orderedItems,w.drawCalls,w.meshSwitches,w.constantUpdates,w.uploadedBytes,w.vertices,w.triangles}};
}
inline constexpr const char* kWakeCounterNames[]{"observed","enabled","visible_water","updated","cache_active","source_revision","cache_revision","source_particles","source_waves","cached_particles","cached_instances","cached_tiles","submitted_instances","draw_calls","uploads","uploaded_bytes","index_leaf_checks","tile_candidate_visits","tile_duplicate_visits"};
inline auto WakeValues(const WakeCounters& w)
{
    return std::array<uint64_t,std::size(kWakeCounterNames)>{{w.observed,w.enabled,w.visibleWater,w.updated,w.cacheActive,w.sourceRevision,w.cacheRevision,w.sourceParticles,w.sourceWaves,w.cachedParticles,w.cachedInstances,w.cachedTiles,w.submittedInstances,w.drawCalls,w.uploads,w.uploadedBytes,w.indexLeafChecks,w.tileCandidateVisits,w.tileDuplicateVisits}};
}
inline constexpr const char* kWaterCounterNames[]{"observed","enabled","has_depth_consumers","source_objects","visible_objects","object_submit_calls","generic_submit_calls","shader_switches","depth_copies","frame_input_captures","frame_input_reuses","batch_draw_calls","batched_objects","batch_uploads","batch_uploaded_bytes","batch_fallback_objects"};
inline auto WaterValues(const WaterCounters& w)
{
    return std::array<uint64_t,std::size(kWaterCounterNames)>{{w.observed,w.enabled,w.hasDepthConsumers,w.sourceObjects,w.visibleObjects,w.objectSubmitCalls,w.genericSubmitCalls,w.shaderSwitches,w.depthCopies,w.frameInputCaptures,w.frameInputReuses,w.batchDrawCalls,w.batchedObjects,w.batchUploads,w.batchUploadedBytes,w.batchFallbackObjects}};
}
enum class GpuState:uint8_t { NoQuery,Pending,Skipped,Valid,Invalid,Unresolved };
inline constexpr const char* kGpuStates[]{"no_query","pending","not_executed","valid","invalid","unresolved"};
enum Flag:unsigned { NotPlaying=1,Paused=2,Background=4,Panel=8,Frozen=16,Diagnostic=32,
    NoCamera=64,GameplayMenu=128,PreviousExcluded=256,NoSettings=512 };
struct Frame
{
    uint64_t source=0; double elapsed=0,interval=-1,update=-1,render=-1,present=-1;
    unsigned flags=0,condition=unsigned(-1); bool cpuReady=false,cameraReady=false;
    int flow=0,scene=0,mode=0,battlePhase=0; bool battle=false,environmentReady=false;
    uint32_t seed=0,weatherRevision=0; int weatherPreset=0; bool manualWeather=false;
    float gameClock=0,worldTime=0,shipSpeed=0,shipYaw=0,weatherTransition=0;
    std::array<float,6> weatherControls{};
    std::array<float,kDebugWeatherPresetCount> weatherWeights{};
    WeatherFieldSample field{}; float rain=0,fog=0,wind=0,storm=0;
    XMFLOAT3 eye{},forward{},ship{}; float projectionX=0,projectionY=0;
    uint64_t submittedObjects=0,filteredObjects=0,submittedIndices=0;
    UINT cloudWidth=0,cloudHeight=0,cloudDivisor=0;
    bool cloudEffective=false,cloudHistory=false;
    unsigned cloudPath=0;
    bool cloudPostObserved=false,cloudHistoryPolicyAccepted=false;
    float cloudLightningEmission=0,cloudLightningApparent=0,cloudPreviousLightningApparent=0;
    // Existing CPU accumulator and committed render constants only: no new
    // sampling, simulation work, GPU queries or history-policy changes.
    float fftCpuBeforeRender=0,fftCpuEndRender=0;
    bool leviathanActive=false,leviathanOwnsPlayer=false,beamCloudObserved=false;
    int leviathanBeamPhase=0;
    size_t leviathanContactSegmentsLast=0;
    float beamCloudRadius=0,beamCloudIntensity=0,beamCloudPreviousRadius=0,beamCloudPreviousIntensity=0;
    float cloudCutCount=0,cloudCutPreviousCount=0,cloudCutMotionPadding=0,cloudCutRayCone=0;
    bool presentObserved=false,foregroundAtRender=false;
    // Automatic protocol sidecar only. Ordinary CSV and eligibility are unchanged.
    UINT64 foregroundBeginWindow=0,foregroundEndWindow=0;
    DWORD foregroundBeginPid=0,foregroundEndPid=0;
    unsigned foregroundEndFlags=0,foregroundWindowEventFlags=0;
    int32_t presentResult=0;
    UINT presentFlags=0;
    uint64_t foregroundReturnSerial=0;
    uint64_t resizeRequests=0,resizeAttempts=0;
    double foregroundReturnAgeMs=-1;
    bool gpuQueueObserved=false,gpuQueryResolved=false;
    unsigned gpuPendingBeforePresent=0;
    uint64_t gpuQueryResolveLagFrames=0;
    double gpuOldestPendingAgeFrames=-1,gpuQueryReadyAgeMs=-1,gpuQueryPollCpuMs=-1;
    std::array<double,kCpuCount> cpuStages{};
    std::array<double,kRenderCpuCount> renderCpu{};
    bool cpuTraceReady=false;
    double cpuUnattributed=0;
    bool simulationObserved=false,buoyancyObserved=false,waterResponseObserved=false,navalObserved=false;
    uint64_t simulationSerial=0;
    double buoyancyCpu=-1,waterContactCpu=-1,sprayCpu=-1,wakeSourceCpu=-1;
    NavalPerformanceFrame naval;
    std::array<double,kCreatureCpuCount> creatureCpu{};
    std::array<uint64_t,kCreatureCpuCount> creatureCalls{};
    std::array<uint64_t,kSeaContactCounterCount> seaContactCounts{};
    SkyWaterFftObservation::Counts skyWaterFftCounts{};
    ShipWaterObservation::Observation shipWater;
    TownSubmissionObservation::Record townSubmission;
    double skyWaterFftBuildMs=0,skyBubbleFftBuildMs=0;
    bool rainCountsObserved=false;
    std::array<size_t,3> rainCandidates{},rainVisible{};
    WakeCounters wake;
    WaterCounters water;
    bool seaWaterOcclusionObserved=false,seaWaterOcclusionActive=false;
    std::string seaWaterOcclusionReason;
    uint64_t seaWaterOcclusionDraws=0;
    WindCounters windSubmission;
    SceneRebuildObservation::Counters rebuild;
    Clock::time_point windPassBegin{},windSubmissionEnd{};
    std::array<float, size_t(RenderStageTiming::CpuStage::Count)> textureCpu{{-1,-1,-1}};
    std::array<float,kOceanGpuPassCount> gpu{};
    std::array<GpuState,kOceanGpuPassCount> gpuState{};
    GpuState gpuFrame=GpuState::NoQuery;
    bool cloudSunZeroWorkObserved=false,cloudSunZeroWorkConflict=false;
    unsigned cloudSunZeroWorkFlags=0;
    Frame(){renderCpu.fill(-1);}
};
struct Session
{
    std::string utc,reason,metadata,presentationMetadata,identity,audit,exeHash,identityHash,label;
    std::filesystem::path root;
    double requestedSeconds=60,recordedSeconds=0;
    bool durationComplete=false;
    std::vector<Frame> frames;
    std::vector<Settings> conditions;
};
struct Tag { uint64_t session=0,source=0; size_t row=kNoRow; Clock::time_point submitted{}; };
struct ExportResult { bool ok=false; std::string path,error; };
inline Phase phase=Phase::Idle;
inline int durationChoice=1;
inline char captureLabel[96]="manual";
inline uint64_t sessionSerial=0,lastSimulationObservationSerial=0;
inline std::shared_ptr<Session> capture;
inline std::array<Tag,Renderer::kOceanGpuQueryCount> tags{};
inline size_t activeRow=kNoRow,pendingGpu=0;
inline Clock::time_point warmupStart{},recordStart{},drainStart{},previousEnd{};
inline unsigned previousFlags=NotPlaying,windowEvents=0;
inline bool foregroundKnown=false,previousForeground=false;
inline uint64_t foregroundReturnSerial=0;
inline uint64_t resizeRequests=0,resizeAttempts=0;
inline Clock::time_point foregroundReturnTime{};
inline std::future<ExportResult> writer;
inline std::string status="No recording yet",exportPath,exportError;
inline std::array<double,kCpuCount> pendingCpu{};
inline bool Busy(){return phase==Phase::Warmup||phase==Phase::Recording||phase==Phase::Draining||phase==Phase::Writing;}
inline bool ObservingCpu(){return phase==Phase::Warmup||phase==Phase::Recording||(phase==Phase::Draining&&activeRow!=kNoRow);}
inline void CpuRange(CpuStage stage,Clock::time_point begin,Clock::time_point end)
{
    if(ObservingCpu())pendingCpu[size_t(stage)]+=std::chrono::duration<double,std::milli>(end-begin).count();
}
struct CpuScope
{
    CpuStage stage;Clock::time_point begin{};uint64_t session=0;bool active=false;
    explicit CpuScope(CpuStage value):stage(value),session(sessionSerial),active(ObservingCpu()){if(active)begin=Clock::now();}
    CpuScope(const CpuScope&)=delete;CpuScope& operator=(const CpuScope&)=delete;
    void Finish(){if(active){if(session==sessionSerial)CpuRange(stage,begin,Clock::now());active=false;}}
    ~CpuScope(){Finish();}
};
inline void RenderCpu(RenderStage stage,double milliseconds)
{
    if(activeRow==kNoRow)return;
    capture->frames[activeRow].renderCpu[size_t(stage)]=milliseconds;
}
struct RenderCpuScope
{
    RenderStage stage;Clock::time_point begin{};uint64_t session=0;size_t row=kNoRow;
    explicit RenderCpuScope(RenderStage value):stage(value),session(sessionSerial),row(activeRow){if(row!=kNoRow)begin=Clock::now();}
    RenderCpuScope(const RenderCpuScope&)=delete;RenderCpuScope& operator=(const RenderCpuScope&)=delete;
    void Finish(){if(row!=kNoRow){if(session==sessionSerial&&row==activeRow)RenderCpu(stage,std::chrono::duration<double,std::milli>(Clock::now()-begin).count());row=kNoRow;}}
    ~RenderCpuScope(){Finish();}
};
struct SceneRebuildScope
{
    uint64_t serial=sessionSerial;size_t row=activeRow;
    bool owned=false;
    SceneRebuildScope()
    {
        if(row!=kNoRow&&!SceneRebuildObservation::active) {
            SceneRebuildObservation::current={};SceneRebuildObservation::active=true;owned=true;
        }
    }
    SceneRebuildScope(const SceneRebuildScope&)=delete;SceneRebuildScope& operator=(const SceneRebuildScope&)=delete;
    ~SceneRebuildScope()
    {
        if(!owned)return;
        SceneRebuildObservation::active=false;
        if(serial==sessionSerial&&row==activeRow&&capture)capture->frames[row].rebuild=SceneRebuildObservation::current;
    }
};
// CPU-side observations only. GPU marker positions and the four-slot query
// ring are unchanged; these durations never control resource or draw decisions.
struct WindPassScope
{
    uint64_t serial=0;size_t row=kNoRow;bool finished=false;
    WindPassScope(bool postAtmosphere,bool called):serial(sessionSerial),row(activeRow)
    {
        if(row==kNoRow)return;auto& f=capture->frames[row];f.windPassBegin=Clock::now();
        f.windSubmission.observed=true;f.windSubmission.called=called;f.windSubmission.postAtmosphere=postAtmosphere;
        f.windSubmission.enabled=g_game.debugWindVisualsEnabled&&g_game.scene==SceneKind::WorldMap;
        f.windSubmission.foregroundBegin=GetForegroundWindow()==g_renderer.hwnd;
    }
    void Finish()
    {
        if(finished)return;finished=true;
        if(row==kNoRow||serial!=sessionSerial||row!=activeRow)return;
        auto& f=capture->frames[row];auto& w=f.windSubmission;
        w.foregroundEnd=GetForegroundWindow()==g_renderer.hwnd;
        const auto end=Clock::now();
        const auto ms=[](Clock::time_point a,Clock::time_point b){return std::chrono::duration<double,std::milli>(a-b).count();};
        RenderCpu(RenderStage::Wind,ms(end,f.windPassBegin));
        if(f.windSubmissionEnd!=Clock::time_point{})RenderCpu(RenderStage::WindTail,ms(end,f.windSubmissionEnd));
        else {RenderCpu(RenderStage::WindPrepare,ms(end,f.windPassBegin));RenderCpu(RenderStage::WindTail,0);}
        if(w.called){w.activeStrokes=g_windVisualRuntime.strokes.size();w.visibleItems=g_game.debugWindVisualVisibleCount;
            w.drawCalls=g_game.debugWindVisualDrawCalls;w.meshSwitches=g_game.debugWindVisualMeshSwitches;
            w.constantUpdates=g_game.debugWindVisualConstantUpdates;w.vertices=g_game.debugWindVisualVertices;w.triangles=g_game.debugWindVisualTriangles;}
    }
    ~WindPassScope(){Finish();}
};
struct WindSubmitScope
{
    uint64_t serial=0;size_t row=kNoRow;Clock::time_point begin{};
    WindSubmitScope():serial(sessionSerial),row(activeRow)
    {
        if(row==kNoRow||!capture->frames[row].windSubmission.observed){row=kNoRow;return;}
        begin=Clock::now();auto& f=capture->frames[row];f.windSubmission.submissionCalled=true;
        RenderCpu(RenderStage::WindPrepare,std::chrono::duration<double,std::milli>(begin-f.windPassBegin).count());
    }
    ~WindSubmitScope()
    {
        if(row==kNoRow||serial!=sessionSerial||row!=activeRow)return;
        const auto end=Clock::now();capture->frames[row].windSubmissionEnd=end;
        RenderCpu(RenderStage::WindSubmit,std::chrono::duration<double,std::milli>(end-begin).count());
    }
};
inline WindCounters* Wind(){return activeRow!=kNoRow&&capture->frames[activeRow].windSubmission.observed?&capture->frames[activeRow].windSubmission:nullptr;}
inline void Wake(bool enabled,bool updated,bool visibleWater)
{
    if(activeRow==kNoRow)return;auto& w=capture->frames[activeRow].wake;const auto& r=ShipWakeRender::resources;
    w.observed=true;w.enabled=enabled&&g_game.debugShipWakeWaveFieldEnabled;w.updated=updated;w.visibleWater=visibleWater;w.cacheActive=r.active;
    w.sourceRevision=ShipWake::state.revision;w.cacheRevision=r.revision;
    w.sourceParticles=ShipWake::state.particles.size();w.sourceWaves=ShipWake::state.explosionWaves.size();
    w.cachedParticles=r.activeParticles;w.cachedInstances=r.upload.size();w.cachedTiles=r.tiles.size();
    w.submittedInstances=r.submittedInstances;w.drawCalls=r.drawCalls;w.uploads=r.bufferUploads;w.uploadedBytes=r.uploadedBytes;
    w.indexLeafChecks=r.indexLeafChecks;w.indexCpuMs=r.indexCpuMs;
    w.tileCandidateVisits=updated?r.tileCandidateVisits:0;w.tileDuplicateVisits=updated?r.tileDuplicateVisits:0;
    // A disabled showcase never calls Update; do not reuse its previous observations.
    // Storm filtering can do real CPU work and then return updated=false.
    if(enabled)w.details=r.frameDetails;
}
inline WaterCounters* WaterParticles(size_t sourceObjects,bool enabled)
{
    if(activeRow==kNoRow)return nullptr;auto& w=capture->frames[activeRow].water;
    w.observed=true;w.enabled=enabled;w.sourceObjects=sourceObjects;return &w;
}
inline void SeaWaterOcclusionStatus(bool active,const char* reason)
{
    if(activeRow==kNoRow)return;auto& f=capture->frames[activeRow];
    f.seaWaterOcclusionObserved=true;f.seaWaterOcclusionActive=active;
    f.seaWaterOcclusionReason=reason;
}
inline void SeaWaterOcclusionDraw()
{
    if(activeRow==kNoRow)return;auto& f=capture->frames[activeRow];
    if(f.seaWaterOcclusionObserved&&f.seaWaterOcclusionActive)++f.seaWaterOcclusionDraws;
}
inline void ResizeDecision(bool attempted)
{
    if(phase!=Phase::Warmup&&phase!=Phase::Recording)return;
    ++resizeRequests;if(attempted)++resizeAttempts;
}
inline void WindowMessage(UINT message,WPARAM wParam)
{
    if(phase!=Phase::Warmup&&phase!=Phase::Recording)return;
    if(message==WM_KILLFOCUS||(message==WM_ACTIVATEAPP&&!wParam)||(message==WM_SIZE&&wParam==SIZE_MINIMIZED))windowEvents|=Background;
}
inline std::string Quote(const std::string& value){return CloudComparison::Quote(value);}
inline double Seconds(Clock::time_point a,Clock::time_point b){return std::chrono::duration<double>(a-b).count();}
inline void Number(std::ostream& out,double v){if(std::isfinite(v))out<<v;else out<<"null";}
inline void CsvNumber(std::ostream& out,double v){if(std::isfinite(v)&&v>=0)out<<v;}
inline unsigned CurrentFlags(HWND foreground=GetForegroundWindow())
{
    unsigned flags=0;
    if(g_game.flow!=GameFlow::Playing)flags|=NotPlaying;
    if(g_game.pauseMenuOpen)flags|=Paused;
    if(foreground!=g_renderer.hwnd||IsIconic(g_renderer.hwnd))flags|=Background;
    if(g_game.debugPanelOpen)flags|=Panel;
    if(g_game.debugCloudDiagnosticFrozen||g_game.debugTimeScale<=0||PirateGraphics::workbench.freezeDaylight)flags|=Frozen;
    if(CloudComparison::running||PerformanceAbba::running||CloudCutAabb::running||TownPipelineStatistics::ownsGpuTimers||g_townVisualLab.enabled||g_townFormalPerformanceValidation||g_navalConnectionLabHeld)flags|=Diagnostic;
    if(g_game.inventoryOpen||g_game.shopOpen||g_game.lootContainerOpen||g_game.saveMenuOpen||g_game.narrative.open||g_game.questBoard.open||g_cabinMenu.open||g_navalWheel.open)flags|=GameplayMenu;
    return flags;
}
inline bool Eligible(const Frame& frame)
{
    return frame.cpuReady&&frame.cameraReady&&frame.flags==0&&frame.interval>0&&std::isfinite(frame.interval);
}
inline std::string ReadSmallFile(const std::filesystem::path& path)
{
    std::error_code error;const auto size=std::filesystem::file_size(path,error);
    if(error||size>4*1024*1024)return {};
    std::ifstream in(path,std::ios::binary);if(!in)return {};
    std::string result(size,'\0');if(size&&!in.read(result.data(),std::streamsize(size)))return {};
    return result;
}
inline std::string ExeSha256(const std::filesystem::path& path)
{
    std::ifstream in(path,std::ios::binary);if(!in)throw std::runtime_error("Cannot read executable for SHA256");
    std::vector<UCHAR> object,buffer(1024*1024);
    struct Handles {
        BCRYPT_ALG_HANDLE algorithm=nullptr;BCRYPT_HASH_HANDLE hash=nullptr;
        ~Handles(){if(hash)BCryptDestroyHash(hash);if(algorithm)BCryptCloseAlgorithmProvider(algorithm,0);}
    } handles;
    const auto require=[](bool ok){if(!ok)throw std::runtime_error("Executable SHA256 failed");};
    DWORD bytes=0,written=0;
    require(BCryptOpenAlgorithmProvider(&handles.algorithm,BCRYPT_SHA256_ALGORITHM,nullptr,0)>=0);
    require(BCryptGetProperty(handles.algorithm,BCRYPT_OBJECT_LENGTH,reinterpret_cast<PUCHAR>(&bytes),sizeof(bytes),&written,0)>=0&&bytes>0);
    object.resize(bytes);
    require(BCryptCreateHash(handles.algorithm,&handles.hash,object.data(),bytes,nullptr,0,0)>=0);
    while(in) {
        in.read(reinterpret_cast<char*>(buffer.data()),std::streamsize(buffer.size()));
        if(in.gcount())require(BCryptHashData(handles.hash,buffer.data(),ULONG(in.gcount()),0)>=0);
    }
    require(in.eof()&&!in.bad());std::array<UCHAR,32> hash{};
    require(BCryptFinishHash(handles.hash,hash.data(),ULONG(hash.size()),0)>=0);
    std::ostringstream out;out<<std::uppercase<<std::hex<<std::setfill('0');
    for(auto byte:hash)out<<std::setw(2)<<unsigned(byte);return out.str();
}
inline std::string IdentityExeHash(const std::string& text)
{
    auto pos=text.find("\"exeSha256\"");if(pos==std::string::npos)return {};
    pos=text.find(':',pos);if(pos==std::string::npos)return {};
    pos=text.find('"',pos);if(pos==std::string::npos)return {};
    const auto end=text.find('"',pos+1);if(end!=pos+65)return {};
    std::string result=text.substr(pos+1,64);
    for(char& c:result){if(c>='a'&&c<='f')c=char(c-'a'+'A');if(!((c>='0'&&c<='9')||(c>='A'&&c<='F')))return {};}
    return result;
}
inline std::string HardwareMetadata()
{
    std::ostringstream out;out.imbue(std::locale::classic());out<<'{';
    SYSTEM_INFO cpu{};GetNativeSystemInfo(&cpu);int registers[4]{};char brand[49]{};
    __cpuid(registers,static_cast<int>(0x80000000u));
    if(static_cast<unsigned>(registers[0])>=0x80000004u)
        for(int i=0;i<3;++i){__cpuid(registers,static_cast<int>(0x80000002u)+i);std::memcpy(brand+16*i,registers,16);}
    MEMORYSTATUSEX memory{};memory.dwLength=sizeof(memory);
    out<<"\"cpu\":"<<Quote(brand)<<",\"logical_processors\":"<<cpu.dwNumberOfProcessors;
    if(GlobalMemoryStatusEx(&memory))out<<",\"physical_memory_bytes\":"<<memory.ullTotalPhys;
    DXGI_ADAPTER_DESC desc{};ComPtr<IDXGIDevice> dxgi;ComPtr<IDXGIAdapter> adapter;
    if(g_renderer.device&&SUCCEEDED(g_renderer.device.As(&dxgi))&&SUCCEEDED(dxgi->GetAdapter(&adapter))&&SUCCEEDED(adapter->GetDesc(&desc))) {
        char name[512]{};WideCharToMultiByte(CP_UTF8,0,desc.Description,-1,name,sizeof(name),nullptr,nullptr);
        out<<",\"gpu\":"<<Quote(name)<<",\"vendor_id\":"<<desc.VendorId<<",\"device_id\":"<<desc.DeviceId
            <<",\"dedicated_video_memory_bytes\":"<<desc.DedicatedVideoMemory;
    }
    out<<",\"feature_level\":"<<unsigned(g_renderer.device->GetFeatureLevel())
        <<",\"d3d_debug_layer\":"<<((g_renderer.device->GetCreationFlags()&D3D11_CREATE_DEVICE_DEBUG)?"true":"false")<<'}';
    return out.str();
}
inline std::string PresentationMetadata()
{
    DXGI_SWAP_CHAIN_DESC desc{};BOOL fullscreen=FALSE;UINT latency=0;
    const HRESULT descHr=g_renderer.swapChain?g_renderer.swapChain->GetDesc(&desc):E_POINTER;
    const HRESULT fullscreenHr=g_renderer.swapChain?g_renderer.swapChain->GetFullscreenState(&fullscreen,nullptr):E_POINTER;
    ComPtr<IDXGIDevice1> device;
    HRESULT latencyHr=g_renderer.device?g_renderer.device.As(&device):E_POINTER;
    if(SUCCEEDED(latencyHr))latencyHr=device->GetMaximumFrameLatency(&latency);
    std::ostringstream out;out.imbue(std::locale::classic());
    out<<"{\"desc_hresult\":"<<static_cast<int32_t>(descHr)<<",\"swap_effect\":";
    if(SUCCEEDED(descHr))out<<unsigned(desc.SwapEffect);else out<<"null";
    out<<",\"buffer_count\":";if(SUCCEEDED(descHr))out<<desc.BufferCount;else out<<"null";
    out<<",\"swap_flags\":";if(SUCCEEDED(descHr))out<<desc.Flags;else out<<"null";
    out<<",\"fullscreen_hresult\":"<<static_cast<int32_t>(fullscreenHr)<<",\"fullscreen\":";
    if(SUCCEEDED(fullscreenHr))out<<(fullscreen?"true":"false");else out<<"null";
    out<<",\"maximum_frame_latency_hresult\":"<<static_cast<int32_t>(latencyHr)<<",\"maximum_frame_latency\":";
    if(SUCCEEDED(latencyHr))out<<latency;else out<<"null";
    out<<",\"query_ring_slots\":"<<Renderer::kOceanGpuQueryCount
       <<",\"tearing_detection_attempted\":"<<(Dx11Presentation::state.detectionAttempted?"true":"false")
       <<",\"tearing_support_hresult\":"<<static_cast<int32_t>(Dx11Presentation::state.supportResult)
       <<",\"tearing_supported\":"<<(Dx11Presentation::state.tearingSupported?"true":"false")<<'}';return out.str();
}
inline void WriteStats(std::ostream& out,std::vector<double> values)
{
    out<<"{\"count\":"<<values.size();
    if(!values.empty()) {
        std::sort(values.begin(),values.end());double sum=0;size_t over16=0,over33=0,over50=0;
        for(double value:values){sum+=value;over16+=value>1000.0/60;over33+=value>1000.0/30;over50+=value>50;}
        const auto percentile=[&](double p){return values[size_t(std::ceil(p*values.size()))-1];};
        out<<",\"mean_ms\":"<<sum/values.size()<<",\"p95_ms\":"<<percentile(.95)<<",\"p99_ms\":"<<percentile(.99)
            <<",\"max_ms\":"<<values.back()<<",\"over_16_667_ms\":"<<over16<<",\"over_33_333_ms\":"<<over33<<",\"over_50_ms\":"<<over50;
    }
    out<<'}';
}
inline ExportResult Export(const Session& data)
{
    ExportResult result;
    try {
        const auto parent=data.root/"performance_logs";std::filesystem::create_directories(parent);
        std::filesystem::path folder;
        for(unsigned attempt=0;attempt<100;++attempt) {
            auto candidate=parent/(data.utc+"_"+std::to_string(GetCurrentProcessId())+"_"+std::to_string(GetTickCount64())+"_"+std::to_string(attempt));
            if(std::filesystem::create_directory(candidate)){folder=std::move(candidate);break;}
        }
        if(folder.empty())throw std::runtime_error("Cannot create a unique log directory");
        result.path=folder.u8string();
        const auto write=[&](const char* name,const auto& emit) {
            const auto destination=folder/name;auto temporary=destination;temporary+=".part";
            std::ofstream out(temporary,std::ios::binary);out.exceptions(std::ios::badbit|std::ios::failbit);
            out.imbue(std::locale::classic());out<<std::setprecision(10);emit(out);out.close();
            std::filesystem::rename(temporary,destination);
        };
        write("frames.csv",[&](std::ostream& out) {
            out<<"source_frame,elapsed_s,eligible,cpu_ready,flags,condition,frame_interval_ms,cpu_simulation_ms,cpu_render_present_ms,cpu_render_without_present_ms,cpu_present_ms,gpu_frame_state,flow,scene,mode,battle,battle_phase,world_seed,game_clock_s,world_time_s,weather_preset,weather_manual,weather_transition,weather_revision,environment_ready,coverage,moisture,convection,instability,rain,fog,wind,storm,ship_x,ship_y,ship_z,ship_speed,ship_yaw,camera_ready,eye_x,eye_y,eye_z,forward_x,forward_y,forward_z,projection_x,projection_y,submitted_objects,filtered_objects,submitted_indices,cloud_width,cloud_height,cloud_divisor,cloud_effective,cloud_history";
            for(int i=0;i<6;++i)out<<",weather_control_"<<i;
            for(size_t i=0;i<kDebugWeatherPresetCount;++i)out<<",weather_weight_"<<i;
            for(auto name:kPassNames)out<<",gpu_"<<name<<"_ms,gpu_"<<name<<"_state";
            out<<",cpu_weather_texture_ms,cpu_hull_field_ms,cpu_hull_texture_submit_ms";
            out<<",cloud_frame_path,cpu_trace_ready,cpu_unattributed_ms";
            for(auto name:kCpuNames)out<<",cpu_loop_"<<name<<"_ms";
            for(auto name:kRenderCpuNames)out<<",cpu_pass_"<<name<<"_ms";
            for(auto name:kWakeCounterNames)out<<",wake_"<<name;
            out<<",wake_index_cpu_ms";for(auto name:kWaterCounterNames)out<<",water_"<<name;
            out<<",cloud_post_observed,cloud_lightning_emission,cloud_lightning_apparent,cloud_previous_lightning_apparent,cloud_history_policy_accepted";
            out<<",present_observed,present_result,foreground_at_render,foreground_return_serial,foreground_return_age_ms,resize_requests,resize_attempts";
            out<<",gpu_queue_observed,gpu_pending_before_present,gpu_oldest_pending_age_frames,gpu_query_resolved,gpu_query_resolve_lag_frames,gpu_query_ready_age_ms,gpu_query_poll_cpu_ms";
            for(auto name:kWindCounterNames)out<<",wind_"<<name;out<<",wind_map_result,present_flags";
            out<<",rebuild_observed,rebuild_complete,rebuild_phase_mask";
            for(auto name:kTownRebuildPhaseNames)out<<",cpu_rebuild_"<<name<<"_ms";
            for(auto name:SceneRebuildObservation::kDetailNames)out<<",cpu_rebuild_"<<name<<"_ms,rebuild_"<<name<<"_calls";
            out<<",sky_glow_water_queries,sky_trail_sections,sky_history_points,sky_submitted_vertices,sky_submitted_indices,rebuild_fft_requests,rebuild_fft_hits,rebuild_fft_builds,rebuild_fft_initializations,sky_effects_fft_requests,sky_effects_fft_hits,sky_effects_fft_builds,sky_effects_fft_initializations";
            for(auto name:SceneRebuildObservation::kWaterCacheNames)out<<",rebuild_ship_cache_"<<name;
            for(auto name:SceneRebuildObservation::kWaterCacheNames)out<<",water_effects_cache_"<<name;
            for(size_t i=static_cast<size_t>(SceneRebuildObservation::DetailStage::WaterDeck);i<SceneRebuildObservation::kDetailCount;++i)
                for(auto name:SceneRebuildObservation::kWaterCacheNames)out<<','<<SceneRebuildObservation::kDetailNames[i]<<"_cache_"<<name;
            for(auto name:{"ripple","runoff","drip","flight"})out<<",water_deck_source_"<<name;
            for(auto name:{"ripple","runoff","drip","flight","rebuilt_root","rebuilt_particle","swimmer_drop"})
                out<<",water_deck_visits_"<<name<<",water_deck_objects_"<<name;
            out<<",water_ripple_creates,water_ripple_updates,water_ripple_vertices,water_ripple_indices,water_ripple_create_bytes,water_ripple_map_calls,water_ripple_map_failures,water_ripple_map_bytes,cpu_rebuild_water_ripple_map_ms,water_splash_objects,water_splash_contacts,water_swimmer_objects,water_legacy_objects";
            out<<",rebuild_mesh_map_calls,rebuild_mesh_map_failures,rebuild_mesh_uploaded_vertices,rebuild_mesh_uploaded_bytes,cpu_rebuild_mesh_map_ms,cpu_rebuild_mesh_pack_unmap_ms";
            out<<",wake_rebuild_observed";
            for(auto name:kWakeDetailNames)out<<",wake_prepared_"<<name;
            for(auto name:kWakeDetailCpuNames)out<<",wake_"<<name<<"_cpu_ms";
            for(auto name:kWakeMapDetailNames)out<<",wake_"<<name;
            out<<",sea_water_occlusion_observed,sea_water_occlusion_active,sea_water_occlusion_reason,sea_water_occlusion_draws";
            out<<",fft_cpu_before_render_ms,fft_cpu_end_render_ms,leviathan_active,leviathan_owns_player,leviathan_beam_phase,leviathan_contact_segments_last";
            out<<",beam_cloud_observed,beam_cloud_radius,beam_cloud_intensity,beam_cloud_previous_radius,beam_cloud_previous_intensity,cloud_cut_count,cloud_cut_previous_count,cloud_cut_motion_padding,cloud_cut_ray_cone";
            out<<",cloud_sun_zero_work_observed,cloud_sun_zero_work_flags,cloud_sun_zero_work_conflict";
            out<<",wake_island_interaction_observed,wake_island_interaction_ignored";
            out<<",wake_mrt_split_observed,wake_mrt_split_enabled,wake_mrt_grouped_maps,wake_mrt_fallback_maps,wake_mrt_wave_group_instances,wake_mrt_surface_group_instances,wake_mrt_baseline_instances,wake_mrt_actual_draw_instances,wake_mrt_radial_duplicate_instances";
            out<<",wake_mrt_append_masks_enabled,wake_mrt_classifications,wake_mrt_mask_capacity";
            for(auto index:kCloudSamplingSettings)out<<','<<kSettingNames[size_t(index)];
            for(auto index:kUnifiedCloudSettings)out<<','<<kSettingNames[size_t(index)];
            out<<",simulation_detail_observed,simulation_update_serial,ship_buoyancy_observed,ship_water_response_observed,cpu_ship_buoyancy_ms,cpu_ship_water_contact_ms,cpu_ship_spray_ms,cpu_ship_wake_source_ms";
            out<<",naval_observed,naval_rail_cpu_ms,naval_crew_cpu_ms,naval_path_cpu_ms,naval_ladder_cpu_ms,naval_actors_cpu_ms,naval_combat_cpu_ms,naval_guard_cpu_ms,naval_transparent_main_cpu_ms,naval_transparent_reflection_cpu_ms";
            out<<",naval_rail_queries,naval_rail_candidates,naval_rail_rebuilds,naval_path_queries,naval_path_tree_hits,naval_path_tree_builds,naval_obstacle_queries,naval_obstacle_candidates,naval_pose_hits,naval_pose_misses";
            out<<",rain_counts_observed,rain_candidates_near,rain_candidates_mid,rain_candidates_far,rain_visible_near,rain_visible_mid,rain_visible_far";
            for(auto name:kCreatureCpuNames)out<<",cpu_creature_"<<name<<"_ms,creature_"<<name<<"_calls";
            for(auto name:kSeaContactCounterNames)out<<",sea_contact_"<<name;
            for(auto name:SkyWaterFftObservation::names)out<<",sky_water_"<<name;
            out<<",cpu_sky_water_fft_build_ms,cpu_sky_bubble_fft_build_ms";
            for(auto stage:ShipWaterObservation::stageNames){out<<",ship_water_"<<stage<<"_calls,cpu_ship_water_"<<stage<<"_ms";
                for(auto counter:ShipWaterObservation::counterNames)out<<",ship_water_"<<stage<<'_'<<counter;}
            TownSubmissionObservation::CsvHeader(out);
            out<<'\n';
            for(const auto& f:data.frames) {
                if(static_cast<size_t>(f.gpuFrame)>=std::size(kGpuStates)||f.cloudPath>=std::size(kCloudPaths)||
                    std::any_of(f.gpuState.begin(),f.gpuState.end(),[](GpuState state){return static_cast<size_t>(state)>=std::size(kGpuStates);}))
                    throw std::runtime_error("Invalid captured GPU/cloud enum at source "+std::to_string(f.source));
                out<<f.source<<','<<f.elapsed<<','<<Eligible(f)<<','<<f.cpuReady<<','<<f.flags<<',';
                if(!(f.flags&NoSettings))out<<f.condition;out<<',';CsvNumber(out,f.interval);
                out<<',';CsvNumber(out,f.update);out<<',';CsvNumber(out,f.render);out<<',';
                if(f.present>=0&&f.render>=f.present)CsvNumber(out,f.render-f.present);
                out<<',';CsvNumber(out,f.present);
                out<<','<<kGpuStates[size_t(f.gpuFrame)]<<','<<f.flow<<','<<f.scene<<','<<f.mode<<','<<f.battle<<','<<f.battlePhase
                    <<','<<f.seed<<','<<f.gameClock<<','<<f.worldTime<<','<<f.weatherPreset<<','<<f.manualWeather<<','<<f.weatherTransition
                    <<','<<f.weatherRevision<<','<<f.environmentReady<<','<<f.field.coverage<<','<<f.field.moisture<<','<<f.field.convection
                    <<','<<f.field.instability<<','<<f.rain<<','<<f.fog<<','<<f.wind<<','<<f.storm
                    <<','<<f.ship.x<<','<<f.ship.y<<','<<f.ship.z<<','<<f.shipSpeed<<','<<f.shipYaw<<','<<f.cameraReady
                    <<','<<f.eye.x<<','<<f.eye.y<<','<<f.eye.z<<','<<f.forward.x<<','<<f.forward.y<<','<<f.forward.z
                    <<','<<f.projectionX<<','<<f.projectionY<<','<<f.submittedObjects<<','<<f.filteredObjects<<','<<f.submittedIndices
                    <<','<<f.cloudWidth<<','<<f.cloudHeight<<','<<f.cloudDivisor<<','<<f.cloudEffective<<','<<f.cloudHistory;
                for(int i=0;i<6;++i)out<<','<<f.weatherControls[i];for(auto weight:f.weatherWeights)out<<','<<weight;
                for(size_t i=0;i<kOceanGpuPassCount;++i){out<<',';if(f.gpuState[i]==GpuState::Valid)CsvNumber(out,f.gpu[i]);out<<','<<kGpuStates[size_t(f.gpuState[i])];}
                for(float ms:f.textureCpu){out<<',';CsvNumber(out,ms);}
                out<<','<<kCloudPaths[f.cloudPath]<<','<<f.cpuTraceReady<<',';if(f.cpuTraceReady)Number(out,f.cpuUnattributed);
                for(double ms:f.cpuStages){out<<',';if(f.cpuTraceReady)CsvNumber(out,ms);}
                for(double ms:f.renderCpu){out<<',';CsvNumber(out,ms);}
                const auto wake=WakeValues(f.wake);for(size_t i=0;i<wake.size();++i){out<<',';if(i==0||f.wake.observed)out<<wake[i];}
                out<<',';if(f.wake.observed&&f.wake.updated)Number(out,f.wake.indexCpuMs);
                const auto water=WaterValues(f.water);for(size_t i=0;i<water.size();++i){out<<',';if(i==0||f.water.observed)out<<water[i];}
                out<<','<<f.cloudPostObserved;
                if(f.cloudPostObserved)out<<','<<f.cloudLightningEmission<<','<<f.cloudLightningApparent
                    <<','<<f.cloudPreviousLightningApparent<<','<<f.cloudHistoryPolicyAccepted;
                else out<<",,,,";
                out<<','<<f.presentObserved<<',';if(f.presentObserved)out<<f.presentResult;
                out<<','<<f.foregroundAtRender<<','<<f.foregroundReturnSerial<<',';CsvNumber(out,f.foregroundReturnAgeMs);
                out<<','<<f.resizeRequests<<','<<f.resizeAttempts;
                out<<','<<f.gpuQueueObserved<<',';if(f.gpuQueueObserved)out<<f.gpuPendingBeforePresent;
                out<<',';CsvNumber(out,f.gpuOldestPendingAgeFrames);out<<','<<f.gpuQueryResolved<<',';
                if(f.gpuQueryResolved)out<<f.gpuQueryResolveLagFrames;
                out<<',';CsvNumber(out,f.gpuQueryReadyAgeMs);out<<',';CsvNumber(out,f.gpuQueryPollCpuMs);
                for(auto value:WindValues(f.windSubmission))out<<','<<value;
                out<<',';if(f.windSubmission.mapObserved)out<<f.windSubmission.mapResult;
                out<<',';if(f.presentObserved)out<<f.presentFlags;
                const auto& rebuild=f.rebuild;
                out<<','<<rebuild.observed<<','<<rebuild.complete<<',';if(rebuild.observed)out<<rebuild.phaseMask;
                for(size_t i=0;i<rebuild.phaseMs.size();++i){out<<',';if(rebuild.observed&&(rebuild.phaseMask&(uint32_t(1)<<i)))CsvNumber(out,rebuild.phaseMs[i]);}
                for(size_t i=0;i<rebuild.detailMs.size();++i){out<<',';if(rebuild.observed&&rebuild.detailCalls[i])CsvNumber(out,rebuild.detailMs[i]);
                    out<<',';if(rebuild.observed)out<<rebuild.detailCalls[i];}
                for(auto value:{rebuild.skyGlowWaterQueries,rebuild.skyTrailSections,rebuild.skyHistoryPoints,rebuild.skySubmittedVertices,rebuild.skySubmittedIndices,
                    rebuild.fftRequests,rebuild.fftHits,rebuild.fftBuilds,rebuild.fftInitializations}){out<<',';if(rebuild.observed)out<<value;}
                for(auto value:rebuild.skyEffectsFft){out<<',';if(rebuild.observed)out<<value;}
                for(auto value:rebuild.waterCache){out<<',';if(rebuild.observed)out<<value;}
                for(auto value:rebuild.waterEffectsCache){out<<',';if(rebuild.observed)out<<value;}
                for(size_t i=static_cast<size_t>(SceneRebuildObservation::DetailStage::WaterDeck);i<SceneRebuildObservation::kDetailCount;++i)
                    for(auto value:rebuild.waterCacheDetails[i]){out<<',';if(rebuild.observed)out<<value;}
                for(auto value:rebuild.waterDeckSources){out<<',';if(rebuild.observed)out<<value;}
                for(size_t i=0;i<rebuild.waterDeckVisits.size();++i){out<<',';if(rebuild.observed)out<<rebuild.waterDeckVisits[i];
                    out<<',';if(rebuild.observed)out<<rebuild.waterDeckObjects[i];}
                for(auto value:{rebuild.waterRippleCreates,rebuild.waterRippleUpdates,rebuild.waterRippleVertices,rebuild.waterRippleIndices,rebuild.waterRippleCreateBytes,
                    rebuild.waterRippleMapCalls,rebuild.waterRippleMapFailures,rebuild.waterRippleMapBytes}){out<<',';if(rebuild.observed)out<<value;}
                out<<',';if(rebuild.observed)CsvNumber(out,rebuild.waterRippleMapMs);
                for(auto value:{rebuild.waterSplashObjects,rebuild.waterSplashContacts,rebuild.waterSwimmerObjects,rebuild.waterLegacyObjects}){out<<',';if(rebuild.observed)out<<value;}
                out<<',';if(rebuild.observed)out<<rebuild.meshMapCalls;
                out<<',';if(rebuild.observed)out<<rebuild.meshMapFailures;
                out<<',';if(rebuild.observed)out<<rebuild.meshUploadedVertices;
                out<<',';if(rebuild.observed)out<<rebuild.meshUploadedBytes;
                out<<',';if(rebuild.observed)CsvNumber(out,rebuild.meshMapMs);
                out<<',';if(rebuild.observed)CsvNumber(out,rebuild.meshPackUnmapMs);
                const auto& wakeDetails=f.wake.details;
                out<<','<<wakeDetails.observed;
                for(auto value:WakeDetailValues(wakeDetails)){out<<',';if(wakeDetails.observed)out<<value;}
                for(auto value:WakeDetailCpuValues(wakeDetails)){out<<',';if(wakeDetails.observed)CsvNumber(out,value);}
                for(auto value:WakeMapDetailValues(wakeDetails)){out<<',';if(wakeDetails.observed)out<<value;}
                out<<','<<f.seaWaterOcclusionObserved;
                if(f.seaWaterOcclusionObserved)out<<','<<f.seaWaterOcclusionActive<<','<<f.seaWaterOcclusionReason<<','<<f.seaWaterOcclusionDraws;
                else out<<",,,";
                out<<',';Number(out,f.fftCpuBeforeRender);out<<',';Number(out,f.fftCpuEndRender);
                out<<','<<f.leviathanActive<<','<<f.leviathanOwnsPlayer<<','<<f.leviathanBeamPhase<<','<<f.leviathanContactSegmentsLast;
                out<<','<<f.beamCloudObserved;
                if(f.beamCloudObserved)out<<','<<f.beamCloudRadius<<','<<f.beamCloudIntensity<<','<<f.beamCloudPreviousRadius<<','<<f.beamCloudPreviousIntensity
                    <<','<<f.cloudCutCount<<','<<f.cloudCutPreviousCount<<','<<f.cloudCutMotionPadding<<','<<f.cloudCutRayCone;
                else out<<",,,,,,,,";
                out<<','<<f.cloudSunZeroWorkObserved<<',';
                if(f.cloudSunZeroWorkObserved)out<<f.cloudSunZeroWorkFlags;
                out<<','<<f.cloudSunZeroWorkConflict;
                out<<','<<wakeDetails.islandInteractionObserved<<',';
                if(wakeDetails.islandInteractionObserved)out<<wakeDetails.islandInteractionIgnored;
                out<<','<<wakeDetails.mrtSplitObserved<<',';
                if(wakeDetails.mrtSplitObserved)out<<wakeDetails.mrtSplitEnabled;
                out<<',';if(wakeDetails.observed)out<<wakeDetails.mrtGroupedMaps;
                out<<',';if(wakeDetails.observed)out<<wakeDetails.mrtFallbackMaps;
                out<<',';if(wakeDetails.observed)out<<wakeDetails.mrtWaveInstances;
                out<<',';if(wakeDetails.observed)out<<wakeDetails.mrtSurfaceInstances;
                out<<',';if(wakeDetails.observed)out<<wakeDetails.mrtBaselineInstances;
                out<<',';if(wakeDetails.observed)out<<wakeDetails.mrtActualDrawInstances;
                out<<',';if(wakeDetails.observed)out<<wakeDetails.mrtRadialDuplicateInstances;
                out<<',';if(wakeDetails.mrtSplitObserved)out<<wakeDetails.mrtAppendMasksEnabled;
                out<<',';if(wakeDetails.observed)out<<wakeDetails.mrtClassifications;
                out<<',';if(wakeDetails.observed)out<<wakeDetails.mrtMaskCapacity;
                // Reuse this frame's pre-draw condition snapshot, never live UI values at export.
                const bool hasSamplingSettings=!(f.flags&NoSettings)&&f.condition<data.conditions.size();
                for(auto index:kCloudSamplingSettings){out<<',';if(hasSamplingSettings)Number(out,data.conditions[f.condition][size_t(index)]);}
                for(auto index:kUnifiedCloudSettings){out<<',';if(hasSamplingSettings)Number(out,data.conditions[f.condition][size_t(index)]);}
                out<<','<<f.simulationObserved<<',';if(f.simulationObserved)out<<f.simulationSerial;
                out<<','<<f.buoyancyObserved<<','<<f.waterResponseObserved;
                out<<',';if(f.buoyancyObserved)CsvNumber(out,f.buoyancyCpu);
                for(double value:{f.waterContactCpu,f.sprayCpu,f.wakeSourceCpu}){out<<',';if(f.waterResponseObserved)CsvNumber(out,value);}
                out<<','<<f.navalObserved;
                const auto& naval=f.naval;
                for(float value:{naval.railMs,naval.crewMs,naval.pathMs,naval.ladderMs,naval.actorsMs,naval.combatMs,naval.guardMs,naval.transparentMainMs,naval.transparentReflectionMs}){out<<',';if(f.navalObserved)CsvNumber(out,value);}
                for(unsigned value:{naval.railQueries,naval.railCandidates,naval.railRebuilds,naval.pathQueries,naval.pathTreeHits,naval.pathTreeBuilds,naval.obstacleQueries,naval.obstacleCandidates,naval.poseHits,naval.poseMisses}){out<<',';if(f.navalObserved)out<<value;}
                out<<','<<f.rainCountsObserved;
                for(auto value:f.rainCandidates){out<<',';if(f.rainCountsObserved)out<<value;}
                for(auto value:f.rainVisible){out<<',';if(f.rainCountsObserved)out<<value;}
                for(size_t i=0;i<kCreatureCpuCount;++i){out<<',';if(f.simulationObserved&&f.creatureCalls[i])CsvNumber(out,f.creatureCpu[i]);
                    out<<',';if(f.simulationObserved)out<<f.creatureCalls[i];}
                for(auto value:f.seaContactCounts){out<<',';if(f.simulationObserved)out<<value;}
                for(auto value:f.skyWaterFftCounts){out<<',';if(f.simulationObserved)out<<value;}
                out<<',';if(f.simulationObserved)CsvNumber(out,f.skyWaterFftBuildMs);
                out<<',';if(f.simulationObserved)CsvNumber(out,f.skyBubbleFftBuildMs);
                for(size_t i=0;i<ShipWaterObservation::stageCount;++i){out<<',';if(f.simulationObserved)out<<f.shipWater.calls[i];
                    out<<',';if(f.simulationObserved&&f.shipWater.calls[i])CsvNumber(out,f.shipWater.ms[i]);
                    for(auto value:f.shipWater.counters[i]){out<<',';if(f.simulationObserved)out<<value;}}
                TownSubmissionObservation::Csv(out,f.townSubmission);
                out<<'\n';
            }
        });
        if(!data.identity.empty())write("build_identity.json",[&](std::ostream& out){out<<data.identity;});
        if(!data.audit.empty())write("delivery_audit.json",[&](std::ostream& out){out<<data.audit;});
        // Summary is written last. Its presence is the export completion marker.
        write("summary.json",[&](std::ostream& out) {
            out<<"{\n\"schema\":2,\"backend\":\"DX11\",\"export_complete\":true,\"utc\":"<<Quote(data.utc)
                <<",\"capture_label\":"<<Quote(data.label)
                <<",\"cloud_material_version\":11,\"cloud_lighting_implementation\":\"selectable_cloud_lighting_v2\",\"cloud_shape_implementation\":\"selectable_tower_unified_legacy_v3\""
                <<",\"stop_reason\":"<<Quote(data.reason)<<",\"duration_complete\":"<<(data.durationComplete?"true":"false")
                <<",\"requested_seconds\":"<<data.requestedSeconds<<",\"recorded_seconds\":"<<data.recordedSeconds
                <<",\"warmup_seconds\":3,\"weather_weight_count\":"<<kDebugWeatherPresetCount<<",\"frame_limit\":"<<kMaxFrames<<",\"condition_limit\":"<<ConditionLimit(data.requestedSeconds)
                <<",\"condition_record_bytes\":"<<sizeof(Settings)<<",\"condition_reserved_bytes\":"<<data.conditions.capacity()*sizeof(Settings)
                <<",\"frame_record_bytes\":"<<sizeof(Frame)<<",\"frame_reserved_bytes\":"<<data.frames.capacity()*sizeof(Frame)
                <<",\"total_rows\":"<<data.frames.size()
                <<",\"wind_observation\":{\"schema\":1,\"instance_stride_bytes\":"<<sizeof(WindVisualInstance)
                <<",\"pass_constant_bytes\":"<<sizeof(WindVisualPassConstantBuffer)<<'}'
                <<",\"rebuild_observation\":{\"schema\":1,\"phase_count\":"<<SceneRebuildObservation::kPhaseCount
                <<",\"mesh_vertex_stride_bytes\":"<<sizeof(PirateRender::MeshVertex)<<'}'
                <<",\"wake_observation\":{\"schema\":1,\"particle_stride_bytes\":"<<sizeof(ShipWake::Particle)
                <<",\"instance_stride_bytes\":"<<sizeof(ShipWakeRender::Instance)<<'}'
                <<",\"wake_map_observation\":{\"schema\":1,\"gpu_parent\":\"wake_map_draw\",\"recording_only\":true,\"maximum_extra_timestamp_ends_per_frame\":6}"
                <<",\"sea_water_occlusion_observation\":{\"schema\":1,\"recording_only\":true,\"gpu_queries_added\":false}"
                <<",\"leviathan_observation\":{\"schema\":1,\"recording_only\":true,\"gpu_queries_added\":false,\"beam_phases\":[\"idle\",\"charging\",\"firing\",\"recovery\"]}"
                <<",\"executable_sha256\":"<<Quote(data.exeHash)<<",\"identity_executable_sha256\":"<<Quote(data.identityHash)
                <<",\"identity_matches_executable\":"<<(data.identityHash.empty()?"null":data.identityHash==data.exeHash?"true":"false")
                <<",\"hardware\":"<<data.metadata<<",\"presentation\":"<<data.presentationMetadata
                <<",\n\"definitions\":{\"cpu_simulation\":\"Existing AdvanceSharedGameSimulation timer; excludes audio, streaming and later progression bookkeeping\","
                "\"leviathan_observation\":\"FFT values sample the existing accumulator at Render entry and completion. It resets inside UpdateGameSimulation, so paused/early-return frames may retain prior work; these are not extra CPU spans and must not be added to simulation/render. Contact segments are the last built contact frame, not samples emitted this frame. Beam phase is simulation state; cloud support is the current/previous b1/b3 constants read after Bind. Support counts do not measure native-fallback pixel coverage.\","
                "\"frame_interval\":\"Consecutive Render completion times; includes update, audio, streaming, submission, message handling and Present waiting; not GPU latency\","
                "\"cpu_render\":\"Render call including Present; subtraction of Present is CPU submission work, not GPU time\","
                "\"cpu_loop\":\"Nonoverlapping main-thread intervals between consecutive Render completions; RenderPresent already includes all CPU render children and Present\","
                "\"cpu_previous_tail\":\"Wind log/title/lab pacing after PREVIOUS Render completion, charged to the next frame interval\","
                "\"cpu_unattributed\":\"Signed frame interval minus CPU loop intervals; includes observer bookkeeping and uninstrumented gaps. Negative values expose overlap rather than being clamped.\","
                "\"cpu_pass\":\"Same-frame measured render children. Particle collect/sort/depth-copy-submit/crest-draw are inside WaterParticles. Reflection includes early setup and optional late draw. Do not sum children with parents.\","
                "\"cpu_rebuild\":\"Actual scene rebuild phases are nonoverlapping children of cpu_pass_rebuild. Unvisited phases are empty. Mesh Map and pack/Unmap spans are nested in those phases, cover only UploadDiscardMeshVertices inside rebuild, and are CPU elapsed time, not pure GPU execution. Complete means the phase timer closed, not whole-frame eligibility.\","
                "\"wake_counters\":\"Source vector sizes include stored entries; cached_* describe the last built cache, updated marks a rebuild THIS frame. Submission/upload counters are this frame only. Index CPU is absent without an update.\","
                "\"water_counters\":\"Visible ordered water objects and scheduled object submit calls, not hardware draws. Shader switches count soft/ribbon selections only; depth_copies counts issued copies.\","
                "\"cloud_frame_path\":\"Frame-level layer/native/bypass decision, not counts or timings of individual pixel contour/fog/high-cloud branches\","
                "\"cloud_lightning\":\"Observed submitted post constants: emission is the maximum of four submitted cloud discharge pulses (strongest stored in lightningPositionIntensity.w); apparent/previous apparent drive history policy. Policy acceptance precedes layer resource checks; cloud_history is effective layer acceptance. Missing observation is empty, not zero lightning.\","
                "\"foreground_recovery\":\"Foreground sampled at Render entry. Return serial counts observed background-to-foreground edges during this capture; age is empty until an edge is seen, not assumed zero at capture start. Resize requests/attempts are cumulative observed decisions since capture warmup, sampled at Render entry; an in-render resize appears on the next row. Existing eligibility is unchanged. Present result is the actual HRESULT, empty if no call was observed.\","
                "\"water_details\":\"Depth copy and ordered draw are recording-only children of WaterParticles; crest spray remains separate. Frame captures/reuses count specialized water preparation only, exclude generic DrawObject internals.\","
                "\"sea_water_occlusion\":\"Requested switch is condition water_sea_opaque_cull. Observed means this source frame reached the final main-view opaque-depth policy after the current depth copy. Active is policy eligibility, not proof that pixels were discarded. Draws counts actual near-world-sea DrawIndexed submissions with this branch enabled, not pixels, occlusion-query hits or savings; active with zero draws is valid. Unobserved policy values remain empty. No GPU queries are added; use the existing OceanNear interval for a controlled comparison, without adding it to Ocean again.\","
                "\"gpu_queue_observation\":\"Pending counts and oldest age refer to existing timestamp-query slots before Present, not DXGI queue depth or display completion. Resolve lag/ready age belong to the original source frame; ready age is CPU time since End(disjoint), includes polling delay and is not pure GPU latency. Poll CPU cost belongs to the polling frame. Presentation metadata is read once before warmup; no queue policy is changed.\","
                "\"wake_tile_visits\":\"Rebuild-only original AABB/halo tile candidate visits and repeated memberships rejected before the unchanged final sorted tile list. Instance order and full-history reconstruction are unchanged.\","
                "\"wake_rebuild_details\":\"Recording-only: observed means CPU history reconstruction was entered. Prepared type counts are actual appended instances; foam/wave/sweep/radial/explosion sum to the rebuilt cache. visited/expired/suppressed/zero_contribution refer to the particle list, not independent explosion waves. CPU particles includes packet and tile-membership construction; maps includes resource/page preparation; indices, structured buffer upload, and map draw submission follow. spatial_index and mrt_group split the original indices interval and must not be added to it; observing adds only their midpoint clock read. Empty phases were not reached; storm filtering can be observed with updated=false.\","
                "\"wake_gpu_children\":\"WakeBufferUpload covers the two structured-buffer uploads after CPU preparation. WakeMapDraw covers binding, map clears/draws and binding restore. Both are non-overlapping children of Wake, exclude earlier map allocation/page upload, and are elapsed GPU intervals, not hardware busy counters. Wake parent can include waiting for CPU preparation.\","
                "\"wake_map_details\":\"Recording-only counts are populated only when wake_rebuild_observed is true. Near, far and swimmer counts are logical source-instance references. Their sum plus wake_mrt_radial_duplicate_instances equals actual wake_submitted_instances on the same source frame; without MRT grouping the duplicate count is zero. far_core_culled_instances counts unique rebuilt instances with at least one removed far-map reference; far_core_skipped_submissions counts removed far-map references across tiles, not unique source particles. Zero removals are valid. Cache-hit/unobserved rows remain empty; condition wake_far_core_cull still records the requested switch.\","
                "\"wake_mrt_split_details\":\"MRT option observation snapshots an actual Update call. When Update is not called observed=0; when no rebuild occurs detailed counts are empty. Grouped maps preserve original contributing order separately for fixed slots 0/4 and 1/2/3; unsafe maps use the original five-target draw. Actual GPU instance submissions equal wave_group_instances plus surface_group_instances plus baseline_instances; radial_duplicate_instances are repeated draws of existing sources, not new particles. Original scan classification and partition are included in CPU indices. With wake_mrt_append_masks_enabled, classification moves into CPU particles and partition remains in indices; use the complete Wake parent for net cost. wake_mrt_classifications counts the final instances classified once in either path; wake_mrt_mask_capacity is allocated mask elements on rebuilt observed frames. Extra upload/draw costs remain measured.\","
                "\"wake_map_gpu_children\":\"WakeNearMapDraw, WakeFarMapDraw and WakeSwimmerMapDraw are non-overlapping children of WakeMapDraw, covering each map clear/draw scope. They exclude shared bind/restore work. Never sum these with WakeMapDraw or Wake. Missing/not-executed queries remain empty, including all-suppressed or absent-swimmer maps. GPU results are resolved to the original source frame. Recording adds up to six timestamp-query End submissions per frame; elapsed GPU intervals can include waiting and query overhead, not pure hardware busy time.\","
                "\"simulation_details\":\"simulation_update_serial advances only on UpdateGameSimulation entry. Detail values require a new serial since the previous recorder boundary; per-stage flags additionally require that stage to have completed. Modal and standalone-creature early returns leave boat stages empty, never reuse their old HUD values. The boat values preserve existing HUD attribution: wake_source also includes residual creatures/swimmer updates; contact subtracts the legacy combined wake-source accumulator and is clamped. They are not a new exact partition and must not be summed with simulation.\","
                "\"naval_details\":\"Recording enables existing naval clocks without F2. Observed requires a new simulation step with naval timers enabled. Path/rail/ladder/guard may nest inside crew/actors/combat; transparent main/reflection are render work. Never sum all naval clocks or add them to their parent CPU totals. Empty means no valid observation; enabled untouched counters are zero.\","
                "\"creature_details\":\"Recording-only aggregate high-level CPU timers. Calls and milliseconds accumulate within the same observed simulation update. Sea/Sky control include their water advance and observe work; sea water observe includes contact build (including recovery attempts) and ambient motions. World timers include controller and other standalone-world work. NPC and detached residual-water calls may also contribute. These nested and cross-owner aggregates must not all be summed or subtracted as an exclusive partition. Zero calls have empty milliseconds; early-return calls still count their small executed work.\","
                "\"sky_rebuild_details\":\"SkyAppend and IslandLoop are children of RebuildIslands; SkyEffects belongs to SkyAppend. Eye/Trail/Airflow/Submit are SkyEffects children. FFT counts cover actual Update calls only during observed rebuild; Effects counts are scoped deltas. Requests/hits/builds do not change cache thresholds, ordering, initialization or publication. No per-water-query clocks.\","
                "\"sky_water_fft_details\":\"P06 fft_builds counts logical misses/publications. fft_compute_builds counts ordinary kernel calculations, fft_payload_hits counts copies, and fft_validation_builds counts extra reference kernels in check mode. Existing FFT clocks include actual lookup/copy/reference work. Other P06 counts cover one actual Sky Water::Advance scope within each observed simulation update. BubbleAdvance is its child; bubble FFT counters and reused existing FFT compute clocks are subsets of the whole advance. Timings exclude initialization/allocation before the existing FFT clock and include no extra per-query clocks. Exact build keys include spectrum/weather identities and six float-bit inputs, with 32-key capacity; overflow is separate and never treated as unique. Identities are retained only during the diagnostic scope. At most eight traces of sixteen requests are exported; numeric bit fields preserve exact time/intensity. Recording counters, comparisons and shared_ptr retention have nonzero diagnostic overhead and do not implement payload reuse.\","
                "\"ship_water_details\":\"P08 recording-only coarse timers and counters. Buoyancy includes cache Begin; Contacts is UpdateShipWaterInteraction only. Deck/Splash are children of Spray; Integrate is nested Splash and includes child emission and expiry. Particle type counts are actual Integrate visits, including landed particles. Contacts counts twelve actual contact iterations per substep. Cache events are counted at unchanged producers; Ocean evaluations/AtTime/Sample are actual calls, not unique coordinates or cache hits. PastAtTime means the original previous-history interpolation branch ran. No per-query clocks, replay, query-order, timestep, population or quality changes. Counters and coarse clocks add diagnostic overhead.\","
                "\"water_effects_details\":\"P07 WaterDeck/Splash/Swimmer/Legacy partition WaterEffects, excluding RainImpacts. RippleGeometry/Upload are nested Deck children; ripple Map is a reused existing Map clock inside Upload. Sources/visits/objects and actual produced vertex/index counts are separate. Creates/updates count attempts; create bytes include original vertex/index inputs while Map bytes come from existing actual upload observations. Ship-cache events are incremented at original producer boundaries and reset only with Rebuild, so local deltas survive legacy debug-counter resets. Physics upgrades/visible builds are separate from entry samples. No query order, geometry, slot lifecycle, cache predicate or quality changes. Coarse clocks/counters have nonzero diagnostic overhead.\","
                "\"sea_contact_details\":\"P04 geometry and union CPU are children of SeaContactBuild; Geometry excludes Union and includes early returns. Counts aggregate each actual simulation update, including recovery BuildAt calls. Raw/final are sums, raw_peak is the largest single build. Pair/probe/inside are attempted visits, AABB-pass is not an intersection count. Diagnostic counters and two coarse clocks do not alter sampling/order and have nonzero observer overhead.\","
                "\"rain_details\":\"RainAirborne and RainImpacts CPU are children of Post; RainPrepare/RainSort/RainSubmit are children of RainAirborne. ShadowPrepare covers CSM preparation separately from the existing shadow draw CPU interval. Rain GPU spans surround actual draw submission and omit CPU generation; both belong to FrameTotal and may include hardware waits. Rain candidate/visible counts are same-frame statistics after actual rain preparation; unobserved calls remain empty. No quality or rain density change is made.\","
                "\"gpu_frame_total\":\"Render entry through final HUD/tools; excludes Present, compositor and CPU simulation\","
                "\"gpu_overlap\":\"CloudPipeline includes cloud density/sun, temporal and atmosphere composition. Ocean and Wake include their children. Do not add all stages or CPU and GPU together.\","
                "\"gpu_missing\":\"Empty CSV values have explicit no_query/not_executed/invalid/unresolved states; never treated as zero\","
                "\"percentile\":\"Nearest rank, ceil(p*N); FPS is 1000 / mean frame interval\","
                "\"eligible\":\"CPU completed, camera/settings present, playing, foreground, no pause/menu/F1/freeze/exclusive diagnostic, previous interval boundary also clean\","
                "\"conditions\":\"Effective flags captured before scene drawing and before F1 edits; cloud extent/effectiveness/history are per-frame\","
                "\"cloud_sampling\":\"View/light percentages and effective camera-distance LOD splits, full transition width, noise bias, maximum distance and fade start use that same condition snapshot in both CSV and JSON. Distances use world units. 100 means the distance_lod_v1 authored sampling reference, not necessarily the current default; these are controls, not measured sample counts.\","
                "\"unified_clouds\":\"Twelve unified cloud controls are captured from the same pre-draw snapshot in CSV and JSON. Two 2D maps define the shared low/middle volume; humidity blends separated groups into a thick deck.\","
                "\"aggregate_scope\":\"Summary pools conditions, scenes and weather. Filter CSV by condition/scene/battle/weather for controlled comparisons.\","
                "\"counters\":\"Renderer tracked submitted/filtered objects and indices, not hardware draw calls\"}"
                <<",\n\"flag_bits\":{\"not_playing\":1,\"pause\":2,\"background\":4,\"F1_panel\":8,\"frozen_time\":16,\"exclusive_diagnostic\":32,\"missing_camera\":64,\"gameplay_menu\":128,\"previous_boundary_excluded\":256,\"missing_settings\":512}"
                <<",\"quality_enums\":{\"ocean\":[\"High\",\"Medium\",\"Low\"],\"cloud\":[\"Low\",\"Medium\",\"High\"]}"
                <<",\n\"conditions\":[";
            for(size_t c=0;c<data.conditions.size();++c) {
                if(c)out<<',';out<<'{';for(size_t i=0;i<std::size(kSettingNames);++i){if(i)out<<',';out<<Quote(kSettingNames[i])<<':';Number(out,data.conditions[c][i]);}out<<'}';
            }
            out<<"],\n\"statistics\":[";
            // Both all-row and clean-gameplay statistics keep contamination visible.
            for(int subset=0;subset<2;++subset) {
                if(subset)out<<',';out<<"{\"subset\":"<<Quote(subset?"eligible_gameplay":"all_completed_rows");
                std::vector<double> values;values.reserve(data.frames.size());double intervalSum=0;size_t eligibleCount=0;
                for(const auto& f:data.frames)if(f.cpuReady&&(!subset||Eligible(f))&&f.interval>0&&std::isfinite(f.interval)){values.push_back(f.interval);intervalSum+=f.interval;}
                eligibleCount=values.size();out<<",\"frame_interval\":";WriteStats(out,std::move(values));
                out<<",\"fps_from_mean_interval\":";if(intervalSum>0)out<<1000*eligibleCount/intervalSum;else out<<"null";
                const char* names[]{"cpu_simulation","cpu_render_present","cpu_present","cpu_render_without_present"};
                for(int metric=0;metric<4;++metric) {
                    values.clear();for(const auto& f:data.frames)if(f.cpuReady&&(!subset||Eligible(f))) {
                        const double value=metric==0?f.update:metric==1?f.render:metric==2?f.present:
                            (f.present>=0&&f.render>=f.present?f.render-f.present:-1);
                        if(value>=0&&std::isfinite(value))values.push_back(value);
                    }
                    out<<','<<Quote(names[metric])<<':';WriteStats(out,std::move(values));
                }
                out<<",\"cpu_loop\":{";
                for(size_t stage=0;stage<kCpuCount;++stage) {
                    if(stage)out<<',';values.clear();for(const auto& f:data.frames)if(f.cpuTraceReady&&(!subset||Eligible(f)))values.push_back(f.cpuStages[stage]);
                    out<<Quote(kCpuNames[stage])<<':';WriteStats(out,std::move(values));
                }
                values.clear();for(const auto& f:data.frames)if(f.cpuTraceReady&&(!subset||Eligible(f)))values.push_back(f.cpuUnattributed);
                out<<",\"unattributed\":";WriteStats(out,std::move(values));out<<"},\"cpu_render_children\":{";
                for(size_t stage=0;stage<kRenderCpuCount;++stage) {
                    if(stage)out<<',';values.clear();for(const auto& f:data.frames)if(f.cpuReady&&(!subset||Eligible(f))&&f.renderCpu[stage]>=0)values.push_back(f.renderCpu[stage]);
                    out<<Quote(kRenderCpuNames[stage])<<':';WriteStats(out,std::move(values));
                }
                out<<'}';
                out<<",\"gpu\":{";
                for(size_t pass=0;pass<kOceanGpuPassCount;++pass) {
                    if(pass)out<<',';out<<Quote(kPassNames[pass])<<":{";std::array<size_t,6> counts{};values.clear();
                    for(const auto& f:data.frames)if(f.cpuReady&&(!subset||Eligible(f))) {
                        ++counts[size_t(f.gpuState[pass])];if(f.gpuState[pass]==GpuState::Valid)values.push_back(f.gpu[pass]);
                    }
                    out<<"\"states\":{";for(size_t i=0;i<counts.size();++i){if(i)out<<',';out<<Quote(kGpuStates[i])<<':'<<counts[i];}
                    out<<"},\"timing\":";WriteStats(out,std::move(values));out<<'}';
                }
                out<<"}}";
            }
            out<<"]\n}\n";
        });
        result.ok=true;
    }catch(const std::exception& e){result.error=e.what();}
    catch(...){result.error="Unknown performance export error";}
    return result;
}
inline void PollWriter()
{
    if(phase!=Phase::Writing||!writer.valid()||writer.wait_for(std::chrono::seconds(0))!=std::future_status::ready)return;
    try {
        const auto result=writer.get();exportPath=result.path;exportError=result.error;
        phase=result.ok?Phase::Ready:Phase::Failed;status=result.ok?"Export complete":"Export failed; recording retained for retry";
    }catch(const std::exception& e){exportError=e.what();phase=Phase::Failed;status="Export failed; recording retained for retry";}
}
inline void LaunchWriter()
{
    if(!capture||activeRow!=kNoRow)return;
    for(auto& frame:capture->frames)if(frame.gpuFrame==GpuState::Pending) {
        frame.gpuFrame=GpuState::Unresolved;frame.gpuState.fill(GpuState::Unresolved);
    }
    pendingGpu=0;tags={};exportError.clear();
    try {
        const std::shared_ptr<const Session> frozen=capture;
        writer=std::async(std::launch::async,[frozen]{return Export(*frozen);});
        phase=Phase::Writing;status="Writing CSV + summary in background";
    }catch(const std::exception& e){phase=Phase::Failed;status="Cannot start export; recording retained for retry";exportError=e.what();}
}
inline void Stop(const char* reason)
{
    if(phase!=Phase::Recording&&phase!=Phase::Warmup)return;
    const auto now=Clock::now();capture->reason=reason;
    capture->recordedSeconds=phase==Phase::Warmup?0:Seconds(now,recordStart);
    capture->durationComplete=capture->reason=="duration_elapsed";
    phase=Phase::Draining;drainStart=now;status="Finishing pending GPU queries (no blocking wait)";
    g_navalPerformanceCapture=false;
}
inline void Start(double requestedSeconds=0)
{
    if(requestedSeconds!=0&&(!std::isfinite(requestedSeconds)||requestedSeconds<30||requestedSeconds>185)){
        status="Invalid recording duration";return;
    }
    if(PirateGraphics::parameterComparisonHeld){status="End the manual parameter comparison before recording";return;}
    if(Busy())return;
    if(g_game.flow!=GameFlow::Playing||(CurrentFlags()&Diagnostic)) {status="Start in gameplay without an exclusive diagnostic";return;}
    try {
        auto data=std::make_shared<Session>();data->frames.reserve(kMaxFrames);data->label=captureLabel;
        data->root=CloudComparison::ExecutableFolder();wchar_t exe[32768]{};
        const auto n=GetModuleFileNameW(nullptr,exe,DWORD(std::size(exe)));if(!n||n>=std::size(exe))throw std::runtime_error("Executable path unavailable");
        data->exeHash=ExeSha256(exe);data->identity=ReadSmallFile(data->root/"dx11_build_identity.json");
        data->audit=ReadSmallFile(data->root/"dx11_delivery_audit.json");data->identityHash=IdentityExeHash(data->identity);
        data->metadata=HardwareMetadata();data->presentationMetadata=PresentationMetadata();
        const int durations[]{30,60,120};data->requestedSeconds=requestedSeconds>0?requestedSeconds:durations[std::clamp(durationChoice,0,2)];
        data->conditions.reserve(ConditionLimit(data->requestedSeconds));
        SYSTEMTIME utc{};GetSystemTime(&utc);char name[64]{};
        std::snprintf(name,sizeof(name),"%04u%02u%02uT%02u%02u%02uZ",utc.wYear,utc.wMonth,utc.wDay,utc.wHour,utc.wMinute,utc.wSecond);data->utc=name;
        capture=std::move(data);++sessionSerial;tags={};pendingCpu={};pendingGpu=0;activeRow=kNoRow;previousEnd={};previousFlags=NotPlaying;windowEvents=0;
        foregroundKnown=false;previousForeground=false;foregroundReturnSerial=0;foregroundReturnTime={};
        resizeRequests=0;resizeAttempts=0;
        lastSimulationObservationSerial=g_simulationPerformanceObservation.serial;SkyWaterFftObservation::ResetCapture();g_navalPerformanceCapture=true;
        exportError.clear();exportPath.clear();warmupStart=Clock::now();phase=Phase::Warmup;status="Warming up for 3 seconds";
        g_game.debugPanelOpen=false;
    }catch(const std::exception& e){exportError=e.what();status="Recording could not start";}
}
inline void BeginRender()
{
    PirateGraphics::cloudSunZeroWorkUploadedObserved=false;
    PirateGraphics::cloudSunZeroWorkUploadedFlags=0;
    PollWriter();activeRow=kNoRow;TownSubmissionObservation::Begin(false);
    if(phase==Phase::Warmup&&Seconds(Clock::now(),warmupStart)>=3){recordStart=Clock::now();phase=Phase::Recording;status="Recording normal gameplay";}
    if(phase!=Phase::Recording)return;
    const auto now=Clock::now();
    if(Seconds(now,recordStart)>=capture->requestedSeconds){Stop("duration_elapsed");return;}
    if(capture->frames.size()>=kMaxFrames){Stop("frame_limit");return;}
    capture->frames.emplace_back();activeRow=capture->frames.size()-1;auto& f=capture->frames.back();
    TownSubmissionObservation::Begin(g_townGameplayTestActive);
    const HWND foreground=GetForegroundWindow();
    f.source=TownGraphicsSettings::frame+1;f.elapsed=Seconds(now,recordStart);f.flags=CurrentFlags(foreground);
    if(NavalSalvoProbe::enabled)
    {
        const auto& history=ShipWake::state;
        const auto& ripple=history.cannonRipples;
        const auto live=std::count_if(ripple.liveUntil.begin(),ripple.liveUntil.end(),
            [&](double end){return end>history.time;});
        NavalSalvoProbe::Publish(f.source,g_game.explosionParticles.size(),history.particles.size(),
            static_cast<unsigned>(ripple.pending.size()),static_cast<unsigned>(live),
            static_cast<unsigned>(ripple.merged),static_cast<unsigned>(ripple.skipped));
    }
    if(PerformanceAbba::running||CloudCutAabb::running){f.foregroundBeginWindow=reinterpret_cast<UINT64>(foreground);GetWindowThreadProcessId(foreground,&f.foregroundBeginPid);}
    f.resizeRequests=resizeRequests;f.resizeAttempts=resizeAttempts;
    f.foregroundAtRender=(f.flags&Background)==0;
    if(foregroundKnown&&!previousForeground&&f.foregroundAtRender){++foregroundReturnSerial;foregroundReturnTime=now;}
    foregroundKnown=true;previousForeground=f.foregroundAtRender;f.foregroundReturnSerial=foregroundReturnSerial;
    if(foregroundReturnTime!=Clock::time_point{})f.foregroundReturnAgeMs=Seconds(now,foregroundReturnTime)*1000;
    if(previousFlags)f.flags|=PreviousExcluded;
    f.flow=int(g_game.flow);f.scene=int(g_game.scene);f.mode=int(g_game.mode);f.battle=g_game.shipBattleActive;f.battlePhase=int(g_game.shipBattlePhase);
    f.seed=g_game.worldSeed;f.weatherRevision=g_game.weatherFieldRevision;f.weatherPreset=g_game.debugWeatherPreset;f.manualWeather=g_game.debugWeatherManual;
    f.gameClock=GameClockSeconds();f.worldTime=g_game.timeSeconds;f.ship=g_game.shipPosition;f.shipSpeed=g_game.shipSpeed;f.shipYaw=g_game.shipYaw;
    f.fftCpuBeforeRender=g_game.debugFftOceanCpuMs;
    f.leviathanActive=PirateColossusTest::active;f.leviathanOwnsPlayer=PirateColossusTest::OwnsPlayer();
    f.leviathanBeamPhase=int(PirateColossusTest::Beam::phase);
    f.leviathanContactSegmentsLast=PirateColossusTest::Water::contactFrame.segments.size();
    f.weatherTransition=g_game.debugWeatherPresetTransitionAlpha;
    f.weatherControls={{g_game.debugWeatherCloudCover,g_game.debugWeatherRain,g_game.debugWeatherFog,g_game.debugWeatherWind,g_game.debugWeatherStorm,g_game.debugWeatherMoisture}};
    f.weatherWeights=g_game.debugWeatherPresetWeights;
    const auto& env=g_game.localEnvironment;f.environmentReady=env.initialized;f.field=env.field;
    f.rain=env.rain.precipitation;f.fog=env.fog.nearSurfaceDensity;f.wind=env.surfaceWind;f.storm=g_game.currentWeatherBlend.storm;
    f.flags|=NoSettings;
}
inline void CaptureSettings()
{
    if(activeRow==kNoRow)return;
    const auto settings=ReadSettings();auto& list=capture->conditions;auto& frame=capture->frames[activeRow];
    if(list.empty()||list.back()!=settings) {
        if(list.size()>=ConditionLimit(capture->requestedSeconds)){Stop("condition_limit");return;}
        list.push_back(settings);
    }
    frame.condition=unsigned(list.size()-1);frame.flags&=~NoSettings;
}
inline void TagGpu(int slot)
{
    if(activeRow==kNoRow||slot<0||slot>=Renderer::kOceanGpuQueryCount)return;
    auto& f=capture->frames[activeRow];if(g_renderer.oceanGpuSourceFrames[slot]!=f.source)return;
    tags[slot]={sessionSerial,f.source,activeRow};f.gpuFrame=GpuState::Pending;f.gpuState.fill(GpuState::Pending);++pendingGpu;
}
inline void GpuSubmitted(int slot)
{
    if(activeRow==kNoRow||slot<0||slot>=Renderer::kOceanGpuQueryCount)return;
    auto& tag=tags[slot];
    if(tag.session==sessionSerial&&tag.row==activeRow&&tag.source==capture->frames[activeRow].source)tag.submitted=Clock::now();
}
inline void GpuPoll(double milliseconds)
{
    if(activeRow!=kNoRow)capture->frames[activeRow].gpuQueryPollCpuMs=milliseconds;
}
inline void BeforePresent()
{
    if(activeRow==kNoRow)return;auto& f=capture->frames[activeRow];
    f.gpuQueueObserved=true;f.gpuPendingBeforePresent=0;f.gpuOldestPendingAgeFrames=-1;uint64_t oldest=UINT64_MAX;
    for(int slot=0;slot<Renderer::kOceanGpuQueryCount;++slot)if(g_renderer.oceanGpuQueryIssued[slot]) {
        ++f.gpuPendingBeforePresent;oldest=std::min(oldest,g_renderer.oceanGpuSourceFrames[slot]);
    }
    if(f.gpuPendingBeforePresent&&oldest<=f.source)f.gpuOldestPendingAgeFrames=double(f.source-oldest);
}
inline void ResolveGpu(int slot,uint64_t source,const D3D11_QUERY_DATA_TIMESTAMP_DISJOINT& disjoint,
    const std::array<UINT64,kOceanGpuPassCount>& begin,const std::array<UINT64,kOceanGpuPassCount>& end,
    const std::array<bool,kOceanGpuPassCount>& measured)
{
    if(slot<0||slot>=Renderer::kOceanGpuQueryCount)return;
    const auto tag=tags[slot];tags[slot]={};
    if(!capture||tag.session!=sessionSerial||tag.source!=source||tag.row>=capture->frames.size()||
        (phase!=Phase::Recording&&phase!=Phase::Draining))return;
    auto& f=capture->frames[tag.row];if(f.source!=source||f.gpuFrame!=GpuState::Pending)return;
    const uint64_t observedSource=TownGraphicsSettings::frame+1;
    if(observedSource>=source&&tag.submitted!=Clock::time_point{}) {
        f.gpuQueryResolved=true;f.gpuQueryResolveLagFrames=observedSource-source;
        f.gpuQueryReadyAgeMs=Seconds(Clock::now(),tag.submitted)*1000;
    }
    if(pendingGpu)--pendingGpu;const bool valid=!disjoint.Disjoint&&disjoint.Frequency>0;
    f.gpuFrame=valid?GpuState::Valid:GpuState::Invalid;
    for(size_t i=0;i<kOceanGpuPassCount;++i) {
        if(!measured[i]){f.gpuState[i]=GpuState::Skipped;continue;}
        if(!valid||end[i]<begin[i]){f.gpuState[i]=GpuState::Invalid;continue;}
        const double ms=1000.0*double(end[i]-begin[i])/double(disjoint.Frequency);
        if(!std::isfinite(ms)||ms>double(FLT_MAX)){f.gpuState[i]=GpuState::Invalid;continue;}
        f.gpu[i]=float(ms);f.gpuState[i]=GpuState::Valid;
    }
}
inline void Camera(const XMFLOAT3& eye,const XMMATRIX& view,const XMMATRIX& projection)
{
    if(activeRow==kNoRow)return;auto& f=capture->frames[activeRow];f.eye=eye;f.cameraReady=true;
    XMFLOAT4X4 v{},p{};XMStoreFloat4x4(&v,view);XMStoreFloat4x4(&p,projection);
    f.forward={v._13,v._23,v._33};f.projectionX=p._11;f.projectionY=p._22;
}
// A single requested backbuffer readback can observe the following real
// swap-chain Present even when the performance recorder is idle.
struct ReadbackPresentation {
    bool pending=false, foreground=false, minimized=false;
    HRESULT result=E_PENDING;
};
inline ReadbackPresentation readbackPresentation{};
inline void Present(double milliseconds,HRESULT result,UINT flags)
{
    if(readbackPresentation.pending){
        readbackPresentation={false,GetForegroundWindow()==g_renderer.hwnd,
            IsIconic(g_renderer.hwnd)!=FALSE,result};
    }
    if(activeRow==kNoRow)return;auto& f=capture->frames[activeRow];
    f.present=milliseconds;f.presentObserved=true;f.presentResult=static_cast<int32_t>(result);
    f.presentFlags=flags;
}
inline void RainCounts(const PirateRainVisual::Statistics& statistics,bool observed)
{
    if(activeRow==kNoRow||!observed)return;
    auto& f=capture->frames[activeRow];f.rainCountsObserved=true;
    f.rainCandidates=statistics.candidates;f.rainVisible=statistics.visible;
}
inline void CloudSunZeroWorkSubmitted(float packedFlags)
{
    const bool valid=std::isfinite(packedFlags)&&packedFlags>=0.0f&&packedFlags<=8388607.0f&&std::floor(packedFlags)==packedFlags;
    const unsigned flags=valid?static_cast<unsigned>(packedFlags):0u;
    PirateGraphics::cloudSunZeroWorkUploadedObserved=valid;
    PirateGraphics::cloudSunZeroWorkUploadedFlags=flags;
    if(activeRow==kNoRow)return;auto& f=capture->frames[activeRow];
    f.cloudSunZeroWorkConflict|=!valid||(f.cloudSunZeroWorkObserved&&
        ((f.cloudSunZeroWorkFlags^flags)&PirateGraphics::CloudSunZeroWorkFlag)!=0u);
    f.cloudSunZeroWorkObserved=valid;f.cloudSunZeroWorkFlags=flags;
}
inline void CloudPost(float emission,float apparent,float previousApparent,bool historyPolicyAccepted)
{
    if(activeRow==kNoRow)return;auto& f=capture->frames[activeRow];
    f.cloudPostObserved=true;f.cloudLightningEmission=emission;f.cloudLightningApparent=apparent;
    f.cloudPreviousLightningApparent=previousApparent;f.cloudHistoryPolicyAccepted=historyPolicyAccepted;
}
inline void CloudLayer(bool ready,bool sharedNative)
{
    if(activeRow==kNoRow)return;auto& f=capture->frames[activeRow];
    // Both Bind calls precede CloudLayer. Read the actual uploaded current and
    // previous support, including the clean frame after a beam stops firing.
    f.beamCloudObserved=PirateBeamLightDx11::uploadedValid&&PirateAtmosphereCutDx11::uploadedValid;
    if(f.beamCloudObserved) {
        const auto& beam=PirateBeamLightDx11::uploaded;const auto& cut=PirateAtmosphereCutDx11::uploaded;
        f.beamCloudRadius=beam.startRadius.w;f.beamCloudIntensity=beam.endIntensity.w;
        f.beamCloudPreviousRadius=beam.previousStartRadius.w;f.beamCloudPreviousIntensity=beam.previousEndIntensity.w;
        f.cloudCutCount=cut.meta.x;f.cloudCutPreviousCount=cut.meta.y;
        f.cloudCutMotionPadding=cut.meta.z;f.cloudCutRayCone=cut.meta.w;
    }
    f.cloudWidth=CloudVolume::width;f.cloudHeight=CloudVolume::height;f.cloudDivisor=CloudVolume::divisor;
    f.cloudEffective=ready;f.cloudHistory=ready&&CloudVolume::accepted;
    if(!PirateGraphics::showcase.atmosphere)f.cloudPath=6;
    else if(!PirateGraphics::showcase.clouds)f.cloudPath=7;
    else if(ready)f.cloudPath=sharedNative?9:1;
    else if(std::strcmp(CloudVolume::status,"native")==0)f.cloudPath=2;
    else if(std::strcmp(CloudVolume::status,"native_diagnostic")==0)f.cloudPath=3;
    else if(std::strcmp(CloudVolume::status,"native_resource_fallback")==0)f.cloudPath=4;
    else if(std::strcmp(CloudVolume::status,"native_shader_fallback")==0)f.cloudPath=5;
    else f.cloudPath=8;
}
inline void EndCpuFrame(Clock::time_point now)
{
    if(phase==Phase::Writing){PollWriter();return;}
    if(phase!=Phase::Recording&&phase!=Phase::Warmup&&phase!=Phase::Draining)return;
    const HWND foreground=GetForegroundWindow();const auto endFlags=CurrentFlags(foreground),eventFlags=windowEvents;
    const auto flags=endFlags|eventFlags;windowEvents=0;
    if(activeRow!=kNoRow) {
        auto& f=capture->frames[activeRow];f.cpuReady=true;f.flags|=flags;
        for(size_t i=0;i<f.textureCpu.size();++i)
            if(RenderStageTiming::cpu[i].frame==f.source && f.source)
                f.textureCpu[i]=RenderStageTiming::cpu[i].ms;
        if(PerformanceAbba::running||CloudCutAabb::running){f.foregroundEndWindow=reinterpret_cast<UINT64>(foreground);GetWindowThreadProcessId(foreground,&f.foregroundEndPid);
            f.foregroundEndFlags=endFlags;f.foregroundWindowEventFlags=eventFlags;}
        if(!f.cameraReady)f.flags|=NoCamera;
        if(previousEnd!=Clock::time_point{})f.interval=Seconds(now,previousEnd)*1000;
        f.cpuTraceReady=f.interval>=0;f.cpuStages=pendingCpu;
        double measured=0;for(double ms:pendingCpu)measured+=ms;f.cpuUnattributed=f.interval-measured;
        f.update=g_game.debugSysUpdateGameCpuMs;f.render=g_game.debugSysRenderCpuMs;
        f.fftCpuEndRender=g_game.debugFftOceanCpuMs;
        const auto& simulation=g_simulationPerformanceObservation;
        f.simulationObserved=simulation.serial!=lastSimulationObservationSerial;
        if(f.simulationObserved) {
            f.simulationSerial=simulation.serial;f.buoyancyObserved=simulation.buoyancyObserved;
            f.creatureCpu=simulation.creatureMs;f.creatureCalls=simulation.creatureCalls;
            f.seaContactCounts=simulation.seaContactCounts;
            f.skyWaterFftCounts=SkyWaterFftObservation::counts;
            f.shipWater=ShipWaterObservation::current;
            f.skyWaterFftBuildMs=SkyWaterFftObservation::buildMs;
            f.skyBubbleFftBuildMs=SkyWaterFftObservation::bubbleBuildMs;
            f.waterResponseObserved=simulation.waterResponseObserved;
            if(f.buoyancyObserved)f.buoyancyCpu=g_game.debugSysBuoyancyCpuMs;
            if(f.waterResponseObserved) {
                f.waterContactCpu=g_game.debugSysWaterContactCpuMs;f.sprayCpu=g_game.debugSysSprayCpuMs;
                f.wakeSourceCpu=g_game.debugSysWakeCpuMs;
            }
            f.navalObserved=g_navalPerformance.enabled;if(f.navalObserved)f.naval=g_navalPerformance;
        }
        if(TownSubmissionObservation::active){
            f.townSubmission=TownSubmissionObservation::current;TownSubmissionObservation::active=false;
        }
        f.submittedObjects=PirateGraphics::submittedObjects;f.filteredObjects=PirateGraphics::filteredObjects;f.submittedIndices=PirateGraphics::submittedIndices;
        activeRow=kNoRow;
    }
    pendingCpu={};lastSimulationObservationSerial=g_simulationPerformanceObservation.serial;
    if(phase==Phase::Warmup||phase==Phase::Recording){previousEnd=now;previousFlags=flags;}
    if(phase==Phase::Draining&&(!pendingGpu||Seconds(Clock::now(),drainStart)>=2))LaunchWriter();
    PollWriter();
}
inline void Shutdown() noexcept
{
    g_navalPerformanceCapture=false;
    try {
        if(phase==Phase::Warmup||phase==Phase::Recording)Stop("renderer_shutdown");
        if(phase==Phase::Draining){activeRow=kNoRow;LaunchWriter();}
        if(phase==Phase::Writing&&writer.valid()){writer.wait();PollWriter();}
    }catch(...){/* Shutdown must remain possible even after a disk/device error. */}
}
inline void DrawUi()
{
    ImGui::SeparatorText("Performance recording");ImGui::TextWrapped("%s",status.c_str());
    ImGui::BeginDisabled(Busy());ImGui::InputText("Capture label",captureLabel,sizeof(captureLabel));
    ImGui::Combo("Record duration",&durationChoice,"30 seconds\0" "60 seconds\0" "120 seconds\0");
    if(ImGui::Button("Record performance (closes F1)"))Start();ImGui::EndDisabled();
    if(phase==Phase::Recording||phase==Phase::Warmup) {
        const double elapsed=phase==Phase::Warmup?0:Seconds(Clock::now(),recordStart);
        ImGui::SameLine();if(ImGui::Button("Stop + export"))Stop("user_stopped");
        ImGui::Text("Recorded %.1f / %.0f s | %zu frames",elapsed,capture->requestedSeconds,capture->frames.size());
    }
    if(phase==Phase::Failed&&capture&&ImGui::Button("Retry export"))LaunchWriter();
    if(!exportPath.empty()){ImGui::TextWrapped("Output: %s",exportPath.c_str());if(ImGui::Button("Copy log folder"))ImGui::SetClipboardText(exportPath.c_str());}
    if(!exportError.empty())ImGui::TextWrapped("Error: %s",exportError.c_str());
    ImGui::Text("Weather preset transition: %.1f%%",100.0f*g_game.debugWeatherPresetTransitionAlpha);
    ImGui::TextWrapped("3 s warmup, then normal play. F1/menu/background frames are flagged. CSV + JSON are saved beside the EXE in performance_logs. No camera, weather or quality changes.");
}
}
