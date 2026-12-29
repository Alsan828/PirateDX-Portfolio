#pragma once

// User-started rendering benchmark, not gameplay or a simulated timing test.
// The same 900 script frames are rendered by the real pipeline in A-A-B-B.
// No weapon update, collision, damage, particles, extra query or blocking readback.
// Requires CloudCutAabb::running declared before PerformanceLog.
namespace CloudCutAabb
{
using Clock=PerformanceLog::Clock;
inline constexpr unsigned WarmupFrames=120,SampleFrames=900,LegCount=4;
inline constexpr float ScriptHz=30.0f;
enum class Step { Warmup,Sample,Drain,Refocus,Export };
inline Step step=Step::Export;
struct Row { size_t row=0;unsigned leg=0,tick=0;bool sample=false;uint64_t inputHash=0;unsigned attempt=0;bool discarded=false; };
struct Shot { XMFLOAT3 start{},end{}; };
struct FocusInterruption {
    unsigned attempt=0,leg=0,tick=0;Step phase=Step::Warmup;std::string cause;
    UINT message=0;UINT64 parameter=0,source=0,beginWindow=0,endWindow=0,observedWindow=0;
    DWORD beginPid=0,endPid=0,observedPid=0;unsigned flags=0,endFlags=0,windowEventFlags=0;bool frameObserved=false,minimized=false;
};
inline std::vector<Row> rows;
inline std::vector<FocusInterruption> focusInterruptions;
inline std::array<Shot,5> shots{};
inline unsigned leg=0,tick=0,warmup=0,attempt=0;
inline int choice=0,selected=0; // cut, one native ray, both, fresh beam, trace-only layout
inline bool initialized=false,haveView=false,restored=true,complete=false;
inline bool savedCut=false,savedSingle=false,savedBeam=false,savedLayout=false,savedFrozen=false,savedWake=false,savedWind=false;
inline bool savedPanel=false,savedFps=false,savedCompact=false,savedPicking=false,savedSync=false;
inline UINT savedSyncInterval=0;
inline std::array<PirateAtmosphereCut::Scar,PirateAtmosphereCut::Capacity> savedScars{};
inline XMFLOAT2 savedAdvection{};
inline bool savedWindReady=false;
inline uint64_t savedEpoch=0;
inline float savedCutClock=0;
inline PirateBeamLight::Snapshot savedLight{};
inline XMFLOAT4X4 lockedView{},lockedProjection{};
inline XMFLOAT3 lockedEye{};
inline unsigned lockedWidth=0,lockedHeight=0,lockedDivisor=0,lockedPath=0;
inline uint64_t conditionHash=0;
inline size_t lastRow=PerformanceLog::kNoRow;
inline Clock::time_point began{},drainBegan{},refocusBegan{},refocusStable{};
inline std::shared_ptr<PerformanceLog::Session> session;
inline std::string status="Aim at clouds in the colossus test, then start",reason,path,error;

inline bool VariantB(){return leg>=2;}
inline bool WantCut(){return selected==3||selected==4||(VariantB()&&(selected==0||selected==2));}
inline bool WantSingle(){return selected==3||selected==4||(VariantB()&&(selected==1||selected==2));}
inline bool WantBeam(){return selected==4||(VariantB()&&selected==3);}
inline bool WantLayout(){return VariantB()&&selected==4;}
inline void ApplyVariant()
{
    g_game.debugCloudCutReconstructionCandidate=WantCut();g_game.debugCloudSingleNativeSample=WantSingle();
    g_game.debugCloudBeamReconstruction=WantBeam();
    g_game.debugCloudLayoutEmptySkip=WantLayout();
}
inline uint64_t Hash(uint64_t h,const void* data,size_t size)
{return CloudComparison::Hash(h,data,size);}
inline void ResetRenderHistory()
{
    g_renderer.cloudHistoryValid=false;g_renderer.cloudTemporalFrameIndex=0;
    CloudVolume::valid=false;CloudVolume::lightingHistoryValid=false;
    CloudVolume::readIndex=0;CloudVolume::historyJitter={};
    PirateAtmosphereCutDx11::previous={};PirateAtmosphereCutDx11::uploadedValid=false;
    PirateBeamLightDx11::previous={};PirateBeamLightDx11::pending={};
    PirateBeamLightDx11::previousEye={};PirateBeamLightDx11::pendingEye={};
    PirateBeamLightDx11::previousCone=PirateBeamLightDx11::pendingCone=0;
    PirateBeamLightDx11::pendingValid=false;PirateBeamLightDx11::uploadedValid=false;
}
inline void Restore()
{
    if(restored)return;
    g_game.debugCloudCutReconstructionCandidate=savedCut;
    g_game.debugCloudSingleNativeSample=savedSingle;
    g_game.debugCloudBeamReconstruction=savedBeam;
    g_game.debugCloudLayoutEmptySkip=savedLayout;
    g_game.debugCloudDiagnosticFrozen=savedFrozen;g_game.debugShipWakeMapFrozen=savedWake;
    g_game.debugWindVisualAnimationPaused=savedWind;g_game.debugPanelOpen=savedPanel;
    g_game.debugFpsVisible=savedFps;PirateGraphics::workbench.compact=savedCompact;
    PirateGraphics::workbench.picking=savedPicking;PirateGraphics::workbench.dx11VerticalSync=savedSync;
    PirateGraphics::flyCamera.look=false; // release transient input consumed during playback
    PirateGraphics::dx11PresentSyncInterval=savedSyncInterval;
    PirateAtmosphereCut::scars=savedScars;PirateAtmosphereCut::previousAdvection=savedAdvection;
    PirateAtmosphereCut::windReady=savedWindReady;PirateAtmosphereCut::epoch=savedEpoch;
    PirateAtmosphereCut::clock=savedCutClock;PirateBeamLight::current=savedLight;
    ResetRenderHistory();ResetGameKeys();
    PirateGraphics::flyCamera.rawX=PirateGraphics::flyCamera.rawY=0;
    restored=true;
}
inline void Cancel(const char* why)
{
    if(!running)return;
    complete=false;reason=why;status=why;
    PerformanceLog::Stop("cloud_cut_aabb_interrupted");step=Step::Export;
    Restore();running=false;
}
inline const char* StepName(Step value)
{
    switch(value){case Step::Warmup:return "warmup";case Step::Sample:return "sample";
    case Step::Drain:return "drain";case Step::Refocus:return "refocus";default:return "export";}
}
inline void RequestRefocus(const char* why,const PerformanceLog::Frame* frame=nullptr,UINT message=0,WPARAM parameter=0)
{
    if(!running)return;
    if(step==Step::Refocus){refocusStable={};return;}
    FocusInterruption event;event.attempt=attempt;event.leg=leg;event.tick=tick;event.phase=step;
    event.cause=why;event.message=message;event.parameter=static_cast<UINT64>(parameter);
    const HWND foreground=GetForegroundWindow();event.observedWindow=reinterpret_cast<UINT64>(foreground);
    GetWindowThreadProcessId(foreground,&event.observedPid);event.minimized=IsIconic(g_renderer.hwnd)!=FALSE;
    if(frame){event.frameObserved=true;event.source=frame->source;event.flags=frame->flags;
        event.beginWindow=frame->foregroundBeginWindow;event.endWindow=frame->foregroundEndWindow;
        event.beginPid=frame->foregroundBeginPid;event.endPid=frame->foregroundEndPid;
        event.endFlags=frame->foregroundEndFlags;event.windowEventFlags=frame->foregroundWindowEventFlags;}
    focusInterruptions.push_back(event);
    // Never retain the fast part of a disturbed run or mix A/B across retries.
    // Keep every raw row, but reject the entire four-leg attempt.
    for(auto& row:rows)if(row.attempt==attempt)row.discarded=true;
    step=Step::Refocus;refocusBegan=Clock::now();refocusStable={};lastRow=PerformanceLog::kNoRow;
    status="Focus changed: waiting for the game, then repeating all four AABB legs";
    if(attempt>=2)Cancel("Interrupted: focus retry limit reached; discarded attempts retained");
}
inline void RecoverAttempt()
{
    ++attempt;leg=tick=warmup=0;initialized=false;lastRow=PerformanceLog::kNoRow;
    ApplyVariant();
    step=Step::Warmup;refocusStable={};
    status="Foreground stable: restarting A-A-B-B with fresh warmup; old attempt excluded";
}
inline void Poll();
inline void Start()
{
    if(PirateGraphics::parameterComparisonHeld){status="End the manual parameter comparison before recording";return;}
    using namespace PerformanceLog;
    Poll();
    if(running||session||Busy()||PerformanceAbba::running||CloudComparison::running){status="Another recording or comparison is active";return;}
    if(PirateColossusTest::Control::Roaring()||PirateColossusTest::Control::Dismissing()){
        status="Wait for the transformation or dismissal animation to finish";return;
    }
    const unsigned forbidden=NotPlaying|Paused|Background|Diagnostic|GameplayMenu;
    if((CurrentFlags()&forbidden)||!PirateColossusTest::OwnsPlayer()||g_townVisualLab.enabled||
       PirateColossusTest::Beam::phase!=PirateColossusTest::Beam::Phase::Idle||
       g_game.debugWeatherPresetTransitionAlpha<.999f){status="Use the colossus form, release firing, and wait for stable weather";return;}
    if(!g_game.debugVolumetricCloudsEnabled||!g_game.debugCloudTemporalEnabled||g_game.debugCloudRawAtmosphere||
       g_game.debugCloudDiagnosticView!=0||g_game.debugCloudMorphologyView!=0||!g_game.debugCloudEdgeAA||
       !PirateGraphics::showcase.atmosphere||!PirateGraphics::showcase.clouds||!CloudVolume::UseSharedNativeTrace()||
       CloudVolume::RequestedDivisor()!=2){status="Enable half-resolution shaded clouds, contour AA, temporal reconstruction and shared native trace";return;}
    if(g_renderer.previousCloudLightning>.002f){status="Wait for the lightning flash to finish before freezing the scene";return;}
    savedCut=g_game.debugCloudCutReconstructionCandidate;savedSingle=g_game.debugCloudSingleNativeSample;
    savedBeam=g_game.debugCloudBeamReconstruction;
    savedLayout=g_game.debugCloudLayoutEmptySkip;
    savedFrozen=g_game.debugCloudDiagnosticFrozen;savedWake=g_game.debugShipWakeMapFrozen;
    savedWind=g_game.debugWindVisualAnimationPaused;savedPanel=g_game.debugPanelOpen;savedFps=g_game.debugFpsVisible;
    savedCompact=PirateGraphics::workbench.compact;savedPicking=PirateGraphics::workbench.picking;
    savedSync=PirateGraphics::workbench.dx11VerticalSync;savedSyncInterval=PirateGraphics::dx11PresentSyncInterval;
    savedScars=PirateAtmosphereCut::scars;savedAdvection=PirateAtmosphereCut::previousAdvection;
    savedWindReady=PirateAtmosphereCut::windReady;savedEpoch=PirateAtmosphereCut::epoch;
    savedCutClock=PirateAtmosphereCut::clock;savedLight=PirateBeamLight::current;
    PerformanceLog::Start();if(phase!=Phase::Warmup){status="Raw performance recording could not start";return;}
    session=capture;session->label="cloud_cut_aabb";session->requestedSeconds=1800;
    rows.clear();rows.reserve(LegCount*(WarmupFrames+SampleFrames));focusInterruptions.clear();attempt=0;
    selected=std::clamp(choice,0,3);
    leg=tick=warmup=0;lockedWidth=lockedHeight=lockedDivisor=lockedPath=0;conditionHash=0;
    haveView=initialized=complete=false;restored=false;step=Step::Warmup;
    reason.clear();path.clear();error.clear();lastRow=kNoRow;began=Clock::now();refocusBegan=refocusStable={};
    g_game.debugCloudDiagnosticFrozen=true;g_game.debugShipWakeMapFrozen=true;g_game.debugWindVisualAnimationPaused=true;
    ApplyVariant();
    g_game.debugFpsVisible=false;PirateGraphics::workbench.compact=false;PirateGraphics::workbench.picking=false;
    PirateGraphics::workbench.dx11VerticalSync=false;PirateGraphics::dx11PresentSyncInterval=0;
    ResetGameKeys();PirateGraphics::flyCamera.look=false;PirateGraphics::flyCamera.rawX=PirateGraphics::flyCamera.rawY=0;
    PirateAtmosphereCut::Reset();PirateBeamLight::Clear();ResetRenderHistory();
    running=true;status="AABB: fixed scene and camera; preparing identical cloud-cut playback";
}
inline void BeforeRender()
{
    Poll();if(!running)return;
    if(PerformanceLog::Seconds(Clock::now(),began)>1700){Cancel("Interrupted: benchmark timed out");return;}
    if(g_game.flow!=GameFlow::Playing||
       !PirateColossusTest::OwnsPlayer()||g_game.pauseMenuOpen||g_game.debugPanelOpen||!g_game.debugCloudDiagnosticFrozen||
       !g_game.debugShipWakeMapFrozen||!g_game.debugWindVisualAnimationPaused){Cancel("Interrupted: scene, panel or freeze changed");return;}
    const bool foreground=GetForegroundWindow()==g_renderer.hwnd&&!IsIconic(g_renderer.hwnd);
    if(step==Step::Refocus){
        if(foreground){
            if(refocusStable==Clock::time_point{})refocusStable=Clock::now();
            if(PerformanceLog::Seconds(Clock::now(),refocusStable)>=.5)RecoverAttempt();
        }else refocusStable={};
        if(step==Step::Refocus&&PerformanceLog::Seconds(Clock::now(),refocusBegan)>=10)
            Cancel("Interrupted: foreground did not return within 10 seconds; no focus was forced");
        return;
    }
    if(!foreground)RequestRefocus("before_render_foreground_changed");
}
inline void TagFrame()
{
    lastRow=PerformanceLog::kNoRow;if(!running)return;
    if(PerformanceLog::phase!=PerformanceLog::Phase::Warmup&&PerformanceLog::phase!=PerformanceLog::Phase::Recording){Cancel("Interrupted: raw recorder stopped");return;}
    if(PerformanceLog::activeRow==PerformanceLog::kNoRow)return;
    if(step==Step::Refocus){lastRow=PerformanceLog::activeRow;return;}
    if(!initialized){
        // Reset only when the first recorded frame of this leg exists. The
        // recorder's initial wall-clock warmup cannot give A extra history.
        PirateAtmosphereCut::Reset();PirateBeamLight::Clear();ResetRenderHistory();
        ApplyVariant();
        initialized=true;
    }
    lastRow=PerformanceLog::activeRow;
    if(step!=Step::Drain)rows.push_back({lastRow,leg,step==Step::Sample?tick:warmup,step==Step::Sample,0,attempt,false});
}
inline void Replay()
{
    PirateAtmosphereCut::scars={};PirateBeamLight::Clear();
    const float t=step==Step::Sample?static_cast<float>(tick)/ScriptHz:30.0f;
    PirateAtmosphereCut::clock=t;PirateAtmosphereCut::previousAdvection=g_game.atmosphericWind.lowCloud.advection;
    PirateAtmosphereCut::windReady=true;
    if(step==Step::Sample){
        for(unsigned i=0;i<shots.size();++i){
            const float fireAt=3.0f+3.0f*static_cast<float>(i),endAt=fireAt+.5f;
            if(t<fireAt||t>=endAt+PirateAtmosphereCut::Lifetime)continue;
            auto& scar=PirateAtmosphereCut::scars[i];scar.start=shots[i].start;scar.end=shots[i].end;
            scar.age=std::max(0.0f,t-endAt);scar.radius=PirateLeviathanBeamTuning::CloudCutRadius(PirateLeviathanBeamTuning::MaxRadius);
            scar.shot=static_cast<uint64_t>(i)+1;
            if(t<endAt)PirateBeamLight::Publish(scar.start,scar.end,PirateLeviathanBeamTuning::MaxRadius,1.0f);
        }
    }
    if(lastRow!=PerformanceLog::kNoRow&&step!=Step::Drain&&step!=Step::Refocus&&!rows.empty()){
        const auto cut=PirateAtmosphereCut::Read();const auto light=PirateBeamLight::Read();
        uint64_t h=Hash(14695981039346656037ull,&cut,sizeof(cut));h=Hash(h,&light,sizeof(light));rows.back().inputHash=h;
    }
}
inline void LockCamera(XMMATRIX& view,XMMATRIX& projection,XMFLOAT3& eye)
{
    if(!running)return;
    if(!haveView){
        XMStoreFloat4x4(&lockedView,view);XMStoreFloat4x4(&lockedProjection,projection);lockedEye=eye;
        const auto inverse=XMMatrixInverse(nullptr,view*projection);
        // Fixed screen directions produce repeated, separate visible cuts.
        // User aims the camera at clouds before starting; no collision query.
        static constexpr float uv[5][2]={{.5f,.40f},{.38f,.43f},{.62f,.43f},{.46f,.30f},{.56f,.34f}};
        for(unsigned i=0;i<shots.size();++i){
            const auto p=XMVector3TransformCoord(XMVectorSet(uv[i][0]*2-1,1-uv[i][1]*2,1,1),inverse);
            const auto direction=XMVector3Normalize(p-XMLoadFloat3(&eye));XMFLOAT3 d{};XMStoreFloat3(&d,direction);
            if(!PirateAtmosphereCut::Finite(d)){Cancel("Interrupted: invalid camera ray");return;}
            XMStoreFloat3(&shots[i].start,XMLoadFloat3(&eye)+direction*8.0f);
            XMStoreFloat3(&shots[i].end,XMLoadFloat3(&eye)+direction*PirateColossusTest::Beam::Range);
        }
        haveView=true;
    }
    view=XMLoadFloat4x4(&lockedView);projection=XMLoadFloat4x4(&lockedProjection);eye=lockedEye;
    Replay();
}
inline bool BeamEnabled(){return running&&PirateBeamLight::Read().endIntensity.w>0;}
inline void PostConditions(const PostProcessConstantBuffer& cb)
{
    if(!running||step==Step::Refocus||lastRow==PerformanceLog::kNoRow)return;
    auto key=cb;key.temporalParams0={};key.previousViewProjection=XMMatrixIdentity();key.previousCloudAdvectionParams={};
    key.cloudVolumeReconstructionParams={0,0,0,cb.cloudVolumeReconstructionParams.w};
    std::array<float,sizeof(key)/sizeof(float)> finite{};std::memcpy(finite.data(),&key,sizeof(key));
    for(float value:finite)if(!std::isfinite(value)){Cancel("Interrupted: non-finite cloud constants");return;}
    key.cloudDiagnosticParams.w=static_cast<float>(static_cast<unsigned>(cb.cloudDiagnosticParams.w)&~(8u|16u|8192u|16384u));
    uint64_t h=Hash(14695981039346656037ull,&key,sizeof(key));
    const auto settings=PerformanceLog::ReadSettings();
    for(size_t i=0;i<settings.size();++i){
        const auto name=PerformanceLog::kSettingNames[i];
        if(std::strcmp(name,"cloud_cut_reconstruction_candidate")&&std::strcmp(name,"cloud_single_native_sample")&&
           std::strcmp(name,"cloud_beam_reconstruction")&&std::strcmp(name,"cloud_layout_empty_skip"))h=Hash(h,&settings[i],sizeof(settings[i]));
    }
    h=Hash(h,&CloudVolume::lastLighting,sizeof(CloudVolume::lastLighting));
    if(!conditionHash)conditionHash=h;
    else if(conditionHash!=h){Cancel("Interrupted: weather, lighting, camera or rendering settings changed");return;}
    const unsigned actualFlags=static_cast<unsigned>(cb.cloudDiagnosticParams.w);
    if(bool(actualFlags&8192u)!=WantCut()||bool(actualFlags&16384u)!=WantSingle()||bool(actualFlags&8u)!=WantBeam()||
       bool(actualFlags&16u)!=WantLayout())
        Cancel("Interrupted: candidate flags did not reach the shader");
    // Include the uploaded current AND previous support, not only the desired
    // CPU script. Equal hashes then cover the actual b3/b1 rendering inputs.
    if(running&&step!=Step::Drain&&!rows.empty()){
        auto& fingerprint=rows.back().inputHash;
        fingerprint=Hash(fingerprint,&PirateAtmosphereCutDx11::uploaded,sizeof(PirateAtmosphereCutDx11::uploaded));
        fingerprint=Hash(fingerprint,&PirateBeamLightDx11::uploaded,sizeof(PirateBeamLightDx11::uploaded));
    }
}
inline void AfterCpuFrame()
{
    using namespace PerformanceLog;
    Poll();if(!running||lastRow==kNoRow)return;
    const auto& f=session->frames[lastRow];
    const UINT64 gameWindow=reinterpret_cast<UINT64>(g_renderer.hwnd);
    if(step==Step::Refocus){
        // Waiting frames remain raw-only. End-of-frame checks and window
        // messages must both reset the stability timer, including transient
        // foreground changes between BeforeRender and Present completion.
        if(!f.cpuReady||!f.presentObserved||f.presentResult!=S_OK||f.resizeAttempts||
           !f.foregroundAtRender||(f.flags&Background)||f.foregroundBeginWindow!=gameWindow||f.foregroundEndWindow!=gameWindow)
            refocusStable={};
        return;
    }
    if(!f.cpuReady||!f.cameraReady||!f.presentObserved||f.presentResult!=S_OK||f.resizeAttempts||
       (f.flags&(NotPlaying|Paused|Panel|GameplayMenu|NoCamera|NoSettings))){Cancel("Interrupted: incomplete frame, scene, resize or Present failure");return;}
    if(!f.foregroundAtRender||(f.flags&Background)||f.foregroundBeginWindow!=gameWindow||f.foregroundEndWindow!=gameWindow){
        RequestRefocus("frame_foreground_observation_changed",&f);return;
    }
    if(!f.cloudEffective||f.cloudPath!=9u||f.cloudDivisor!=2){Cancel("Interrupted: half-resolution shared native cloud path did not execute");return;}
    const auto expectedCut=PirateAtmosphereCut::Read();const auto expectedLight=PirateBeamLight::Read();
    if(!f.beamCloudObserved||f.cloudCutCount!=static_cast<float>(expectedCut.count)||
       f.beamCloudRadius!=expectedLight.startRadius.w||f.beamCloudIntensity!=expectedLight.endIntensity.w){
        Cancel("Interrupted: scripted cloud cuts or light were not uploaded");return;
    }
    if(!lockedWidth){lockedWidth=f.cloudWidth;lockedHeight=f.cloudHeight;lockedDivisor=f.cloudDivisor;lockedPath=f.cloudPath;}
    if(f.cloudWidth!=lockedWidth||f.cloudHeight!=lockedHeight||f.cloudDivisor!=lockedDivisor||f.cloudPath!=lockedPath){Cancel("Interrupted: cloud resolution or path changed");return;}
    if(g_game.debugCloudCutReconstructionCandidate!=WantCut()||g_game.debugCloudSingleNativeSample!=WantSingle()||
       g_game.debugCloudBeamReconstruction!=WantBeam()||g_game.debugCloudLayoutEmptySkip!=WantLayout()||
       PirateGraphics::dx11PresentSyncInterval!=0){Cancel("Interrupted: variant or VSync changed");return;}
    if(step==Step::Warmup){if(++warmup==WarmupFrames){step=Step::Sample;tick=0;}}
    else if(step==Step::Sample){
        if(++tick==SampleFrames){
            if(leg+1<LegCount){++leg;tick=warmup=0;step=Step::Warmup;initialized=false;}
            else {step=Step::Drain;drainBegan=Clock::now();}
        }
    }else if(step==Step::Drain){
        bool pending=false;for(const auto& row:rows)if(!row.discarded&&row.sample&&session->frames[row.row].gpuFrame==GpuState::Pending){pending=true;break;}
        if(!pending||Seconds(Clock::now(),drainBegan)>=5){
            complete=true;reason="script_complete";Stop("cloud_cut_aabb_complete");step=Step::Export;Restore();running=false;
        }
    }
}
inline const char* ScriptPhase(const Row& row)
{
    if(!row.sample)return "warmup";
    if(row.tick<90)return "clean_before";
    if(row.tick>=825)return "clean_after";
    if(row.tick>=465)return "refill";
    return ((row.tick-90)%90)<15?"opening":"residual_between_shots";
}
inline void ExportSidecar()
{
    using namespace PerformanceLog;
    if(!session||Busy())return;
    try{
        if(phase!=Phase::Ready||exportPath.empty())throw std::runtime_error("Raw export failed: "+exportError);
        const auto folder=std::filesystem::u8path(exportPath),target=folder/"cloud_cut_aabb.json",temp=folder/"cloud_cut_aabb.json.part";
        const auto framesHash=ExeSha256(folder/"frames.csv"),summaryHash=ExeSha256(folder/"summary.json");
        std::array<size_t,LegCount> samples{},valid{};bool inputsMatch=true;
        std::array<uint64_t,SampleFrames> reference{};
        for(const auto& row:rows)if(!row.discarded&&row.sample){
            ++samples[row.leg];const auto& f=session->frames[row.row];
            const auto good=[&](OceanGpuPass pass){return f.gpuState[size_t(pass)]==GpuState::Valid;};
            if(f.gpuFrame==GpuState::Valid&&good(OceanGpuPass::FrameTotal)&&good(OceanGpuPass::CloudPipeline)&&
               good(OceanGpuPass::CloudVolumeDensitySun)&&good(OceanGpuPass::CloudVolumeTemporal)&&good(OceanGpuPass::AtmosphereRaymarch))++valid[row.leg];
            if(row.leg==0)reference[row.tick]=row.inputHash;else if(reference[row.tick]!=row.inputHash)inputsMatch=false;
        }
        bool comparable=complete&&restored&&inputsMatch;
        for(unsigned i=0;i<LegCount;++i)if(samples[i]!=SampleFrames||valid[i]!=SampleFrames)comparable=false;
        std::ofstream out(temp,std::ios::binary);out.exceptions(std::ios::badbit|std::ios::failbit);out.imbue(std::locale::classic());out<<std::setprecision(17);
        out<<"{\"schema\":2,\"protocol\":\"cloud_cut_AABB_fixed_frame_v2\",\"complete\":"<<(complete?"true":"false")
           <<",\"valid_for_full_paired_comparison\":"<<(comparable?"true":"false")<<",\"reason\":"<<Quote(reason)
           <<",\"settings_restored\":"<<(restored?"true":"false")<<",\"snapshot_frozen\":true,\"camera_locked\":true"
           <<",\"script_hz\":30,\"script_seconds_per_leg\":30,\"sample_frames_per_leg\":900,\"warmup_frames_per_leg\":120"
           <<",\"wall_duration_is_not_script_duration\":true,\"weapon_damage_particles_simulated\":false,\"cloud_light_scripted\":true"
           <<",\"candidate_b\":"<<Quote(selected==0?"cut_reconstruction":selected==1?"single_native_ray":selected==2?"both":"beam_reconstruction")
           <<",\"original_cut_candidate\":"<<(savedCut?"true":"false")<<",\"original_single_ray\":"<<(savedSingle?"true":"false")
           <<",\"original_beam\":"<<(savedBeam?"true":"false")
           <<",\"original_layout_empty_skip\":"<<(savedLayout?"true":"false")
           <<",\"original_sync_interval\":"<<savedSyncInterval<<",\"condition_hash\":"<<Quote(std::to_string(conditionHash))
           <<",\"cut_light_inputs_match_all_legs\":"<<(inputsMatch?"true":"false")<<",\"cloud_width\":"<<lockedWidth
           <<",\"cloud_height\":"<<lockedHeight<<",\"cloud_divisor\":"<<lockedDivisor<<",\"cloud_path\":"<<lockedPath
           <<",\"frames_sha256\":"<<Quote(framesHash)<<",\"summary_sha256\":"<<Quote(summaryHash)
           <<",\"active_attempt\":"<<attempt<<",\"game_window\":"<<Quote(std::to_string(reinterpret_cast<UINT64>(g_renderer.hwnd)))
           <<",\"game_pid\":"<<GetCurrentProcessId()<<",\"focus_interruptions\":[";
        for(size_t i=0;i<focusInterruptions.size();++i){if(i)out<<',';const auto& e=focusInterruptions[i];
            out<<"{\"attempt\":"<<e.attempt<<",\"leg\":"<<e.leg<<",\"script_tick\":"<<e.tick<<",\"phase\":"<<Quote(StepName(e.phase))
               <<",\"cause\":"<<Quote(e.cause)<<",\"message\":"<<e.message<<",\"message_parameter\":"<<Quote(std::to_string(e.parameter))
               <<",\"frame_observed\":"<<(e.frameObserved?"true":"false")<<",\"source_frame\":"<<e.source<<",\"flags\":"<<e.flags
               <<",\"end_current_flags\":"<<e.endFlags<<",\"window_event_flags\":"<<e.windowEventFlags
               <<",\"foreground_begin_window\":"<<Quote(std::to_string(e.beginWindow))<<",\"foreground_begin_pid\":"<<e.beginPid
               <<",\"foreground_end_window\":"<<Quote(std::to_string(e.endWindow))<<",\"foreground_end_pid\":"<<e.endPid
               <<",\"observed_window\":"<<Quote(std::to_string(e.observedWindow))<<",\"observed_pid\":"<<e.observedPid
               <<",\"minimized\":"<<(e.minimized?"true":"false")<<'}';}
        out<<']'
           <<",\"shot_script\":{\"at_seconds\":[3,6,9,12,15],\"duration_seconds\":0.5,\"beam_radius\":"<<PirateLeviathanBeamTuning::MaxRadius<<",\"range\":"<<PirateColossusTest::Beam::Range<<"},\"shots\":[";
        for(size_t i=0;i<shots.size();++i){if(i)out<<',';const auto& s=shots[i];out<<"{\"start\":["<<s.start.x<<','<<s.start.y<<','<<s.start.z<<"],\"end\":["<<s.end.x<<','<<s.end.y<<','<<s.end.z<<"]}";}
        out<<"],\"legs\":[";
        for(unsigned i=0;i<LegCount;++i){if(i)out<<',';out<<"{\"leg\":"<<i<<",\"variant\":"<<Quote(i<2?"A":"B")<<",\"sample_rows\":"<<samples[i]<<",\"valid_gpu_rows\":"<<valid[i]<<'}';}
        out<<"],\"rows\":[";
        for(size_t i=0;i<rows.size();++i){if(i)out<<',';const auto& r=rows[i];const auto& f=session->frames[r.row];
            out<<"{\"row\":"<<r.row<<",\"source_frame\":"<<f.source<<",\"attempt\":"<<r.attempt<<",\"discarded\":"<<(r.discarded?"true":"false")
               <<",\"leg\":"<<r.leg<<",\"sample\":"<<(r.sample?"true":"false")
               <<",\"script_tick\":"<<r.tick<<",\"script_phase\":"<<Quote(ScriptPhase(r))<<",\"cut_light_input_hash\":"<<Quote(std::to_string(r.inputHash))
               <<",\"foreground_begin_window\":"<<Quote(std::to_string(f.foregroundBeginWindow))<<",\"foreground_begin_pid\":"<<f.foregroundBeginPid
               <<",\"foreground_end_window\":"<<Quote(std::to_string(f.foregroundEndWindow))<<",\"foreground_end_pid\":"<<f.foregroundEndPid
               <<",\"end_current_flags\":"<<f.foregroundEndFlags<<",\"window_event_flags\":"<<f.foregroundWindowEventFlags<<'}';}
        out<<"]}\n";out.close();std::filesystem::rename(temp,target);path=target.u8string();
        status=comparable?"AABB complete; all four scripts and GPU rows verified. Settings restored.":
            "AABB not complete: "+reason+". Partial data retained; do not compare as a finished run.";
    }catch(const std::exception& e){error=e.what();status="Cloud comparison export failed; raw recording retained";}
    session.reset();
}
inline void Poll(){PerformanceLog::PollWriter();if(session&&step==Step::Export&&!PerformanceLog::Busy())ExportSidecar();}
inline bool HandleMessage(UINT message,WPARAM wParam)
{
    if(!running)return false;
    if(message==WM_CLOSE||message==WM_DESTROY){Cancel("Interrupted: application closed");return false;}
    if(message==WM_KILLFOCUS||(message==WM_ACTIVATEAPP&&!wParam)||
       (message==WM_SIZE&&wParam==SIZE_MINIMIZED)){
        RequestRefocus("window_focus_message",nullptr,message,wParam);return false;
    }
    if((message==WM_KEYDOWN||message==WM_SYSKEYDOWN)&&(wParam==VK_ESCAPE||wParam==VK_F1)){Cancel("Interrupted by user");return true;}
    if(message==WM_KEYDOWN||message==WM_KEYUP||message==WM_SYSKEYDOWN||message==WM_SYSKEYUP||message==WM_CHAR||message==WM_INPUT||
       (message>=WM_MOUSEFIRST&&message<=WM_MOUSELAST)){ResetGameKeys();return true;}
    return false;
}
inline void Shutdown() noexcept
{try{if(running)Cancel("Interrupted: shutdown");PerformanceLog::Shutdown();Poll();}catch(...){Restore();running=false;}}
inline void DrawUi()
{
    Poll();ImGui::SeparatorText("Automatic cloud-cut AABB");ImGui::TextWrapped("%s",status.c_str());
    ImGui::BeginDisabled(running||session||PerformanceLog::Busy()||PerformanceAbba::running||CloudComparison::running);
    ImGui::Combo("Cloud candidate B",&choice,"Fresh cut reconstruction\0One native cloud ray\0Both\0Fresh beam reconstruction\0");
    if(ImGui::Button("Start cloud-cut AABB"))Start();ImGui::EndDisabled();
    ImGui::TextWrapped("Fresh beam reconstruction keeps the accepted cut reconstruction and single native ray enabled in both A and B; only B uses fresh beam reconstruction. The first three comparisons retain their original baseline, with fresh beam reconstruction off throughout.");
    ImGui::TextWrapped("Trace-only layout skip keeps all three accepted cloud optimizations enabled in A and B. Only B skips proven empty layout regions in the half-resolution density and sunlight trace; full-resolution tracing stays on the original path. The first four comparisons keep layout skipping off throughout.");
    ImGui::TextWrapped("In the colossus form, aim at clouds first. A-A-B-B replays the same fixed camera, five cloud cuts and refill: 30 script seconds (900 frames) per leg, plus 120 warmup frames. Actual duration depends on FPS. VSync temporarily off; other settings restored. No weapon damage or particles. Esc cancels. Frozen/diagnostic CSV flags are intentional; use cloud_cut_aabb.json for phase and row selection.");
    ImGui::TextWrapped("Brief focus changes wait up to 10 seconds, then restart all four legs after 0.5 seconds of stable foreground (at most two retries). Rejected attempts remain in the log. No window is activated automatically. Wait for AABB complete before leaving the game.");
    if(!path.empty())ImGui::TextWrapped("Output: %s",path.c_str());if(!error.empty())ImGui::TextWrapped("%s",error.c_str());
}
inline void DrawOverlay()
{
    if(!running)return;ImGui::SetNextWindowPos(ImVec2(15,115),ImGuiCond_Always);ImGui::SetNextWindowBgAlpha(.8f);
    ImGui::Begin("Cloud-cut AABB",nullptr,ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoInputs|ImGuiWindowFlags_NoDecoration);
    if(step==Step::Refocus){
        ImGui::TextUnformatted("AABB PAUSED: waiting for stable game foreground");
        ImGui::TextUnformatted("Interrupted attempt excluded. All four legs will restart. Esc cancels.");ImGui::End();return;
    }
    ImGui::Text("Attempt %u | %u/3600 sample frames",attempt+1,leg*SampleFrames+tick);
    ImGui::Text("Cloud AABB %u/4 | %c | %s | %.1f/30 script seconds",leg+1,VariantB()?'B':'A',step==Step::Warmup?"warmup":step==Step::Drain?"finishing GPU queries":"replay",static_cast<double>(tick)/ScriptHz);
    ImGui::TextUnformatted("Camera held. Esc cancels and restores settings.");ImGui::End();
}
}
