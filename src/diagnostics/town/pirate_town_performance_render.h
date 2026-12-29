#pragma once

#include "pirate_town_cpu_cycle_capture.h"

// Aggregate one-second samples; never insert a GPU wait or a timer per draw.
// GPU columns are existing asynchronous WHOLE-PASS readings, not building-only.
inline constexpr const char* kTownRenderCpuPhaseNames[] = {
    "rebuild", "wake", "water", "ocean", "shoreline", "water_particles", "post", "present"};
inline constexpr std::pair<const char*, OceanGpuPass> kTownExtraGpuPhases[] = {
    {"wake", OceanGpuPass::Wake}, {"ocean", OceanGpuPass::Ocean},
    {"water_probe", OceanGpuPass::WaterProbe},
    {"shoreline", OceanGpuPass::Shoreline}, {"water_particles", OceanGpuPass::WaterParticles},
    {"wind_visual", OceanGpuPass::WindVisual}, {"atmosphere_raymarch", OceanGpuPass::AtmosphereRaymarch},
    {"cloud_volume_temporal", OceanGpuPass::CloudVolumeTemporal}, {"cloud_volume_density_sun", OceanGpuPass::CloudVolumeDensitySun}, {"atmosphere_composite", OceanGpuPass::AtmosphereComposite},
    {"ocean_copy", OceanGpuPass::OceanCopy}, {"ocean_far", OceanGpuPass::OceanFar}, {"ocean_near", OceanGpuPass::OceanNear},
    {"shadow",OceanGpuPass::Shadow},{"ladder_deform",OceanGpuPass::LadderDeform}};
struct TownPerformanceWindow
{
    TownPerfClock::time_point start{};
    bool startup = false;
    bool sceneSettling = false;
    bool staticVertexSettling = false;
    bool gwalkStaticVertexSettling = false;
    bool shadowCullSettling = false;
    bool graphicsSettling = false;
    bool hudDetailsStart = false, hudLayoutChanged = false;
    float simulationStart = 0, gameClockStart = 0;
    uint32_t weatherRevisionStart = 0, weatherFieldRevisionStart = 0;
    WeatherState weatherStart{};
    uint64_t frames = 0;
    uint64_t foregroundFrames = 0;
    uint64_t pausedFrames = 0;
    uint64_t fullFrameCount = 0, framesOver33Ms = 0, framesOver50Ms = 0;
    double fullFramePeakMs = 0;
    double renderMs = 0, peakRenderMs = 0, sceneMs = 0, reflectionMs = 0, shadowMs = 0;
    double updateGameMs = 0;
    std::array<double, std::size(kTownRenderCpuPhaseNames)> renderPhaseMs{};
};
inline TownPerformanceWindow g_townPerfWindow;
inline TownPerfClock::time_point g_townPerfPreviousRenderEnd{};

