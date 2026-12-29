#pragma once

// Included inside TownWaterOcclusion. A separate experiment in exchanging
// submission work for a bounded wait. Never uses a historical visibility result.
namespace CurrentResult
{
inline const bool requested=TownEnvironmentFlag(L"PIRATEDX_TOWN_WATER_CURRENT_RESULT",false);
inline uint64_t frame=0,samples=0,timeouts=0,failures=0;
inline bool ready=false,skippedReflection=false;
inline double waitMs=0;
inline void BeginFrame() {frame=0;samples=0;ready=false;skippedReflection=false;waitMs=0;}
inline bool ReflectionIsInvisible()
{
    if(!requested || !TownReflectionDefer::DirectScope() || !runtime.stageB ||
        !runtime.issued || !runtime.eligible || runtime.failed || runtime.active>=0 || runtime.currentSlot<0)
        return false;
    auto& slot=runtime.slots[static_cast<size_t>(runtime.currentSlot)];
    if(slot.frame!=runtime.frame || !slot.pending || !slot.probeEnded || !slot.draws || slot.consumersMarked)
        return false;
    ComPtr<ID3D11Predicate> external;BOOL value=FALSE;
    auto* context=g_renderer.context.Get();context->GetPredication(&external,&value);
    if(external)return false;
    const auto start=std::chrono::steady_clock::now();
    UINT64 observed=0;HRESULT status=context->GetData(slot.samples.Get(),&observed,sizeof(observed),D3D11_ASYNC_GETDATA_DONOTFLUSH);
    if(status==S_FALSE)context->Flush();
    while(status==S_FALSE)
    {
        waitMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
        if(waitMs>=100) {++timeouts;return false;}
        SwitchToThread();
        status=context->GetData(slot.samples.Get(),&observed,sizeof(observed),D3D11_ASYNC_GETDATA_DONOTFLUSH);
    }
    waitMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    if(status!=S_OK) {++failures;return false;}
    // Reading a completed query does not retire/reuse its slot. The existing
    // EVENT still covers the subsequent water consumers before pool reuse.
    ready=true;frame=slot.frame;samples=observed;
    skippedReflection=observed==0;
    return skippedReflection;
}
inline void WriteCsvHeader(std::ostream& out)
{
    out<<",water_current_result_requested,water_current_result_ready,water_current_result_frame"
        ",water_current_result_samples,water_current_result_wait_ms,water_current_result_skipped_reflection"
        ",water_current_result_timeouts,water_current_result_failures";
}
inline void WriteCsv(std::ostream& out)
{
    out<<','<<requested<<','<<ready<<','<<frame<<','<<samples<<','<<waitMs<<','<<skippedReflection<<','<<timeouts<<','<<failures;
}
}
