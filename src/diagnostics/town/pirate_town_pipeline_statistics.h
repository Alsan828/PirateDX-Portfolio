#pragma once
#include <cwchar>
#include <iomanip>
#include <sstream>

// Short, opt-in measurement process. Includes whole regions, not just buildings.
namespace TownPipelineStatistics
{
// Target mode observes the current temporary production path without enabling
// legacy lab-conflict switches or taking ownership of its GPU timer intervals.
inline const bool targetRequested = TownEnvironmentFlag(L"PIRATEDX_TOWN_TARGET_PIPELINE_STATISTICS", false);
inline const bool requested = targetRequested || TownEnvironmentFlag(L"PIRATEDX_TOWN_PIPELINE_STATISTICS", false);
inline const bool ownsGpuTimers = requested && !targetRequested;
inline const bool timedRegions=ownsGpuTimers || TownPixelCostProbe::requested;
enum class Pass : unsigned { Main, Reflection, Shadow };
inline constexpr const char* names[] = {"main_opaque", "reflection_opaque", "shadow_caster"};
inline constexpr unsigned kSamples = 8, kSlots = 4, kWarmupFrames = 120;
inline const unsigned passCount = targetRequested ? 2u : 3u;
inline int TargetTownIsland()
{
    if (!g_directGameplaySession || g_game.flow != GameFlow::Playing ||
        g_game.scene != SceneKind::WorldMap || !g_goldenwakeWorld.loaded ||
        !g_townWorldLighting.loaded || !g_townWorldLighting.active ||
        g_townWorldLighting.worldSeed != g_game.worldSeed) return -1;
    int found = -1;
    for (const auto& instance : g_worldIslandInstances)
    {
        const int id = instance.islandIndex;
        if (!instance.streamed || !instance.assetsBuilt || instance.objects.empty() || id < 0 ||
            static_cast<size_t>(id) >= g_game.islands.size() || !IsRebuiltGoldenwake(g_game.islands[id])) continue;
        if (found >= 0 || g_townWorldLighting.islandIndex != id) return -1;
        found = id;
    }
    return found;
}
struct Sample
{
    uint64_t frame = 0, renderSourceFrame=0, townDraws = 0, townTriangles = 0;
    unsigned pass = 0;
    UINT width = 0, height = 0, sampleCount = 0, viewportCount = 0;
    std::array<D3D11_VIEWPORT, D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE> viewports{};
    XMFLOAT4X4 viewProjection{};
    XMFLOAT3 eye{};
    double cpuMs = 0, gpuMs = 0;
    float gameTime = 0;
    double stableWallSeconds=0;
    double utcEpoch=0;
    float gameClock=0;
    bool fixedEnvironment=false,worldFrozen=false;
    uint64_t simulationSteps=0;
    WeatherFieldSample environmentField{};
    bool reflectionOrderEnabled = false;
    uint64_t reflectionOrderRevision = 0;
    TownReflectionOrder::Counts reflectionOrder;
    UINT64 start = 0, end = 0, frequency = 0;
    TownPixelCostProbe::Sample pixelProbe;
    std::string pixelPathEvidence;
    DebugGpuPassTiming latestWholePass;
    D3D11_QUERY_DATA_PIPELINE_STATISTICS statistics{};
};
struct Slot
{
    ComPtr<ID3D11Query> statistics, disjoint, begin, end;
    bool pending = false;
    TownPerfClock::time_point issuedAt{};
    Sample sample;
};
struct ViewKey
{
    XMFLOAT3 camera{}, captain{};
    float yaw = 0, pitch = 0, clock = 0, gain = 0, fov = 0;
    int quality = 0, normalQuality = 0, oceanQuality = 0, materialDiagnostic = 0, checkpoint = 0, island = 0;
    int townWaterRequested = -1, townWaterActual = 0;
    uint64_t townWaterRevision = 0;
    bool reflectionOrderRequested = false, reflectionOrderActual = false;
    uint64_t reflectionOrderRevision = 0;
    uint64_t worldGeneration = 0;
    unsigned cloudMode = 0;
    uint32_t seed = 0;
    UINT width = 0, height = 0;
    bool lighting = false, shadows = false;
    int mode = 0;
    UINT sceneWidth = 0, sceneHeight = 0;
};
inline ViewKey CurrentView()
{
    ViewKey key;
    key.camera = g_game.camera.position; key.captain = g_game.captainPosition;
    key.yaw = g_game.camera.yaw; key.pitch = g_game.camera.pitch;
    key.clock = g_townGameplayTestClock; key.gain = TownNightIndirectGain();
    key.fov = g_game.gameplayCameraFovDegrees;
    key.quality = TownShadowRequestedQuality(); key.normalQuality = g_game.townQuality;
    key.oceanQuality = g_game.debugOceanQuality; key.materialDiagnostic = g_townMaterialDiagnostic;
    key.townWaterRequested = TownWaterQuality::Requested(); key.townWaterActual = TownWaterQuality::ActiveQuality();
    key.townWaterRevision = TownWaterQuality::revision;
    key.reflectionOrderRequested = TownReflectionOrder::requested;
    key.reflectionOrderActual = TownReflectionOrder::enabled;
    key.reflectionOrderRevision = TownReflectionOrder::revision;
    key.worldGeneration = g_goldenwakeRawHeightGeneration;
    key.cloudMode = CloudVolume::RequestedDivisor();
    key.checkpoint = g_townGameplayTestCheckpoint; key.island = g_game.activeWorldIslandIndex;
    key.seed = g_game.worldSeed; key.width = g_renderer.width; key.height = g_renderer.height;
    key.lighting = g_game.debugSceneLightingEnabled; key.shadows = g_game.debugSceneShadowsEnabled;
    key.mode = static_cast<int>(g_game.mode);
    key.sceneWidth = g_sceneRenderWidth; key.sceneHeight = g_sceneRenderHeight;
    if (targetRequested) key.island = TargetTownIsland();
    return key;
}
inline bool SameView(const ViewKey& a, const ViewKey& b)
{
    const auto withinTolerance = [](float x, float y, float tolerance) {
        return std::isfinite(x) && std::isfinite(y) && std::abs(x - y) <= tolerance;
    };
    const auto position = [&](const XMFLOAT3& x, const XMFLOAT3& y) {
        return withinTolerance(x.x,y.x,.02f) && withinTolerance(x.y,y.y,.02f) && withinTolerance(x.z,y.z,.02f);
    };
    // Aboard diagnostics pin the observer, not the moving ship/captain. Log
    // live game time and captain position; never freeze physics for a sample.
    const bool liveAboard = targetRequested && a.mode == b.mode &&
        (a.mode == static_cast<int>(PlayerMode::ShipSteering) || a.mode == static_cast<int>(PlayerMode::DeckWalk));
    return position(a.camera,b.camera) && (liveAboard || position(a.captain,b.captain)) &&
        withinTolerance(a.yaw,b.yaw,.002f) && withinTolerance(a.pitch,b.pitch,.002f) && withinTolerance(a.fov,b.fov,.01f) &&
        a.clock == b.clock && a.gain == b.gain && a.quality == b.quality &&
        a.normalQuality == b.normalQuality && a.cloudMode == b.cloudMode &&
        a.oceanQuality == b.oceanQuality && a.materialDiagnostic == b.materialDiagnostic &&
        a.townWaterRequested == b.townWaterRequested && a.townWaterActual == b.townWaterActual &&
        a.townWaterRevision == b.townWaterRevision &&
        a.reflectionOrderRequested == b.reflectionOrderRequested &&
        a.reflectionOrderActual == b.reflectionOrderActual && a.reflectionOrderRevision == b.reflectionOrderRevision &&
        a.worldGeneration == b.worldGeneration &&
        a.checkpoint == b.checkpoint && a.island == b.island && a.seed == b.seed &&
        a.width == b.width && a.height == b.height && a.lighting == b.lighting && a.shadows == b.shadows &&
        a.mode == b.mode && a.sceneWidth == b.sceneWidth && a.sceneHeight == b.sceneHeight;
}
struct Runtime
{
    std::array<Slot, kSlots> slots;
    std::array<Sample, kSamples * 3> samples;
    std::array<unsigned, 3> valid{}, pending{}, missed{};
    ID3D11Device* device = nullptr;
    std::filesystem::path directory;
    std::string environment;
    uint64_t frame = 0, armFrame = 0, armRenderSourceFrame=0;
    unsigned count = 0, issued = 0, invalid = 0, discarded = 0, skippedBusy = 0;
    unsigned stableFrames = 0, nextPass = 0;
    int selected = -1;
    bool initialized = false, entered = false, done = false, frameIssued = false, inRegion = false;
    bool anchorValid = false, ioFailed = false;
    const char* status = "waiting_press_F3";
    ViewKey anchor;
    TownPerfClock::time_point startedAt{};
    TownPerfClock::time_point stableSince{};
};
inline Runtime runtime;

inline void WriteQuoted(std::ostream& out, const std::string& value)
{
    out << '"';
    for (unsigned char ch : value)
    {
        if (ch == '"' || ch == '\\') out << '\\' << static_cast<char>(ch);
        else if (ch < 32) out << "\\u00" << "0123456789abcdef"[ch >> 4] << "0123456789abcdef"[ch & 15];
        else out << static_cast<char>(ch);
    }
    out << '"';
}
inline std::string EnvironmentSnapshot()
{
    // Capture all town experiment switches without logging unrelated secrets.
    std::ostringstream out;
    out << '{'; bool comma = false;
    LPWCH block = GetEnvironmentStringsW();
    if (block)
    {
        for (const wchar_t* entry = block; *entry; entry += std::wcslen(entry) + 1)
        {
            if (_wcsnicmp(entry,L"PIRATEDX_TOWN_",14) != 0) continue;
            const wchar_t* equal = std::wcschr(entry,L'=');
            if (!equal) continue;
            const auto utf8 = [](const wchar_t* text, int length) {
                const int size = WideCharToMultiByte(CP_UTF8,0,text,length,nullptr,0,nullptr,nullptr);
                std::string result(static_cast<size_t>(std::max(size,0)), '\0');
                if (size) WideCharToMultiByte(CP_UTF8,0,text,length,result.data(),size,nullptr,nullptr);
                return result;
            };
            if (comma) out << ','; comma = true;
            WriteQuoted(out,utf8(entry,static_cast<int>(equal-entry))); out << ':';
            WriteQuoted(out,utf8(equal+1,static_cast<int>(std::wcslen(equal+1))));
        }
        FreeEnvironmentStringsW(block);
    }
    out << '}'; return out.str();
}
inline void WriteReport()
{
    if (!runtime.initialized || runtime.directory.empty()) return;
    std::ofstream out(runtime.directory / "pipeline_statistics.json", std::ios::trunc);
    if (!out) { runtime.ioFailed = true; return; }
    out << std::setprecision(12) << "{\n\"schema\":2,\"diagnostic_process\":true,\"fps_acceptance_allowed\":false,"
        << "\"pid\":" << GetCurrentProcessId() << ",\"status\":\"" << runtime.status << "\","
        << "\"complete\":" << (runtime.done && runtime.count == kSamples*passCount && std::string(runtime.status)=="complete" ? "true" : "false")
        << ",\"last_render_frame\":" << runtime.frame << ",\"samples_required_per_region\":" << kSamples
        << ",\"manual_arm_required\":" << (targetRequested ? "false" : "true")
        << ",\"target_counters_only\":" << (targetRequested && !TownPixelCostProbe::requested ? "true" : "false")
        << ",\"pixel_probe_reuses_frame_disjoint\":" << (TownPixelCostProbe::requested ? "true" : "false")
        << ",\"armed\":" << (runtime.entered ? "true" : "false")
        << ",\"arm_render_frame\":" << runtime.armFrame
        << ",\"arm_source_render_frame\":" << runtime.armRenderSourceFrame
        << ",\"ring_slots\":" << kSlots << ",\"warmup_frames\":" << kWarmupFrames
        << ",\"target_minimum_stable_seconds\":" << (targetRequested ? 30 : 0)
        << ",\"issued\":" << runtime.issued << ",\"invalid\":" << runtime.invalid
        << ",\"discarded_pending\":" << runtime.discarded << ",\"skipped_busy\":" << runtime.skippedBusy
        << ",\"regular_ocean_fire_gpu_timers_suppressed\":" << (ownsGpuTimers ? "true" : "false")
        << ",\"environment\":" << runtime.environment;
    const auto& key = runtime.anchor;
    out << ",\"fixed_view\":{\"camera\":[" << key.camera.x << ',' << key.camera.y << ',' << key.camera.z
        << "],\"captain\":[" << key.captain.x << ',' << key.captain.y << ',' << key.captain.z
        << "],\"yaw\":" << key.yaw << ",\"pitch\":" << key.pitch << ",\"fov_degrees\":" << key.fov
        << ",\"test_clock\":" << key.clock << ",\"night_gain\":" << key.gain
        << ",\"quality\":" << key.quality << ",\"normal_quality\":" << key.normalQuality
        << ",\"ocean_quality\":" << key.oceanQuality << ",\"material_diagnostic\":" << key.materialDiagnostic
        << ",\"reflection_order_requested\":" << key.reflectionOrderRequested
        << ",\"reflection_order_actual\":" << key.reflectionOrderActual
        << ",\"reflection_order_revision\":" << key.reflectionOrderRevision
        << ",\"world_generation\":" << key.worldGeneration
        << ",\"cloud_requested_mode\":" << key.cloudMode << ",\"checkpoint\":" << key.checkpoint
        << ",\"world_seed\":" << key.seed << ",\"island\":" << key.island
        << ",\"window_width\":" << key.width << ",\"window_height\":" << key.height
        << ",\"lighting\":" << key.lighting << ",\"shadows\":" << key.shadows
        << ",\"player_mode\":" << key.mode << ",\"scene_width\":" << key.sceneWidth
        << ",\"scene_height\":" << key.sceneHeight << '}';
    out << ",\"resolved_process_switches\":{\"batching\":" << g_townBatchEnabled
        << ",\"batch_profile\":" << pirate::town::GetTownBatchParameters().profile
        << ",\"material_cache\":" << g_townMaterialCacheEnabled << ",\"material_run\":" << g_townMaterialRunEnabled
        << ",\"transform_cache\":" << g_townTransformCacheEnabled << ",\"early_depth_main\":" << g_townEarlyDepthEnabled
        << ",\"early_depth_reflection\":" << g_townReflectionEarlyDepthEnabled
        << ",\"shared_surface\":" << g_townSharedSurfaceEnabled << ",\"static_opening_batch\":" << g_townStaticOpeningBatchEnabled
        << ",\"shadow_texel_snap\":" << TownShadowSnap::requested << '}';
    out << ",\"regions\":[";
    for (unsigned i=0;i<passCount;++i)
    {
        if (i) out << ',';
        out << "{\"id\":" << i << ",\"name\":\"" << names[i] << "\",\"valid\":" << runtime.valid[i]
            << ",\"pending\":" << runtime.pending[i] << ",\"selected_but_not_executed\":" << runtime.missed[i] << '}';
    }
    out << "],\"samples\":[\n";
    for (unsigned i=0;i<runtime.count;++i)
    {
        if (i) out << ",\n";
        const auto& s=runtime.samples[i]; const auto& p=s.statistics;
        out << "{\"frame\":" << s.frame << ",\"pass_id\":" << s.pass << ",\"pass\":\"" << names[s.pass]
            << "\",\"gpu_timing_available\":" << (timedRegions ? "true" : "false")
            << ",\"render_source_frame\":" << s.renderSourceFrame
            << ",\"stable_wall_seconds\":" << s.stableWallSeconds
            << ",\"target_width\":" << s.width << ",\"target_height\":" << s.height
            << ",\"target_sample_count\":" << s.sampleCount << ",\"cpu_submission_ms\":" << s.cpuMs
            << ",\"gpu_region_ms\":" << s.gpuMs << ",\"timestamp_begin\":" << s.start
            << ",\"timestamp_end\":" << s.end << ",\"timestamp_frequency\":" << s.frequency
            << ",\"disjoint\":false,\"town_submitted_draws\":" << s.townDraws
            << ",\"town_submitted_triangles\":" << s.townTriangles << ",\"game_time\":" << s.gameTime
            << ",\"utc_epoch_s\":" << std::setprecision(17) << s.utcEpoch << std::setprecision(12)
            << ",\"game_clock_s\":" << s.gameClock << ",\"fixed_environment\":" << s.fixedEnvironment
            << ",\"world_frozen\":" << s.worldFrozen << ",\"simulation_steps\":" << s.simulationSteps
            << ",\"environment_field\":[" << s.environmentField.coverage << ',' << s.environmentField.moisture
            << ',' << s.environmentField.convection << ',' << s.environmentField.instability << ']'
            << ",\"eye\":[" << s.eye.x << ',' << s.eye.y << ',' << s.eye.z << ']'
            << ",\"IAVertices\":" << p.IAVertices << ",\"IAPrimitives\":" << p.IAPrimitives
            << ",\"VSInvocations\":" << p.VSInvocations << ",\"GSInvocations\":" << p.GSInvocations
            << ",\"GSPrimitives\":" << p.GSPrimitives << ",\"CInvocations\":" << p.CInvocations
            << ",\"CPrimitives\":" << p.CPrimitives << ",\"PSInvocations\":" << p.PSInvocations
            << ",\"HSInvocations\":" << p.HSInvocations << ",\"DSInvocations\":" << p.DSInvocations
            << ",\"CSInvocations\":" << p.CSInvocations << ",\"viewports\":[";
        for (UINT v=0;v<s.viewportCount;++v)
        {
            if (v) out << ','; const auto& vp=s.viewports[v];
            out << '[' << vp.TopLeftX << ',' << vp.TopLeftY << ',' << vp.Width << ',' << vp.Height
                << ',' << vp.MinDepth << ',' << vp.MaxDepth << ']';
        }
        out << "],\"reflection_order\":{\"enabled\":" << s.reflectionOrderEnabled
            << ",\"revision\":" << s.reflectionOrderRevision
            << ",\"effective\":" << (s.reflectionOrderEnabled && s.reflectionOrder.moved != 0)
            << ",\"calls\":" << s.reflectionOrder.calls << ",\"objects\":" << s.reflectionOrder.eligibleObjects
            << ",\"barriers\":" << s.reflectionOrder.barriers << ",\"skipped\":" << s.reflectionOrder.skipped
            << ",\"groups\":" << s.reflectionOrder.groups << ",\"clusters\":" << s.reflectionOrder.clusters
            << ",\"moved\":" << s.reflectionOrder.moved << ",\"fallback_runs\":" << s.reflectionOrder.fallbackRuns
            << ",\"pass_rejected\":" << s.reflectionOrder.passRejected << ",\"cpu_ms\":" << s.reflectionOrder.cpuMs << '}';
        if(TownPixelCostProbe::requested)
        {
            out << ",\"pixel_cost_probe\":";TownPixelCostProbe::WriteSample(out,s.pixelProbe);
            out << ",\"sample_binding_evidence\":\"expected_source_state_matched_to_prewarm_actual_audit\",\"single_factor_binding_proof_complete\":false";
            const auto b0File="pixel_sample_b0_"+std::to_string(s.renderSourceFrame)+"_"+std::to_string(s.pass)+".bin";
            TownPixelCostProbe::WriteSceneInputs(runtime.directory/b0File,s.pixelProbe);
            out<<",\"scene_input_file\":";TownPixelCostProbe::Quote(out,b0File);
            out << ",\"pixel_path_evidence\":" << (s.pixelPathEvidence.empty()?"null":s.pixelPathEvidence)
                << ",\"whole_pass_latest_async\":{\"source_render_frame\":" << s.latestWholePass.sourceFrame
                << ",\"same_hardware_sample_frame\":false,\"available\":" << (s.latestWholePass.hasResult&&s.latestWholePass.hasTiming&&s.latestWholePass.executed?"true":"false")
                << ",\"gpu_ms\":";
            if(s.latestWholePass.hasResult&&s.latestWholePass.hasTiming&&s.latestWholePass.executed)out<<s.latestWholePass.ms;else out<<"null";
            out<<'}';
        }
        out << ",\"view_projection\":[";
        for (unsigned row=0;row<4;++row) for (unsigned col=0;col<4;++col)
        { if (row || col) out << ','; out << s.viewProjection.m[row][col]; }
        out << "]}";
    }
    out << "\n]}\n"; out.close(); if (!out) runtime.ioFailed=true;
    if(TownPixelCostProbe::requested){TownPixelCostProbe::WriteMaterials(runtime.directory);TownPixelCostProbe::WriteAudit(runtime.directory);}
}
inline void Finish(const char* status)
{
    if (!requested || runtime.done) return;
    runtime.done=true; runtime.status=status; runtime.selected=-1;
    for (auto& slot:runtime.slots)
    {
        if (slot.pending) { ++runtime.discarded; --runtime.pending[slot.sample.pass]; }
        slot={}; // Release ended queries; never wait for or reuse pending work.
    }
    WriteReport();
}
inline void ResetDevice()
{
    if (requested && runtime.entered && !runtime.done) Finish("resize_or_device_reset");
}
inline bool Scope()
{
    return (targetRequested ? TargetTownIsland() >= 0 &&
        (g_game.mode == PlayerMode::IslandWalk || g_game.mode == PlayerMode::ShipSteering || g_game.mode == PlayerMode::DeckWalk) :
        g_townGameplayTestActive && TownQualityAppliesToCurrentGoldenwake()) &&
        !g_game.pauseMenuOpen && !g_townVisualLab.enabled && !g_townWorldLightLab.enabled &&
        !g_goldenwakeWalkLab.enabled && g_game.debugCloudDiagnosticView == 0;
}
inline void InitializeReport()
{
    if (runtime.initialized) return;
    runtime.initialized=true; runtime.environment=EnvironmentSnapshot();
    runtime.directory=TownPerformanceDirectory(); WriteReport();
}
inline const char* HudStatus()
{
    if (runtime.ioFailed) return "REPORT WRITE FAILED";
    if (!runtime.entered && !runtime.done) return targetRequested ? "WAITING FOR TEMPORARY TOWN VIEW" : "WAITING - PRESS F3 TO ARM";
    // The small HUD font supports uppercase ASCII. Keep machine report keys
    // unchanged and translate only the visible status line.
    static std::array<char, 96> label{};
    size_t i = 0;
    for (; runtime.status[i] && i + 1 < label.size(); ++i)
    {
        const char c = runtime.status[i];
        label[i] = c == '_' ? ' ' : (c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c);
    }
    label[i] = '\0';
    return label.data();
}
inline void RequestArm()
{
    // One arm per process. Invalid scope does not consume that opportunity.
    if (!requested || runtime.done || runtime.entered || !Scope()) return;
    if(TownPixelCostProbe::requested && (!TownPixelCostProbe::ready || !TownPixelCostProbe::AuditReady()))return;
    InitializeReport();
    if (!g_townPerfEnabled) { Finish("town_perf_counters_required"); return; }
    if (targetRequested && TownEnvironmentFlag(L"PIRATEDX_TOWN_PIPELINE_STATISTICS",false))
    { Finish("target_and_legacy_modes_conflict"); return; }
    if (TownEnvironmentFlag(L"PIRATEDX_TOWN_WATER_OCCLUSION_QUERY",false) ||
        TownEnvironmentFlag(L"PIRATEDX_TOWN_WATER_PREDICATION",false))
    { Finish("conflicting_query_or_capture_process"); return; }
    runtime.entered=true; runtime.armFrame=runtime.frame;runtime.armRenderSourceFrame=TownGraphicsSettings::frame;
    runtime.startedAt=TownPerfClock::now(); runtime.device=g_renderer.device.Get();
    runtime.stableSince=runtime.startedAt;
    runtime.anchor=CurrentView(); runtime.anchorValid=true; runtime.stableFrames=0;
    runtime.status="warming_up"; WriteReport();
}
inline void Poll()
{
    for (auto& slot:runtime.slots)
    {
        if (!slot.pending || slot.sample.frame >= runtime.frame) continue;
        if (runtime.frame-slot.sample.frame > 240 ||
            TownPerfClock::now()-slot.issuedAt > std::chrono::seconds(10))
        { Finish("query_timeout"); return; }
        auto& s=slot.sample;
        D3D11_QUERY_DATA_TIMESTAMP_DISJOINT disjoint{};
        const UINT flags=D3D11_ASYNC_GETDATA_DONOTFLUSH;
        const HRESULT a=g_renderer.context->GetData(slot.statistics.Get(),&s.statistics,sizeof(s.statistics),flags);
        const HRESULT b=timedRegions ? g_renderer.context->GetData(slot.begin.Get(),&s.start,sizeof(s.start),flags) : S_OK;
        const HRESULT c=timedRegions ? g_renderer.context->GetData(slot.end.Get(),&s.end,sizeof(s.end),flags) : S_OK;
        const HRESULT d=ownsGpuTimers ? g_renderer.context->GetData(slot.disjoint.Get(),&disjoint,sizeof(disjoint),flags) : S_OK;
        if (FAILED(a)||FAILED(b)||FAILED(c)||FAILED(d)) { Finish("query_read_error"); return; }
        if (a!=S_OK||b!=S_OK||c!=S_OK||d!=S_OK) continue;
        if(TownPixelCostProbe::requested)
        {
            const auto frequency=TownPixelCostProbe::resolvedFrameFrequency.find(s.renderSourceFrame);
            if(frequency==TownPixelCostProbe::resolvedFrameFrequency.end())continue;
            disjoint=frequency->second;
        }
        slot.pending=false; --runtime.pending[s.pass];
        if (timedRegions && (disjoint.Disjoint || !disjoint.Frequency || s.end<s.start)) { ++runtime.invalid; continue; }
        s.frequency=disjoint.Frequency;
        s.gpuMs=timedRegions ? static_cast<double>(s.end-s.start)*1000.0/static_cast<double>(s.frequency) : 0.0;
        runtime.samples[runtime.count++]=s; ++runtime.valid[s.pass];
    }
    if (runtime.count==kSamples*passCount) Finish("complete");
}
inline void BeginFrame()
{
    if (!requested || runtime.done) return;
    ++runtime.frame;
    InitializeReport();
    if(TownPixelCostProbe::requested && TownPixelCostProbe::failed){Finish(TownPixelCostProbe::reason);return;}
    if (targetRequested && !runtime.entered && Scope() && GetForegroundWindow()==g_renderer.hwnd) RequestArm();
    if (!runtime.entered) return; // F3 starts both the warmup and the deadline.
    if (runtime.selected>=0 && !runtime.frameIssued) ++runtime.missed[static_cast<unsigned>(runtime.selected)];
    runtime.selected=-1; runtime.frameIssued=false;
    if (!Scope()) { if (runtime.entered) Finish("scope_exit"); return; }
    if (!g_townPerfEnabled) { Finish("town_perf_counters_required"); return; }
    if (runtime.ioFailed) { Finish("report_write_failed"); return; }
    if (!g_renderer.context || !g_renderer.device || runtime.device!=g_renderer.device.Get())
    { Finish("device_changed"); return; }
    if (FAILED(g_renderer.device->GetDeviceRemovedReason())) { Finish("device_removed"); return; }
    if (TownPerfClock::now()-runtime.startedAt>std::chrono::seconds(90)) { Finish("capture_timeout"); return; }
    const auto view=CurrentView();
    const bool stationary=!g_townGameplayTestAutoWalk && GetForegroundWindow()==g_renderer.hwnd;
    if (!stationary || !runtime.anchorValid || !SameView(runtime.anchor,view))
    {
        if (runtime.issued) { Finish("view_or_quality_changed"); return; }
        runtime.anchor=view; runtime.anchorValid=true; runtime.stableFrames=0;
        runtime.stableSince=TownPerfClock::now();
        return;
    }
    Poll(); if (runtime.done) return;
    if (++runtime.stableFrames<=kWarmupFrames) return;
    if(targetRequested && TownPerfClock::now()-runtime.stableSince<std::chrono::seconds(30))return;
    if (runtime.issued>=72) { Finish("sample_attempt_limit"); return; }
    for (unsigned offset=0;offset<passCount;++offset)
    {
        const unsigned pass=(runtime.nextPass+offset)%passCount;
        if (runtime.valid[pass]+runtime.pending[pass]>=kSamples) continue;
        runtime.selected=static_cast<int>(pass); runtime.nextPass=(pass+1)%passCount; break;
    }
}
inline bool EnsureQueries(Slot& slot)
{
    if (slot.statistics && (!timedRegions || (slot.begin && slot.end && (!ownsGpuTimers || slot.disjoint)))) return true;
    const auto create=[&](D3D11_QUERY type,ComPtr<ID3D11Query>& query) {
        if (query) return true;
        const D3D11_QUERY_DESC desc{type,0}; return SUCCEEDED(g_renderer.device->CreateQuery(&desc,&query));
    };
    return create(D3D11_QUERY_PIPELINE_STATISTICS,slot.statistics) &&
        (!ownsGpuTimers || create(D3D11_QUERY_TIMESTAMP_DISJOINT,slot.disjoint)) &&
        (!timedRegions || (create(D3D11_QUERY_TIMESTAMP,slot.begin) && create(D3D11_QUERY_TIMESTAMP,slot.end)));
}
inline bool CaptureTarget(Sample& sample)
{
    ComPtr<ID3D11RenderTargetView> rtv; ComPtr<ID3D11DepthStencilView> dsv;
    g_renderer.context->OMGetRenderTargets(1,rtv.GetAddressOf(),dsv.GetAddressOf());
    ComPtr<ID3D11Resource> resource;
    if (rtv) rtv->GetResource(resource.GetAddressOf());
    else if (dsv) dsv->GetResource(resource.GetAddressOf());
    if (!resource) return false;
    ComPtr<ID3D11Texture2D> texture;
    if (FAILED(resource.As(&texture))) return false;
    D3D11_TEXTURE2D_DESC desc{}; texture->GetDesc(&desc);
    sample.width=desc.Width; sample.height=desc.Height; sample.sampleCount=desc.SampleDesc.Count;
    sample.viewportCount=static_cast<UINT>(sample.viewports.size());
    g_renderer.context->RSGetViewports(&sample.viewportCount,sample.viewports.data());
    return sample.width && sample.height && sample.viewportCount && sample.viewportCount<=sample.viewports.size();
}
class Region
{
public:
    Region(Pass pass, const XMMATRIX& view, const XMMATRIX* projection = nullptr)
    {
        const auto passId=static_cast<unsigned>(pass);
        if(TownPixelCostProbe::requested && TownPixelCostProbe::ready && passId<2 && !TownPixelCostProbe::audits[passId].done)
        {
            if(TownPixelCostProbe::collecting){TownPixelCostProbe::Fail("nested_state_audit");return;}
            auditPass_=passId;
            auto& audit=TownPixelCostProbe::audits[passId];audit.sourceFrame=TownGraphicsSettings::frame;
            TownPixelCostProbe::StartSample(audit.sample,passId,true);return;
        }
        if (!requested || runtime.done || runtime.selected!=static_cast<int>(pass) || runtime.frameIssued) return;
        if (runtime.inRegion) { Finish("nested_region"); return; }
        for (auto& slot:runtime.slots) if (!slot.pending) { slot_=&slot; break; }
        if (!slot_) { ++runtime.skippedBusy; return; }
        if (!EnsureQueries(*slot_)) { slot_=nullptr; Finish("query_creation_failed"); return; }
        auto& s=slot_->sample; s={};
        if (!CaptureTarget(s)) { slot_=nullptr; Finish("target_unavailable"); return; }
        s.frame=runtime.frame; s.renderSourceFrame=TownGraphicsSettings::frame; s.pass=static_cast<unsigned>(pass);
        if(TownPixelCostProbe::requested && (g_renderer.oceanGpuQueryActiveIndex<0 ||
            g_renderer.oceanGpuSourceFrames[g_renderer.oceanGpuQueryActiveIndex]!=s.renderSourceFrame))
        {slot_=nullptr;Finish("pixel_probe_missing_frame_disjoint");return;}
        s.eye=g_renderCameraPosition; s.gameTime=g_game.timeSeconds;
        s.stableWallSeconds=std::chrono::duration<double>(TownPerfClock::now()-runtime.stableSince).count();
        s.utcEpoch=std::chrono::duration<double>(std::chrono::system_clock::now().time_since_epoch()).count();
        s.gameClock=GameClockSeconds();s.fixedEnvironment=TownAboardEnvironment::Active();
        s.worldFrozen=g_game.debugCloudDiagnosticFrozen;s.simulationSteps=TownAboardEnvironment::simulationSteps;
        s.environmentField=g_game.localEnvironment.field;
        XMStoreFloat4x4(&s.viewProjection,projection ? view * *projection : view);
        draws_=g_townPerf.draws[s.pass]; triangles_=g_townPerf.triangles[s.pass];
        if(TownPixelCostProbe::requested)
        {
            TownPixelCostProbe::StartSample(s.pixelProbe,s.pass);
            s.latestWholePass=g_game.debugOceanGpuPassTimings[static_cast<size_t>(s.pass==0?OceanGpuPass::Opaque:OceanGpuPass::Reflection)];
        }
        runtime.frameIssued=true; runtime.inRegion=true; ++runtime.issued;
        runtime.status="collecting";
        // These timestamps enclose exactly this region's statistics query.
        if (ownsGpuTimers) g_renderer.context->Begin(slot_->disjoint.Get());
        if (timedRegions) g_renderer.context->End(slot_->begin.Get());
        g_renderer.context->Begin(slot_->statistics.Get());
        start_=TownPerfClock::now();
    }
    ~Region()
    {
        if(auditPass_<2)
        {
            auto& audit=TownPixelCostProbe::audits[auditPass_];TownPixelCostProbe::EndSample(audit.sample);
            if(audit.sample.unknown || !audit.sample.eligible){TownPixelCostProbe::Fail("prewarm_state_audit_failed");}
            TownPixelCostProbe::WriteAudit(TownPerformanceDirectory());return;
        }
        if (!slot_) return;
        auto& s=slot_->sample;
        s.cpuMs=std::chrono::duration<double,std::milli>(TownPerfClock::now()-start_).count();
        s.townDraws=g_townPerf.draws[s.pass]-draws_;
        s.townTriangles=g_townPerf.triangles[s.pass]-triangles_;
        g_renderer.context->End(slot_->statistics.Get());
        if (timedRegions) g_renderer.context->End(slot_->end.Get());
        if (ownsGpuTimers) g_renderer.context->End(slot_->disjoint.Get());
        if(TownPixelCostProbe::requested)
        {
            TownPixelCostProbe::EndSample(s.pixelProbe);
            s.pixelPathEvidence=TownPixelCostProbe::RuntimeEvidence(s.pass);
        }
        slot_->pending=true; slot_->issuedAt=TownPerfClock::now(); ++runtime.pending[s.pass];
        if (s.pass == static_cast<unsigned>(Pass::Reflection))
        {
            s.reflectionOrderEnabled = TownReflectionOrder::enabled;
            s.reflectionOrderRevision = TownReflectionOrder::revision;
            s.reflectionOrder = TownReflectionOrder::counts;
        }
        runtime.inRegion=false;
    }
    Region(const Region&)=delete;
    Region& operator=(const Region&)=delete;
private:
    unsigned auditPass_=3;
    Slot* slot_=nullptr;
    TownPerfClock::time_point start_{};
    uint64_t draws_=0,triangles_=0;
};
// Defined after runtime: exits before runtime destruction, using only owned CPU data.
struct ExitReport { ~ExitReport() { if (requested && runtime.initialized && !runtime.done) Finish("process_exit"); } };
inline ExitReport exitReport;
}

namespace TownPixelCostProbe
{
inline void BeginFrame()
{
    if(!requested)return;
    if(failed){ready=false;return;}
    const bool wasReady=ready;
    ready=!failed && TownAboardEnvironment::Active() && TownPipelineStatistics::TargetTownIsland()>=0 &&
        TownSeaViewGoldenwakeOptimizationScope() && TownPipelineStatistics::Scope() &&
        g_townMaterialDiagnostic==0 && g_game.debugCloudDiagnosticView==0 && !g_game.debugCloudDiagnosticFrozen &&
        GetForegroundWindow()==g_renderer.hwnd && !IsIconic(g_renderer.hwnd) &&
        g_game.townQuality==0 && g_game.debugOceanQuality==0;
    if(ready)reason="ready_post_base_color_material_lighting_tail";
    else if(wasReady)Fail("pixel_probe_scope_or_quality_changed");
}
}
