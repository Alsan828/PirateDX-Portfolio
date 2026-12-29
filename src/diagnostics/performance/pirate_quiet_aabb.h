#pragma once
// Included inside PiratePerformanceSuite after the protocol and render APIs.
// This worker owns its hidden window, temporary profile and captured GPU data.
// It never presents, synthesizes desktop input, changes other processes, or
// treats throttled frame intervals as game throughput.
#include "pirate_quiet_wave_aabb.h"
namespace Quiet
{
using namespace Detail;
inline unsigned warmupFrames=0,leg=0,legFrames=0,attempts=0;
inline bool initialized=false,frozen=false,legActive=false,paused=false,finished=false;
inline bool haveCamera=false,visualEqual=true,wakeEqual=true;
inline bool haveConditions=false;
inline uint64_t conditionHash=0;
inline unsigned cloudPath=0,cloudWidth=0,cloudHeight=0,cloudDivisor=0;
inline Clock::time_point nextFrame{},lastControlRead{},pausedAt{};
inline bool controlAllows=false;
inline std::string controlReason="not_sampled";
inline XMFLOAT4X4 cameraView{},cameraProjection{};
inline XMFLOAT3 cameraEye{};
inline uint64_t inputHash=0,outputHash=0;
inline std::array<uint64_t,4> nativeHashes{};
inline std::vector<unsigned char> baselinePixels;
struct Row {size_t index=0;unsigned leg=0,mask=0;uint64_t input=0,output=0;bool waveEnabled=false;uint64_t waveHash=0;};
inline std::vector<Row> rows;
inline void Event(const char* action,const std::string& reason)
{
    std::ofstream out(request.output/L"quiet_events.jsonl",std::ios::binary|std::ios::app);
    out.imbue(std::locale::classic());
    out<<"{\"wall_seconds\":"<<std::setprecision(12)<<Seconds(began)<<",\"action\":"<<Quote(action)
       <<",\"reason\":"<<Quote(reason)<<",\"attempt\":"<<attempts<<",\"leg\":"<<leg
       <<",\"source_frame\":"<<TownGraphicsSettings::frame<<"}\n";
    if(!out)throw std::runtime_error("Quiet control event could not be recorded");
}
inline const char* LegName(unsigned n){static const char* names[]{"A1","A2","B1","B2"};return names[std::min(n,3u)];}
inline void ResetHistories()
{
    g_renderer.cloudHistoryValid=false;CloudVolume::valid=false;CloudVolume::lightingHistoryValid=false;
    g_renderer.cloudTemporalFrameIndex=0;
}
inline void BeginLeg()
{
    const bool candidate=!WaveShapeMode()&&leg>=2;
    if(WaveShapeMode())ApplyWaveParameters(leg);
    PirateVisualEquivalentCandidates::SetEnabled(candidate);
    ShipWakeRender::smallTileDedupEnabled=candidate;
    ShipWakeRender::resources.tileMembership.clear();
    ResetHistories();legFrames=0;legActive=true;
    Event("leg_started",LegName(leg));
}
inline bool ControlAllows()
{
    const auto now=Clock::now();
    if(lastControlRead!=Clock::time_point{}&&std::chrono::duration<double>(now-lastControlRead).count()<.2)return controlAllows;
    lastControlRead=now;controlAllows=false;controlReason="control_unavailable";
    try{
        const auto path=CheckedPath((request.output.parent_path()/L"quiet_control.json").u8string());
        const auto age=fs::file_time_type::clock::now()-fs::last_write_time(path);
        if(age<std::chrono::seconds(-1)||age>std::chrono::seconds(5)){controlReason="heartbeat_stale";return false;}
        auto text=Read(path);auto fields=Reader{text}.Parse();
        if(Str(fields,"schema")!="piratedx-quiet-control-v1"||Str(fields,"run_id")!=request.run||Str(fields,"owner_token")!=request.owner){controlReason="control_identity_mismatch";return false;}
        const bool allow=Bool(fields,"allow_work");Str(fields,"heartbeat_utc");controlReason=Str(fields,"reason");
        controlAllows=allow&&fields.empty();
        if(!fields.empty())controlReason="unknown_control_field";
    }catch(const std::exception& error){controlReason=std::string("control_read_failed: ")+error.what();}
    return controlAllows;
}
inline void WriteReport()
{
    if(finished)return;finished=true;
    std::ofstream csv(request.output/L"quiet_aabb.csv",std::ios::binary);
    csv.imbue(std::locale::classic());csv<<std::setprecision(12);
    csv<<"attempt,leg,source_frame,candidate_mask,valid,wake_input_hash,wake_output_hash,render_cpu_ms,wake_cpu_ms,wake_particles_cpu_ms,wake_indices_cpu_ms,post_cpu_ms,ocean_gpu_ms,cloud_gpu_ms,frame_gpu_ms";
    if(WaveShapeMode())csv<<",wave_enabled,wave_parameter_hash";
    csv<<'\n';
    size_t validRows=0;
    if(PerformanceLog::capture)for(const auto& row:rows){
        const auto& frame=PerformanceLog::capture->frames.at(row.index);
        const bool valid=frame.cpuReady&&frame.cameraReady&&!frame.presentObserved&&
            frame.gpuFrame==PerformanceLog::GpuState::Valid&&frame.wake.observed&&frame.wake.updated&&
            frame.gpuState[size_t(OceanGpuPass::OceanNear)]==PerformanceLog::GpuState::Valid&&
            frame.gpuState[size_t(OceanGpuPass::CloudPipeline)]==PerformanceLog::GpuState::Valid&&
            frame.gpuState[size_t(OceanGpuPass::FrameTotal)]==PerformanceLog::GpuState::Valid;
        validRows+=valid?1:0;
        csv<<attempts<<','<<LegName(row.leg)<<','<<frame.source<<','<<row.mask<<','<<valid<<','<<row.input<<','<<row.output<<','
            <<frame.render<<','<<frame.renderCpu[size_t(PerformanceLog::RenderStage::Wake)]<<','
            <<frame.wake.details.particlesMs<<','<<frame.wake.details.indicesMs<<','
            <<frame.renderCpu[size_t(PerformanceLog::RenderStage::Post)];
        for(auto pass:{OceanGpuPass::OceanNear,OceanGpuPass::CloudPipeline,OceanGpuPass::FrameTotal}){
            csv<<',';if(frame.gpuState[size_t(pass)]==PerformanceLog::GpuState::Valid)csv<<frame.gpu[size_t(pass)];
        }
        if(WaveShapeMode())csv<<','<<row.waveEnabled<<','<<row.waveHash;
        csv<<'\n';
    }
    csv.flush();if(!csv)throw std::runtime_error("Quiet AABB CSV could not be saved");
    const bool complete=leg==4&&rows.size()==size_t(request.quietSampleFrames)*4&&failure.empty();
    const bool masksMatch=std::all_of(rows.begin(),rows.end(),[](const Row& row){return row.mask==(WaveShapeMode()?0u:(row.leg<2?0u:15u));});
    const bool equivalent=!WaveShapeMode()&&complete&&visualEqual&&wakeEqual&&masksMatch&&validRows==rows.size();
    std::array<uint64_t,4> waveOutputHashes{};std::array<bool,4> waveOutputSeen{};
    bool repeatWakeEqual=true,waveParametersMatch=true;
    if(WaveShapeMode())for(const auto& row:rows) {
        if(row.leg>=4){waveParametersMatch=false;continue;}
        if(!waveOutputSeen[row.leg]){waveOutputHashes[row.leg]=row.output;waveOutputSeen[row.leg]=true;}
        else repeatWakeEqual=repeatWakeEqual&&waveOutputHashes[row.leg]==row.output;
        const auto expected=WaveParameters(row.leg>=2);
        waveParametersMatch=waveParametersMatch&&row.waveEnabled==expected.enabled&&
            row.waveHash==WaveParameterHash(expected)&&row.waveHash==legWaveHashes[row.leg];
    }
    if(WaveShapeMode())for(unsigned n=0;n<4;++n)
        waveParametersMatch=waveParametersMatch&&waveOutputSeen[n]&&
            OceanWaveTuning::Same(legWaveParameters[n],WaveParameters(n>=2));
    repeatWakeEqual=repeatWakeEqual&&waveOutputHashes[0]==waveOutputHashes[1]&&waveOutputHashes[2]==waveOutputHashes[3];
    const bool abVisualChanged=nativeHashes[0]!=nativeHashes[2];
    const bool comparisonPassed=WaveShapeMode()&&complete&&CrestInputPreserved()&&abVisualChanged&&repeatVisualEqual&&repeatWakeEqual&&
        masksMatch&&waveParametersMatch&&validRows==rows.size();
    routeCompleted=complete;
    std::ofstream out(request.output/L"quiet_result.json",std::ios::binary);
    out<<"{\"schema\":\"piratedx-quiet-aabb-result-v1\",\"run_id\":"<<Quote(request.run)
       <<",\"owner_token\":"<<Quote(request.owner)<<",\"completed\":"<<(complete?"true":"false")
       <<",\"visual_equal\":"<<(complete&&visualEqual?"true":"false")
       <<",\"wake_equal\":"<<(complete&&wakeEqual?"true":"false")<<",\"attempts\":"<<attempts
       <<",\"equivalence_passed\":"<<(equivalent?"true":"false")
       <<",\"sample_frames\":"<<request.quietSampleFrames<<",\"valid_frames\":"<<validRows
       <<",\"leg_native_hashes\":[";
    for(unsigned i=0;i<4;++i){if(i)out<<',';out<<Quote(std::to_string(nativeHashes[i]));}
    out<<']';
    if(WaveShapeMode()) {
        out<<",\"variant_id\":\"wave_shape_v1\",\"wave_b_preset\":\"layered_crests_v1\",\"wave_parameters\":{\"A\":"
           <<WaveParameterJson(WaveParameters(false))<<",\"B\":"<<WaveParameterJson(WaveParameters(true))<<"},\"leg_wave_parameters\":[";
        for(unsigned n=0;n<4;++n){if(n)out<<',';out<<WaveParameterJson(legWaveParameters[n]);}
        out<<"],\"leg_wave_parameter_hashes\":[";
        for(unsigned n=0;n<4;++n){if(n)out<<',';out<<Quote(std::to_string(legWaveHashes[n]));}
        out<<"],\"repeat_visual_equal\":"<<(complete&&repeatVisualEqual?"true":"false")
           <<",\"repeat_wake_equal\":"<<(complete&&repeatWakeEqual?"true":"false")
           <<",\"ab_visual_changed\":"<<(complete&&abVisualChanged?"true":"false")
           <<",\"comparison_passed\":"<<(comparisonPassed?"true":"false");
        WriteCrestInputReport(out,complete);
    }
    out<<",\"hidden\":"<<(!IsWindowVisible(g_renderer.hwnd)?"true":"false")
       <<",\"audio_initialized\":"<<(g_audio.initialized?"true":"false")
       <<",\"cpu_priority_class\":"<<GetPriorityClass(GetCurrentProcess())
       <<",\"width\":1920,\"height\":1080,\"max_render_hz\":2,\"fixed_simulation_dt\":0.0166666666666667,"
          "\"presented\":false,\"normal_fps_measured\":false,\"frozen_snapshot\":true,"
          "\"visual_check\":\"Exact worker backbuffer bytes at matching temporal frame; A/A drift fails equivalence. No desktop capture.\","
          "\"failure\":"<<(failure.empty()?"null":Quote(failure))<<"}\n";
    out.flush();if(!out)throw std::runtime_error("Quiet AABB result could not be saved");
}
inline void Drain()
{
    if(g_renderer.context)ResolveOceanGpuQueries(g_game.timeSeconds);
    PerformanceLog::EndCpuFrame(Clock::now());
    if(PerformanceLog::phase==PerformanceLog::Phase::Ready||PerformanceLog::phase==PerformanceLog::Phase::Failed){
        exportComplete=PerformanceLog::phase==PerformanceLog::Phase::Ready;
        if(!exportComplete&&failure.empty())failure="Quiet raw-log export failed";
        WriteReport();Finish();
    }
}
inline bool BudgetReady()
{
    try{
        PollCancel();if(exitRequested)return false;
        if(Seconds(began)>request.timeout){Stop("Quiet worker wall-clock deadline exceeded");if(exitRequested)return false;}
        if(stage==Stage::Draining){Drain();Sleep(20);return false;}
        if(!ControlAllows()){
            if(!paused){paused=true;pausedAt=Clock::now();Event("paused",controlReason);}
            Sleep(50);return false;
        }
        if(paused){
            paused=false;Event("resumed",controlReason);
            // Reject the complete interrupted round, not merely its slow frames.
            // Raw recorder data remains available, but no cross-pause pair is certified.
            if(frozen&&legActive){leg=0;rows.clear();nativeHashes={};baselinePixels.clear();visualEqual=wakeEqual=true;
                ++attempts;candidatePixels.clear();repeatVisualEqual=true;legWaveParameters={};legWaveHashes={};BeginLeg();}
        }
        if(Clock::now()<nextFrame){Sleep(20);return false;}
        nextFrame=Clock::now()+std::chrono::milliseconds(500);
        return true;
    }catch(const std::exception& error){Fail(error.what());return false;}
}
inline void NativePixels()
{
    ComPtr<ID3D11Texture2D> source,staging;
    ThrowIfFailed(g_renderer.swapChain->GetBuffer(0,IID_PPV_ARGS(&source)),"Quiet backbuffer unavailable");
    D3D11_TEXTURE2D_DESC desc{};source->GetDesc(&desc);
    if(desc.Width!=1920||desc.Height!=1080||desc.SampleDesc.Count!=1||
       (desc.Format!=DXGI_FORMAT_R8G8B8A8_UNORM&&desc.Format!=DXGI_FORMAT_B8G8R8A8_UNORM))
        throw std::runtime_error("Quiet native image differs from the 1080p contract");
    desc.Usage=D3D11_USAGE_STAGING;desc.BindFlags=0;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;desc.MiscFlags=0;
    ThrowIfFailed(g_renderer.device->CreateTexture2D(&desc,nullptr,&staging),"Quiet readback allocation failed");
    g_renderer.context->CopyResource(staging.Get(),source.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    ThrowIfFailed(g_renderer.context->Map(staging.Get(),0,D3D11_MAP_READ,0,&mapped),"Quiet readback failed");
    struct Unmap {ID3D11Texture2D* texture;~Unmap(){g_renderer.context->Unmap(texture,0);}} unmap{staging.Get()};
    std::vector<unsigned char> pixels(size_t(desc.Width)*desc.Height*4);
    for(UINT y=0;y<desc.Height;++y)std::memcpy(pixels.data()+size_t(y)*desc.Width*4,
        static_cast<const unsigned char*>(mapped.pData)+size_t(y)*mapped.RowPitch,size_t(desc.Width)*4);
    nativeHashes[leg]=CloudComparison::Hash(14695981039346656037ull,pixels.data(),pixels.size());
    if(WaveShapeMode()) {
        if(leg==1)repeatVisualEqual=repeatVisualEqual&&(pixels==baselinePixels);
        if(leg==2)candidatePixels=pixels;
        if(leg==3)repeatVisualEqual=repeatVisualEqual&&(pixels==candidatePixels);
    }
    if(leg==0)baselinePixels=std::move(pixels);else visualEqual=visualEqual&&(pixels==baselinePixels);
}
inline void BeforeSimulation()
{
    try{
        if(stage==Stage::Waiting){
            if(g_deferredLaunchPlan.kind!=DeferredLaunchKind::None||g_startupLoading.active||g_game.flow!=GameFlow::Playing)return;
            g_game.debugOceanQuality=0;PirateGraphics::workbench.dx11VerticalSync=false;PirateGraphics::dx11PresentSyncInterval=0;
            g_game.debugTimeScale=1;PirateGraphics::workbench.freezeDaylight=false;
            PirateVisualEquivalentCandidates::SetEnabled(false);ShipWakeRender::smallTileDedupEnabled=false;
            if(WaveShapeMode()){OceanWaveTuning::settings=WaveParameters(false);OceanWaveTuning::Commit(g_game.timeSeconds,true);}
            InitializeNaturalConditions();EnterShipSteering();
            if(g_game.mode!=PlayerMode::ShipSteering)throw std::runtime_error("Quiet normal-sailing helm was not available");
            g_game.debugFpsVisible=false;g_game.debugPanelOpen=false;PirateGraphics::workbench.compact=false;
            g_game.debugWindVisualAnimationPaused=false;g_game.debugCloudDiagnosticFrozen=false;
            throttle=1;rudder=0;stage=Stage::Warming;initialized=true;routeStarted=true;
            Event("sailing_warmup","fixed_60_hz_simulation_at_max_2_hz_submission");
        }
        if(!initialized)return;
        if(SceneRenderWidth()!=1920||SceneRenderHeight()!=1080||g_game.debugOceanQuality!=0||
           g_game.worldSeed!=request.seed||g_game.flow!=GameFlow::Playing||g_game.shipBattleActive||
           g_game.pauseMenuOpen||g_game.playerHealth<=0||IsWindowVisible(g_renderer.hwnd)||
           GetForegroundWindow()==g_renderer.hwnd||g_audio.initialized)
            throw std::runtime_error("Quiet worker lost hidden 1080p High ordinary-sailing conditions");
        if(frozen&&!legActive&&PerformanceLog::phase==PerformanceLog::Phase::Recording)BeginLeg();
    }catch(const std::exception& error){Fail(error.what());}
}
inline void AfterFrame()
{
    try{
        if(!initialized||stage==Stage::Draining)return;
        if(!frozen){
            if(++warmupFrames<request.quietWarmupFrames)return;
            if(ShipWake::state.particles.size()<100)throw std::runtime_error("Quiet sailing did not develop a real wake");
            std::snprintf(PerformanceLog::captureLabel,sizeof(PerformanceLog::captureLabel),"quiet_aabb_v1");
            PerformanceLog::Start();
            if(PerformanceLog::phase!=PerformanceLog::Phase::Warmup||!PerformanceLog::capture)
                throw std::runtime_error("Quiet raw recorder did not start");
            startedLogger=true;PerformanceLog::capture->root=request.output;PerformanceLog::capture->requestedSeconds=request.timeout;
            frozen=true;throttle=rudder=0;stage=Stage::Capturing;++attempts;
            g_game.debugCloudDiagnosticFrozen=true;g_game.debugShipWakeMapFrozen=true;g_game.debugWindVisualAnimationPaused=true;
            ShipWakeRender::forceComparisonRebuild=true;inputHash=PerformanceAbba::InputHash();
            Event("snapshot_ready","wake_particles="+std::to_string(ShipWake::state.particles.size()));
            return;
        }
        if(!legActive)return;
        ++legFrames;
        if(legFrames<=16)return;
        if(!PerformanceLog::capture||PerformanceLog::capture->frames.empty())throw std::runtime_error("Quiet sample has no source frame");
        const auto& frame=PerformanceLog::capture->frames.back();
        if(rows.empty()){cloudPath=frame.cloudPath;cloudWidth=frame.cloudWidth;cloudHeight=frame.cloudHeight;cloudDivisor=frame.cloudDivisor;}
        else if(frame.cloudPath!=cloudPath||frame.cloudWidth!=cloudWidth||frame.cloudHeight!=cloudHeight||frame.cloudDivisor!=cloudDivisor)
            throw std::runtime_error("Quiet cloud render path or effective resolution changed");
        const auto currentInput=PerformanceAbba::InputHash(),currentOutput=PerformanceAbba::OutputHash();
        if(currentInput!=inputHash)throw std::runtime_error("Quiet frozen wake input changed");
        if(rows.empty())outputHash=currentOutput;else wakeEqual=wakeEqual&&currentOutput==outputHash;
        bool waveEnabled=false;uint64_t waveHash=0;
        if(WaveShapeMode()) {
            const auto waveFrame=OceanWaveTuning::Resolve(g_game.timeSeconds);
            waveEnabled=waveFrame.to.values.enabled;waveHash=WaveParameterHash(waveFrame.to.values);
            if(!OceanWaveTuning::Same(OceanWaveTuning::settings,legWaveParameters[leg])||
               !OceanWaveTuning::Same(waveFrame.to.values,legWaveParameters[leg])||waveHash!=legWaveHashes[leg])
                throw std::runtime_error("Quiet wave parameters changed within a leg");
            const auto& water=OceanQuery::current;
            const float enabled=waveEnabled?1.0f:0.0f;
            if(g_game.scene!=SceneKind::WorldMap||!water.valid||water.time!=g_game.timeSeconds||
               water.tuningRevision!=waveFrame.revision||water.math.waveTuneBands.w!=enabled||
               water.math.waveTunePreviousBands.w!=enabled)
                throw std::runtime_error("Quiet rendered water did not apply the current wave leg");
        }
        rows.push_back({PerformanceLog::capture->frames.size()-1,leg,
            PirateVisualEquivalentCandidates::EnabledMask()|(ShipWakeRender::smallTileDedupEnabled?8u:0u),currentInput,currentOutput,waveEnabled,waveHash});
        if(legFrames==16+request.quietSampleFrames){
            // The readback and byte comparison are outside recorded CPU work.
            NativePixels();if(WaveShapeMode())ObserveCrestParticles(leg);++leg;
            if(leg==4){legActive=false;PerformanceLog::Stop("quiet_aabb_frames_complete");stage=Stage::Draining;}
            else BeginLeg();
        }
    }catch(const std::exception& error){Fail(error.what());}
}
}
inline bool QuietBudgetReady(){return !QuietBackground()||Quiet::BudgetReady();}
inline float QuietSimulationDelta(float realDelta){return QuietBackground()?(Quiet::frozen?0.f:1.f/60.f):realDelta;}
inline uint32_t QuietWorldSeed(uint32_t normalSeed){return QuietBackground()?Detail::request.seed:normalSeed;}
inline std::filesystem::path FailureLogPath(){return QuietBackground()?Detail::request.output/L"PirateDX_fatal_error.log":std::filesystem::path(L"PirateDX_fatal_error.log");}
inline void QuietPostConditions(const PostProcessConstantBuffer& constants)
{
    if(!QuietBackground()||!Quiet::legActive||Quiet::legFrames<16)return;
    auto key=constants;key.temporalParams0={};key.cloudVolumeReconstructionParams={0,0,0,constants.cloudVolumeReconstructionParams.w};
    key.previousViewProjection=XMMatrixIdentity();key.previousCloudAdvectionParams={};
    uint64_t hash=CloudComparison::Hash(14695981039346656037ull,&key,sizeof(key));
    auto settings=PerformanceLog::ReadSettings();
    for(auto index:{PerformanceLog::SettingIndex::candidate_reuse_main_sea,PerformanceLog::SettingIndex::candidate_omit_cloud_upload,
        PerformanceLog::SettingIndex::candidate_omit_crest_noise,PerformanceLog::SettingIndex::candidate_wake_small_tiles})settings[size_t(index)]=0;
    for(double value:settings)PerformanceAbba::Add(hash,value);
    PerformanceAbba::Add(hash,g_game.worldSeed);PerformanceAbba::Add(hash,g_game.weatherFieldRevision);
    PerformanceAbba::Add(hash,g_staticObjects.size());PerformanceAbba::Add(hash,g_dynamicObjects.size());PerformanceAbba::Add(hash,g_waterObjects.size());
    if(!Quiet::haveConditions){Quiet::conditionHash=hash;Quiet::haveConditions=true;}
    else if(hash!=Quiet::conditionHash)throw std::runtime_error("Quiet camera, weather, quality or scene constants changed");
}
inline void QuietLockCamera(XMMATRIX& view,XMMATRIX& projection,XMFLOAT3& eye)
{
    if(!QuietBackground()||!Quiet::frozen)return;
    if(!Quiet::haveCamera){XMStoreFloat4x4(&Quiet::cameraView,view);XMStoreFloat4x4(&Quiet::cameraProjection,projection);Quiet::cameraEye=eye;Quiet::haveCamera=true;}
    view=XMLoadFloat4x4(&Quiet::cameraView);projection=XMLoadFloat4x4(&Quiet::cameraProjection);eye=Quiet::cameraEye;
}
