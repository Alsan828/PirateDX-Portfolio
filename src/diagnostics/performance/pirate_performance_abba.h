#pragma once
#include "pirate_performance_abba_focus.h"

// User-started, real DX11 render comparison. The simulation is held at the
// current complete wake history; both variants rebuild and draw that history.
// No synthetic timings, gameplay save, extra GPU queries or blocking GetData.
namespace PerformanceAbba
{
using Clock=PerformanceLog::Clock;
enum class Step { Warmup,Settle,Sample,Baseline,Focus,Recovery,Drain,Refocus,Export };
inline const char* StepName(Step s)
{
    switch(s){case Step::Warmup:return "warmup";case Step::Settle:return "settle";case Step::Sample:return "sample";case Step::Baseline:return "baseline";
    case Step::Focus:return "focus";case Step::Recovery:return "recovery";case Step::Drain:return "drain";case Step::Refocus:return "refocus";default:return "export";}
}
struct Leg
{
    bool queue=false,steadyQueue=false,b=false,preparation=false,preparationOptimized=false,dedup=false;
    bool presentation=false,tearing=false,presentFlagsObserved=false,cloud=false,sharedNative=false;int round=0,order=0;
    unsigned cloudWarmupStable=0;
    unsigned attempt=0;bool discarded=false;
    DWORD helperPid=0;
    UINT latency=0,presentFlags=0;uint64_t inputHash=0,outputHash=0;
    bool checked=false;std::vector<size_t> measured;
    uint64_t focusBegin=0,focusEnd=0,focusFrequency=0,returnSerial=0;
};
inline const char* ExperimentName(const Leg& l)
{
    return l.steadyQueue?"steady_queue":(l.cloud?"cloud_shared_native":(l.queue?(l.presentation?"presentation_recovery":"recovery"):(l.preparation?"wake_preparation":"wake")));
}
struct Row {size_t row=0,leg=0;Step step=Step::Warmup;};
struct FocusInterruption
{
    size_t leg=0;uint64_t source=0;unsigned flags=0;Step phase=Step::Warmup;
    UINT64 beginWindow=0,endWindow=0;DWORD beginPid=0,endPid=0;
    LONG helperState=0,helperFailure=0;std::string cause;
};
inline std::vector<Leg> legs;
inline std::vector<Row> rows;
inline std::vector<FocusInterruption> focusInterruptions;
inline unsigned restarts=0;
inline size_t legIndex=0,lastRow=PerformanceLog::kNoRow;
inline Step step=Step::Warmup;
inline unsigned stepFrames=0;
inline Clock::time_point started{},stepStarted{},legStarted{};
inline Clock::time_point refocusStable{},nullForegroundSince{};
inline int mode=6; // both, wake only, queue only, wake preparation, presentation recovery, cloud shared trace, steady queue
inline bool savedFrozen=false,savedWake=false,savedWind=false,savedPanel=false,savedFps=false,savedCompact=false;
inline bool savedSync=true,savedDedup=true,savedForce=false,savedPreparation=true,restored=false,complete=false,haveView=false,haveConditions=false;
inline bool savedPicking=false;
inline bool savedTearing=true,savedTearingCapable=false;
inline bool savedCloudSharedNative=false;
inline UINT lockedCloudWidth=0,lockedCloudHeight=0,lockedCloudDivisor=0;
inline std::array<unsigned,6> steadyCloudState{};inline bool haveSteadyCloudState=false;
inline UINT savedLatency=0;
inline ComPtr<IDXGIDevice1> latencyDevice;
inline XMFLOAT4X4 lockedView{},lockedProjection{};inline XMFLOAT3 lockedEye{};
inline uint64_t conditionHash=0,inputHash=0,outputHash=0,revision=0;
inline double wakeTime=0;
inline std::shared_ptr<PerformanceLog::Session> session;
inline std::string status="No automatic comparison yet",reason,path,error;
inline void Poll();
inline uint64_t Hash(uint64_t h,const void* p,size_t n){return CloudComparison::Hash(h,p,n);}
template<class T> inline void Add(uint64_t& h,const T& value){h=Hash(h,&value,sizeof(value));}
inline uint64_t InputHash()
{
    uint64_t h=14695981039346656037ull;const auto& s=ShipWake::state;
    Add(h,s.time);Add(h,s.nextSource);Add(h,s.tick);Add(h,s.revision);Add(h,s.emitted);Add(h,s.impacts);Add(h,s.resets);
    Add(h,s.hullHash);Add(h,s.seed);Add(h,s.debugSerial);Add(h,s.scene);Add(h,s.currentOffset);Add(h,s.current);Add(h,s.initialized);
    Add(h,s.particles.size());Add(h,s.explosionWaves.size());Add(h,s.hull.size());
    for(const auto& p:s.particles){Add(h,p.origin);Add(h,p.direction);Add(h,p.drift);Add(h,p.born);Add(h,p.life);Add(h,p.radius);Add(h,p.width);
        Add(h,p.energy);Add(h,p.aeration);Add(h,p.shear);Add(h,p.seed);Add(h,p.wavelength);Add(h,p.phase);Add(h,p.radialSpeed);Add(h,p.source);
        Add(h,p.waveNumber);Add(h,p.angularFrequency);Add(h,p.groupSpeed);}
    for(const auto& p:s.explosionWaves){Add(h,p.origin);Add(h,p.born);Add(h,p.radius);Add(h,p.width);Add(h,p.speed);Add(h,p.amplitude);Add(h,p.life);Add(h,p.foam);}
    for(const auto& p:s.hull){Add(h,p.p);Add(h,p.normal);Add(h,p.length);}
    const auto pose=[&](const auto& list){for(const auto& p:list){Add(h,p.p);Add(h,p.yaw);Add(h,p.valid);Add(h,p.identity);Add(h,p.visual);}};
    pose(s.previous);pose(s.emittedPose);return h;
}
inline uint64_t OutputHash()
{
    uint64_t h=14695981039346656037ull;const auto& r=ShipWakeRender::resources;
    Add(h,r.upload.size());for(const auto& p:r.upload){Add(h,p.centerAxes);Add(h,p.directionAge);Add(h,p.material);Add(h,p.wave);Add(h,p.flow);}
    Add(h,r.bounds.size());for(const auto& b:r.bounds){Add(h,b.minX);Add(h,b.minZ);Add(h,b.maxX);Add(h,b.maxZ);}
    Add(h,r.mapIndices.size());for(auto i:r.mapIndices)Add(h,i);
    Add(h,r.tiles.size());for(const auto& t:r.tiles){Add(h,t.first);Add(h,t.second);}
    Add(h,r.nearMap.center);Add(h,r.nearMap.extent);Add(h,r.nearMap.resolution);
    Add(h,r.nearRange.first);Add(h,r.nearRange.count);Add(h,r.swimmerRange.first);Add(h,r.swimmerRange.count);
    for(const auto& t:r.tileRanges){Add(h,t.first);Add(h,t.count);}return h;
}
inline void Move(Step value){step=value;stepFrames=0;stepStarted=Clock::now();}
inline bool Restore()
{
    PerformanceAbbaFocus::Cancel();PerformanceAbbaFocus::Release();
    bool ok=true;
    if(latencyDevice&&savedLatency){UINT actual=0;ok=SUCCEEDED(latencyDevice->SetMaximumFrameLatency(savedLatency))&&
        SUCCEEDED(latencyDevice->GetMaximumFrameLatency(&actual))&&actual==savedLatency;}
    ShipWakeRender::deduplicateTiles=savedDedup;ShipWakeRender::forceComparisonRebuild=savedForce;
    ShipWakeRender::optimizeSmallTilePreparation=savedPreparation;
    Dx11Presentation::allowTearing=savedTearing;
    PirateGraphics::workbench.cloudSharedNativeTrace=savedCloudSharedNative;
    g_game.debugCloudDiagnosticFrozen=savedFrozen;g_game.debugShipWakeMapFrozen=savedWake;g_game.debugWindVisualAnimationPaused=savedWind;
    g_game.debugPanelOpen=savedPanel;g_game.debugFpsVisible=savedFps;PirateGraphics::workbench.compact=savedCompact;
    PirateGraphics::workbench.dx11VerticalSync=savedSync;PirateGraphics::dx11PresentSyncInterval=savedSync?1u:0u;
    PirateGraphics::workbench.picking=savedPicking;
    PirateGraphics::flyCamera.rawX=PirateGraphics::flyCamera.rawY=0;ResetGameKeys();
    g_renderer.cloudHistoryValid=false;CloudVolume::valid=false;CloudVolume::lightingHistoryValid=false;
    restored=ok;return ok;
}
inline void Cancel(const char* why)
{
    if(!running)return;complete=false;reason=why;status=why;
    PerformanceAbbaFocus::Cancel();PerformanceLog::Stop("automatic_abba_interrupted");Move(Step::Export);
    // Release user input/freeze immediately, even if the disk writer is slow.
    Restore();running=false;
}
inline bool GameForeground(HWND window){return window==g_renderer.hwnd;}
inline bool HelperExited()
{
    return PerformanceAbbaFocus::process&&WaitForSingleObject(PerformanceAbbaFocus::process,0)==WAIT_OBJECT_0;
}
inline void RequestRefocus(const char* why,const PerformanceLog::Frame* frame=nullptr,UINT64 observedWindow=UINT64_MAX)
{
    if(!running||step==Step::Refocus)return;
    const auto& l=legs[legIndex];FocusInterruption event;event.leg=legIndex;event.phase=step;event.cause=why;
    if(frame){event.source=frame->source;event.flags=frame->flags;event.beginWindow=frame->foregroundBeginWindow;
        event.endWindow=frame->foregroundEndWindow;event.beginPid=frame->foregroundBeginPid;event.endPid=frame->foregroundEndPid;}
    else {event.source=TownGraphicsSettings::frame+1;
        const HWND front=observedWindow==UINT64_MAX?GetForegroundWindow():reinterpret_cast<HWND>(observedWindow);
        event.endWindow=reinterpret_cast<UINT64>(front);GetWindowThreadProcessId(front,&event.endPid);}
    if(PerformanceAbbaFocus::shared){event.helperState=InterlockedCompareExchange(&PerformanceAbbaFocus::shared->state,0,0);event.helperFailure=PerformanceAbbaFocus::shared->failure;}
    focusInterruptions.push_back(event);
    // A focus event invalidates its entire ABBA round, never just its slow row.
    // Keep the rejected attempt and every raw frame in the export.
    for(auto& old:legs)if(old.queue==l.queue&&old.steadyQueue==l.steadyQueue&&old.preparation==l.preparation&&old.presentation==l.presentation&&old.cloud==l.cloud&&old.round==l.round&&old.attempt==l.attempt)old.discarded=true;
    PerformanceAbbaFocus::Cancel();Move(Step::Refocus);refocusStable={};nullForegroundSince={};
    status="Brief focus change: waiting, then automatically repeating the whole ABBA round";
}
inline bool ApplyLeg()
{
    auto& l=legs[legIndex];const UINT wanted=l.steadyQueue?(l.b?1u:3u):
        (l.queue&&!l.presentation?(l.b?1u:savedLatency):savedLatency);
    if(latencyDevice){UINT actual=0;
        if(FAILED(latencyDevice->SetMaximumFrameLatency(wanted))||FAILED(latencyDevice->GetMaximumFrameLatency(&actual))||actual!=wanted){
            Cancel("Interrupted: frame-latency setting was not applied");return false;}l.latency=actual;}
    ShipWakeRender::deduplicateTiles=(l.queue||l.preparation||l.cloud)?savedDedup:l.b;
    ShipWakeRender::optimizeSmallTilePreparation=l.preparation?l.b:savedPreparation;
    l.dedup=ShipWakeRender::deduplicateTiles;l.preparationOptimized=ShipWakeRender::optimizeSmallTilePreparation;
    Dx11Presentation::allowTearing=l.presentation?l.b:savedTearing;
    l.tearing=Dx11Presentation::allowTearing;l.presentFlagsObserved=false;
    PirateGraphics::workbench.cloudSharedNativeTrace=l.cloud?l.b:savedCloudSharedNative;
    l.sharedNative=PirateGraphics::workbench.cloudSharedNativeTrace;l.cloudWarmupStable=0;
    if(l.cloud){g_renderer.cloudHistoryValid=false;CloudVolume::valid=false;CloudVolume::lightingHistoryValid=false;
        g_renderer.cloudTemporalFrameIndex=0;}
    ShipWakeRender::resources.tileMembership.clear(); // outside measured rebuilds
    legStarted=Clock::now();Move(Step::Warmup);return true;
}
inline void RecoverRound()
{
    const auto failed=legs[legIndex];
    if(failed.attempt>=2||restarts>=3){Cancel("Interrupted: repeated focus changes exceeded automatic retry limit; all attempts retained");return;}
    size_t insert=legIndex+1;
    while(insert<legs.size()&&legs[insert].queue==failed.queue&&legs[insert].steadyQueue==failed.steadyQueue&&legs[insert].preparation==failed.preparation&&legs[insert].presentation==failed.presentation&&legs[insert].cloud==failed.cloud&&legs[insert].round==failed.round&&legs[insert].attempt==failed.attempt)++insert;
    std::array<Leg,4> retry{};
    for(int order=0;order<4;++order){auto& l=retry[order];l.queue=failed.queue;l.steadyQueue=failed.steadyQueue;l.preparation=failed.preparation;l.presentation=failed.presentation;l.cloud=failed.cloud;l.round=failed.round;l.order=order;l.b=order==1||order==2;l.attempt=failed.attempt+1;}
    // Only future, untagged legs are shifted; existing row->leg IDs stay valid.
    legs.insert(legs.begin()+insert,retry.begin(),retry.end());legIndex=insert;++restarts;
    status="Automatic ABBA resumed; interrupted round retained and repeated";ApplyLeg();
}
inline void Start()
{
    if(PirateGraphics::parameterComparisonHeld){status="End the manual parameter comparison before recording";return;}
    using namespace PerformanceLog;
    if(running||Busy()||session){status="Wait for the previous export to finish";return;}
    if(ShipWake::StormTrailsSuppressed(g_game)){
        status="Storm ship trails are stopped. For full-wake ABBA, disable the storm trial and sail a few seconds; ordinary recording is available.";return;}
    const unsigned forbidden=NotPlaying|Paused|Background|Frozen|Diagnostic|GameplayMenu;
    if((CurrentFlags()&forbidden)||g_game.shipBattleActive||PirateGraphics::flyCamera.enabled||
        !ShipWake::Supported()||!g_game.debugShipWakeWaveFieldEnabled||!PirateGraphics::showcase.water||!PirateGraphics::showcase.wakeMaps||ShipWake::state.particles.size()<100){
        status="Start in ordinary sailing with visible water and a developed wake; close other diagnostics/menus";return;}
    // The UI runs after the current cloud submission. Freezing an active
    // flash would keep the original lightning history cut true indefinitely.
    if(mode==5&&g_renderer.previousCloudLightning>0.002f){
        status="Wait for the lightning flash to finish, then start Cloud shared trace again";return;}
    latencyDevice.Reset();savedLatency=0;
    if(FAILED(g_renderer.device.As(&latencyDevice))||FAILED(latencyDevice->GetMaximumFrameLatency(&savedLatency))){
        latencyDevice.Reset();if(mode!=1&&mode!=3){status="Frame-latency control unavailable; select a wake-only comparison";return;}}
    DXGI_SWAP_CHAIN_DESC desc{};
    if((mode==0||mode==2||mode==4||mode==6)&&(((mode==0||mode==2)&&savedLatency<=1)||FAILED(g_renderer.swapChain->GetDesc(&desc))||!desc.Windowed)){
        status=mode==4?"Presentation recovery requires windowed mode":(mode==6?"Steady queue comparison requires windowed mode":"Recovery comparison requires an original latency above 1; select Steady queue for 3 versus 1");return;}
    if(mode==4&&!Dx11Presentation::Capable()){
        status="Presentation recovery comparison requires supported unsynchronized display; select another comparison";return;}
    if(mode==5&&(!g_game.debugVolumetricCloudsEnabled||!g_game.debugCloudTemporalEnabled||g_game.debugCloudRawAtmosphere||
       g_game.debugCloudDiagnosticView!=0||!PirateGraphics::showcase.atmosphere||!PirateGraphics::showcase.clouds||
       !CloudVolume::sharedNativeCompositeShader||CloudVolume::RequestedDivisor()<2)){
        status="Cloud comparison requires shaded temporal clouds and the available trial shader";return;}
    savedFrozen=g_game.debugCloudDiagnosticFrozen;savedWake=g_game.debugShipWakeMapFrozen;savedWind=g_game.debugWindVisualAnimationPaused;
    savedPanel=g_game.debugPanelOpen;savedFps=g_game.debugFpsVisible;savedCompact=PirateGraphics::workbench.compact;
    savedSync=PirateGraphics::workbench.dx11VerticalSync;savedDedup=ShipWakeRender::deduplicateTiles;savedForce=ShipWakeRender::forceComparisonRebuild;
    savedPreparation=ShipWakeRender::optimizeSmallTilePreparation;
    savedTearing=Dx11Presentation::allowTearing;savedTearingCapable=Dx11Presentation::Capable();
    savedCloudSharedNative=PirateGraphics::workbench.cloudSharedNativeTrace;
    lockedCloudWidth=lockedCloudHeight=lockedCloudDivisor=0;haveSteadyCloudState=false;
    savedPicking=PirateGraphics::workbench.picking;
    // Preserve the ordinary recorder's warmup, query ownership and CSV schema.
    PerformanceLog::Start();if(PerformanceLog::phase!=Phase::Warmup){status="Cannot start raw performance recording";return;}
    session=capture;session->label="automatic_abba";session->requestedSeconds=1800;
    legs.clear();rows.clear();rows.reserve(kMaxFrames);focusInterruptions.clear();restarts=0;refocusStable=nullForegroundSince={};lastRow=kNoRow;legIndex=0;
    for(int experiment=0;experiment<2;++experiment){if(((mode==1||mode==3||mode==5)&&experiment==1)||((mode==2||mode==4||mode==6)&&experiment==0))continue;
        for(int round=0;round<3;++round)for(int order=0;order<4;++order){Leg l;l.queue=experiment==1;l.steadyQueue=mode==6;l.preparation=mode==3;l.presentation=mode==4;l.cloud=mode==5;l.b=order==1||order==2;l.round=round;l.order=order;legs.push_back(l);}}
    complete=restored=haveView=haveConditions=false;conditionHash=outputHash=0;path.clear();error.clear();reason.clear();
    g_game.debugCloudDiagnosticFrozen=true;g_game.debugShipWakeMapFrozen=true;g_game.debugWindVisualAnimationPaused=true;
    g_game.debugFpsVisible=false;PirateGraphics::workbench.compact=false;PirateGraphics::workbench.picking=false;
    PirateGraphics::workbench.dx11VerticalSync=false;PirateGraphics::dx11PresentSyncInterval=0;
    ShipWakeRender::forceComparisonRebuild=true;ResetGameKeys();
    PirateGraphics::flyCamera.look=false;PirateGraphics::flyCamera.rawX=PirateGraphics::flyCamera.rawY=0;
    inputHash=InputHash();revision=ShipWake::state.revision;wakeTime=ShipWake::state.time;
    running=true;started=Clock::now();status="Automatic ABBA running; Esc cancels and restores settings";ApplyLeg();
}
inline void LockCamera(XMMATRIX& view,XMMATRIX& projection,XMFLOAT3& eye)
{
    if(!running)return;if(!haveView){XMStoreFloat4x4(&lockedView,view);XMStoreFloat4x4(&lockedProjection,projection);lockedEye=eye;haveView=true;}
    view=XMLoadFloat4x4(&lockedView);projection=XMLoadFloat4x4(&lockedProjection);eye=lockedEye;
}
inline void PostConditions(const PostProcessConstantBuffer& cb)
{
    if(!running||step==Step::Export)return;
    auto key=cb;key.temporalParams0={};key.cloudVolumeReconstructionParams={0,0,0,cb.cloudVolumeReconstructionParams.w};
    key.previousViewProjection=XMMatrixIdentity();key.previousCloudAdvectionParams={};
    std::array<float,sizeof(key)/sizeof(float)> finite{};std::memcpy(finite.data(),&key,sizeof(key));
    for(auto v:finite)if(!std::isfinite(v)){Cancel("Interrupted: non-finite rendering condition");return;}
    uint64_t h=Hash(14695981039346656037ull,&key,sizeof(key));const auto settings=PerformanceLog::ReadSettings();
    for(size_t i=0;i<settings.size();++i)
        if(!legs[legIndex].cloud||std::strcmp(PerformanceLog::kSettingNames[i],"cloud_shared_native_requested")!=0)Add(h,settings[i]);
    Add(h,g_game.worldSeed);Add(h,g_game.weatherFieldRevision);Add(h,g_staticObjects.size());Add(h,g_dynamicObjects.size());Add(h,g_waterObjects.size());
    if(!haveConditions){conditionHash=h;haveConditions=true;}else if(h!=conditionHash)Cancel("Interrupted: weather, camera, quality or scene changed");
}
inline void BeforeRender()
{
    Poll();
    if(!running||step==Step::Export)return;
    if(PerformanceLog::Seconds(Clock::now(),started)>1790||PerformanceLog::Seconds(Clock::now(),legStarted)>180){Cancel("Interrupted: automatic comparison timed out");return;}
    if(g_game.flow!=GameFlow::Playing||g_game.pauseMenuOpen||g_game.debugPanelOpen||!g_game.debugCloudDiagnosticFrozen||
       !g_game.debugShipWakeMapFrozen||ShipWake::state.revision!=revision||ShipWake::state.time!=wakeTime||IsIconic(g_renderer.hwnd)){
        Cancel("Interrupted: scene, freeze, wake history or window changed");return;}
    const HWND front=GetForegroundWindow();
    if(step==Step::Refocus){
        if(HelperExited())PerformanceAbbaFocus::Release();
        if(GameForeground(front)&&!PerformanceAbbaFocus::Active()){
            if(refocusStable==Clock::time_point{})refocusStable=Clock::now();
            if(PerformanceLog::Seconds(Clock::now(),refocusStable)>=.5)RecoverRound();
        }else refocusStable={};
        if(step==Step::Refocus&&PerformanceLog::Seconds(Clock::now(),stepStarted)>5)Cancel("Interrupted: foreground did not return within 5 seconds; no focus was forced");
        return;
    }
    if(step==Step::Focus){auto& l=legs[legIndex];const auto* shared=PerformanceAbbaFocus::shared;
        if(!shared){RequestRefocus("focus_helper_missing",nullptr,reinterpret_cast<UINT64>(front));return;}
        const LONG state=InterlockedCompareExchange(&PerformanceAbbaFocus::shared->state,0,0);
        if(state==-2){Cancel("Interrupted by user in the foreground helper; partial logs retained");return;}
        if(state<0){
            if(shared->failure==4)Cancel("Interrupted: foreground acknowledgement timed out; slow frame retained without retry");
            else RequestRefocus("focus_helper_failed",nullptr,reinterpret_cast<UINT64>(front));return;}
        if(state==3&&GameForeground(front)){l.focusBegin=shared->beginQpc;l.focusEnd=shared->endQpc;l.focusFrequency=shared->frequency;
            if(!l.focusBegin||l.focusEnd<=l.focusBegin){Cancel("Interrupted: missing real foreground event");return;}
            InterlockedExchange(&PerformanceAbbaFocus::shared->state,4);Move(Step::Recovery);}
    }else if(PerformanceAbbaFocus::Active()){
        const LONG state=InterlockedCompareExchange(&PerformanceAbbaFocus::shared->state,0,0);
        if(state==-2){Cancel("Interrupted by user in the foreground helper; partial logs retained");return;}
        if(state<0){RequestRefocus("focus_helper_acknowledgement_failed",nullptr,reinterpret_cast<UINT64>(front));return;}
        if(HelperExited())PerformanceAbbaFocus::Release();
    }
    const bool plannedHandoff=step==Step::Focus||(step==Step::Recovery&&PerformanceLog::Seconds(Clock::now(),stepStarted)<=1);
    if(!front&&plannedHandoff){
        if(nullForegroundSince==Clock::time_point{})nullForegroundSince=Clock::now();
        if(PerformanceLog::Seconds(Clock::now(),nullForegroundSince)>.25)RequestRefocus("foreground_unobservable_during_handoff",nullptr,reinterpret_cast<UINT64>(front));
    }else {
        nullForegroundSince={};
        if(!GameForeground(front)&&!(step==Step::Focus&&PerformanceAbbaFocus::OwnForeground(g_renderer.hwnd,front)))RequestRefocus(front?"unexpected_foreground_window":"foreground_unobservable",nullptr,reinterpret_cast<UINT64>(front));
    }
}
inline void TagFrame()
{
    lastRow=PerformanceLog::kNoRow;
    if(!running||step==Step::Export)return;
    if(PerformanceLog::phase!=PerformanceLog::Phase::Warmup&&PerformanceLog::phase!=PerformanceLog::Phase::Recording){Cancel("Interrupted: raw recorder stopped before the protocol finished");return;}
    if(PerformanceLog::activeRow!=PerformanceLog::kNoRow){lastRow=PerformanceLog::activeRow;rows.push_back({lastRow,legIndex,step});
        if(step==Step::Sample||step==Step::Baseline||step==Step::Focus||step==Step::Recovery)legs[legIndex].measured.push_back(lastRow);}
}
inline bool ValidatePacket()
{
    const uint64_t in=InputHash(),out=OutputHash();auto& l=legs[legIndex];
    if(l.steadyQueue){DXGI_SWAP_CHAIN_DESC desc{};
        if(FAILED(g_renderer.swapChain->GetDesc(&desc))||!desc.Windowed){Cancel("Interrupted: steady queue comparison requires the same windowed presentation");return false;}}
    UINT latency=0;
    if(latencyDevice&&(FAILED(latencyDevice->GetMaximumFrameLatency(&latency))||latency!=l.latency)){
        Cancel("Interrupted: actual frame-latency setting changed");return false;}
    if(!ShipWakeRender::forceComparisonRebuild||ShipWakeRender::deduplicateTiles!=((l.queue||l.preparation||l.cloud)?savedDedup:l.b)||
       ShipWakeRender::deduplicateTiles!=l.dedup||ShipWakeRender::optimizeSmallTilePreparation!=l.preparationOptimized||
       ShipWakeRender::optimizeSmallTilePreparation!=(l.preparation?l.b:savedPreparation)){
        Cancel("Interrupted: wake comparison variant changed");return false;}
    if(Dx11Presentation::Capable()!=savedTearingCapable||Dx11Presentation::allowTearing!=l.tearing||
       l.tearing!=(l.presentation?l.b:savedTearing)){
        Cancel("Interrupted: presentation comparison variant changed");return false;}
    if(PirateGraphics::workbench.cloudSharedNativeTrace!=l.sharedNative||l.sharedNative!=(l.cloud?l.b:savedCloudSharedNative)||
       (l.cloud&&(!CloudVolume::sharedNativeCompositeShader||CloudVolume::UseSharedNativeTrace()!=l.b))){
        Cancel("Interrupted: cloud comparison variant changed");return false;}
    if(in!=inputHash||ShipWakeRender::resources.upload.empty()||ShipWakeRender::resources.tiles.empty()){
        Cancel("Interrupted: complete wake input was changed or missing");return false;}
    if(!outputHash)outputHash=out;
    if(out!=outputHash){Cancel("Interrupted: wake variants did not produce identical packets/tiles");return false;}
    l.inputHash=in;l.outputHash=out;return true;
}
inline void AfterCpuFrame()
{
    using namespace PerformanceLog;
    Poll();
    if(!running||step==Step::Export||step==Step::Refocus)return;
    if(lastRow==kNoRow)return;
    const auto& f=session->frames[lastRow];auto& l=legs[legIndex];
    if(!f.cpuReady||!f.cameraReady||!f.presentObserved||f.presentResult!=S_OK||f.resizeAttempts){Cancel("Interrupted: incomplete frame, resize or Present failure");return;}
    const UINT expectedPresentFlags=l.tearing&&savedTearingCapable?DXGI_PRESENT_ALLOW_TEARING:0;
    if(f.presentFlags!=expectedPresentFlags){Cancel("Interrupted: actual presentation flags did not match the selected variant");return;}
    l.presentFlags=f.presentFlags;l.presentFlagsObserved=true;
    const UINT64 gameWindow=reinterpret_cast<UINT64>(g_renderer.hwnd);
    const auto allowed=[&](UINT64 window,DWORD pid){
        if(window==gameWindow)return true;
        if(step==Step::Focus)return !window||pid==l.helperPid;
        return !window&&step==Step::Recovery&&f.foregroundReturnSerial==l.returnSerial+1&&f.foregroundReturnAgeMs>=0&&f.foregroundReturnAgeMs<=1000;
    };
    const bool recoveryEdge=step==Step::Recovery&&f.foregroundReturnSerial==l.returnSerial+1&&f.foregroundReturnAgeMs>=0&&f.foregroundReturnAgeMs<=1000;
    if(!allowed(f.foregroundBeginWindow,f.foregroundBeginPid)||!allowed(f.foregroundEndWindow,f.foregroundEndPid)||
       (step!=Step::Focus&&!recoveryEdge&&((f.flags&Background)||!f.foregroundAtRender))){RequestRefocus("frame_focus_observation_changed",&f);return;}
    if(l.cloud){
        if(!f.cloudEffective||f.cloudPath!=(l.b?9u:1u)||!f.cloudWidth||!f.cloudHeight||f.cloudDivisor<2){
            Cancel("Interrupted: the requested cloud shader did not execute");return;}
        if(!lockedCloudWidth){lockedCloudWidth=f.cloudWidth;lockedCloudHeight=f.cloudHeight;lockedCloudDivisor=f.cloudDivisor;}
        if(f.cloudWidth!=lockedCloudWidth||f.cloudHeight!=lockedCloudHeight||f.cloudDivisor!=lockedCloudDivisor){
            Cancel("Interrupted: actual cloud resolution changed");return;}
        if(step==Step::Warmup)l.cloudWarmupStable=f.cloudHistory?l.cloudWarmupStable+1:0;
        else if(!f.cloudHistory){Cancel("Interrupted: cloud history changed after warmup; raw frames retained");return;}
    }
    if(l.steadyQueue&&step==Step::Sample){
        // Queue depth is the only variable. Keep actual cloud work as well as
        // requested quality fixed; no history reset or new cloud sampling mode.
        const std::array<unsigned,6> actual{{f.cloudWidth,f.cloudHeight,f.cloudDivisor,unsigned(f.cloudEffective),f.cloudPath,unsigned(f.cloudHistory)}};
        if(!haveSteadyCloudState){steadyCloudState=actual;haveSteadyCloudState=true;}
        else if(actual!=steadyCloudState){Cancel("Interrupted: actual cloud path, history or resolution changed during steady queue comparison");return;}
    }
    if(!f.wake.updated||!f.wake.visibleWater||!f.wake.enabled){Cancel("Interrupted: the full wake was not rebuilt/drawn");return;}
    ++stepFrames;
    if(step==Step::Warmup&&stepFrames>=120&&Seconds(Clock::now(),stepStarted)>=2&&(!l.cloud||l.cloudWarmupStable>=64)){if(ValidatePacket())Move(Step::Settle);}
    else if(step==Step::Settle&&stepFrames==8)Move(l.queue&&!l.steadyQueue?Step::Baseline:Step::Sample);
    else if(step==Step::Sample&&stepFrames==300){if(ValidatePacket())Move(Step::Drain);}
    else if(step==Step::Baseline&&stepFrames==120){l.returnSerial=foregroundReturnSerial;
        if(!PerformanceAbbaFocus::Launch(g_renderer.hwnd,error)){Cancel("Interrupted: cannot launch foreground helper");return;}l.helperPid=PerformanceAbbaFocus::childPid;Move(Step::Focus);}
    else if(step==Step::Recovery&&stepFrames==300){
        if(foregroundReturnSerial!=l.returnSerial+1||!l.focusFrequency||double(l.focusEnd-l.focusBegin)/double(l.focusFrequency)<2){Cancel("Interrupted: real focus loss/return was not observed");return;}
        if(ValidatePacket())Move(Step::Drain);
    }else if(step==Step::Drain){
        bool pending=false;
        for(auto row:l.measured){const auto& sample=session->frames[row];
            if(sample.gpuFrame==GpuState::Pending){pending=true;continue;}
            if(sample.gpuFrame!=GpuState::Valid||sample.gpuState[size_t(OceanGpuPass::Wake)]!=GpuState::Valid){Cancel("Interrupted: missing or invalid GPU sample; no rows were replaced");return;}}
        if(l.cloud&&!pending)for(auto row:l.measured)for(auto pass:{OceanGpuPass::CloudPipeline,OceanGpuPass::CloudVolumeDensitySun,OceanGpuPass::CloudVolumeTemporal,OceanGpuPass::AtmosphereRaymarch})
            if(session->frames[row].gpuState[size_t(pass)]!=GpuState::Valid){Cancel("Interrupted: incomplete cloud GPU measurements; raw frames retained");return;}
        if(l.steadyQueue&&!pending)for(auto row:l.measured){const auto& sample=session->frames[row];
            if(sample.gpuState[size_t(OceanGpuPass::Ocean)]!=GpuState::Valid){Cancel("Interrupted: incomplete ocean GPU measurement in steady queue comparison");return;}
            for(auto pass:{OceanGpuPass::CloudPipeline,OceanGpuPass::CloudVolumeDensitySun,OceanGpuPass::CloudVolumeTemporal,OceanGpuPass::AtmosphereRaymarch})
                if(sample.gpuState[size_t(pass)]!=GpuState::Valid&&sample.gpuState[size_t(pass)]!=GpuState::Skipped){Cancel("Interrupted: incomplete atmosphere GPU observation in steady queue comparison");return;}}
        if(pending){if(Seconds(Clock::now(),stepStarted)>2)Cancel("Interrupted: GPU query drain timeout");return;}
        if(PerformanceAbbaFocus::Active()){
            if(HelperExited())PerformanceAbbaFocus::Release();
            else if(Seconds(Clock::now(),stepStarted)>2)RequestRefocus("focus_helper_did_not_exit_after_acknowledgement");
            return;
        }
        l.checked=true;
        if(++legIndex==legs.size()){complete=true;reason="protocol_complete";Stop("automatic_abba_complete");Move(Step::Export);}
        else ApplyLeg();
    }
}
inline void ExportSidecar()
{
    using namespace PerformanceLog;
    if(!session||Busy())return;
    try{
        if(!restored)Restore();running=false;
        if(!restored){complete=false;reason="settings_restore_failed";}
        if(phase!=Phase::Ready||exportPath.empty())throw std::runtime_error("Raw log export failed: "+exportError);
        const auto folder=std::filesystem::u8path(exportPath);const auto target=folder/"automatic_abba.json";
        const auto csvHash=ExeSha256(folder/"frames.csv"),summaryHash=ExeSha256(folder/"summary.json");
        const auto temporary=folder/"automatic_abba.json.part";
        std::ofstream out(temporary,std::ios::binary);out.exceptions(std::ios::badbit|std::ios::failbit);out.imbue(std::locale::classic());out<<std::setprecision(17);
        out<<"{\"schema\":2,\"protocol\":\"ABBA\",\"rounds\":3,\"complete\":"<<((complete&&restored)?"true":"false")
           <<",\"reason\":"<<Quote(reason)<<",\"settings_restored\":"<<(restored?"true":"false")
           <<",\"snapshot_frozen\":true,\"forced_real_wake_rebuild\":true,\"sample_frames\":300,\"baseline_frames\":120,\"original_latency\":"<<savedLatency
           <<",\"original_dedup\":"<<(savedDedup?"true":"false")<<",\"original_wake_preparation_optimized\":"<<(savedPreparation?"true":"false")
           <<",\"original_allow_tearing\":"<<(savedTearing?"true":"false")<<",\"tearing_capable\":"<<(savedTearingCapable?"true":"false")
           <<",\"original_cloud_shared_native\":"<<(savedCloudSharedNative?"true":"false")
           <<",\"locked_cloud_width\":"<<lockedCloudWidth<<",\"locked_cloud_height\":"<<lockedCloudHeight<<",\"locked_cloud_divisor\":"<<lockedCloudDivisor
           <<",\"game_window\":"<<reinterpret_cast<UINT64>(g_renderer.hwnd)<<",\"round_restarts\":"<<restarts
           <<",\"frames_sha256\":"<<Quote(csvHash)<<",\"summary_sha256\":"<<Quote(summaryHash)
           <<",\"condition_hash\":"<<Quote(std::to_string(conditionHash))<<",\"input_hash\":"<<Quote(std::to_string(inputHash))<<",\"output_hash\":"<<Quote(std::to_string(outputHash));
        if(!legs.empty()&&legs.front().steadyQueue)out<<",\"steady_queue_latency_a\":3,\"steady_queue_latency_b\":1";
        out<<",\"legs\":[";
        for(size_t i=0;i<legs.size();++i){const auto& l=legs[i];if(i)out<<',';
            out<<"{\"experiment\":"<<Quote(ExperimentName(l))<<",\"round\":"<<l.round<<",\"order\":"<<l.order<<",\"variant\":"<<Quote(l.b?"B":"A")
               <<",\"wake_preparation_optimized\":"<<(l.preparationOptimized?"true":"false")<<",\"wake_dedup\":"<<(l.dedup?"true":"false")
               <<",\"cloud_shared_native\":"<<(l.sharedNative?"true":"false")<<",\"cloud_warmup_accepted_frames\":"<<l.cloudWarmupStable
               <<",\"allow_tearing\":"<<(l.tearing?"true":"false")<<",\"present_flags\":";
            if(l.presentFlagsObserved)out<<l.presentFlags;else out<<"null";
            out<<",\"attempt\":"<<l.attempt<<",\"discarded\":"<<(l.discarded?"true":"false")<<",\"discard_reason\":"<<Quote(l.discarded?"focus_round_restart":"")<<",\"helper_pid\":"<<l.helperPid
               <<",\"latency\":"<<l.latency<<",\"checked\":"<<(l.checked?"true":"false")<<",\"input_hash\":"<<Quote(std::to_string(l.inputHash))<<",\"output_hash\":"<<Quote(std::to_string(l.outputHash))
               <<",\"focus_begin_qpc\":"<<l.focusBegin<<",\"focus_end_qpc\":"<<l.focusEnd<<",\"focus_frequency\":"<<l.focusFrequency<<",\"return_serial_before\":"<<l.returnSerial<<'}';}
        out<<"],\"rows\":[";for(size_t i=0;i<rows.size();++i){const auto& r=rows[i];if(i)out<<',';
            const auto& f=session->frames[r.row];
            out<<"{\"row\":"<<r.row<<",\"source_frame\":"<<f.source<<",\"leg\":"<<r.leg<<",\"phase\":"<<Quote(StepName(r.step))
               <<",\"foreground_begin_window\":"<<f.foregroundBeginWindow<<",\"foreground_end_window\":"<<f.foregroundEndWindow
               <<",\"foreground_begin_pid\":"<<f.foregroundBeginPid<<",\"foreground_end_pid\":"<<f.foregroundEndPid<<'}';}
        out<<"],\"focus_interruptions\":[";
        for(size_t i=0;i<focusInterruptions.size();++i){if(i)out<<',';const auto& e=focusInterruptions[i];
            out<<"{\"leg\":"<<e.leg<<",\"source_frame\":"<<e.source<<",\"phase\":"<<Quote(StepName(e.phase))<<",\"cause\":"<<Quote(e.cause)<<",\"flags\":"<<e.flags
               <<",\"begin_window\":"<<e.beginWindow<<",\"end_window\":"<<e.endWindow<<",\"begin_pid\":"<<e.beginPid<<",\"end_pid\":"<<e.endPid
               <<",\"helper_state\":"<<e.helperState<<",\"helper_failure\":"<<e.helperFailure<<'}';}
        out<<"]}\n";out.close();std::filesystem::rename(temporary,target);path=target.u8string();
        status=complete&&restored?"ABBA complete; raw logs + automatic_abba.json exported. Settings restored.":"ABBA interrupted; partial raw logs retained; no comparison conclusion.";
    }catch(const std::exception& e){error=e.what();status="Automatic comparison export failed; raw log remains available";}
    session.reset();latencyDevice.Reset();
}
inline void Poll(){PerformanceLog::PollWriter();if(session&&step==Step::Export&&!PerformanceLog::Busy())ExportSidecar();}
inline bool HandleMessage(UINT message,WPARAM wParam)
{
    if(!running)return false;
    if(message==WM_CLOSE||message==WM_DESTROY){Cancel("Interrupted: application closed");return false;}
    // Focus messages can describe child focus or an activation handoff. Preserve
    // their raw log flags; inspect actual HWNDs at frame boundaries before acting.
    if((message==WM_KEYDOWN||message==WM_SYSKEYDOWN)&&(wParam==VK_ESCAPE||wParam==VK_F1)){Cancel("Interrupted by user; partial logs retained");return true;}
    if(message==WM_KEYDOWN||message==WM_KEYUP||message==WM_SYSKEYDOWN||message==WM_SYSKEYUP||message==WM_CHAR||message==WM_INPUT||
       (message>=WM_MOUSEFIRST&&message<=WM_MOUSELAST)){ResetGameKeys();return true;}return false;
}
inline void Shutdown() noexcept
{
    try{if(running)Cancel("Interrupted: renderer shutdown");PerformanceLog::Shutdown();Poll();}catch(...){if(running)Restore();running=false;}
}
inline void DrawUi()
{
    Poll();ImGui::SeparatorText("Automatic A/B comparison");ImGui::TextWrapped("%s",status.c_str());
    if(!reason.empty())ImGui::TextWrapped("Stop reason: %s",reason.c_str());
    ImGui::BeginDisabled(running||PerformanceLog::Busy()||session!=nullptr||CloudComparison::running);
    ImGui::Combo("Comparison",&mode,"Wake + foreground recovery\0Wake only\0Foreground recovery only\0Wake preparation only\0Presentation recovery only\0Cloud shared trace only\0Steady queue only\0");
    if(ImGui::Button("Start automatic ABBA (3 rounds)"))Start();ImGui::EndDisabled();
    ImGui::TextWrapped("Sail/turn first to build a wake, then start. Holds the current scene/camera and repeats A-B-B-A three times. VSync is temporarily off; quality stays unchanged. Recovery switches to its own window for 2 seconds per leg. Usually 2-8 minutes; slower computers take longer. Brief focus interruptions automatically repeat the affected full round; all attempts are kept. Esc cancels. All settings are restored.");
    if(mode==3)ImGui::TextWrapped("Wake preparation: compares the original preparation with the optimized preparation on the same complete wake. No automatic focus switching.");
    if(mode==4)ImGui::TextWrapped("Presentation recovery: compares two VSync-off display paths on the same scene. Keeps the original queue limit and switches out for two seconds.");
    if(mode==5)ImGui::TextWrapped("Cloud shared trace: compares accepted and trial cloud composition at the same quality. Waits for stable history in each leg; no focus switching. Restores your trial setting when finished.");
    if(mode==6)ImGui::TextWrapped("Steady queue: compares queue limit 3 (A) with 1 (B), without switching windows. Each leg fully warms up, settles for 8 frames, then records 300 frames. Rendering quality and display flags stay fixed. This measures elapsed frame/pass time, not GPU busy time. Your pre-test queue limit is restored.");
    if(!path.empty()){ImGui::TextWrapped("Output: %s",path.c_str());if(ImGui::Button("Copy ABBA result folder"))ImGui::SetClipboardText(std::filesystem::u8path(path).parent_path().u8string().c_str());}
    if(!error.empty())ImGui::TextWrapped("%s",error.c_str());
}
inline void DrawOverlay()
{
    if(!running)return;ImGui::SetNextWindowPos(ImVec2(15,75),ImGuiCond_Always);ImGui::SetNextWindowBgAlpha(.8f);
    ImGui::Begin("Automatic comparison",nullptr,ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoInputs|ImGuiWindowFlags_NoDecoration);
    const auto& l=legs[std::min(legIndex,legs.size()-1)];
    ImGui::Text("ABBA %zu/%zu | %s | round %d | %c | %s",std::min(legIndex+1,legs.size()),legs.size(),ExperimentName(l),l.round+1,l.b?'B':'A',StepName(step));
    ImGui::Text("Automatic round retries: %u. Esc cancels and restores settings.",restarts);ImGui::End();
}
}
