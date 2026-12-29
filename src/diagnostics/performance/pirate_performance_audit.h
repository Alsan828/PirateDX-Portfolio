// Included inside PiratePerformanceSuite after the legacy suite implementation.
// Dedicated, foreground-only audit routes. Ordinary launches and old suite
// request/route semantics remain untouched. No game outcome is manufactured.
#pragma once
namespace Audit
{
using namespace Detail;
inline bool initialized=false,formAccepted=false,waterEntered=false,waterExited=false;
inline size_t peakSkyWaterParticles=0,skyObservedFrames=0;
inline float minSkyY=0,maxSkyY=0,maxImmersion=0;
inline bool defaultFoam=false,defaultCloudSun=false,defaultMrt=false;
inline bool actualWakeAppendMasks=true,actualContactPairIndex=true,actualSkyWaterDirections=true,actualFftScopeReuse=true;
inline bool actualWaterQueryReuse=true,actualTownAabb=false,actualTownSharedRead=true,actualTownHlodRead=true,actualTownSourceEvidence=false;
inline bool originalCrestCandidate=false,actualCrestCandidate=false;
inline bool actualPacketStorageReuse=false;
inline int originalReflectionSteps=0,actualReflectionSteps=0;
inline int originalWaterLook=0,actualWaterLook=0;
inline WaterStyleTuning::Settings actualWaterStyle{};
inline WaterGeometryDetail::Settings actualWaterGeometry{};
// 2026-11-19 near-water audit variants. Each row sets only runtime switches
// that already exist (or NearWaterOpt flags). Unknown nw_ ids are rejected.

namespace NearWaterVisual {
inline bool requested=false,captured=false,pending=false,lowCamera=false;
inline int phase=-1;inline unsigned frames=0;
inline constexpr int kStates=7;
inline const char* names[kStates]={"original","defaults_px1","px2","wakecov","ship","candidate_set","original_again"};
inline const char* rowIds[kStates]={nullptr,"nw_defaults_v1","nw_px2_v1","nw_wakecov_v1","nw_shiprange_v1","nw_lossy_all_v1",nullptr};
inline std::vector<std::string> written;
inline std::string error;
}
namespace NearWaterAudit {
struct Row{const char* id;bool lossy;void(*apply)();};
inline void Ref(){}
inline void NoPixel(){WaterGeometryDetail::settings.pixelNormals=false;}
inline void NoGeometry(){WaterGeometryDetail::settings.geometry=false;}
inline void Flat(){WaterGeometryDetail::settings.pixelNormals=false;WaterGeometryDetail::settings.geometry=false;}
inline void Cap3(){WaterGeometryDetail::settings.cap=3;}
inline void Radius24(){WaterGeometryDetail::settings.range=0;}
inline void Bands(){WaterGeometryDetail::settings.opticalBandReuse=true;}


inline void Original(){WaterGeometryDetail::settings.opticalBandReuse=false;NearWaterOpt::screenEdgePx=0.0f;NearWaterOpt::exactVertexGuards=false;NearWaterOpt::wakeCoverageOnly=false;NearWaterOpt::compactShipEdge=false;g_game.debugWaterEmptyWakePageCullingEnabled=false;}
inline void Defaults(){g_game.debugWaterEmptyWakePageCullingEnabled=true;}
inline void Px(float px){NearWaterOpt::screenEdgePx=px;g_game.debugWaterEmptyWakePageCullingEnabled=true;}
inline void Px0(){Px(0.0f);}
inline void Px1(){Px(1.0f);}
inline void Px2(){Px(2.0f);}
inline void Px3(){Px(3.0f);}
inline void Px4(){Px(4.0f);}

inline void WakeCov(){Defaults();NearWaterOpt::wakeCoverageOnly=true;}
inline void ShipRange(){Defaults();NearWaterOpt::compactShipEdge=true;}
inline void WakeCovPx2(){Px(2.0f);NearWaterOpt::wakeCoverageOnly=true;}
inline void LossyAll(){Px(2.0f);NearWaterOpt::wakeCoverageOnly=true;NearWaterOpt::compactShipEdge=true;}

inline const Row* alternateRow=nullptr;
inline unsigned abFrames=0;
inline const Row* FindById(const char* id);
inline void AbPx1(){alternateRow=FindById("nw_px1_v1");}
inline void VisualRequest();
inline const Row* abBaseRow=nullptr;
inline void Guards(){Defaults();NearWaterOpt::exactVertexGuards=true;}
inline void AbGuards();
inline void AbFinal();

inline void AbNewDefaults(){alternateRow=FindById("nw_defaults_v1");}
inline void AbPx2(){alternateRow=FindById("nw_px2_v1");}
inline void AbPx3(){alternateRow=FindById("nw_px3_v1");}
inline void AbDefaults(){alternateRow=FindById("nw_px0_v1");}
inline void AbWakeCov(){alternateRow=FindById("nw_wakecov_v1");}
inline void AbShip(){alternateRow=FindById("nw_shiprange_v1");}
inline void AbLossy(){alternateRow=FindById("nw_lossy_all_v1");}
inline void AbBandsOnly(){alternateRow=FindById("nw_bands_only_v1");}
inline void AbEmptyOnly(){alternateRow=FindById("nw_empty_only_v1");}
inline void BandsOnly(){Original();WaterGeometryDetail::settings.opticalBandReuse=true;}
inline void EmptyOnly(){Original();g_game.debugWaterEmptyWakePageCullingEnabled=true;}
inline const Row rows[]={
    {"nw_reference_v1",false,Ref},
    {"nw_diag_no_pixel_normals_v1",true,NoPixel},
    {"nw_diag_no_near_geometry_v1",true,NoGeometry},
    {"nw_diag_flat_v1",true,Flat},
    {"nw_diag_near_cap3_v1",true,Cap3},
    {"nw_diag_near_radius24_v1",true,Radius24},
    {"nw_bands_v1",false,Bands},

    {"nw_wakecov_v1",true,WakeCov},{"nw_shiprange_v1",true,ShipRange},{"nw_wakecov_px2_v1",true,WakeCovPx2},{"nw_lossy_all_v1",true,LossyAll},

    {"nw_bands_only_v1",false,BandsOnly},{"nw_empty_only_v1",false,EmptyOnly},
    {"nw_ab_defaults_v1",false,AbDefaults},{"nw_guards_v1",false,Guards},{"nw_ab_guards_v1",false,AbGuards},{"nw_ab_final_v1",false,AbFinal},{"nw_visual_v1",true,VisualRequest},{"nw_visual_low_v1",true,VisualRequest},{"nw_ab_newdefaults_v1",false,AbNewDefaults},{"nw_ab_px1_v1",true,AbPx1},{"nw_ab_px2_v1",true,AbPx2},{"nw_ab_px3_v1",true,AbPx3},
    {"nw_ab_wakecov_v1",true,AbWakeCov},{"nw_ab_ship_v1",true,AbShip},{"nw_ab_lossy_v1",true,AbLossy},
    {"nw_ab_bands_v1",false,AbBandsOnly},{"nw_ab_empty_v1",false,AbEmptyOnly},
    {"nw_original_v1",false,Original},{"nw_defaults_v1",false,Defaults},
    {"nw_px0_v1",false,Px0},{"nw_px1_v1",true,Px1},{"nw_px2_v1",true,Px2},{"nw_px3_v1",true,Px3},{"nw_px4_v1",true,Px4},

};
inline const Row* Find(const std::string& id){for(const auto& r:rows)if(id==r.id)return &r;return nullptr;}
inline const Row* FindById(const char* id){for(const auto& r:rows)if(std::string(id)==r.id)return &r;return nullptr;}
inline void VisualRequest(){}
inline void AbGuards(){alternateRow=FindById("nw_guards_v1");abBaseRow=FindById("nw_defaults_v1");}
inline void AbFinal(){alternateRow=FindById("nw_defaults_v1");}
inline void ApplyAbState(int s)
{
    WaterGeometryDetail::settings=WaterGeometryDetail::Settings{};NearWaterOpt::Reset();
    g_game.debugWaterEmptyWakePageCullingEnabled=true;
    if(s==0){if(abBaseRow)abBaseRow->apply();else Original();}else alternateRow->apply();
}

inline bool Is(const std::string& id){return id.rfind("nw_",0)==0;}
inline bool Lossy(const std::string& id){const Row* r=Find(id);return r&&r->lossy;}
inline bool Preserved(const std::string& id){const Row* r=Find(id);return r&&!r->lossy;}
}

inline bool actualEmptyPageCull=false;
inline uint64_t waterOnlyFrames=0,waterOnlyAirFrames=0;
inline bool boardingOrderAccepted=false,boardingBridgeOpen=false,boardingGrappleObserved=false;
inline unsigned boardingPeakAlliedAboard=0,boardingPeakEnemyAboard=0,boardingPeakCrossing=0,boardingPeakGrapple=0;
inline unsigned boardingObservedFrames=0,boardingPhaseMask=0;
inline unsigned presentationSubmissions=0,presentationMismatches=0;
inline std::array<float,4> firstPresentation{},lastPresentation{};
inline void ObservePresentationViewport(float x,float y,float width,float height)
{
    if(!request.audit||(!TowerViews::Showing() && PerformanceLog::phase!=PerformanceLog::Phase::Recording))return;
    const std::array<float,4> actual{x,y,width,height};
    const auto expected=PirateRender::ResolveOriginalPresentationViewportCpu(
        g_renderer.width,g_renderer.height,SceneRenderWidth(),SceneRenderHeight());
    if(!presentationSubmissions)firstPresentation=actual;
    lastPresentation=actual;++presentationSubmissions;
    if(x!=expected.x||y!=expected.y||width!=expected.width||height!=expected.height)
        ++presentationMismatches;
}
inline bool Boarding(){return request.route=="audit_boarding_v1";}
inline bool WarshipFleet(){return request.route=="audit_warship_fleet_v1";}
inline bool WarshipBattle(){return request.route=="audit_warship_battle_v1"||WarshipFleet();}
inline bool Salvo(){return request.route=="audit_naval_salvo36_v1";}
inline bool SkyCloud(){return request.route=="audit_sky_cloud_v1";}

inline int TownCoverageCheckpoint()
{
    if(request.route=="audit_town_west_v1")return 3;
    if(request.route=="audit_town_seaward_v1")return 0;
    if(request.route=="audit_town_sunset_v1"||request.route=="audit_town_heat_v1")return 2;
    if(request.route=="audit_town_walk_v1")return 1;
    return -1;
}
inline bool TownWalking(){return request.route=="audit_town_walk_v1";}
inline const char* TownCoverageName(int index)
{
    switch(index){case 0:return "SOUTH_PIER";case 1:return "MAIN_STREET";
        case 2:return "CHURCH_APPROACH";case 3:return "WEST_LANE";default:return "";}
}
inline bool townCoveragePlaced=false;
inline DirectX::XMFLOAT3 townCoverageStart{};
inline void InitializeTownCoverage()
{
    const int index=TownCoverageCheckpoint();if(index<0)return;
    if(size_t(index)>=g_goldenwakeWorld.checkpoints.size()||
        g_goldenwakeWorld.checkpoints[size_t(index)].name!=TownCoverageName(index))
        throw std::runtime_error("Audit authored town checkpoint identity mismatch");
    // Use the existing inspection transaction, including water/support/capsule
    // checks. Only the requested cursor and camera are selected before warmup.
    g_game.camera.yaw=index==3?DirectX::XM_PIDIV2:index==1?0.f:DirectX::XM_PI;
    g_game.camera.pitch=-.04f;
    g_townGameplayTestCheckpointCursor=index-1;
    StepTownGameplayTestCheckpoint(false);
    if(g_townGameplayTestCheckpoint!=index||g_townGameplayTestCheckpointResult!="placed")
        throw std::runtime_error("Audit town checkpoint rejected: "+g_townGameplayTestCheckpointResult);
    g_townGameplayTestClock=((request.route=="audit_town_sunset_v1"||request.route=="audit_town_heat_v1")?18.f:12.f)*3600.f;
    g_game.gameTimeSeconds=g_townGameplayTestClock;
    townCoveragePlaced=true;townCoverageStart=g_game.captainPosition;
    EventAt("authored_town_checkpoint_placed",true);
}

inline bool SupportedRoute(const std::string& scenario,const std::string& route)
{
    return (scenario=="sailing"&&(route=="audit_sailing_v1"||route=="audit_sailing_static_v1"||route=="audit_sailing_sky_v1"))||
        (scenario=="sky_ravager"&&(route=="audit_sky_flight_v1"||route=="audit_sky_water_v1"||route=="audit_sky_cloud_v1"))||
        (scenario=="naval"&&(route=="audit_naval_v1"||route=="audit_warship_battle_v1"||route=="audit_warship_fleet_v1"||route=="audit_boarding_v1"||route=="audit_naval_salvo36_v1"))||
        (scenario=="colossus"&&(route=="audit_colossus_v1"||route=="audit_colossus_water_v1"))||
        (scenario=="town"&&(route=="audit_town_static_v1"||route=="audit_town_heat_v1"||route=="audit_town_west_v1"||
            route=="audit_town_seaward_v1"||route=="audit_town_sunset_v1"||route=="audit_town_walk_v1"));
}
inline int WeatherPreset(const std::string& value)
{
    if(value=="natural")return 0;
    if(value=="clear")return 1;
    if(value=="sunset")return 2;
    if(value=="night")return 3;
    if(value=="storm")return 6;
    if(value=="cloudy")return 8;
    if(value=="overcast")return 9;
    if(value=="light_rain")return 10;
    if(value=="heavy_rain")return 11;
    if(value=="rainstorm")return 12;
    throw std::runtime_error("Unsupported audit weather condition");
}
inline bool ConditionsMatch()
{
    const auto& waterStyle=WaterStyleTuning::ForLook(actualWaterLook);
    return SceneRenderWidth()==request.sceneWidth&&SceneRenderHeight()==request.sceneHeight&&
        g_game.debugWaterEmptyWakePageCullingEnabled==actualEmptyPageCull&&
        WaterGeometryDetail::Same(WaterGeometryDetail::settings,actualWaterGeometry)&&
        g_game.debugOceanQuality==0&&RenderSampling::settings.cloudViewPercent==RenderSampling::kDefaultCloudViewPercent&&
        RenderSampling::settings.cloudLightPercent==RenderSampling::kDefaultCloudLightPercent&&
        !PirateGraphics::workbench.dx11VerticalSync&&PirateGraphics::dx11PresentSyncInterval==0&&
        g_game.debugTimeScale==1&&!PirateGraphics::workbench.freezeDaylight&&
        !g_game.debugCloudDiagnosticFrozen&&g_game.worldSeed==request.seed&&
        !g_game.debugWeatherManual&&g_game.debugWeatherPreset==request.weatherPreset&&
        PirateGraphics::foamZeroWorkEnabled==defaultFoam&&
        PirateGraphics::cloudSunZeroWorkEnabled==defaultCloudSun&&
        ShipWakeRender::mrtSplitEnabled==defaultMrt&&
        ShipWakeRender::mrtAppendMasksEnabled==actualWakeAppendMasks&&
        PirateColossusTest::Contacts::pairIndexEnabled==actualContactPairIndex&&
        PirateSkyRavager::Effects::waterDirectionsEnabled==actualSkyWaterDirections&&
        FftOceanScopedReuse::enabled==actualFftScopeReuse&&
        OceanQuery::ConvergedGerstner::enabled==actualWaterQueryReuse&&
        TownShadowAabb::enabled==actualTownAabb&&
        TownDepthPrepass::packetStorageReuseRequested==actualPacketStorageReuse&&
        TownModelReadReuse::enabled==actualTownSharedRead&&
        TownHlodReadReuse::enabled==actualTownHlodRead&&
        TownSourceEvidenceReuse::enabled==actualTownSourceEvidence&&
        PirateVisualEquivalentCandidates::omitOverwrittenCrestNoise==actualCrestCandidate&&
        RenderSampling::settings.oceanReflectionSteps==actualReflectionSteps&&
        g_game.debugWaterRenderLook==actualWaterLook&&
        waterStyle.reduceLongWaveNormals==actualWaterStyle.reduceLongWaveNormals&&
        waterStyle.longWaveNormalStrength==actualWaterStyle.longWaveNormalStrength&&
        waterStyle.reduceMidWaveNormals==actualWaterStyle.reduceMidWaveNormals&&
        waterStyle.midWaveNormalStrength==actualWaterStyle.midWaveNormalStrength;
}
// Read the existing completed frame observations only, including partial runs.
// This adds no camera override, position write or raw eligibility exception.
struct SkyCameraObservation
{
    size_t observed=0,above600=0,windowFrames=0,windowAbove600=0;
    float minimum=0,maximum=0;
    size_t cloudWindowFrames=0;float minimumCloudMargin=0,maximumCloudUpper=0;
    bool timelineComplete=true,windowCovered=false;
};
inline SkyCameraObservation SkyCameraStats()
{
    SkyCameraObservation value;
    if(!SkyCloud()||!startedLogger||!PerformanceLog::capture)return value;
    int64_t cursor=0;
    constexpr int64_t begin=30000000000LL,end=75000000000LL;
    for(const auto& frame:PerformanceLog::capture->frames){
        const bool observed=frame.cpuReady&&frame.cameraReady&&
            frame.presentObserved&&frame.presentResult==S_OK&&std::isfinite(frame.eye.y);
        if(observed){
            if(!value.observed)value.minimum=value.maximum=frame.eye.y;
            else{value.minimum=std::min(value.minimum,frame.eye.y);value.maximum=std::max(value.maximum,frame.eye.y);}
            ++value.observed;if(frame.eye.y>600.f)++value.above600;
        }
        if(!frame.cpuReady||!std::isfinite(frame.interval)||frame.interval<=0){
            value.timelineComplete=false;continue;
        }
        // Same complete-frame interval axis as summarize_baseline.py.
        const int64_t next=cursor+static_cast<int64_t>(std::llround(frame.interval*1000000.0));
        if(next>begin&&cursor<end){
            ++value.windowFrames;
            if(observed&&PerformanceLog::Eligible(frame)&&frame.eye.y>600.f)++value.windowAbove600;
            const auto found=std::lower_bound(auditCloudSupport.begin(),auditCloudSupport.end(),frame.source,
                [](const AuditCloudSupport& a,uint64_t source){return a.source<source;});
            if(observed&&found!=auditCloudSupport.end()&&found->source==frame.source&&
               found->eyeY==frame.eye.y&&std::isfinite(found->upper)){
                const float margin=frame.eye.y-found->upper;
                if(!value.cloudWindowFrames){value.minimumCloudMargin=margin;value.maximumCloudUpper=found->upper;}
                else {value.minimumCloudMargin=std::min(value.minimumCloudMargin,margin);
                      value.maximumCloudUpper=std::max(value.maximumCloudUpper,found->upper);}
                ++value.cloudWindowFrames;
            }
        }
        cursor=next;
    }
    value.windowCovered=value.timelineComplete&&cursor>=end;
    return value;
}
inline void WriteSkyCamera(std::ostream& out)
{
    if(!SkyCloud())return;
    const auto value=SkyCameraStats();
    out<<",\"sky_high_altitude_v1\":{\"coverage_claim\":\"high_altitude_flight_only\","
       <<"\"cloud_density_validated\":false,\"camera_observed_frames\":"<<value.observed
       <<",\"camera_eye_y_min\":";
    if(value.observed)out<<value.minimum;else out<<"null";
    out<<",\"camera_eye_y_max\":";
    if(value.observed)out<<value.maximum;else out<<"null";
    out<<",\"camera_above_600_frames\":"<<value.above600
       <<",\"analysis_start_seconds\":30,\"analysis_seconds\":45"
       <<",\"analysis_axis\":\"complete_frame_interval_overlap_same_as_summary\""
       <<",\"analysis_camera_frames\":"<<value.windowFrames
       <<",\"analysis_eligible_above_600_frames\":"<<value.windowAbove600
       <<",\"analysis_interval_covered\":"<<(value.windowCovered?"true":"false")
       <<",\"cloud_support_observed_frames\":"<<value.cloudWindowFrames
       <<",\"cloud_support_upper_max\":"<<value.maximumCloudUpper
       <<",\"camera_above_cloud_support_min_margin\":"<<value.minimumCloudMargin
       <<",\"cloud_support_validated\":"<<((value.windowCovered&&value.windowFrames>0&&
            value.cloudWindowFrames==value.windowFrames&&value.minimumCloudMargin>0)?"true":"false")
       <<",\"cloud_support_scope\":\"uploaded_volumetric_cloud_layer_with_all_supported_growth_and_spread\""
       <<",\"normal_form_switch_accepted\":"<<(formAccepted?"true":"false")<<"}";
}
inline std::pair<size_t,float> SkyLookCameraStats()
{
    size_t count=0;float minimum=1.0f;
    if(request.route!="audit_sailing_sky_v1"||!PerformanceLog::capture)return {count,minimum};
    for(const auto& frame:PerformanceLog::capture->frames){
        if(!frame.cpuReady||!frame.cameraReady||!frame.presentObserved||frame.presentResult!=S_OK)continue;
        if(!std::isfinite(frame.forward.y))return {0,-1.0f};
        ++count;minimum=std::min(minimum,frame.forward.y);
    }
    return {count,minimum};
}
inline void Write(std::ostream& out)
{
    out<<"{\"measurement_kind\":"<<Quote(TowerCloudVisualAuditRequested()?"cloud_image_readback":"foreground_full_rate_diagnostic")<<",\"default_visual_settings_preserved\":"
       <<((!Salvo()&&(request.variant=="town_packet_storage_original_v1"||request.variant=="town_packet_storage_reuse_v1"||request.variant=="water_empty_pages_v1"||request.variant=="water_reference_v1"||request.variant=="water_optical_bands_v1"||request.variant=="current_defaults_v1"||request.variant=="cannon_pcm_legacy_v1"||request.variant=="cannon_pcm_reuse_v1"||request.variant=="cannon_pcm_check_v1"||request.variant=="cannon_audio_reliable_v1"||request.variant=="cannon_audio_legacy_v1"||request.variant=="cannon_audio_check_v1"||request.variant=="cannon_water_reuse_v1"||request.variant=="cannon_water_original_v1"||request.variant=="cannon_water_check_v1"||request.variant=="weather_grid_reuse_v1"||request.variant=="weather_grid_original_v1"||request.variant=="weather_grid_check_v1"||request.variant=="wake_mrt_append_masks_v1"||request.variant=="wake_mrt_scan_masks_v1"||request.variant=="contact_pair_index_v1"||request.variant=="contact_pair_scan_v1"||request.variant=="sky_water_directions_v1"||request.variant=="sky_water_direct_v1"||request.variant=="fft_scope_reuse_v1"||request.variant=="fft_scope_original_v1"||request.variant=="water_query_reuse_v1"||request.variant=="water_query_original_v1"||request.variant=="town_aabb_v1"||request.variant=="town_aabb_original_v1"||request.variant=="town_load_observe_v1"||request.variant=="town_load_shared_v1"||request.variant=="town_load_original_v1"||request.variant=="town_hlod_shared_v1"||request.variant=="town_hlod_original_v1"||request.variant=="town_source_shared_v1"||request.variant=="town_source_original_v1"||request.variant=="cloud_path_observe_v1"||request.variant=="cloud_metadata_observe_v1"||request.variant=="cloud_camera_density_v1"||request.variant=="cloud_dry_zero_check_v1"||NearWaterAudit::Preserved(request.variant)))?"true":"false")
       <<",\"near_water_screen_edge_px\":"<<NearWaterOpt::screenEdgePx<<",\"near_water_wake_coverage\":"<<(NearWaterOpt::wakeCoverageOnly?1:0)<<",\"near_water_compact_ship\":"<<(NearWaterOpt::compactShipEdge?1:0)
       <<",\"near_water_variant\":\""<<(NearWaterAudit::Is(request.variant)?request.variant:std::string())<<"\""
       <<",\"lossy_diagnostic\":"<<((Salvo()||NearWaterAudit::Lossy(request.variant)||request.variant=="water_camera_budget_v1"||request.variant=="water_combined_v1"||request.variant=="ssr4_diagnostic_v1"||request.variant=="cel_style_v1"||request.variant=="woodcut_style_v1")?"true":"false")
       <<",\"water_empty_page_culling\":"<<(actualEmptyPageCull?"true":"false")
       <<",\"water_sky_look_camera_frames\":"<<SkyLookCameraStats().first
       <<",\"water_sky_look_min_forward_y\":"<<SkyLookCameraStats().second
       <<",\"water_only_observed_frames\":"<<waterOnlyFrames
       <<",\"water_only_air_frames\":"<<waterOnlyAirFrames
       <<",\"water_optical_band_reuse\":"<<(actualWaterGeometry.opticalBandReuse?"true":"false")
       <<",\"water_full_camera_budget\":"<<(actualWaterGeometry.cameraBudget?"true":"false")
       <<",\"water_render_look\":"<<actualWaterLook<<",\"original_water_render_look\":"<<originalWaterLook
       <<",\"reduce_long_wave_normals\":"<<(actualWaterStyle.reduceLongWaveNormals?"true":"false")
       <<",\"long_wave_normal_strength\":"<<actualWaterStyle.longWaveNormalStrength
       <<",\"reduce_mid_wave_normals\":"<<(actualWaterStyle.reduceMidWaveNormals?"true":"false")
       <<",\"mid_wave_normal_strength\":"<<actualWaterStyle.midWaveNormalStrength
       <<",\"town_authored_clock_held\":"<<(request.scenario=="town"?"true":"false")
       <<",\"town_coverage_v1\":{\"requested_checkpoint\":"<<TownCoverageCheckpoint()
       <<",\"name\":"<<Quote(TownCoverageName(TownCoverageCheckpoint()))<<",\"placed\":"<<(townCoveragePlaced?"true":"false")
       <<",\"actual_checkpoint\":"<<g_townGameplayTestCheckpoint<<",\"result\":"<<Quote(g_townGameplayTestCheckpointResult)
       <<",\"held_clock_seconds\":"<<g_townGameplayTestClock<<",\"walking\":"<<(TownWalking()?"true":"false")
       <<",\"placed_feet\":["<<townCoverageStart.x<<','<<townCoverageStart.y<<','<<townCoverageStart.z<<"]}"
       <<",\"candidate_omit_crest_noise\":"<<(actualCrestCandidate?"true":"false")
       <<",\"original_candidate_omit_crest_noise\":"<<(originalCrestCandidate?"true":"false")
       <<",\"ocean_reflection_steps_override\":"<<actualReflectionSteps
       <<",\"original_ocean_reflection_steps_override\":"<<originalReflectionSteps
       <<",\"requested_scene_width\":"<<request.sceneWidth<<",\"requested_scene_height\":"<<request.sceneHeight
       <<",\"output_width\":"<<g_renderer.width<<",\"output_height\":"<<g_renderer.height
       <<",\"presentation_viewport_v1\":{\"policy\":\"allocated_scene_aspect\",\"recorded_submissions\":"<<presentationSubmissions
       <<",\"mismatches\":"<<presentationMismatches<<",\"first\":["<<firstPresentation[0]<<','<<firstPresentation[1]<<','<<firstPresentation[2]<<','<<firstPresentation[3]
       <<"],\"last\":["<<lastPresentation[0]<<','<<lastPresentation[1]<<','<<lastPresentation[2]<<','<<lastPresentation[3]<<"]}"
       <<",\"cloud_view_step_percent\":"<<RenderSampling::settings.cloudViewPercent
       <<",\"cloud_light_step_percent\":"<<RenderSampling::settings.cloudLightPercent
       <<",\"default_foam_zero_work\":"<<(defaultFoam?"true":"false")
       <<",\"default_cloud_sun_zero_work\":"<<(defaultCloudSun?"true":"false")
       <<",\"default_wake_grouping\":"<<(defaultMrt?"true":"false")
       <<",\"contact_pair_index_enabled\":"<<(PirateColossusTest::Contacts::pairIndexEnabled?"true":"false")
       <<",\"water_query_reuse_enabled\":"<<(OceanQuery::ConvergedGerstner::enabled?"true":"false")
       <<",\"water_query_calls\":"<<OceanQuery::ConvergedGerstner::calls
       <<",\"water_query_hits\":"<<OceanQuery::ConvergedGerstner::hits
       <<",\"water_query_fallbacks\":"<<OceanQuery::ConvergedGerstner::fallbacks
       <<",\"water_query_checks\":"<<OceanQuery::ConvergedGerstner::checks
       <<",\"water_query_failures\":"<<OceanQuery::ConvergedGerstner::failures
       <<",\"fft_scope_enabled\":"<<(FftOceanScopedReuse::enabled?"true":"false")
       <<",\"fft_scope_calls\":"<<FftOceanScopedReuse::scopes
       <<",\"fft_scope_payload_hits\":"<<FftOceanScopedReuse::hits
       <<",\"fft_scope_computes\":"<<FftOceanScopedReuse::computes
       <<",\"fft_scope_checks\":"<<FftOceanScopedReuse::checks
       <<",\"fft_scope_failures\":"<<FftOceanScopedReuse::failures
       <<",\"fft_bubble_replay_cases\":"<<PirateSkyRavager::BubbleTrail::replayCases
       <<",\"fft_bubble_replay_failures\":"<<PirateSkyRavager::BubbleTrail::replayFailures
       <<",\"fft_bubble_replay_queries\":"<<PirateSkyRavager::BubbleTrail::replayQueries
       <<",\"sky_water_directions_enabled\":"<<(PirateSkyRavager::Effects::waterDirectionsEnabled?"true":"false")
       <<",\"sky_water_validation_frames\":"<<PirateSkyRavager::Effects::waterDirectionValidationFrames
       <<",\"sky_water_checks\":"<<PirateSkyRavager::Effects::waterDirectionChecks
       <<",\"sky_water_failures\":"<<PirateSkyRavager::Effects::waterDirectionFailures
       <<",\"sky_water_sample_checks\":"<<PirateSkyRavager::Effects::waterSampleChecks
       <<",\"sky_water_sample_failures\":"<<PirateSkyRavager::Effects::waterSampleFailures
       <<",\"sky_water_mesh_checks\":"<<PirateSkyRavager::Effects::waterMeshChecks
       <<",\"sky_water_mesh_failures\":"<<PirateSkyRavager::Effects::waterMeshFailures
       <<",\"contact_pair_validation_cases\":"<<PirateColossusTest::Contacts::pairValidationCases
       <<",\"contact_pair_validation_failures\":"<<PirateColossusTest::Contacts::pairValidationFailures
       <<",\"wake_mrt_append_masks_enabled\":"<<(ShipWakeRender::mrtAppendMasksEnabled?"true":"false")
       <<",\"form_switch_accepted\":"<<(formAccepted?"true":"false")
       <<",\"sky_observed_frames\":"<<skyObservedFrames
       <<",\"sky_minimum_y\":"<<minSkyY<<",\"sky_maximum_y\":"<<maxSkyY
       <<",\"sky_maximum_immersion_blend\":"<<maxImmersion
       <<",\"sky_water_entered\":"<<(waterEntered?"true":"false")
       <<",\"sky_water_exited\":"<<(waterExited?"true":"false")
       <<",\"sky_peak_water_particles\":"<<peakSkyWaterParticles;
    WriteSkyCamera(out);
    out<<",\"cannon_audio_device_v1\":";NavalAudioObservation::Write(out,g_game.masterVolume);
    out<<",\"cannon_pcm_v1\":";ExplosionPcmAudio::Write(out);
    out<<",\"cannon_water_directions_v1\":{\"enabled\":"<<(PirateCannonWater::enabled?"true":"false")
       <<",\"scope\":\"actual_swept_cannon_queries_after_initialize_including_warmup\",\"scopes\":"<<PirateCannonWater::scopes
       <<",\"direction_requests\":"<<PirateCannonWater::directionRequests<<",\"direction_hits\":"<<PirateCannonWater::directionHits
       <<",\"direction_checks\":"<<PirateCannonWater::directionChecks<<",\"direction_failures\":"<<PirateCannonWater::directionFailures
       <<",\"height_requests\":"<<PirateCannonWater::heightRequests<<",\"fft_requests\":"<<PirateCannonWater::fftRequests
       <<",\"height_checks\":"<<PirateCannonWater::sampleChecks<<",\"height_failures\":"<<PirateCannonWater::sampleFailures<<"}";

    out<<",\"weather_grid_uniform_v1\":{\"enabled\":"<<(WeatherFieldUniformReuse::enabled?"true":"false")
       <<",\"grids\":"<<WeatherFieldUniformReuse::grids<<",\"uniform_grids\":"<<WeatherFieldUniformReuse::uniformGrids
       <<",\"checks\":"<<WeatherFieldUniformReuse::checks<<",\"failures\":"<<WeatherFieldUniformReuse::failures<<"}";

    out<<",\"boarding_order_accepted\":"<<(boardingOrderAccepted?"true":"false")
       <<",\"boarding_authored_preset\":"<<(Boarding()?4:-1)
       <<",\"boarding_bridge_open_observed\":"<<(boardingBridgeOpen?"true":"false")
       <<",\"boarding_grapple_observed\":"<<(boardingGrappleObserved?"true":"false")
       <<",\"boarding_phase_mask\":"<<boardingPhaseMask<<",\"boarding_observed_frames\":"<<boardingObservedFrames
       <<",\"boarding_peak_alive_allies_on_enemy_deck\":"<<boardingPeakAlliedAboard
       <<",\"boarding_peak_alive_enemies_on_own_deck\":"<<boardingPeakEnemyAboard
       <<",\"boarding_peak_gangway_crossers\":"<<boardingPeakCrossing
       <<",\"boarding_peak_active_grapplers\":"<<boardingPeakGrapple
       <<",\"boarding_count_scope\":\"recorded_frames_peak_simultaneous_alive_physical_deck_attachments_not_cumulative_unique_actors\""
       <<",\"camera_policy\":\"normal_gameplay_camera_no_pose_override\""
       <<",\"graphics_parameter_receipt\":\"complete_pre_draw_conditions_in_frames_summary\""
       <<",\"sky_water_fft_traces\":";
    SkyWaterFftObservation::Write(out);
    out<<",\"town_load_v1\":";TownLoadObservation::Write(out);
    out<<",\"cloud_path_probe_v1\":";CloudPathProbe::Write(out);
    out<<",\"cloud_metadata_v1\":";CloudPathProbe::Metadata::Write(out);
    out<<",\"cloud_camera_v1\":";CloudPathProbe::Camera::Write(out);
    out<<",\"cloud_dry_v1\":";CloudPathProbe::Dry::Write(out);
    if(Salvo()){
        out<<",\"naval_salvo_v1\":";
        NavalSalvoProbe::Write(out,request.output,PerformanceLog::ExeSha256);
        out<<",\"salvo_ripple_budget_enabled\":"<<(ShipWake::cannonRippleBudgetEnabled?"true":"false")
           <<",\"salvo_master_volume\":"<<g_game.masterVolume;
    }
    TownShadowAabb::Write(out);
    const auto& storage=TownDepthPrepass::packetStorage;
    out<<",\"town_packet_storage_v1\":{\"enabled\":"<<(TownDepthPrepass::packetStorageReuseRequested?"true":"false")
       <<",\"reserve_requested\":"<<(TownDepthPrepass::packetReserveRequested?"true":"false")
       <<",\"borrows\":"<<storage.borrows<<",\"capacity_reuses\":"<<storage.nonemptyCapacityBorrows
       <<",\"returns\":"<<storage.returns<<",\"oversized_returns\":"<<storage.oversizedReturns
       <<",\"peak_retained_capacity\":"<<storage.peakRetainedCapacity<<",\"retained_capacity\":"<<storage.RetainedCapacity()
       <<",\"retained_size\":"<<storage.RetainedSize()<<",\"packet_bytes\":"<<sizeof(TownDepthPrepass::Packet)<<'}';
    out<<",\"town_model_shared_read_enabled\":"<<(TownModelReadReuse::enabled?"true":"false")
       <<",\"town_hlod_shared_read_enabled\":"<<(TownHlodReadReuse::enabled?"true":"false")
       <<",\"town_frozen_source_enabled\":"<<(TownSourceEvidenceReuse::enabled?"true":"false")
       <<",\"town_load_measurement_scope\":\"entry_ready_and_complete_synchronous_building_transactions\"";
    out<<",\"normal_saves_allowed\":false,\"game_certified\":false}";
}
inline void StartScenario()
{
    if(request.variant=="cannon_audio_legacy_v1"){
        ExplosionPcmAudio::enabled=false;
        NavalAudioObservation::reliableDevice=false;
        for(int i=0;i<static_cast<int>(g_audio.explosionSfxChannels.size());++i)CloseExplosionSfxChannel(i);
    }
    if(request.variant=="cannon_audio_reliable_v1"||request.variant=="cannon_audio_check_v1"){
        ExplosionPcmAudio::enabled=false;NavalAudioObservation::reliableDevice=true;WarmExplosionSfxAudio();
    }
    NavalAudioObservation::validate=request.variant=="cannon_audio_check_v1";
    if(request.variant=="cannon_pcm_legacy_v1"||request.variant=="cannon_pcm_reuse_v1"||request.variant=="cannon_pcm_check_v1"){
        for(int i=0;i<12;++i)CloseExplosionSfxChannel(i);
        ExplosionPcmAudio::enabled=request.variant!="cannon_pcm_legacy_v1";
        NavalAudioObservation::reliableDevice=true;WarmExplosionSfxAudio();
    }
    ExplosionPcmAudio::validate=request.variant=="cannon_pcm_check_v1";

    if(request.variant=="town_load_shared_v1")TownModelReadReuse::enabled=true;
    if(request.variant=="town_load_original_v1")TownModelReadReuse::enabled=false;
    if(request.variant=="town_hlod_shared_v1")TownHlodReadReuse::enabled=true;
    if(request.variant=="town_hlod_original_v1")TownHlodReadReuse::enabled=false;
    if(request.variant=="town_source_shared_v1")TownSourceEvidenceReuse::enabled=true;
    if(request.variant=="town_source_original_v1")TownSourceEvidenceReuse::enabled=false;
    if(request.variant=="town_packet_storage_original_v1")TownDepthPrepass::packetStorageReuseRequested=false;
    if(request.variant=="town_packet_storage_reuse_v1")TownDepthPrepass::packetStorageReuseRequested=true;
    actualPacketStorageReuse=TownDepthPrepass::packetStorageReuseRequested;
    actualTownSourceEvidence=TownSourceEvidenceReuse::enabled;
    actualTownHlodRead=TownHlodReadReuse::enabled;
    actualTownSharedRead=TownModelReadReuse::enabled;
    if(request.variant=="town_load_observe_v1"||request.variant=="town_load_shared_v1"||request.variant=="town_load_original_v1"||request.variant=="town_hlod_shared_v1"||request.variant=="town_hlod_original_v1"||request.variant=="town_source_shared_v1"||request.variant=="town_source_original_v1")TownLoadObservation::Start();
    stage=Stage::Waiting;
    if(request.scenario=="sailing"){
        // Existing authored NewGame seed hook, set only in this isolated process.
        const auto seed=std::to_wstring(request.seed);
        if(!SetEnvironmentVariableW(L"PIRATEDX_FORMAL_MAP_SEED",seed.c_str()))
            throw std::runtime_error("Cannot configure isolated audit NewGame seed");
        BeginDeferredLaunch(DeferredLaunchKind::NewGame);
    }else if(request.scenario=="naval"){
        SelectNavalTestPreset(Boarding()?4:0);g_navalTestConfig.seed=static_cast<int>(request.seed);
        if(!Boarding()){g_navalTestConfig.spawn=1;g_navalTestConfig.diagnostics=0;}
        g_navalTestConfig.invulnerable=0;g_navalTestConfig.infiniteSupplies=0;
        if(Salvo()){
            g_navalTestConfig.playerShipKind=1;
            g_navalTestConfig.cannonPairs=18;
            g_navalTestConfig.enemyCount=1;
            g_navalTestConfig.distance=160;
            g_navalTestConfig.enemyCannons=0;
            g_navalTestConfig.enemyGuards=0;
            g_navalTestConfig.enemyWindMage=0;
        }
        if(WarshipBattle()){
            g_navalTestConfig.playerShipKind=1;g_navalTestConfig.enemyShipKind=1;
            g_navalTestConfig.cannonPairs=18;g_navalTestConfig.enemyCannons=18;
            g_navalTestConfig.crewCount=10;g_navalTestConfig.enemyGuards=6;
            g_navalTestConfig.enemyCount=WarshipFleet()?kMaxShipBattleEnemyShips:1;g_navalTestConfig.enemyTier=2;
            g_navalTestConfig.ammunition=120;g_navalTestConfig.materials=60;
            g_navalTestConfig.distance=40;
        }
        BeginDeferredLaunch(DeferredLaunchKind::NavalTest);
    }else if(request.scenario=="town"){
        BeginDeferredLaunch(DeferredLaunchKind::TownTest);
    }else{
        PirateColossusTest::WorldSeed=request.seed;
        BeginDeferredLaunch(DeferredLaunchKind::ColossusTest);
    }
}
inline void Initialize()
{
    TowerViews::enabled=TowerCloudVisualAuditRequested();
    if(request.variant=="water_empty_pages_v1"||request.variant=="water_reference_v1"||request.variant=="water_optical_bands_v1"||
       request.variant=="water_camera_budget_v1"||request.variant=="water_combined_v1"){
        WaterGeometryDetail::settings.opticalBandReuse=request.variant=="water_optical_bands_v1"||request.variant=="water_combined_v1";
        WaterGeometryDetail::settings.cameraBudget=request.variant=="water_camera_budget_v1"||request.variant=="water_combined_v1";
    }
    if(request.variant=="water_empty_pages_v1"||request.variant=="water_reference_v1"||request.variant=="water_empty_pages_v1")
        g_game.debugWaterEmptyWakePageCullingEnabled=request.variant=="water_empty_pages_v1";
    if(NearWaterAudit::Is(request.variant)){
        const NearWaterAudit::Row* row=NearWaterAudit::Find(request.variant);
        if(!row)throw std::runtime_error("Unknown near-water audit variant");
        WaterGeometryDetail::settings=WaterGeometryDetail::Settings{};NearWaterOpt::Reset();
        g_game.debugWaterEmptyWakePageCullingEnabled=true;NearWaterAudit::alternateRow=nullptr;NearWaterAudit::abBaseRow=nullptr;NearWaterAudit::abFrames=0;
        NearWaterOpt::abState=-1;row->apply();
        if(NearWaterAudit::alternateRow){NearWaterAudit::ApplyAbState(0);NearWaterOpt::abState=0;}
        if(request.variant=="nw_visual_v1"){NearWaterVisual::requested=true;NearWaterAudit::Defaults();}
        if(request.variant=="nw_visual_low_v1"){NearWaterVisual::requested=true;NearWaterVisual::lowCamera=true;NearWaterAudit::Defaults();}
    }
    actualEmptyPageCull=g_game.debugWaterEmptyWakePageCullingEnabled;
    auditCloudSupport.reserve(36000);
    actualWaterGeometry=WaterGeometryDetail::settings;
    NavalAudioObservation::Reset();ExplosionPcmAudio::Reset();
    if(request.variant=="cannon_water_original_v1")PirateCannonWater::enabled=false;
    if(request.variant=="cannon_water_reuse_v1"||request.variant=="cannon_water_check_v1")PirateCannonWater::enabled=true;
    PirateCannonWater::validationEnabled=request.variant=="cannon_water_check_v1";PirateCannonWater::observe=true;
    PirateCannonWater::scopes=PirateCannonWater::directionRequests=PirateCannonWater::directionHits=PirateCannonWater::directionChecks=PirateCannonWater::directionFailures=0;
    PirateCannonWater::sampleChecks=PirateCannonWater::sampleFailures=PirateCannonWater::fftRequests=PirateCannonWater::heightRequests=0;

    if(request.variant=="weather_grid_original_v1")WeatherFieldUniformReuse::enabled=false;
    if(request.variant=="weather_grid_reuse_v1"||request.variant=="weather_grid_check_v1")WeatherFieldUniformReuse::enabled=true;
    WeatherFieldUniformReuse::validate=request.variant=="weather_grid_check_v1";
    WeatherFieldUniformReuse::grids=WeatherFieldUniformReuse::uniformGrids=WeatherFieldUniformReuse::checks=WeatherFieldUniformReuse::failures=0;

    // Size change occurs once before warmup through the existing scene-resource
    // allocator. Shadow/reflection/wake quality stays at its authored settings.
    if(SceneRenderWidth()!=request.sceneWidth||SceneRenderHeight()!=request.sceneHeight){
        auto next=TownSceneResolution::Create(request.sceneWidth,request.sceneHeight);
        TownSceneResolution::UnbindSceneResources();next.SwapRenderer();
        TownSceneResolution::Publish(request.sceneWidth,request.sceneHeight);
    }
    PirateGraphics::workbench.dx11VerticalSync=false;PirateGraphics::dx11PresentSyncInterval=0;
    // Preserve current visual defaults. A non-High/50/50 build fails instead of
    // silently relabelling modified settings as the expected baseline.
    defaultFoam=PirateGraphics::foamZeroWorkEnabled;
    defaultCloudSun=PirateGraphics::cloudSunZeroWorkEnabled;
    defaultMrt=ShipWakeRender::mrtSplitEnabled;
    originalCrestCandidate=PirateVisualEquivalentCandidates::omitOverwrittenCrestNoise;
    originalReflectionSteps=RenderSampling::settings.oceanReflectionSteps;
    originalWaterLook=g_game.debugWaterRenderLook;
    if(request.variant=="sea_crest_zero_work_v1")PirateVisualEquivalentCandidates::omitOverwrittenCrestNoise=true;
    if(request.variant=="wake_mrt_append_masks_v1")ShipWakeRender::mrtAppendMasksEnabled=true;
    if(request.variant=="wake_mrt_scan_masks_v1")ShipWakeRender::mrtAppendMasksEnabled=false;
    actualWakeAppendMasks=ShipWakeRender::mrtAppendMasksEnabled;
    if(request.variant=="contact_pair_index_v1")PirateColossusTest::Contacts::pairIndexEnabled=true;
    if(request.variant=="contact_pair_scan_v1")PirateColossusTest::Contacts::pairIndexEnabled=false;
    actualContactPairIndex=PirateColossusTest::Contacts::pairIndexEnabled;
    if(request.variant=="sky_water_directions_v1")PirateSkyRavager::Effects::waterDirectionsEnabled=true;
    if(request.variant=="sky_water_direct_v1")PirateSkyRavager::Effects::waterDirectionsEnabled=false;
    actualSkyWaterDirections=PirateSkyRavager::Effects::waterDirectionsEnabled;
    if(request.variant=="fft_scope_reuse_v1")FftOceanScopedReuse::enabled=true;
    if(request.variant=="fft_scope_original_v1")FftOceanScopedReuse::enabled=false;
    FftOceanScopedReuse::validate=request.variant=="fft_scope_check_v1";
    actualFftScopeReuse=FftOceanScopedReuse::enabled;
    if(request.variant=="water_query_reuse_v1"||request.variant=="water_query_check_v1")OceanQuery::ConvergedGerstner::enabled=true;
    if(request.variant=="water_query_original_v1")OceanQuery::ConvergedGerstner::enabled=false;
    OceanQuery::ConvergedGerstner::validate=request.variant=="water_query_check_v1";
    OceanQuery::ConvergedGerstner::observe=true;OceanQuery::ConvergedGerstner::Reset();
    actualWaterQueryReuse=OceanQuery::ConvergedGerstner::enabled;
    TownShadowAabb::enabled=request.variant=="town_aabb_v1"||request.variant=="town_aabb_check_v1";
    TownShadowAabb::validate=request.variant=="town_aabb_check_v1";
    actualTownAabb=TownShadowAabb::enabled;
    PirateSkyRavager::Effects::waterDirectionsValidate=request.variant=="sky_water_check_v1";
    PirateColossusTest::Contacts::pairValidationEnabled=request.variant=="contact_pair_check_v1";
    if(request.variant=="ssr4_diagnostic_v1")RenderSampling::settings.oceanReflectionSteps=4;
    if(request.variant=="cel_style_v1")SetDebugWaterRenderLook(static_cast<int>(WaterRenderLook::Cel));
    if(request.variant=="woodcut_style_v1")SetDebugWaterRenderLook(static_cast<int>(WaterRenderLook::Woodcut));
    actualCrestCandidate=PirateVisualEquivalentCandidates::omitOverwrittenCrestNoise;
    actualReflectionSteps=RenderSampling::settings.oceanReflectionSteps;
    actualWaterLook=g_game.debugWaterRenderLook;
    actualWaterStyle=WaterStyleTuning::ForLook(actualWaterLook);
    InitializeNaturalConditions();
    if(request.weatherPreset)SetDebugWeatherPreset(request.weatherPreset);
    if(request.scenario=="sailing"||request.scenario=="naval"){
        EnterShipSteering();
        if(request.route=="audit_sailing_sky_v1"){g_game.shipTopDownCamera=false;g_game.camera.pitch=1.10f;}
        if(g_game.mode!=PlayerMode::ShipSteering)throw std::runtime_error("Audit real helm entry rejected");
        if(request.scenario=="naval"){
            if(WarshipBattle()){
                if(!OwnShipIsWarship()||MountedCannonCountForSide(BroadsideSide::Port)!=18||
                    MountedCannonCountForSide(BroadsideSide::Starboard)!=18||g_game.enemyShipCount!=(WarshipFleet()?kMaxShipBattleEnemyShips:1)||
                    g_game.enemyShips[0].hullKind!=ShipHullKind::Warship)
                    throw std::runtime_error("Warship battle actual hull/mount identity mismatch");
                for(int i=0;i<g_game.enemyShipCount;++i)if(g_game.enemyShips[i].hullKind!=ShipHullKind::Warship||g_game.enemyShips[i].cannons!=18)throw std::runtime_error("Warship fleet actual enemy hull/guns mismatch");
                EventAt(WarshipFleet()?"actual_three_warships_18_mounts_per_side":"actual_two_warships_18_mounts_per_side",true);
            }
            if(Salvo()){
                if(!OwnShipIsWarship() || MountedCannonCountForSide(BroadsideSide::Port)!=18 ||
                    MountedCannonCountForSide(BroadsideSide::Starboard)!=18)
                    throw std::runtime_error("Salvo requires 18 real Warship mounts per side");
                ShipWake::cannonRippleBudgetEnabled=true;
                if(!IssueNavalOrder(2,-1))throw std::runtime_error("Salvo keep-distance order rejected");
                g_game.fireDoctrine=FireDoctrine::HoldFire;
            }else if(Boarding()){
                boardingOrderAccepted=IssueNavalOrder(1,0);EventAt("normal_board_ship_order",boardingOrderAccepted);
                if(!boardingOrderAccepted)throw std::runtime_error("Audit boarding order rejected");
            }else{
                const bool distance=IssueNavalOrder(2,-1),fire=IssueNavalOrder(4,0);
                EventAt("naval_keep_distance_order",distance);EventAt("naval_focus_fire_order",fire);
                if(!distance||!fire)throw std::runtime_error("Audit naval orders rejected");
            }
        }
    }else if(request.scenario!="town"){
        const auto form=request.scenario=="sky_ravager"?PirateColossusFormWheel::Form::SkyRavager:PirateColossusFormWheel::Form::Leviathan;
        formAccepted=SwitchColossusForm(form);EventAt("form_wheel_switch_transaction",formAccepted);
        if(!formAccepted)throw std::runtime_error("Audit normal form-wheel transaction rejected");
        if(request.scenario=="sky_ravager")minSkyY=maxSkyY=PirateSkyRavager::Model::root.y;
    }
    if(request.scenario=="town")InitializeTownCoverage();
    TownLoadObservation::MarkReady();
    initialized=true;stage=Stage::Transforming;
}
inline void BeginCapture()
{
    if(!ConditionsMatch())throw std::runtime_error("Audit actual settings differ before capture");
    if(g_game.debugWeatherPresetTransitionAlpha!=1.0f||g_game.debugWeatherPresetWeights[request.weatherPreset]!=1.0f)
        throw std::runtime_error("Audit weather transition did not settle before capture");
    std::snprintf(PerformanceLog::captureLabel,sizeof(PerformanceLog::captureLabel),"audit_%s_%s",request.scenario.c_str(),request.condition.c_str());
    PerformanceLog::Start(request.measurement);
    if(PerformanceLog::phase!=PerformanceLog::Phase::Warmup||!PerformanceLog::capture)
        throw std::runtime_error("Audit recorder did not enter warmup");
    startedLogger=true;PerformanceLog::capture->root=request.output;PerformanceLog::capture->requestedSeconds=request.measurement;
    stage=Stage::Capturing;
}
inline void RunSalvo()
{
    if(!NavalSalvoProbe::enabled)NavalSalvoProbe::Start();
    NavalSalvoProbe::current={};
    if(!routeStarted){
        initialAmmo=minimumAmmo=Ammo();
        worldTimeStart=g_game.timeSeconds;gameClockStart=GameClockSeconds();
        routeStarted=true;
    }
    if(!ShipWake::cannonRippleBudgetEnabled)throw std::runtime_error("Salvo ripple budget changed");
    if(!actionMask && RouteSeconds()>=8.0){
        actionMask=1;
        const auto world=ShipVisualWorldMatrix(g_game.shipPosition,g_game.shipYaw);
        // Aim through the existing legal arc at a shared approximate flight
        // duration. The real waves and original contact code decide each hit.
        constexpr float aimSeconds=.78f;
        constexpr float muzzleSpeed=38.0f;
        for(auto& station:g_game.shipStations){
            if(station.kind!=ShipStationKind::Cannon || !station.cannonLoaded ||
                station.cannonCooldownRemaining>0 || g_game.ship.roundShot<=0)continue;
            Projectile shot{};
            shot.fromPlayer=true;shot.shipBattleShot=true;shot.cannonManualAim=true;
            shot.cannonStationId=station.stableId;
            shot.cannonSide=CannonMatchesBroadside(station,BroadsideSide::Port)?-1.0f:1.0f;
            shot.cannonYaw=shot.cannonSide*DirectX::XM_PIDIV2;
            const auto muzzle=NavalTransformPoint(NavalWarshipCannonMuzzle(NavalPlayerCannonGun(station),shot.cannonSide),world);
            const auto ahead=Add3D(muzzle,Scale3D(NavalCannonBoreDirection(shot.cannonYaw,0,world),muzzleSpeed*aimSeconds));
            const float targetWater=PlayerWaterSurfaceY(ahead);
            float low=NavalCannonMinimumPitch(ShipHullKind::Warship);
            float high=NavalCannonMaximumPitch(ShipHullKind::Warship);
            for(int i=0;i<9;++i){
                const float pitch=(low+high)*.5f;
                const float y=muzzle.y+NavalCannonBoreDirection(shot.cannonYaw,pitch,world).y*muzzleSpeed*aimSeconds-
                    .5f*kNavalCannonGravity*aimSeconds*aimSeconds;
                if(y>targetWater)low=pitch;else high=pitch;
            }
            shot.cannonPitch=(low+high)*.5f;
            shot.cannonAmmo=CannonAmmoKind::Round;
            const auto side=shot.cannonSide<0?BroadsideSide::Port:BroadsideSide::Starboard;
            shot.damage=22+ActiveCannonCrewCount(side)*4+
                static_cast<int>(CannonCrewEfficiency(side)*1.5f)+g_game.playerStats.cunning;
            if(!BeginNavalCannonShot(shot,true))continue;
            g_game.projectiles.push_back(std::move(shot));
            --g_game.ship.roundShot;
            station.cannonCooldownRemaining=3.0f;station.cannonLoaded=false;
            ++NavalSalvoProbe::launches;++NavalSalvoProbe::current.launched;
        }
        minimumAmmo=Ammo();
        EventAt("warship_36_open_water_ignition",NavalSalvoProbe::launches==36);
    }
    worldTimeEnd=g_game.timeSeconds;gameClockEnd=GameClockSeconds();
}
inline void Route()
{
    if(PerformanceLog::phase!=PerformanceLog::Phase::Recording){if(Salvo())NavalSalvoProbe::enabled=false;return;}
    if(Salvo()){RunSalvo();return;}
    if(WarshipBattle()){
        RunRoute();throttle=.15f;rudder=0;keys['W']=true;keys['D']=false;keys['A']=false;return;
    }
    if(request.route=="audit_colossus_water_v1"){
        ++waterOnlyFrames;if(PirateColossusTest::Control::InAir())++waterOnlyAirFrames;
    }
    if((request.scenario=="naval"&&!Boarding())||request.scenario=="colossus"){RunRoute();return;}
    const bool sky=request.scenario=="sky_ravager";
    const auto position=sky?PirateSkyRavager::Model::root:request.scenario=="town"?g_game.captainPosition:g_game.shipPosition;
    if(!routeStarted){
        positionStart=position;worldTimeStart=g_game.timeSeconds;gameClockStart=GameClockSeconds();
        routeStarted=true;EventAt("audit_measurement_begin",true);
    }
    const double t=RouteSeconds();
    if(Boarding()){
        // Observe physical attachments only; never complete a transfer, spawn
        // an actor or manipulate a bridge/AI state to meet a measurement gate.
        keys.fill(false);throttle=rudder=0;++boardingObservedFrames;
        boardingPhaseMask|=1u<<static_cast<unsigned>(g_navalConnection.phase);
        if(NavalGangwayOpen()&&!boardingBridgeOpen){boardingBridgeOpen=true;EventAt("real_gangway_open_observed",true);}
        unsigned allies=0,enemies=0,crossing=0,grappling=0;
        for(const auto& unit:g_game.footUnits){
            if(!unit.alive||unit.health<=0)continue;
            crossing+=unit.navalGangwayCrossing?1u:0u;
            grappling+=unit.shipBattleBoarderGrappleActive?1u:0u;
            if(unit.navalGangwayCrossing||unit.followGrappleActive||!NavalActorAttached(unit))continue;
            allies+=(unit.team==UnitTeam::Ally&&unit.navalHomeShip==0&&unit.navalFrameShip>0)?1u:0u;
            enemies+=(unit.team==UnitTeam::Enemy&&unit.navalFrameShip==0)?1u:0u;
        }
        if(grappling&&!boardingGrappleObserved){boardingGrappleObserved=true;EventAt("real_grapple_crossing_observed",true);}
        if(allies&&!boardingPeakAlliedAboard)EventAt("real_ally_on_enemy_deck",true);
        if(enemies&&!boardingPeakEnemyAboard)EventAt("real_enemy_on_own_deck",true);
        boardingPeakAlliedAboard=std::max(boardingPeakAlliedAboard,allies);
        boardingPeakEnemyAboard=std::max(boardingPeakEnemyAboard,enemies);
        boardingPeakCrossing=std::max(boardingPeakCrossing,crossing);
        boardingPeakGrapple=std::max(boardingPeakGrapple,grappling);
    }else if(TownWalking()){
        // Actual ordinary movement; collision may block it and must remain.
        keys.fill(false);throttle=rudder=0;
        const double cycle=std::fmod(t,30.0);
        keys['W']=cycle<8;keys['S']=cycle>=15&&cycle<23;
    }else if(!sky){
        throttle=(request.route=="audit_sailing_static_v1"||request.scenario=="town")?0.f:1.f;rudder=0;
        keys['W']=throttle>0;
    }else{
        // Normal controller inputs; position, velocity, damage and water effects
        // are always produced by the game's existing simulation.
        auto& held=PirateSkyRavager::Control::held;held.fill(false);
        if(SkyCloud()){
            // Real Space/C input with the ordinary unbraked cruise controller.
            // Cloud density and achieved height remain observations, never targets.
            held[4]=t<22;held[5]=t>=82&&t<104;
        }else{
            held[0]=true;held[1]=true;
            const double cycle=std::fmod(t,30.0);
            if(request.route=="audit_sky_water_v1"){
                held[5]=cycle>=4&&cycle<12;held[4]=cycle>=14&&cycle<23;
            }else{
                held[4]=cycle<5;held[5]=cycle>=16&&cycle<20;
                held[6]=cycle>=7&&cycle<9;held[1]=!held[6];
            }
        }
        ++skyObservedFrames;
        minSkyY=std::min(minSkyY,position.y);maxSkyY=std::max(maxSkyY,position.y);
        const float immersion=PirateSkyRavager::Control::immersionBlend;
        maxImmersion=std::max(maxImmersion,immersion);
        if(immersion>.2f&&!waterEntered){waterEntered=true;EventAt("sky_water_entry_observed",true);}
        if(waterEntered&&immersion<.02f&&!waterExited){waterExited=true;EventAt("sky_water_exit_observed",true);}
        peakSkyWaterParticles=std::max(peakSkyWaterParticles,PirateSkyRavager::Water::particles.size());
    }
    const float dx=position.x-positionStart.x,dy=position.y-positionStart.y,dz=position.z-positionStart.z;
    maximumMovement=std::max(maximumMovement,std::sqrt(dx*dx+dy*dy+dz*dz));
    maximumHorizontalMovement=std::max(maximumHorizontalMovement,std::sqrt(dx*dx+dz*dz));
    worldTimeEnd=g_game.timeSeconds;gameClockEnd=GameClockSeconds();
}

inline void NearWaterVisualApply(int s)
{
    WaterGeometryDetail::settings=WaterGeometryDetail::Settings{};NearWaterOpt::Reset();
    g_game.debugWaterEmptyWakePageCullingEnabled=true;
    if(!NearWaterVisual::rowIds[s])NearWaterAudit::Original();
    else NearWaterAudit::FindById(NearWaterVisual::rowIds[s])->apply();
    actualWaterGeometry=WaterGeometryDetail::settings;actualEmptyPageCull=g_game.debugWaterEmptyWakePageCullingEnabled;
}
inline void NearWaterVisualStep()
{
    using namespace NearWaterVisual;
    if(!requested||stage!=Stage::Capturing)return;
    if(phase<0){if(RouteSeconds()<15.0)return;phase=0;frames=0;NearWaterOpt::visualFreeze=true;
        if(lowCamera){g_game.shipTopDownCamera=false;g_game.camera.pitch=-0.05f;g_game.camera.yaw+=0.9f;}
        NearWaterVisualApply(0);return;}
    if(phase>=kStates)return;
    if(captured){captured=false;pending=false;++phase;frames=0;
        if(phase>=kStates){NearWaterOpt::visualFreeze=false;NearWaterVisualApply(0);NearWaterAudit::Defaults();
            actualWaterGeometry=WaterGeometryDetail::settings;actualEmptyPageCull=g_game.debugWaterEmptyWakePageCullingEnabled;return;}
        NearWaterVisualApply(phase);return;}
    if(++frames>=20)pending=true;
}
inline void WriteAuditVisualBmp(const std::string& name, UINT stride=1)
{
        Microsoft::WRL::ComPtr<ID3D11Texture2D> backBuffer,staging;
        if(FAILED(g_renderer.swapChain->GetBuffer(0,IID_PPV_ARGS(&backBuffer))))throw std::runtime_error("backbuffer");
        D3D11_TEXTURE2D_DESC desc{};backBuffer->GetDesc(&desc);
        const bool rgba=desc.Format==DXGI_FORMAT_R8G8B8A8_UNORM,bgra=desc.Format==DXGI_FORMAT_B8G8R8A8_UNORM;
        if((!rgba&&!bgra)||desc.SampleDesc.Count!=1||!desc.Width||!desc.Height||desc.Width>8192||desc.Height>8192)
            throw std::runtime_error("Unsupported audit backbuffer format or dimensions");
        desc.Usage=D3D11_USAGE_STAGING;desc.BindFlags=0;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;desc.MiscFlags=0;
        if(FAILED(g_renderer.device->CreateTexture2D(&desc,nullptr,&staging)))throw std::runtime_error("staging");
        g_renderer.context->CopyResource(staging.Get(),backBuffer.Get());
        const UINT w=(desc.Width+stride-1)/stride,h=(desc.Height+stride-1)/stride;const DWORD pixelBytes=w*h*4u,totalBytes=54u+pixelBytes;
        std::vector<unsigned char> bytes(totalBytes,0);
        BITMAPFILEHEADER file{};file.bfType=0x4d42;file.bfSize=totalBytes;file.bfOffBits=54;
        BITMAPINFOHEADER info{};info.biSize=40;info.biWidth=LONG(w);info.biHeight=-LONG(h);info.biPlanes=1;info.biBitCount=32;info.biCompression=BI_RGB;info.biSizeImage=pixelBytes;
        std::memcpy(bytes.data(),&file,sizeof(file));std::memcpy(bytes.data()+14,&info,sizeof(info));
        D3D11_MAPPED_SUBRESOURCE mapped{};if(FAILED(g_renderer.context->Map(staging.Get(),0,D3D11_MAP_READ,0,&mapped)))throw std::runtime_error("map");
        const auto* pixels=static_cast<const unsigned char*>(mapped.pData);
        for(UINT y=0;y<h;++y){
            const auto* row=pixels+size_t(y)*stride*mapped.RowPitch;
            auto* dst=bytes.data()+54+size_t(y)*w*4;
            for(UINT x=0;x<w;++x){
                const auto* src=row+4*x*stride;
                if(stride==1){
                    dst[0]=src[rgba?2:0];dst[1]=src[1];dst[2]=src[rgba?0:2];
                }else{
                    const UINT nx=std::min(stride,desc.Width-x*stride),ny=std::min(stride,desc.Height-y*stride);
                    unsigned b=0,g=0,r=0;
                    for(UINT dy=0;dy<ny;++dy){
                        const auto* sample=src+size_t(dy)*mapped.RowPitch;
                        for(UINT dx=0;dx<nx;++dx,sample+=4){b+=sample[rgba?2:0];g+=sample[1];r+=sample[rgba?0:2];}
                    }
                    const unsigned n=nx*ny;
                    dst[0]=static_cast<unsigned char>((b+n/2)/n);
                    dst[1]=static_cast<unsigned char>((g+n/2)/n);
                    dst[2]=static_cast<unsigned char>((r+n/2)/n);
                }
                dst[3]=255;dst+=4;
            }
        }
        g_renderer.context->Unmap(staging.Get(),0);
        std::ofstream out(request.output/name,std::ios::binary);out.write(reinterpret_cast<const char*>(bytes.data()),totalBytes);
        if(!out)throw std::runtime_error("write");
}
inline void NearWaterVisualBeforePresent()
{
    if(TowerViews::Showing()){
        if(!TowerViews::uploaded || TowerViews::copied)return;
        TowerViews::TimeSettledFrame();
        if(++TowerViews::settled<TowerViews::SettleFrames())return;
        const auto name=TowerViews::Filename();
        TowerViews::ReadSeaDepth();
        WriteAuditVisualBmp(name,TowerViews::Orbit()?3:1);
        PerformanceLog::readbackPresentation={true,false,false,E_PENDING};
        TowerViews::copied=true;
        return;
    }
    using namespace NearWaterVisual;
    if(!requested||!pending||captured)return;
    try{
        const std::string name=std::string(lowCamera?"nw_visual_low_":"nw_visual_")+std::to_string(phase)+"_"+names[phase]+".bmp";
        WriteAuditVisualBmp(name);
        written.push_back(name);
    }catch(const std::exception& e){error=e.what();}
    captured=true;
}
inline void BeforeSimulation()
{
    try{
        PollCancel();if(exitRequested)return;
        if(stage!=Stage::Draining&&Seconds(began)>request.timeout){Stop("Audit loading/route deadline exceeded");return;}
        if(stage==Stage::Prepared||stage==Stage::Draining)return;
        if(stage==Stage::Waiting){
            if(g_deferredLaunchPlan.kind!=DeferredLaunchKind::None||g_startupLoading.active||g_game.flow!=GameFlow::Playing)return;
            if(IsIconic(g_renderer.hwnd)||(!TowerCloudVisualAuditRequested() && GetForegroundWindow()!=g_renderer.hwnd))throw std::runtime_error("Audit game is minimized or missing its required foreground");
            Initialize();return;
        }
        NearWaterVisualStep();
        if(NearWaterAudit::alternateRow){
            const int next=int((NearWaterAudit::abFrames++/24u)&1u);
            if(next!=NearWaterOpt::abState){NearWaterAudit::ApplyAbState(next);NearWaterOpt::abState=next;
                actualWaterGeometry=WaterGeometryDetail::settings;actualEmptyPageCull=g_game.debugWaterEmptyWakePageCullingEnabled;}
        }
        if(!ConditionsMatch())throw std::runtime_error("Audit settings/world identity changed");
        if(IsIconic(g_renderer.hwnd)||(!TowerViews::enabled && GetForegroundWindow()!=g_renderer.hwnd))throw std::runtime_error("Audit window minimized or lost required foreground presentation");
        if(g_game.flow!=GameFlow::Playing||g_game.pauseMenuOpen||g_game.playerHealth<=0) {
            // P13.1: record the actual terminal state before the runner exits.
            // This observes the failure; it never prolongs a battle or health.
            std::ostringstream reason;
            reason<<"Audit left live gameplay: playing="<<(g_game.flow==GameFlow::Playing)
                <<" flow="<<static_cast<int>(g_game.flow)<<" pause="<<g_game.pauseMenuOpen
                <<" health="<<g_game.playerHealth<<" hull="<<g_game.ship.hull
                <<" naval_active="<<g_navalTestActive<<" naval_finished="<<g_navalTestFinished
                <<" mode="<<static_cast<int>(g_game.mode);
            throw std::runtime_error(reason.str());
        }
        if(request.scenario=="sky_ravager"&&!PirateSkyRavager::OwnsPlayer())throw std::runtime_error("Audit lost sky form");
        if(request.scenario=="colossus"&&!PirateColossusTest::OwnsPlayer())throw std::runtime_error("Audit lost sea form");
        if((request.scenario=="sailing"||request.scenario=="naval")&&g_game.mode!=PlayerMode::ShipSteering)
            throw std::runtime_error("Audit left real helm");
        if(request.scenario=="sailing"&&g_game.shipBattleActive)throw std::runtime_error("Sailing audit entered a real battle; preserve partial evidence");
        if(request.scenario=="naval"&&(!g_navalTestActive||g_navalTestFinished))throw std::runtime_error("Audit naval encounter ended");
        if(request.scenario=="town"&&!g_townGameplayTestActive)throw std::runtime_error("Audit left authored town test");
        if(TownCoverageCheckpoint()>=0&&g_game.mode!=PlayerMode::IslandWalk)throw std::runtime_error("Audit town route left ordinary island walking");
        if(stage==Stage::Transforming){
            if((request.scenario=="colossus"&&PirateColossusTest::Control::Modal())||
               (request.scenario=="sky_ravager"&&PirateSkyRavager::Control::Modal()))return;
            stage=Stage::Warming;warmupBegan=Clock::now();
            WriteRuntimeDiagnostic("performance_audit_warmup","run="+request.run+" route="+request.route+
                " seconds="+std::to_string(request.warmup)+" scene="+std::to_string(SceneRenderWidth())+
                "x"+std::to_string(SceneRenderHeight())+" checkpoint="+std::to_string(g_townGameplayTestCheckpoint));
        }
        if(stage==Stage::Warming&&Seconds(warmupBegan)>=request.warmup){
            if(TowerViews::enabled && TowerViews::index<TowerViews::Count()){
                if(TowerViews::index<0 && !TowerViews::WeatherReady())return;
                // A paired image finishes on the matching camera's real Present.
                TowerViews::Step();
                if(TowerViews::index<TowerViews::Count())return;
                if(presentationSubmissions<2 || presentationMismatches)
                    throw std::runtime_error("Tower scene viewport missing or inconsistent");
                visualDiagnosticCompleted=true;
                Finish();return;
            }
            BeginCapture();
        }
        if(stage==Stage::Capturing)Route();
    }catch(const std::exception& error){Fail(error.what());}
}
inline void Validate()
{
    if(TowerViews::enabled && TowerViews::index!=TowerViews::Count()){failure="Cloud tower camera readback incomplete";return;}
    if(ExplosionPcmAudio::validate&&(!ExplosionPcmAudio::ready||ExplosionPcmAudio::clips.size()!=18||!ExplosionPcmAudio::starts||ExplosionPcmAudio::failures||ExplosionPcmAudio::queuedChecks!=ExplosionPcmAudio::starts||ExplosionPcmAudio::volumeChecks!=ExplosionPcmAudio::starts)){failure="Cannon PCM cache/voice/volume/fallback check failed";return;}

    if(NavalAudioObservation::validate&&(!NavalAudioObservation::reliableDevice||g_game.masterVolume<=.01f||
       !NavalAudioObservation::voiceStarts||!NavalAudioObservation::statusPlaying||!NavalAudioObservation::playCalls||
       NavalAudioObservation::layerFailures)){
        failure="Cannon audio reliable-device commands or actual playing status check failed";return;
    }

    if(PirateCannonWater::validationEnabled&&(PirateCannonWater::sampleChecks<1000||!PirateCannonWater::directionHits||
       PirateCannonWater::sampleFailures||PirateCannonWater::directionFailures||
       PirateCannonWater::sampleChecks!=PirateCannonWater::heightRequests||PirateCannonWater::fftRequests!=PirateCannonWater::heightRequests||
       PirateCannonWater::directionChecks!=PirateCannonWater::directionRequests)){
        failure="Actual cannon water direction/height replay or one-FFT-per-query contract failed";return;
    }

    if(WeatherFieldUniformReuse::validate&&(WeatherFieldUniformReuse::checks<kWeatherFieldTexelCount||WeatherFieldUniformReuse::failures)){
        failure="Uniform weather original six-channel grid replay incomplete or mismatched";return;
    }

    if(!PerformanceLog::capture||!PerformanceLog::capture->durationComplete){failure="Audit capture duration incomplete";return;}
    if(presentationSubmissions<2||presentationMismatches){failure="Audit scene presentation viewport missing or inconsistent";return;}
    if(!routeStarted||renderedFrames<2||presentedFrames<2||validGpuFrames==0||
       worldTimeEnd<=worldTimeStart||(request.scenario!="town"&&gameClockEnd<=gameClockStart)){failure="Audit lacks advancing real simulation/render/Present/GPU evidence";return;}
    if(request.route!="audit_sailing_static_v1"&&request.scenario!="town"&&!Boarding()&&!Salvo()&&maximumHorizontalMovement<.25f){failure="Audit actual route did not move horizontally";return;}
    if(request.scenario=="sky_ravager"&&(!formAccepted||skyObservedFrames<2)){
        failure="Audit normal sky form switch or active observations missing";return;}
    if(SkyCloud()){
        const auto camera=SkyCameraStats();
        if(!camera.windowCovered||camera.windowFrames<2||camera.above600<2||
           camera.windowAbove600!=camera.windowFrames){
            failure="Audit high-altitude route lacks an entirely eligible >600 m camera interval at 30..75 s";return;
        }
    }
    if(request.route=="audit_sky_water_v1"&&(!waterEntered||!waterExited||peakSkyWaterParticles==0)){
        failure="Audit sky route did not observe real immersion, exit and water particles";return;}
    if(TownCoverageCheckpoint()>=0&&(!townCoveragePlaced||
       g_townGameplayTestCheckpoint!=TownCoverageCheckpoint()||g_game.mode!=PlayerMode::IslandWalk)){
        failure="Audit town checkpoint/movement state was not preserved";return;}
    if(TownWalking()&&maximumHorizontalMovement<=1.f){failure="Audit town normal walking did not move more than one metre";return;}
    if(Boarding()&&(!boardingOrderAccepted||boardingObservedFrames<2||
       (!boardingBridgeOpen&&!boardingGrappleObserved)||!boardingPeakAlliedAboard||!boardingPeakEnemyAboard)){
        failure="Audit boarding lacks an accepted real order, bridge/grapple and actual living boarders on BOTH destination decks";return;}
    if(WarshipBattle()&&enemyDischarges==0){failure="Warship battle did not observe enemy cannon ignition";return;}
    if(Salvo()&&(NavalSalvoProbe::launches!=36 || initialAmmo-minimumAmmo!=36 || playerDischarges!=36 ||
        NavalSalvoProbe::waterHits!=36 || NavalSalvoProbe::shipHits || NavalSalvoProbe::dropped || NavalSalvoProbe::steps.empty())){
        failure="Salvo requires 36 original ignitions and 36 observed water impacts";return;
    }
    if(request.scenario=="naval"&&!Boarding()&&(initialAmmo-minimumAmmo<=0||playerDischarges==0)){
        failure="Audit naval route did not observe ammunition use and actual cannon ignition";return;}
    if(request.route=="audit_sailing_sky_v1"){
        const auto camera=SkyLookCameraStats();
        if(camera.first<2||camera.second<.80f){failure="Sky-look route lacks observed upward camera frames";return;}
    }
    if(request.route=="audit_colossus_water_v1"&&(presentedBeamReleases.size()<2||waterOnlyFrames<2||waterOnlyAirFrames)){
        failure="Water-only route requires two actual beams and no observed flight frame";return;}
    if(request.route!="audit_colossus_water_v1"&&request.scenario=="colossus"&&(presentedBeamReleases.size()<2||!flightRequested||!flightObserved||!landingObserved)){
        failure="Audit sea form route did not observe two beams and real flight/landing";return;}
    // Original per-frame flags/eligibility and GPU states are exported intact.
    // The runner independently rejects incomplete/noneligible measured windows.
    if(TownShadowAabb::validate&&(TownShadowAabb::checks<8||TownShadowAabb::mismatches||
       !TownShadowAabb::covered[0]||!TownShadowAabb::covered[1]||!TownShadowAabb::covered[2]||
       !(TownShadowAabb::counts[0].skipped+TownShadowAabb::counts[1].skipped+TownShadowAabb::counts[2].skipped))){
        failure="AABB depth checks lack nonempty layers or exercised rejection";return;}
    if((request.variant=="town_load_observe_v1"||request.variant=="town_load_shared_v1"||request.variant=="town_load_original_v1"||request.variant=="town_hlod_shared_v1"||request.variant=="town_hlod_original_v1"||request.variant=="town_source_shared_v1"||request.variant=="town_source_original_v1")&&!TownLoadObservation::Healthy()){failure="Town load observation incomplete";return;}
    if(request.variant=="cloud_dry_zero_check_v1"&&!CloudPathProbe::Dry::Healthy()){failure="Dry native cloud fidelity incomplete or mismatch";return;}
    if(request.variant=="cloud_camera_density_v1"&&!CloudPathProbe::Camera::Healthy()){failure="Private camera density observation incomplete";return;}
    if(request.variant=="cloud_metadata_observe_v1"&&!CloudPathProbe::Metadata::Healthy()){failure="Original cloud metadata readback incomplete";return;}
    if(request.variant=="cloud_path_observe_v1"&&!CloudPathProbe::Healthy()){failure="Cloud path probe quality/state/counter evidence incomplete";return;}
    routeCompleted=true;
}
}