inline void RecordTownTargetFrame(double frameMs, double updateGameCpuMs,
    double renderWallMs, double presentCallMs)
{
    static const bool requested = TownEnvironmentFlag(L"PIRATEDX_FRAME_TARGET_CAPTURE", false);
    if (!requested || !g_directGameplaySession || TownPipelineStatistics::requested ||
        TownCpuCycleProbe::requested) return;
    static std::ofstream file;
    static uint64_t frame = 0;
    static const auto beginning = TownPerfClock::now();
    if (!file.is_open())
    {
        file.open(TownPerformanceDirectory()/"target_frames.csv");
        file.imbue(std::locale::classic());
        file << "frame,elapsed_s,frame_ms,foreground,paused,width,height,quality,mode,eye_x,eye_y,eye_z,yaw,pitch,opaque_ms,reflection_ms,sea_ms,bake_mode,building_main_queries,building_reflection_queries,building_main_predicated,building_reflection_predicated,lod_main_prepared,lod_reflection_prepared,lod_main_original_indices,lod_main_indices,lod_assets_requested,lod_assets_verified,lod_parts_uploaded,lod_upload_failures,lod_near_world_units,lod_reflection_requested,lod_main_submitted,lod_main_submitted_indices,lod_reflection_submitted,lod_reflection_submitted_indices,ocean_quality,water_actual_quality,reflection_precision,world_loaded,world_seed,active_island,playing,traversed_town_island,traversed_town_ambiguous,town_main_traversal_objects,town_reflection_traversal_objects,aboard_packets_requested,aboard_main_packets,aboard_reflection_packets,reflection_depth_requested,reflection_depth_draws,aboard_color_only_requested,aboard_color_only_packets,main_depth_draws,weather_cloud,weather_rain,weather_fog,weather_wind,weather_storm,weather_lightning";
        TownAboardEnvironment::WriteHeader(file);
        ReflectionBudget::WriteHeader(file);
        TownHlod::WriteHeader(file);
        file << ",town_main_depth_gpu_ms,town_main_color_gpu_ms,town_gpu_source_frame,town_gpu_runs,town_gpu_total_runs,town_packet_cpu_ms,town_packet_capture_cpu_ms";
        file << ",reflection_gpu_source_frame,reflection_gpu_executed,reflection_gpu_valid";
        file << ",shadow_gpu_ms,shadow_gpu_source_frame,shadow_gpu_executed,shadow_gpu_valid,shadow_cpu_ms,shadow_draws,shadow_triangles,shadow_hlod_requested,shadow_hlod_selected,shadow_hlod_triangles,shadow_hlod_cpu_ms,shadow_clip_requested,shadow_clip_culled";
        file << ",ladder_gpu_requested,ladder_cpu_ms,ladder_pose_cpu_ms,ladder_dispatch_cpu_ms,ladder_vertices,ladder_dispatches,ladder_gpu_ms,ladder_gpu_source_frame,ladder_gpu_executed,ladder_gpu_valid,ladder_validation,ladder_validated_vertices,ladder_validation_failures,ladder_position_error,ladder_basis_error,ladder_wet_error";
        file << ",update_game_cpu_ms,render_wall_ms,present_call_ms,render_before_present_cpu_ms";
        file << '\n';
        file << std::setprecision(9);
    }
    const auto& opaque = g_game.debugOceanGpuPassTimings[static_cast<size_t>(OceanGpuPass::Opaque)];
    const auto& reflection = g_game.debugOceanGpuPassTimings[static_cast<size_t>(OceanGpuPass::Reflection)];
    const auto& sea = g_game.debugOceanGpuPassTimings[static_cast<size_t>(OceanGpuPass::Ocean)];
    file << ++frame << ',' << std::chrono::duration<double>(TownPerfClock::now()-beginning).count() << ',' << frameMs
         << ',' << (GetForegroundWindow()==g_renderer.hwnd && !IsIconic(g_renderer.hwnd)) << ',' << g_game.pauseMenuOpen
         << ',' << g_sceneRenderWidth << ',' << g_sceneRenderHeight << ',' << g_game.townQuality << ',' << static_cast<int>(g_game.mode)
         << ',' << g_game.camera.position.x << ',' << g_game.camera.position.y << ',' << g_game.camera.position.z
         << ',' << g_game.camera.yaw << ',' << g_game.camera.pitch << ',' << opaque.ms << ',' << reflection.ms << ',' << sea.ms
         << ',' << TownBakedLighting::mode << ',' << TownBuildingPredication::queries[0] << ',' << TownBuildingPredication::queries[1]
         << ',' << TownBuildingPredication::coveredDraws[0] << ',' << TownBuildingPredication::coveredDraws[1]
         << ',' << TownModelLod::prepared[0] << ',' << TownModelLod::prepared[1]
         << ',' << TownModelLod::originalIndices[0] << ',' << TownModelLod::lodIndices[0]
         << ',' << TownModelLod::assetsRequested << ',' << TownModelLod::assetsVerified
         << ',' << TownModelLod::partsUploaded << ',' << TownModelLod::uploadFailures
         << ',' << TownModelLod::nearDistance << ',' << TownModelLod::reflectionRequested
         << ',' << TownModelLod::submitted[0] << ',' << TownModelLod::submittedIndices[0]
         << ',' << TownModelLod::submitted[1] << ',' << TownModelLod::submittedIndices[1]
         << ',' << g_game.debugOceanQuality << ',' << TownWaterQuality::ActiveQuality()
         << ',' << g_game.townReflectionPrecision << ',' << g_goldenwakeWorld.loaded
         << ',' << g_game.worldSeed << ',' << g_game.activeWorldIslandIndex << ',' << (g_game.flow==GameFlow::Playing)
         << ',' << TownDepthPrepass::record.visibleTownIsland << ',' << TownDepthPrepass::record.ambiguousTownIsland
         << ',' << TownDepthPrepass::record.townMainTraversalObjects << ',' << TownDepthPrepass::record.townReflectionTraversalObjects
         << ',' << TownDepthPrepass::aboardRequested << ',' << TownDepthPrepass::record.aboardMainPackets
         << ',' << TownDepthPrepass::record.aboardReflectionPackets
         << ',' << TownDepthPrepass::reflectionRequested << ',' << TownDepthPrepass::record.reflectionDepthDraws
         << ',' << TownDepthPrepass::aboardColorOnlyRequested << ',' << TownDepthPrepass::record.aboardMainColorOnlyPackets
         << ',' << (TownDepthPrepass::record.depthDraws-TownDepthPrepass::record.reflectionDepthDraws);
    const auto weather=WeatherStateAtTime(GameClockSeconds());
    file << ',' << weather.cloudCover << ',' << weather.rain << ',' << weather.fog
         << ',' << weather.wind << ',' << weather.storm << ',' << weather.lightning;
    TownAboardEnvironment::Write(file);
    ReflectionBudget::WriteCsv(file);
    TownHlod::Write(file);
    file << ',' << TownDepthPrepass::gpuMs << ',' << TownDepthPrepass::colorGpuMs << ',' << TownDepthPrepass::gpuFrame
         << ',' << TownDepthPrepass::gpuRuns << ',' << TownDepthPrepass::gpuTotalRuns << ',' << TownDepthPrepass::record.cpuMs << ',' << TownDepthPrepass::record.captureCpuMs;
    file << ',' << reflection.sourceFrame << ',' << reflection.executed << ',' << reflection.hasTiming;
    const auto& shadow=g_game.debugOceanGpuPassTimings[static_cast<size_t>(OceanGpuPass::Shadow)];
    const auto& ladder=g_game.debugOceanGpuPassTimings[static_cast<size_t>(OceanGpuPass::LadderDeform)];
    file << ',' << (shadow.hasTiming&&shadow.executed?shadow.ms:-1.f) << ',' << shadow.sourceFrame << ',' << shadow.executed << ',' << shadow.hasTiming
         << ',' << g_game.debugPassShadowCpuMs << ',' << TownHlod::shadowDraws << ',' << TownHlod::shadowTriangles
         << ',' << TownHlod::shadowRequested << ',' << TownHlod::shadowCounts.selected << ',' << TownHlod::shadowCounts.triangles << ',' << TownHlod::shadowCounts.cpuMs
         << ',' << TownHlod::shadowClipRequested << ',' << TownHlod::shadowClipCulled;
    file << ',' << ShipLadderGpu::requested << ',' << ShipLadderGpu::totalCpuMs << ',' << ShipLadderGpu::poseCpuMs << ',' << ShipLadderGpu::dispatchCpuMs
         << ',' << ShipLadderGpu::verticesUpdated << ',' << ShipLadderGpu::dispatches << ',' << (ladder.hasTiming&&ladder.executed?ladder.ms:-1.f)
         << ',' << ladder.sourceFrame << ',' << ladder.executed << ',' << ladder.hasTiming << ',' << ShipLadderGpu::validate
         << ',' << ShipLadderGpu::validatedVertices << ',' << ShipLadderGpu::validationFailures << ',' << ShipLadderGpu::maxPositionError << ',' << ShipLadderGpu::maxBasisError << ',' << ShipLadderGpu::maxWetError;
    // The pre-Present wall interval includes scene construction, D3D11 calls,
    // and diagnostics; it is not an isolated command submission measurement.
    file << ',' << updateGameCpuMs << ',' << renderWallMs << ',' << presentCallMs
         << ',' << (renderWallMs - presentCallMs) << '\n';
    if (frame%60==0) file.flush();
}

