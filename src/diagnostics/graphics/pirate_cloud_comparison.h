#pragma once
#include <fstream>
#include <iomanip>
#include <sstream>
#include <vector>

// User-operated capture only. No startup run, screenshots, gameplay-save writes,
// or CPU timing substitutions. Query tags travel with their originating frame.
namespace CloudComparison
{
inline constexpr unsigned kWarmup=64,kWindow=240;
struct Sample { uint64_t frame=0; double cloud=0,trace=0,temporal=0,compose=0,total=0; };
struct Result { std::vector<Sample> samples; UINT width=0,height=0; unsigned invalid=0; };
struct Tag { uint64_t session=0; int variant=0; bool eligible=false; unsigned divisor=0; };
inline std::array<Tag,Renderer::kOceanGpuQueryCount> tags{};
inline std::array<Result,2> results;
inline Sample latest;
inline int latestDivisor=0,variant=0,savedResolution=0;
inline unsigned stable=0;
inline uint64_t session=0,conditionHash=0,latestFrame=0;
inline bool haveConditions=false,haveView=false,complete=false,savedPanel=false,savedCompact=false,samplingBegan=false;
inline bool savedFrozen=false,savedWakeFrozen=false,savedWindPaused=false;
inline XMFLOAT4X4 lockedView{},lockedProjection{};
inline XMFLOAT3 lockedEye{};
inline PostProcessConstantBuffer conditions{};
inline CloudMaterial::Constants materialConditions{};
inline PirateGraphics::ShowcaseSettings showcaseConditions;
inline UINT outputWidth=0,outputHeight=0,sceneWidth=0,sceneHeight=0;
inline uint32_t worldSeed=0,weatherRevision=0;
inline int cloudQuality=0,oceanQuality=0,weatherPreset=0;
inline unsigned presentSyncInterval=1;
inline bool sharedNativeTrace=false;
inline bool cloudHeightVariation=false;
inline float clock=0,worldTime=0;
inline std::string status="Not measured / No capture yet",exportPath,exportError;

inline std::string Quote(const std::string& text)
{
    std::ostringstream out;out<<'"';
    for(unsigned char c:text) {
        if(c=='"'||c=='\\')out<<'\\'<<char(c);
        else if(c<32)out<<"\\u00"<<std::hex<<std::setw(2)<<std::setfill('0')<<unsigned(c)<<std::dec;
        else out<<char(c);
    }
    out<<'"';return out.str();
}
inline std::filesystem::path ExecutableFolder()
{
    wchar_t path[32768]{};const DWORD n=GetModuleFileNameW(nullptr,path,DWORD(std::size(path)));
    if(!n||n>=std::size(path))throw std::runtime_error("Executable path unavailable");
    return std::filesystem::path(path).parent_path();
}
inline double Mean(const Result& r,double Sample::*field)
{
    double sum=0;for(const auto& sample:r.samples)sum+=sample.*field;
    return r.samples.empty()?0:sum/r.samples.size();
}
inline void Export()
{
    try {
        SYSTEMTIME utc{};GetSystemTime(&utc);std::ostringstream name;
        name<<"cloud_ab_"<<utc.wYear<<'_'<<utc.wMonth<<'_'<<utc.wDay<<'_'<<utc.wHour<<'_'<<utc.wMinute<<'_'<<utc.wSecond
            <<'_'<<GetCurrentProcessId()<<'_'<<GetTickCount64()<<".json";
        const auto folder=ExecutableFolder()/"graphics_debug";std::filesystem::create_directories(folder);
        const auto path=folder/name.str();std::ofstream out(path,std::ios::binary);out.exceptions(std::ios::badbit|std::ios::failbit);
        const int cloudFlags=static_cast<int>(conditions.cloudDiagnosticParams.w+.5f);
        const bool contourAA=(cloudFlags&32768)!=0,lobeDetail=(cloudFlags&65536)!=0;
        const int morphology=static_cast<int>(conditions.cloudRegimeDebugParams.x+.5f);
        const bool stormStructure=(cloudFlags&262144)!=0 && (cloudFlags&1024)!=0 && (morphology==0||morphology==3);
        const bool legacy=materialConditions.variant.x>=.5f;
        const bool bankAltitude=legacy && (cloudFlags&2097152)!=0 && (cloudFlags&1024)!=0 && morphology!=4 && cloudHeightVariation;
        const bool layeredVolume=legacy && (stormStructure||bankAltitude);
        const float lowBase=conditions.volumetricCloudParams1.x;
        const float lowSpan=legacy?std::max(conditions.volumetricCloudParams1.y,2.0f)*2.4f:materialConditions.unifiedGeometry.x;
        const bool stormGrowth=legacy && stormStructure && (cloudFlags&4194304)==0;
        const float lowSupportTop=lowBase+lowSpan*(1.0f+(materialConditions.variant.x<-.5f?1.04f:0.0f)+
            (stormGrowth?1.55f:0.0f)+(bankAltitude?((cloudFlags&524288)!=0?.42f:.30f):0.0f));
        const float metric=conditions.cloudHighDistanceControls.w;
        const float storm=std::clamp(conditions.atmosphereSkyParams2.y,0.0f,1.0f);
        const float originalHighAltitude=470.0f+140.0f*storm;
        const float selectedMiddle=PirateCloudAltitude::MiddleBaseWorld(materialConditions.middleLayer.y,metric);
        const float middleBase=std::max(selectedMiddle,lowSupportTop+24.0f);
        const bool middleSlot=legacy && materialConditions.middleLayer.x>.5f && conditions.volumetricCloudParams0.x>.0001f;
        const float highAltitude=metric>0.0f?(7200.0f+600.0f*storm)*metric:legacy?(middleSlot?std::max(originalHighAltitude+middleBase-materialConditions.middleLayer.y,
            middleBase+materialConditions.middleLayer.z+40.0f):originalHighAltitude):std::max(originalHighAltitude,lowSupportTop+40.0f);
        const int quality=std::clamp(cloudQuality,0,2);
        constexpr int spacing[3][3]{{10,60,180},{6,36,120},{4,24,80}};
        constexpr int lowViewCaps[2][3][3]{{{20,12,8},{32,16,12},{48,24,16}},{{24,16,12},{40,24,16},{64,32,24}}};
        constexpr int ordinaryLightCounts[3][3]{{3,2,2},{4,3,2},{6,4,3}};
        constexpr int stormLightCounts[3][3]{{5,3,2},{7,4,2},{10,6,3}};
        out<<std::setprecision(10)<<"{\n\"schema\":6,\n\"backend\":\"DX11\",\n\"complete\":"<<(complete?"true":"false")
            <<",\n\"status\":"<<Quote(status)<<",\n\"conditions_captured\":"<<(haveConditions?"true":"false")<<",\n\"session\":"<<session
            <<",\n\"wave_crest_implementation\":\"breaking\""
            <<",\n\"gpu_scope\":\"frame: Render entry through final HUD/tools, excludes Present/VSync, OS compositor and CPU simulation; cloud: density/sun trace + temporal + native atmosphere/cloud compose, includes fog and native edge fallback, excludes outline/presentation\""
            <<",\n\"resolution_definition\":\"full W x H; half ceil(W/2) x ceil(H/2); W,H are scene extent; output unchanged\""
            <<",\n\"statistics\":\"arithmetic means of 240 valid GPU source frames after 64 consecutive accepted-history frames; no switch/invalid/disjoint samples\""
            <<",\n\"scene_extent\":["<<sceneWidth<<','<<sceneHeight<<"],\n\"output_extent\":["<<outputWidth<<','<<outputHeight<<']'
            <<",\n\"condition_fnv1a64\":"<<Quote(std::to_string(conditionHash))<<",\n\"world_seed\":"<<worldSeed
            <<",\n\"weather_revision\":"<<weatherRevision<<",\n\"weather_preset\":"<<weatherPreset<<",\n\"game_clock_seconds\":"<<clock
            <<",\n\"world_time_seconds\":"<<worldTime<<",\n\"cloud_quality\":"<<cloudQuality<<",\n\"ocean_quality\":"<<oceanQuality
            <<",\n\"present_sync_interval\":"<<presentSyncInterval<<",\n\"cloud_shared_native_trace\":"<<(sharedNativeTrace?"true":"false")
            <<",\n\"cloud_development_mode\":"<<((static_cast<int>(conditions.cloudDiagnosticParams.w+.5f)>>10)&3)
            <<",\n\"continuous_distance\":"<<((static_cast<int>(conditions.cloudDiagnosticParams.w+.5f)&4096)?"true":"false")
            <<",\n\"cloud_contour_aa\":"<<(contourAA?"true":"false")
            <<",\n\"cloud_lobe_detail\":"<<(lobeDetail?"true":"false")
            <<",\n\"layered_cirrus\":"<<((cloudFlags&131072)?"true":"false")
            <<",\n\"cirrocumulus\":"<<(conditions.cloudHighDistanceControls.z>.5f?"true":"false")
            <<",\n\"storm_structure_requested\":"<<((cloudFlags&262144)?"true":"false")
            <<",\n\"storm_structure_active\":"<<(stormStructure?"true":"false")
            <<",\n\"layered_volume_sampling_active\":"<<(layeredVolume?"true":"false")
            <<",\n\"cloud_volume_sampling_implementation\":\"distance_lod_v1\""
            <<",\n\"cloud_lod_tier_order\":[\"near\",\"middle\",\"far\"]"
            <<",\n\"low_volume_budget_scope\":\"authored_100pct caps are before the captured view/light multipliers; they are upper bounds, not executed work. Unified mode uses one slab; legacy mode may use two low slabs plus an independent middle integral. Empty segments use zero views; nonempty segments use ceil(length/spacing), minimum4 before the view multiplier. Light counts retain a minimum2 after scaling.\""
            <<",\n\"cloud_subpixel_sampling\":\"half/quarter with temporal: four phases at +/-0.25 target texels; b10 current/previous jitter; native/RAW/no-temporal use zero offsets\""
            <<",\n\"cloud_contour_correction\":\"opacity spread >0.08: two fixed native-pixel subsamples, smoothly blended by spread; included in compose/pipeline, excluded from trace+temporal\""
            <<",\n\"storm_sampling\":\"Both recipes retain the storm light budget; legacy also retains its independent middle-light budget.\""
            <<",\n\"altitude_sampling\":\"The tower candidate and unified model share the natural layer bounds. Legacy can add an independent middle slot.\""
            <<",\n\"distance_detail_policy\":\"Tower cells use filtered shell detail; unified uses projected two-map detail; legacy uses 3D noise.\""
            <<",\n\"temporal_weight\":"<<(contourAA?.80:.86)<<",\n\"world_frozen\":true,\n\"camera_locked\":true,\n\"workbench_hidden_during_samples\":true"
            <<",\n\"post_parameter_layout\":\"PostProcessConstantBuffer float32; temporal, previous view/advection and reconstruction xyz zeroed for equality; reconstruction w retains manual weather controls\",\n\"post_parameters\":[";
        std::array<float,sizeof(PostProcessConstantBuffer)/sizeof(float)> floats{};std::memcpy(floats.data(),&conditions,sizeof(conditions));
        for(size_t i=0;i<floats.size();++i){if(i)out<<',';out<<floats[i];}out<<']';
        // Retained exports must describe the captured frame, not UI values restored after the A/B run.
        const auto capturedValue=[&](const char* key,float value){
            out<<",\n"<<Quote(key)<<':';if(haveConditions)out<<value;else out<<"null";
        };
        const auto capturedTiers=[&](const char* key,const int* values,int slabs=1){
            out<<",\n"<<Quote(key)<<':';
            if(!haveConditions){out<<"null";return;}
            out<<'['<<values[0]*slabs<<','<<values[1]*slabs<<','<<values[2]*slabs<<']';
        };
        capturedValue("cloud_view_step_multiplier",conditions.renderStepControls.y);
        capturedValue("cloud_light_step_multiplier",conditions.renderStepControls.z);
        capturedValue("cloud_lod_near_middle_distance",conditions.cloudDistanceLodControls.x);
        capturedValue("cloud_lod_middle_far_distance",conditions.cloudLodDistanceControls.z);
        capturedValue("cloud_lod_transition_width",conditions.cloudDistanceLodControls.y);
        capturedValue("cloud_visibility_optimization",conditions.cloudDistanceLodControls.z);
        capturedValue("cloud_noise_lod_bias",conditions.cloudLodDistanceControls.w);
        const float rangeScale=metric>0.0f ? PirateCloudAltitude::VolumeRangeMetresPerSetting*metric : 1.0f;
        capturedValue("cloud_volume_max_distance",conditions.cloudLodDistanceControls.x*rangeScale);
        capturedValue("cloud_volume_fade_start",conditions.cloudLodDistanceControls.y*rangeScale);
        capturedValue("cloud_world_units_per_metre",metric);
        capturedValue("low_volume_slab_limit",layeredVolume?2.0f:1.0f);
        capturedTiers("authored_100pct_volume_step_spacing",spacing[quality]);
        capturedTiers("authored_100pct_low_volume_view_cap_per_slab",lowViewCaps[lobeDetail?1:0][quality]);
        capturedTiers("authored_100pct_low_volume_view_cap_all_slabs",lowViewCaps[lobeDetail?1:0][quality],layeredVolume?2:1);
        capturedTiers("authored_100pct_low_volume_light_steps",stormStructure?stormLightCounts[quality]:ordinaryLightCounts[quality]);
        out<<",\n\"cloud_material_version\":11,\n\"cloud_shape_model\":"<<Quote(CloudMaterial::ModelName(materialConditions))<<""
            <<",\n\"cloud_material_layout\":\"b2: active common6, unified3, retained legacy common6, middle7, variant1; 368 bytes. Captured parameters retain both banks; upload selects active common6.\""
            <<",\n\"low_or_unified_volume_support\":["<<lowBase<<','<<lowSupportTop<<']'
            <<",\n\"high_cloud_resolved_altitude\":"<<highAltitude
            <<",\n\"cloud_material_parameters\":[";
        std::array<float,sizeof(CloudMaterial::Constants)/sizeof(float)> materialFloats{};
        std::memcpy(materialFloats.data(),&materialConditions,sizeof(materialConditions));
        for(size_t i=0;i<materialFloats.size();++i){if(i)out<<',';out<<materialFloats[i];}out<<']';
        capturedValue("cloud_algorithm",materialConditions.variant.x);
        capturedValue("height_erosion",materialConditions.variant.y);
        capturedValue("thin_wisp_retention",materialConditions.variant.z);
        capturedValue("bottom_occlusion",materialConditions.variant.w);
        capturedValue("middle_slot_active",middleSlot?1.0f:0.0f);
        capturedValue("middle_slot_base",middleBase);
        capturedValue("middle_slot_top",middleBase+materialConditions.middleLayer.z);
        constexpr int middleCaps[3][3]{{20,12,8},{32,20,12},{48,32,16}};
        if(legacy)capturedTiers("authored_100pct_middle_view_caps",middleCaps[quality]);
        capturedValue("edge_detail_size",materialConditions.shape1.w);
        capturedValue("wisp_evolution_speed",materialConditions.shape0.z);
        capturedValue("unifiedGeometry_x",materialConditions.unifiedGeometry.x);
        capturedValue("unifiedGeometry_y",materialConditions.unifiedGeometry.y);
        capturedValue("unifiedGeometry_z",materialConditions.unifiedGeometry.z);
        capturedValue("unifiedGeometry_w",materialConditions.unifiedGeometry.w);
        capturedValue("unifiedHumidity_x",materialConditions.unifiedHumidity.x);
        capturedValue("unifiedHumidity_y",materialConditions.unifiedHumidity.y);
        capturedValue("unifiedHumidity_z",materialConditions.unifiedHumidity.z);
        capturedValue("unifiedHumidity_w",materialConditions.unifiedHumidity.w);
        capturedValue("unifiedShape_x",materialConditions.unifiedShape.x);
        capturedValue("unifiedShape_y",materialConditions.unifiedShape.y);
        capturedValue("unifiedShape_z",materialConditions.unifiedShape.z);
        capturedValue("unifiedShape_w",materialConditions.unifiedShape.w);
        DXGI_ADAPTER_DESC adapter{};ComPtr<IDXGIDevice> dxgi;ComPtr<IDXGIAdapter> deviceAdapter;
        if(SUCCEEDED(g_renderer.device.As(&dxgi))&&SUCCEEDED(dxgi->GetAdapter(&deviceAdapter))&&SUCCEEDED(deviceAdapter->GetDesc(&adapter)))
            out<<",\n\"gpu_vendor_id\":"<<adapter.VendorId<<",\n\"gpu_device_id\":"<<adapter.DeviceId<<",\n\"gpu_dedicated_bytes\":"<<adapter.DedicatedVideoMemory;
        std::ifstream identity(ExecutableFolder()/"graphics_workbench_delivery_20261014.json",std::ios::binary);
        const std::string identityText((std::istreambuf_iterator<char>(identity)),{});
        out<<",\n\"showcase_settings\":{";
        bool firstSetting=true;const auto emit=[&](const char* key,double value){if(!firstSetting)out<<',';firstSetting=false;out<<Quote(key)<<':'<<value;};
        const auto& settings=showcaseConditions;
        emit("ownShip",settings.ownShip);emit("otherShips",settings.otherShips);emit("actors",settings.actors);emit("foliage",settings.foliage);emit("authoredBuildings",settings.authoredBuildings);
        emit("staticScene",settings.staticScene);emit("dynamicScene",settings.dynamicScene);emit("water",settings.water);emit("particles",settings.particles);emit("glass",settings.glass);
        emit("shadows",settings.shadows);emit("reflections",settings.reflections);emit("wakeMaps",settings.wakeMaps);emit("shoreline",settings.shoreline);emit("atmosphere",settings.atmosphere);
        emit("oceanCrestSpray",settings.oceanCrestSpray);emit("oceanSpindrift",settings.oceanSpindrift);
        emit("crestSprayDensity",settings.crestSprayDensity);emit("crestSpraySize",settings.crestSpraySize);
        emit("crestSprayLifetime",settings.crestSprayLifetime);emit("crestSprayWind",settings.crestSprayWind);
        emit("crestSpraySensitivity",settings.crestSpraySensitivity);emit("crestSprayOpacity",settings.crestSprayOpacity);
        emit("crestSprayImplementation",4); // pure rain attenuation; full storm unchanged
        emit("crestAlignment",settings.crestAlignment);emit("crestUnifiedAppearance",settings.crestUnifiedAppearance);
        emit("crestDiagnostic",settings.crestDiagnostic);emit("crestAlignmentImplementation",1);
        emit("oceanCrestFoam",settings.oceanCrestFoam);
        emit("oceanResidualFoam",settings.oceanResidualFoam);emit("oceanCrestLace",settings.oceanCrestLace);
        emit("fog",settings.fog);emit("directLight",settings.directLight);emit("ambientLight",settings.ambientLight);emit("localLights",settings.localLights);emit("bakedLighting",settings.bakedLighting);
        emit("clouds",settings.clouds);emit("wind",settings.wind);emit("fire",settings.fire);emit("viewmodel",settings.viewmodel);emit("hud",settings.hud);
        emit("wireframe",settings.wireframe);emit("waterWireframe",settings.waterWireframe);emit("cullBackFaces",settings.cullBackFaces);emit("waterShading",settings.waterShading);
        emit("meshView",settings.meshView);emit("screenView",settings.screenView);emit("tessellation",settings.tessellation);emit("tessFactor",settings.tessFactor);emit("displacement",settings.displacement);
        emit("exposure",settings.exposure);emit("gamma",settings.gamma);emit("saturation",settings.saturation);out<<'}';
        out<<",\n\"build_identity_record_json\":"<<Quote(identityText.empty()?"unavailable":identityText)<<",\n\"variants\":[";
        for(int i=0;i<2;++i) {
            if(i)out<<',';const auto& r=results[i];out<<"{\"divisor\":"<<(i+1)<<",\"cloud_extent\":["<<r.width<<','<<r.height
                <<"],\"sample_count\":"<<r.samples.size()<<",\"invalid_gpu_frames\":"<<r.invalid;
            if(!r.samples.empty())out<<",\"mean_cloud_pipeline_gpu_ms\":"<<Mean(r,&Sample::cloud)<<",\"mean_frame_gpu_ms\":"<<Mean(r,&Sample::total)
                <<",\"mean_cloud_trace_temporal_gpu_ms\":"<<(Mean(r,&Sample::trace)+Mean(r,&Sample::temporal))
                <<",\"mean_trace_gpu_ms\":"<<Mean(r,&Sample::trace)<<",\"mean_temporal_gpu_ms\":"<<Mean(r,&Sample::temporal)<<",\"mean_compose_gpu_ms\":"<<Mean(r,&Sample::compose);
            out<<",\"samples\":[";
            for(size_t n=0;n<r.samples.size();++n){if(n)out<<',';const auto& s=r.samples[n];out<<"{\"frame\":"<<s.frame<<",\"cloud\":"<<s.cloud
                <<",\"trace\":"<<s.trace<<",\"temporal\":"<<s.temporal<<",\"compose\":"<<s.compose<<",\"frame_gpu\":"<<s.total<<'}';}
            out<<"]}";
        }
        out<<"]\n}\n";out.close();exportPath=path.u8string();exportError.clear();
    }catch(const std::exception& e){exportError=e.what();}
}
inline void Restore()
{
    running=false;samplingBegan=false;resolutionOverride=savedResolution;
    g_game.debugCloudDiagnosticFrozen=savedFrozen;g_game.debugShipWakeMapFrozen=savedWakeFrozen;g_game.debugWindVisualAnimationPaused=savedWindPaused;
    g_game.debugPanelOpen=savedPanel;g_game.debugFpsVisible=savedCompact;PirateGraphics::workbench.compact=savedCompact;
    g_renderer.cloudHistoryValid=false;CloudVolume::valid=false;g_renderer.cloudTemporalFrameIndex=0;
}
inline void Cancel(const char* reason)
{
    if(!running)return;status=reason;complete=false;Restore();Export();
}
inline void Start()
{
    if(PirateGraphics::parameterComparisonHeld){status="End the manual parameter comparison before recording";return;}
    if(g_game.flow!=GameFlow::Playing||g_townVisualLab.enabled||g_townFormalPerformanceValidation||TownPipelineStatistics::ownsGpuTimers) {
        status="Blocked: use ordinary gameplay without an exclusive GPU diagnostic";return;
    }
    if(!g_game.debugVolumetricCloudsEnabled||!g_game.debugCloudTemporalEnabled||g_game.debugCloudRawAtmosphere||g_game.debugCloudDiagnosticView!=0||
        !PirateGraphics::showcase.atmosphere||!PirateGraphics::showcase.clouds){status="Blocked: enable shaded clouds, atmosphere and temporal reconstruction";return;}
    savedResolution=resolutionOverride;savedFrozen=g_game.debugCloudDiagnosticFrozen;savedPanel=g_game.debugPanelOpen;savedCompact=g_game.debugFpsVisible;
    savedWakeFrozen=g_game.debugShipWakeMapFrozen;savedWindPaused=g_game.debugWindVisualAnimationPaused;
    results={};latest={};latestFrame=0;tags={};++session;variant=0;stable=0;conditionHash=0;haveConditions=haveView=complete=samplingBegan=false;
    conditions={};materialConditions={};showcaseConditions={};outputWidth=outputHeight=sceneWidth=sceneHeight=worldSeed=weatherRevision=0;clock=worldTime=0;
    presentSyncInterval=PirateGraphics::dx11PresentSyncInterval;sharedNativeTrace=CloudVolume::UseSharedNativeTrace();
    cloudHeightVariation=CloudVolume::lastLighting.ambientTop.w>=.5f;
    exportPath.clear();exportError.clear();running=true;resolutionOverride=1;
    PirateGraphics::flyCamera.look=false;PirateGraphics::flyCamera.rawX=PirateGraphics::flyCamera.rawY=0;
    g_game.debugCloudDiagnosticFrozen=true;g_game.debugShipWakeMapFrozen=true;g_game.debugWindVisualAnimationPaused=true;
    g_game.debugPanelOpen=false;g_game.debugFpsVisible=false;PirateGraphics::workbench.compact=false;
    CloudVolume::ReleaseSizeResources();CloudVolume::lightingHistoryValid=false;
    g_renderer.cloudHistoryValid=false;CloudVolume::valid=false;g_renderer.cloudTemporalFrameIndex=0;
    status="Full: waiting for stable cloud history";
}
inline void LockCamera(XMMATRIX& view,XMMATRIX& projection,XMFLOAT3& eye)
{
    if(!running)return;
    if(!haveView){XMStoreFloat4x4(&lockedView,view);XMStoreFloat4x4(&lockedProjection,projection);lockedEye=eye;haveView=true;}
    view=XMLoadFloat4x4(&lockedView);projection=XMLoadFloat4x4(&lockedProjection);eye=lockedEye;
}
inline uint64_t Hash(uint64_t hash,const void* data,size_t count)
{
    const auto bytes=static_cast<const unsigned char*>(data);for(size_t i=0;i<count;++i)hash=(hash^bytes[i])*1099511628211ull;return hash;
}
inline void TagFrame(int slot,const PostProcessConstantBuffer& cb)
{
    if(slot>=0)tags[slot]={0,0,false,CloudVolume::divisor};
    if(!running)return;
    if(GetForegroundWindow()!=g_renderer.hwnd||g_game.debugPanelOpen||g_game.flow!=GameFlow::Playing||!g_game.debugCloudDiagnosticFrozen) {
        Cancel("Interrupted: focus, panel, scene or freeze changed; partial result is not an A/B comparison");return;
    }
    auto key=cb;key.temporalParams0={};
    key.cloudVolumeReconstructionParams={0,0,0,cb.cloudVolumeReconstructionParams.w};
    key.previousViewProjection=XMMatrixIdentity();key.previousCloudAdvectionParams={};
    std::array<float,sizeof(key)/sizeof(float)> finite{};std::memcpy(finite.data(),&key,sizeof(key));
    for(float value:finite)if(!std::isfinite(value)){Cancel("Non-finite render condition; no comparison");return;}
    uint64_t hash=Hash(14695981039346656037ull,&key,sizeof(key));
    hash=Hash(hash,&PirateGraphics::showcase,sizeof(PirateGraphics::showcase));
    hash=Hash(hash,&CloudVolume::lastLighting,sizeof(CloudVolume::lastLighting));
    const auto material=CloudMaterial::lastUploaded;
    hash=Hash(hash,&material,sizeof(material));
    const uint64_t extras[]={g_renderer.width,g_renderer.height,SceneRenderWidth(),SceneRenderHeight(),g_game.worldSeed,g_game.weatherFieldRevision,
        uint64_t(g_game.scene),uint64_t(g_game.mode),g_staticObjects.size(),g_dynamicObjects.size(),g_waterObjects.size(),
        PirateGraphics::dx11PresentSyncInterval,uint64_t(CloudVolume::UseSharedNativeTrace())};
    hash=Hash(hash,extras,sizeof(extras));
    if(!haveConditions){
        conditions=key;materialConditions=material;conditionHash=hash;haveConditions=true;showcaseConditions=PirateGraphics::showcase;
        outputWidth=g_renderer.width;outputHeight=g_renderer.height;sceneWidth=SceneRenderWidth();sceneHeight=SceneRenderHeight();
        worldSeed=g_game.worldSeed;weatherRevision=g_game.weatherFieldRevision;cloudQuality=g_game.debugCloudQuality;oceanQuality=g_game.debugOceanQuality;
        weatherPreset=g_game.debugWeatherPreset;clock=GameClockSeconds();worldTime=g_game.timeSeconds;
        presentSyncInterval=PirateGraphics::dx11PresentSyncInterval;sharedNativeTrace=CloudVolume::UseSharedNativeTrace();
        cloudHeightVariation=CloudVolume::lastLighting.ambientTop.w>=.5f;
    }else if(conditionHash!=hash){Cancel("Conditions changed: restart both variants; partial result is not comparable");return;}
    if(!CloudVolume::effective||CloudVolume::divisor!=unsigned(variant+1)) {Cancel("Cloud resource/shader fallback: no valid comparison");return;}
    if(!CloudVolume::accepted){stable=0;if(samplingBegan)Cancel("Cloud history cut during sampling: restart both variants");return;}
    if(stable<kWarmup){++stable;return;}
    status=variant==0?"Sampling full resolution":"Sampling half width / half height";
    if(slot>=0){tags[slot]={session,variant,true,CloudVolume::divisor};samplingBegan=true;}
    results[variant].width=CloudVolume::width;results[variant].height=CloudVolume::height;
}
inline void Resolve(int slot,uint64_t frame,const D3D11_QUERY_DATA_TIMESTAMP_DISJOINT& disjoint,
    const std::array<UINT64,kOceanGpuPassCount>& begin,const std::array<UINT64,kOceanGpuPassCount>& end)
{
    auto& tag=tags[slot];
    const auto measured=[&](OceanGpuPass p){const auto i=size_t(p);return g_renderer.oceanGpuPassMeasured[slot][i]&&end[i]>=begin[i];};
    const bool valid=!disjoint.Disjoint&&disjoint.Frequency&&measured(OceanGpuPass::FrameTotal)&&measured(OceanGpuPass::CloudPipeline)&&
        measured(OceanGpuPass::CloudVolumeDensitySun)&&measured(OceanGpuPass::CloudVolumeTemporal)&&measured(OceanGpuPass::AtmosphereRaymarch);
    if(!valid){if(running&&tag.eligible&&tag.session==session&&tag.variant==variant)++results[variant].invalid;tag={};return;}
    const auto ms=[&](OceanGpuPass p){const auto i=size_t(p);return double(end[i]-begin[i])*1000.0/double(disjoint.Frequency);};
    Sample sample{frame,ms(OceanGpuPass::CloudPipeline),ms(OceanGpuPass::CloudVolumeDensitySun),ms(OceanGpuPass::CloudVolumeTemporal),ms(OceanGpuPass::AtmosphereRaymarch),ms(OceanGpuPass::FrameTotal)};
    if(frame>latestFrame&&tag.divisor==CloudVolume::RequestedDivisor()&&(!running||tag.session==session)){latest=sample;latestFrame=frame;latestDivisor=int(tag.divisor);}
    if(!running||!tag.eligible||tag.session!=session||tag.variant!=variant){tag={};return;}
    tag={};results[variant].samples.push_back(sample);
    if(results[variant].samples.size()!=kWindow)return;
    if(variant==0){variant=1;resolutionOverride=2;stable=0;samplingBegan=false;latest={};latestFrame=0;
        g_renderer.cloudHistoryValid=false;CloudVolume::valid=false;g_renderer.cloudTemporalFrameIndex=0;status="Half: waiting for stable cloud history";}
    else {complete=true;status="Complete: matched 240-frame GPU windows; visual comparison still pending";Restore();Export();}
}
inline void DrawUi()
{
    ImGui::SeparatorText("Cloud resolution A / B (DX11)");
    const char* modes[]={"Production policy","Full scene width / height (same layer pipeline)","Half width / half height (one quarter pixels)"};
    ImGui::BeginDisabled(running);
    if(ImGui::Combo("Cloud computation resolution",&resolutionOverride,modes,3)){latest={};latestFrame=0;}
    ImGui::TextWrapped("Half = ceil(scene W/2) x ceil(scene H/2). Output, ray quality/budgets and reconstruction remain unchanged. Full A/B uses the same layer pipeline, not the production inline fallback.");
    if(ImGui::Button("Lock scene and collect Full then Half"))Start();
    ImGui::EndDisabled();
    ImGui::TextWrapped("Capture freezes the world, locks the render camera and hides tools. Esc/F1, focus loss or changed conditions cancels. Each variant waits for 64 consecutive accepted history frames, then collects 240 valid GPU frames. Codex has not run this capture.");
    ImGui::TextWrapped("GPU frame covers Render entry through final HUD/tools; excludes CPU simulation, Present/VSync and the OS compositor. Cloud pipeline includes trace, temporal and native cloud/atmosphere composition (including fog/edge fallback); it is not cloud-only arithmetic cost.");
    ImGui::TextWrapped("Status: %s",status.c_str());
    if(latestFrame){ImGui::Text("Source %llu: cloud trace + temporal GPU %.3f ms",static_cast<unsigned long long>(latestFrame),latest.trace+latest.temporal);
        ImGui::Text("Cloud + atmosphere GPU %.3f ms | whole Render GPU %.3f ms",latest.cloud,latest.total);}
    else ImGui::TextDisabled("GPU result: pending / no matching source frame");
    for(int i=0;i<2;++i){const auto& r=results[i];ImGui::Text("%s: %zu / %u valid samples | %u x %u | invalid %u",i==0?"Full":"Half",r.samples.size(),kWindow,r.width,r.height,r.invalid);
        if(!r.samples.empty())ImGui::Text("  arithmetic mean: cloud %.3f ms | frame %.3f ms | trace %.3f | temporal %.3f | compose %.3f",Mean(r,&Sample::cloud),Mean(r,&Sample::total),Mean(r,&Sample::trace),Mean(r,&Sample::temporal),Mean(r,&Sample::compose));}
    if(complete)ImGui::Text("Half - Full mean GPU delta: cloud core %+.3f ms | whole Render %+.3f ms",
        Mean(results[1],&Sample::trace)+Mean(results[1],&Sample::temporal)-Mean(results[0],&Sample::trace)-Mean(results[0],&Sample::temporal),Mean(results[1],&Sample::total)-Mean(results[0],&Sample::total));
    if(!exportPath.empty())ImGui::TextWrapped("Saved conditions + per-frame GPU data: %s",exportPath.c_str());
    if(!exportError.empty())ImGui::TextWrapped("Export failed (results remain in memory): %s",exportError.c_str());
    if(haveConditions&&!running&&ImGui::Button("Export retained conditions / results again"))Export();
}
}
