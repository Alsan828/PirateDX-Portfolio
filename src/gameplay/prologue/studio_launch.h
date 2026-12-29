#pragma once
// The first view owns the voyage buffers, water emitters and lazy driver
// programs. Build it before the title starts to fade. The same Render() path
// preserves scene quality and initializes real temporal samples at t = 0.
namespace PiratePrologue::FirstView {
using Clock=std::chrono::steady_clock;
inline ComPtr<ID3D11Query> done;
inline Clock::time_point started,requested;
inline void Submit(){
    bool warmSea=Frame45::plan.on && Tidebreak::Active();
    if(g_game.flow!=GameFlow::Playing ||
        (!warmSea && (!Active() || !story.started || !GullhookArt::Studio::Enabled())) ||
        TownEnvironmentFlag(L"PIRATEDX_STUDIO_COLD",false))return;
    D3D11_QUERY_DESC tag{};tag.Query=D3D11_QUERY_EVENT;
    if(FAILED(g_renderer.device->CreateQuery(&tag,done.ReleaseAndGetAddressOf())))return;
    started=Clock::now();
    struct Cover {
        Cover(){
            warmingView=true;
            Frame45::priming=Frame45::plan.on;
            Frame45::story=Active();
        }
        ~Cover(){warmingView=false;Frame45::priming=false;Frame45::story=false;}
    } cover;
    Render(g_game.timeSeconds);
    g_renderer.context->End(done.Get());
    g_renderer.context->Flush();
    requested=Clock::now();
}
// Return to the same window message loop that handles the other resource
// stages while the DX11 event is pending. No input or simulation is advanced.
inline bool Wait(){
    const auto at=Clock::now();
    const HRESULT status=g_renderer.context->GetData(done.Get(),nullptr,0,D3D11_ASYNC_GETDATA_DONOTFLUSH);
    using Ms=std::chrono::duration<double,std::milli>;
    if(status==S_FALSE && Ms(at-requested).count()<(Frame45::plan.on?75000.:1800.)){
        Sleep(1);
        return true;
    }
    done.Reset();
    char result[192]{};
    std::snprintf(result,sizeof(result),"chapter=%d cpu=%.2f wait=%.2f total=%.2f status=%ld",
        Stage(),Ms(requested-started).count(),Ms(at-requested).count(),Ms(at-started).count(),long(status));
    WriteRuntimeDiagnostic("studio_opening",result);
    return false;
}
}