inline void WriteTownStaticVertexTransition()
{
    const WeatherState weather = WeatherStateAtTime(GameClockSeconds());
    std::ofstream out(TownPerformanceDirectory() / "static_vertex_transitions.jsonl",std::ios::app);
    out.imbue(std::locale::classic());
    out << "{\"generation\":" << TownStaticVertex::generation
        << ",\"frame\":" << TownStaticVertex::frame
        << ",\"runtime_on\":" << (TownStaticVertex::runtimeApplied ? "true" : "false")
        << ",\"effective\":" << (TownStaticVertex::enabled ? "true" : "false")
        << ",\"reason\":" << std::quoted(TownStaticVertex::reason)
        << ",\"simulation_time\":" << g_game.timeSeconds
        << ",\"game_clock\":" << g_game.gameTimeSeconds
        << ",\"weather_preset\":" << g_game.debugWeatherPreset
        << ",\"weather_time_offset\":" << g_game.debugWeatherTimeOffset
        << ",\"weather_revision\":" << g_game.weatherRevision
        << ",\"weather_field_revision\":" << g_game.weatherFieldRevision
        << ",\"cloud_cover\":" << weather.cloudCover << ",\"storm\":" << weather.storm
        << ",\"rain\":" << weather.rain << ",\"fog\":" << weather.fog
        << ",\"wind\":" << weather.wind << ",\"lightning\":" << weather.lightning
        << ",\"settling_seconds\":2,\"weather_continues\":true}\n";
}

class TownPerformanceFrame
{
public:
    TownPerformanceFrame() : enabled_(g_townPerfEnabled && g_game.flow == GameFlow::Playing)
    {
        if (enabled_)
        {
            start_ = TownPerfClock::now();
            if (!g_townPerfWindow.frames)
            {
                const bool previousEndValid = g_townPerfPreviousRenderEnd != TownPerfClock::time_point{};
                g_townPerfWindow.start = previousEndValid ? g_townPerfPreviousRenderEnd : start_;
                g_townPerfWindow.startup = !previousEndValid;
                g_townPerfWindow.simulationStart = g_game.timeSeconds;
                g_townPerfWindow.gameClockStart = g_game.gameTimeSeconds;
                g_townPerfWindow.weatherRevisionStart = g_game.weatherRevision;
                g_townPerfWindow.weatherFieldRevisionStart = g_game.weatherFieldRevision;
                g_townPerfWindow.weatherStart = WeatherStateAtTime(GameClockSeconds());
                g_townPerfWindow.hudDetailsStart = g_townGameplayTestHudDetails;
            }
            g_townPerfWindow.staticVertexSettling = g_townPerfWindow.staticVertexSettling || TownStaticVertex::Settling();
            g_townPerfWindow.gwalkStaticVertexSettling = g_townPerfWindow.gwalkStaticVertexSettling || TownGwalkStaticVertex::Settling();
            g_townPerfWindow.shadowCullSettling = g_townPerfWindow.shadowCullSettling || TownShadowXYCull::Settling();
            g_townPerfWindow.graphicsSettling = g_townPerfWindow.graphicsSettling || TownGraphicsSettings::Settling();
            g_townPerfWindow.hudLayoutChanged = g_townPerfWindow.hudLayoutChanged ||
                g_townPerfWindow.hudDetailsStart != g_townGameplayTestHudDetails;
        }
        else
        {
            g_townPerfWindow = {};
            g_townPerfPreviousRenderEnd = {};
            g_townPerf = {};
            g_townSharedSurfaceDraws = 0;
        }
    }
    ~TownPerformanceFrame()
    {
        TownCpuCycleCapture::EndFrame();
        if (!enabled_) return;
        static std::ofstream stream(TownPerformanceDirectory() / "frames_cloud_volume_v2.csv");
        static bool header = false;
        auto& sample = g_townPerfWindow;
        if (!header)
        {
            stream << "elapsed_s,frames,batching,linear_collision,town_collision_active,width,height,world_seed,game_time,island,player_x,player_y,player_z,camera_yaw,camera_pitch,"
                "render_wall_avg_ms,render_wall_peak_ms,scene_cpu_avg_ms,reflection_cpu_avg_ms,shadow_cpu_avg_ms,"
                "opaque_gpu_latest_ms,reflection_gpu_latest_ms,color_draws_per_frame,reflection_draws_per_frame,shadow_draws_per_frame,"
                "color_triangles_per_frame,reflection_triangles_per_frame,shadow_triangles_per_frame,"
                "collision_queries,collision_candidates,collision_potential,node_checks,collision_total_ms,index_builds,index_build_ms,"
                "transform_cache,transform_queries,transform_hits,material_cache,material_run,material_queries,material_hits,material_creates,material_updates,material_state_binds,scene_constant_queries,scene_constant_hits,scene_constant_updates,update_game_cpu_avg_ms,foreground,foreground_frames";
            for (const char* phase : kTownUpdatePhaseNames) stream << ",update_" << phase << "_avg_ms";
            for (const char* phase : kTownRenderCpuPhaseNames) stream << ',' << phase << "_cpu_avg_ms";
            stream << ",render_unattributed_cpu_avg_ms";
            for (const auto& phase : kTownExtraGpuPhases) stream << ',' << phase.first << "_gpu_latest_ms";
            stream << ",gpu_queries_pending,pause_menu,paused_frames,fire_gpu_latest_ms,fire_gpu_has_result,fire_visible_volumes,startup_window,opaque_order,opaque_order_groups_latest,opaque_order_clusters_latest,opaque_order_moved_latest";
            for (const char* phase : kTownRebuildPhaseNames) stream << ",rebuild_" << phase << "_avg_ms";
            stream << ",visual_ground_avg_ms,visual_ground_queries,rebuild_visual_ground_avg_ms,rebuild_visual_ground_queries,test_clock_s,test_auto_walk,test_night_gain";
            stream << ",town_early_depth,early_depth_main_draws_per_frame,early_depth_reflection_draws_per_frame,early_depth_shadow_draws_per_frame,full_frame_count,full_frame_peak_ms,frames_over_33_333_ms,frames_over_50_ms,batch_profile";
            stream << ",town_reflection_early_depth,early_depth_underwater_violations,town_shadow_quality";
            TownWaterOcclusion::WriteCsvHeader(stream);
            TownReflectionDefer::WriteCsvHeader(stream);
            TownGroundTriangleCache::WriteCsvHeader(stream);
            TownShadowPositionReuse::WriteCsvHeader(stream);
            TownLadderDeferredUpdate::WriteCsvHeader(stream);
            stream << ",town_fog_zero_skip";
            stream << ",town_light_grid_requested_4m,town_light_grid_applied_4m,town_light_grid_cell,town_light_grid_x,town_light_grid_z,town_light_grid_refs,town_light_grid_max";
            stream << ",town_light_grid_disk_requested,town_light_grid_disk_applied,town_light_grid_disk_rejected";
            TownShipLampFilter::WriteCsvHeader(stream);
            TownFogProfile::WriteCsvHeader(stream);
            stream << ",player_health_latest,player_max_health_latest,player_hunger_latest,player_hydration_latest,player_starvation_damage_timer_latest,player_dehydration_damage_timer_latest,player_damage_feedback_timer_latest,player_damage_feedback_duration_latest";
            stream << ",town_fog_zero_light_skip";
            TownFogDiagnostic::WriteCsvHeader(stream);
            TownDepthPrepass::WriteCsvHeader(stream);
            TownSoftwareOcclusion::WriteCsvHeader(stream);
            stream << ",town_light_height_grid_prepared_layers,town_shadow_loop_requested,town_shadow_texel_loop_requested";
            TownShadowAudit::WriteCsvHeader(stream);
            CloudVolume::WriteCsvHeader(stream);
            stream << ",town_shared_surface_requested,town_shared_surface_variant_draws_per_frame,town_static_opening_batch_requested";
            stream << ",town_pipeline_statistics_diagnostic_process,town_pipeline_statistics_exclude_from_fps";
            TownShadowReceiver::WriteCsvHeader(stream);
            TownStaticVertex::WriteCsvHeader(stream);
            TownGwalkStaticVertex::WriteCsvHeader(stream);
            stream << ",town_gwalk_static_vertex_settling_window";
            TownShadowXYObserver::WriteCsvHeader(stream);
            TownShadowXYCull::WriteCsvHeader(stream);
            stream << ",town_shadow_xy_cull_settling_window";
            TownSceneResolution::WriteCsvHeader(stream);
            stream << ",scene_settling_window";
            stream << ",town_static_vertex_settling_window,town_test_hud_details,simulation_time_start,game_clock_start,game_clock_latest,weather_preset_latest,weather_time_offset_latest,weather_revision_start,weather_revision_latest,weather_field_revision_start,weather_field_revision_latest,weather_field_blend_latest,fog_animation_time_latest";
            stream << ",weather_cloud_start,weather_cloud_latest,weather_storm_start,weather_storm_latest,weather_rain_start,weather_rain_latest,weather_fog_start,weather_fog_latest,weather_wind_start,weather_wind_latest,weather_lightning_start,weather_lightning_latest";
            stream << ",town_test_hud_changed_window";
            stream << ",town_formal_performance_validation_process,town_formal_performance_exclude_from_fps";
            GoldenwakeIndexBindingAudit::WriteCsvHeader(stream);
            TownWaterQuality::WriteCsvHeader(stream);
            WaterOccludedPixel::WriteCsvHeader(stream);
            stream << ",town_baked_lighting_mode,town_baked_lighting_active,town_baked_lighting_status,town_baked_chart_count,town_baked_atlas_pages,town_baked_texture_bytes";
            TownReflectionOrder::WriteCsvHeader(stream);
            stream << ",town_cloud_precision_setting,town_reflection_precision_setting,town_cloud_precision_test_override,town_reflection_precision_test_override"
                ",town_graphics_generation,town_graphics_changed_frame,town_graphics_settling_window,gpu_current_frame";
            const auto gpuHeader = [&](const char* name) {
                // Water probe already exports its own local query serial.
                stream << ',' << name << (std::strcmp(name, "water_probe") == 0
                    ? "_gpu_render_source_frame," : "_gpu_source_frame,")
                    << name << "_gpu_executed," << name << "_gpu_valid";
            };
            gpuHeader("opaque"); gpuHeader("reflection");
            for (const auto& phase : kTownExtraGpuPhases) gpuHeader(phase.first);
            stream << '\n';
            header = true;
        }
        const auto now = TownPerfClock::now();
        const double ms = std::chrono::duration<double, std::milli>(now - start_).count();
        if (g_townPerfPreviousRenderEnd != TownPerfClock::time_point{})
        {
            const double fullFrameMs = std::chrono::duration<double, std::milli>(now - g_townPerfPreviousRenderEnd).count();
            RecordTownTargetFrame(fullFrameMs, g_game.debugSysUpdateGameCpuMs,
                ms, g_game.debugPassPresentCpuMs);
            ++sample.fullFrameCount;
            sample.fullFramePeakMs = std::max(sample.fullFramePeakMs, fullFrameMs);
            sample.framesOver33Ms += fullFrameMs > 1000.0 / 30.0 ? 1 : 0;
            sample.framesOver50Ms += fullFrameMs > 50.0 ? 1 : 0;
        }
        g_townPerfPreviousRenderEnd = now;
        ++sample.frames; sample.renderMs += ms; sample.peakRenderMs = std::max(sample.peakRenderMs, ms);
        sample.sceneSettling = sample.sceneSettling || TownSceneResolution::Settling();
        sample.staticVertexSettling = sample.staticVertexSettling || TownStaticVertex::Settling();
        sample.gwalkStaticVertexSettling = sample.gwalkStaticVertexSettling || TownGwalkStaticVertex::Settling();
        sample.shadowCullSettling = sample.shadowCullSettling || TownShadowXYCull::Settling();
        sample.sceneMs += g_game.debugPassSceneCpuMs;
        sample.reflectionMs += g_game.debugPassReflectCpuMs;
        sample.shadowMs += g_game.debugPassShadowCpuMs;
        sample.updateGameMs += g_game.debugSysUpdateGameCpuMs;
        const float renderPhases[] = {g_game.debugPassRebuildCpuMs, g_game.debugPassWakeCpuMs,
            g_game.debugPassWaterCpuMs, g_game.debugPassOceanCpuMs, g_game.debugPassShorelineCpuMs,
            g_game.debugPassWaterParticlesCpuMs, g_game.debugPassPostCpuMs, g_game.debugPassPresentCpuMs};
        static_assert(std::size(renderPhases) == std::size(kTownRenderCpuPhaseNames));
        for (size_t i = 0; i < std::size(renderPhases); ++i) sample.renderPhaseMs[i] += renderPhases[i];
        const bool foreground = GetForegroundWindow() == g_renderer.hwnd;
        sample.foregroundFrames += foreground ? 1 : 0;
        sample.pausedFrames += g_game.pauseMenuOpen ? 1 : 0;
        const double elapsed = std::chrono::duration<double>(now - sample.start).count();
        if (elapsed < 1.0) return;
        const auto gpuMs = [](OceanGpuPass pass) {
            const auto& timing = g_game.debugOceanGpuPassTimings[static_cast<size_t>(pass)];
            return timing.hasResult && timing.hasTiming && timing.executed ? timing.ms : -1.0f;
        };
        const double divisor = static_cast<double>(sample.frames);
        stream << elapsed << ',' << sample.frames << ',' << g_townBatchEnabled << ',' << g_townCollisionLinear << ','
            << g_townCollisionIndexActive << ',' << g_renderer.width << ',' << g_renderer.height << ','
            << g_game.worldSeed << ',' << g_game.timeSeconds << ','
            << g_game.activeWorldIslandIndex << ',' << g_game.captainPosition.x << ','
            << g_game.captainPosition.y << ',' << g_game.captainPosition.z << ',' << g_game.camera.yaw << ',' << g_game.camera.pitch << ','
            << sample.renderMs / divisor << ',' << sample.peakRenderMs << ',' << sample.sceneMs / divisor << ','
            << sample.reflectionMs / divisor << ',' << sample.shadowMs / divisor << ','
            << gpuMs(OceanGpuPass::Opaque) << ',' << gpuMs(OceanGpuPass::Reflection);
        for (auto value : g_townPerf.draws) stream << ',' << value / divisor;
        for (auto value : g_townPerf.triangles) stream << ',' << value / divisor;
        stream << ',' << g_townPerf.queries << ',' << g_townPerf.candidates << ',' << g_townPerf.potential
            << ',' << g_townPerf.nodeChecks << ',' << g_townPerf.queryMs << ',' << g_townPerf.builds
            << ',' << g_townPerf.buildMs << ',' << g_townTransformCacheEnabled
            << ',' << g_townPerf.transformQueries << ',' << g_townPerf.transformHits
            << ',' << g_townMaterialCacheEnabled << ',' << g_townMaterialRunEnabled
            << ',' << g_townPerf.materialQueries << ',' << g_townPerf.materialHits
            << ',' << g_townPerf.materialCreates << ',' << g_townPerf.materialUpdates
            << ',' << g_townPerf.materialStateBinds << ',' << g_townPerf.sceneConstantQueries
            << ',' << g_townPerf.sceneConstantHits << ',' << g_townPerf.sceneConstantUpdates
            << ',' << sample.updateGameMs / divisor << ',' << foreground << ',' << sample.foregroundFrames;
        for (double phaseMs : g_townPerf.updatePhaseMs) stream << ',' << phaseMs / divisor;
        for (double phaseMs : sample.renderPhaseMs) stream << ',' << phaseMs / divisor;
        // Water contains Ocean/Shoreline/Particles: subtract the parent only.
        // The remaining time includes setup, glass/fire/weather and unmarked
        // work. This residual does not identify a CPU hotspot by itself.
        const double accounted = sample.sceneMs + sample.reflectionMs + sample.shadowMs +
            sample.renderPhaseMs[0] + sample.renderPhaseMs[1] + sample.renderPhaseMs[2] +
            sample.renderPhaseMs[6] + sample.renderPhaseMs[7];
        stream << ',' << (sample.renderMs - accounted) / divisor;
        // Reuse latest nonblocking query results. These include nested ocean
        // passes and are not a sum or a measurement of the whole GPU frame.
        for (const auto& phase : kTownExtraGpuPhases) stream << ',' << gpuMs(phase.second);
        stream << ',' << g_game.debugOceanGpuQueriesPending << ',' << g_game.pauseMenuOpen << ',' << sample.pausedFrames;
        // SampleTime proves a historical successful fire query, not this-frame
        // freshness. The latest reading can remain after all fires disappear.
        const bool fireHasResult = g_game.debugFireGpuSampleTime > 0.0f;
        stream << ',' << (fireHasResult ? g_game.debugFireGpuMs : -1.0f)
            << ',' << fireHasResult << ',' << g_game.debugFireVolumeCount << ',' << sample.startup << ',' << g_townOpaqueOrderEnabled
            << ',' << g_townOpaqueOrderStats.groups << ',' << g_townOpaqueOrderStats.clusters << ',' << g_townOpaqueOrderStats.movedObjects;
        for (double phaseMs : g_townPerf.rebuildPhaseMs) stream << ',' << phaseMs / divisor;
        stream << ',' << g_townPerf.visualGroundMs / divisor << ',' << g_townPerf.visualGroundQueries
            << ',' << g_townPerf.rebuildVisualGroundMs / divisor << ',' << g_townPerf.rebuildVisualGroundQueries
            << ',' << (g_townGameplayTestActive ? g_townGameplayTestClock : -1.0f)
            << ',' << (g_townGameplayTestActive && g_townGameplayTestAutoWalk)
            << ',' << TownNightIndirectGain();
        stream << ',' << g_townEarlyDepthEnabled;
        for (auto count : g_townPerf.earlyDepthDraws) stream << ',' << count / divisor;
        stream << ',' << sample.fullFrameCount << ',' << sample.fullFramePeakMs
            << ',' << sample.framesOver33Ms << ',' << sample.framesOver50Ms
            << ',' << pirate::town::GetTownBatchParameters().profile;
        stream << ',' << g_townReflectionEarlyDepthEnabled << ',' << g_townPerf.earlyDepthUnderwaterViolations << ',' << TownShadowQuality();
        TownWaterOcclusion::WriteCsv(stream);
        TownReflectionDefer::WriteCsv(stream);
        TownGroundTriangleCache::WriteCsv(stream);
        TownShadowPositionReuse::WriteCsv(stream);
        TownLadderDeferredUpdate::WriteCsv(stream);
        stream << ',' << TownFogZeroSkipEnabled();
        const auto& gridAudit = g_townWorldLighting.gridAudit;
        stream << ',' << gridAudit.requested << ',' << gridAudit.applied << ',' << gridAudit.actualCell
            << ',' << gridAudit.actualX << ',' << gridAudit.actualZ
            << ',' << gridAudit.actualReferences << ',' << gridAudit.actualMax;
        stream << ',' << gridAudit.diskRequested << ',' << gridAudit.diskApplied << ',' << gridAudit.diskRejected;
        WriteTownLightGridAudit(gridAudit);
        TownShipLampFilter::WriteCsv(stream);
        TownFogProfile::WriteCsv(stream);
        stream << ',' << g_game.playerHealth << ',' << g_game.playerMaxHealth
            << ',' << g_game.playerHunger << ',' << g_game.playerHydration
            << ',' << g_game.playerStarvationDamageTimer << ',' << g_game.playerDehydrationDamageTimer
            << ',' << g_game.playerDamageFeedbackTimer << ',' << g_game.playerDamageFeedbackDuration;
        stream << ',' << TownFogZeroLightSkipEnabled();
        TownFogDiagnostic::WriteCsv(stream);
        TownDepthPrepass::WriteCsv(stream);
        TownSoftwareOcclusion::WriteCsv(stream);
        stream << ',' << g_townWorldLighting.data.shadowQuality.z << ',' << TownShadowLoop::requested
            << ',' << TownShadowTexelLoop::requested;
        TownShadowAudit::WriteCsv(stream);
        CloudVolume::WriteCsv(stream);
        stream << ',' << g_townSharedSurfaceEnabled << ',' << g_townSharedSurfaceDraws / divisor;
        stream << ',' << g_townStaticOpeningBatchEnabled;
        stream << ',' << TownPipelineStatistics::requested << ',' << TownPipelineStatistics::requested;
        TownShadowReceiver::WriteCsv(stream);
        TownStaticVertex::WriteCsv(stream);
        TownGwalkStaticVertex::WriteCsv(stream);
        stream << ',' << sample.gwalkStaticVertexSettling;
        TownShadowXYObserver::WriteCsv(stream);
        TownShadowXYCull::WriteCsv(stream);
        stream << ',' << sample.shadowCullSettling;
        TownSceneResolution::WriteCsv(stream);
        stream << ',' << sample.sceneSettling;
        stream << ',' << sample.staticVertexSettling << ',' << g_townGameplayTestHudDetails
            << ',' << sample.simulationStart << ',' << sample.gameClockStart << ',' << g_game.gameTimeSeconds
            << ',' << g_game.debugWeatherPreset << ',' << g_game.debugWeatherTimeOffset
            << ',' << sample.weatherRevisionStart << ',' << g_game.weatherRevision
            << ',' << sample.weatherFieldRevisionStart << ',' << g_game.weatherFieldRevision
            << ',' << g_game.weatherFieldInterpolationAlpha << ',' << g_renderFogNoiseParams.z;
        const WeatherState weather = WeatherStateAtTime(GameClockSeconds());
        stream << ',' << sample.weatherStart.cloudCover << ',' << weather.cloudCover
            << ',' << sample.weatherStart.storm << ',' << weather.storm
            << ',' << sample.weatherStart.rain << ',' << weather.rain
            << ',' << sample.weatherStart.fog << ',' << weather.fog
            << ',' << sample.weatherStart.wind << ',' << weather.wind
            << ',' << sample.weatherStart.lightning << ',' << weather.lightning;
        stream << ',' << sample.hudLayoutChanged;
        stream << ',' << g_townFormalPerformanceValidation << ',' << g_townFormalPerformanceValidation;
        GoldenwakeIndexBindingAudit::WriteCsv(stream);
        TownWaterQuality::WriteCsv(stream);
        WaterOccludedPixel::WriteCsv(stream);
        stream << ',' << TownBakedLighting::mode << ',' << TownBakedLighting::active << ',' << TownBakedLighting::status
            << ',' << TownBakedLighting::chartCount << ',' << TownBakedLighting::atlasPages << ',' << TownBakedLighting::textureBytes;
        TownReflectionOrder::WriteCsv(stream);
        stream << ',' << g_game.townCloudPrecision << ',' << g_game.townReflectionPrecision
            << ',' << CloudVolume::TestOverrideActive() << ',' << TownGraphicsSettings::ReflectionTestOverride()
            << ',' << TownGraphicsSettings::generation << ',' << TownGraphicsSettings::changedFrame
            << ',' << sample.graphicsSettling << ',' << TownGraphicsSettings::frame;
        const auto gpuState = [&](OceanGpuPass pass) {
            const auto& timing = g_game.debugOceanGpuPassTimings[static_cast<size_t>(pass)];
            stream << ',' << timing.sourceFrame << ',' << timing.executed
                << ',' << (timing.hasResult && timing.hasTiming && timing.executed);
        };
        gpuState(OceanGpuPass::Opaque); gpuState(OceanGpuPass::Reflection);
        for (const auto& phase : kTownExtraGpuPhases) gpuState(phase.second);
        stream << '\n';
        stream.flush();
        sample = {};
        g_townPerf = {};
        g_townSharedSurfaceDraws = 0;
    }
private:
    bool enabled_;
    TownPerfClock::time_point start_{};
};
