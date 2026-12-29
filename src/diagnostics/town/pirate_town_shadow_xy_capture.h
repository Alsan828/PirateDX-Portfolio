#pragma once
#include <iterator>
#include <new>
#include "rendering/town/lighting/pirate_town_shadow_xy_cull.h"

namespace TownShadowXYCapture
{
// Depth-prepass declarations come later in UI; read its identical process flag.
inline const bool depthPrepassRequested = TownEnvironmentFlag(L"PIRATEDX_TOWN_DEPTH_PREPASS",false);
enum class State { Idle, Armed, Pending, Complete, Failed };
inline State state = State::Idle;
inline const char* status = "F3 CAPTURE ONCE";
inline ComPtr<ID3D11Texture2D> candidate, original, staging[2];
inline ComPtr<ID3D11DepthStencilView> candidateDsv;
inline ComPtr<ID3D11Query> event;
inline ID3D11Device* device = nullptr;
inline D3D11_TEXTURE2D_DESC desc{};
inline UINT presentationWidth = 0, presentationHeight = 0;
inline uint64_t worldGeneration = 0;
inline TownPerfClock::time_point startedAt{};
inline std::array<std::vector<uint8_t>,2> depth;
inline std::string metadata, exeHash;
inline uint64_t candidateSkipped = 0, candidateIndices = 0, mismatch = 0;
inline uint32_t maxDelta = 0;
inline UINT minX = 0, minY = 0, maxX = 0, maxY = 0;
inline bool positiveExact = false;
inline bool submissionsMatch = false;
// Extra diagnostic pass must not inflate the normal frame's CPU submission counters.
struct CounterIsolation
{
    decltype(g_townPerf) perf = g_townPerf;
    decltype(g_townSharedSurfaceDraws) shared = g_townSharedSurfaceDraws;
    TownShadowXYObserver::FrameRecord observer = TownShadowXYObserver::record;
    ~CounterIsolation()
    {
        g_townPerf = perf; g_townSharedSurfaceDraws = shared;
        TownShadowXYObserver::record = observer;
        TownShadowXYCull::passEnabled = false;
        g_townAuthoredBinding.scoped = false;
        EndAuthoredMaterial();
    }
};
inline void Release()
{
    candidate.Reset(); candidateDsv.Reset(); original.Reset(); event.Reset();
    for (auto& texture : staging) texture.Reset();
    for (auto& bytes : depth) bytes.clear();
}
inline void Report()
{
    std::ofstream out(TownPerformanceDirectory()/"shadow_xy_capture.json");
    out.imbue(std::locale::classic());
    out << "{\"capture_process\":true,\"exclude_from_fps\":true,\"status\":" << std::quoted(status)
        << ",\"state\":" << static_cast<unsigned>(state) << ",\"positive_exact_match\":" << (positiveExact ? "true" : "false")
        << ",\"mismatch_pixels\":" << mismatch << ",\"max_depth_code_delta\":" << maxDelta
        << ",\"mismatch_bbox\":[" << minX << ',' << minY << ',' << maxX << ',' << maxY << ']'
        << ",\"candidate_skipped\":" << candidateSkipped << ",\"candidate_skipped_indices\":" << candidateIndices
        << ",\"submission_counts_match\":" << (submissionsMatch ? "true" : "false")
        << metadata << "}\n";
    if (!out) { state = State::Failed; status = "REPORT WRITE FAILED"; positiveExact = false; }
}
inline void Fail(const char* why)
{
    state = State::Failed; status = why; positiveExact = false; Release(); Report();
}
inline bool Conflict()
{
    return TownPipelineStatistics::requested || depthPrepassRequested ||
        TownShadowReceiver::diagnostic || g_game.debugCloudDiagnosticView != 0 || g_townMaterialDiagnostic != 0 ||
        TownEnvironmentFlag(L"PIRATEDX_TOWN_WATER_OCCLUSION_QUERY",false) ||
        TownEnvironmentFlag(L"PIRATEDX_TOWN_WATER_PREDICATION",false);
}
inline void RequestArm()
{
    if (!TownShadowXYCull::captureRequested || state != State::Idle) return;
    if (Conflict()) { Fail("CONFLICTING DIAGNOSTIC"); return; }
    if (!TownShadowXYBounds::Scope()) { Fail("OUTSIDE TOWN TEST"); return; }
    if (!g_townPerfEnabled) { Fail("SUBMISSION COUNTERS REQUIRED"); return; }
    wchar_t path[32768]{};
    const DWORD length = GetModuleFileNameW(nullptr,path,static_cast<DWORD>(std::size(path)));
    if (!length || length >= std::size(path)) { Fail("EXE PATH FAILED"); return; }
    std::ifstream exe(std::filesystem::path(path),std::ios::binary);
    const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(exe)),std::istreambuf_iterator<char>());
    exeHash = !exe.bad() && !bytes.empty() ? TownLightGridSha256(bytes) : std::string{};
    if (exeHash.empty()) { Fail("EXE HASH FAILED"); return; }
    state = State::Armed; status = "ARMED"; startedAt = TownPerfClock::now();
    device = g_renderer.device.Get(); original = g_renderer.shadowDepthTexture;
    presentationWidth = g_renderer.width; presentationHeight = g_renderer.height;
    worldGeneration = g_goldenwakeRawHeightGeneration;
    Report();
}
inline bool StillValid()
{
    if (Conflict()) { Fail("DIAGNOSTIC CONFLICT CHANGED"); return false; }
    if (!TownShadowXYBounds::Scope()) { Fail("SCOPE EXIT"); return false; }
    if (device != g_renderer.device.Get()) { Fail("DEVICE CHANGED"); return false; }
    if (original.Get() != g_renderer.shadowDepthTexture.Get() ||
        presentationWidth != g_renderer.width || presentationHeight != g_renderer.height)
    { Fail("TARGET OR PRESENTATION RESIZED"); return false; }
    if (worldGeneration != g_goldenwakeRawHeightGeneration) { Fail("WORLD CHANGED"); return false; }
    if (TownPerfClock::now()-startedAt > std::chrono::seconds(10)) { Fail("CAPTURE TIMEOUT"); return false; }
    return true;
}
inline bool PrepareResources()
{
    if (!TownShadowXYCull::captureRequested || state != State::Armed || !StillValid()) return false;
    if (!original) { Fail("SHADOW TARGET UNAVAILABLE"); return false; }
    original->GetDesc(&desc);
    if (desc.Format != DXGI_FORMAT_R24G8_TYPELESS || desc.SampleDesc.Count != 1 ||
        desc.Width != kShadowMapSize || desc.Height != kShadowMapSize || desc.MipLevels != 1 || desc.ArraySize != 1)
    { Fail("UNSUPPORTED SHADOW FORMAT"); return false; }
    D3D11_TEXTURE2D_DESC targetDesc = desc;
    if (FAILED(g_renderer.device->CreateTexture2D(&targetDesc,nullptr,&candidate)))
    { Fail("CANDIDATE ALLOCATION FAILED"); return false; }
    D3D11_DEPTH_STENCIL_VIEW_DESC view{};
    g_renderer.shadowDepthView->GetDesc(&view);
    if (view.Format != DXGI_FORMAT_D24_UNORM_S8_UINT ||
        FAILED(g_renderer.device->CreateDepthStencilView(candidate.Get(),&view,&candidateDsv)))
    { Fail("CANDIDATE DSV FAILED"); return false; }
    targetDesc.Usage = D3D11_USAGE_STAGING; targetDesc.BindFlags = 0;
    targetDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ; targetDesc.MiscFlags = 0;
    for (auto& texture : staging)
        if (FAILED(g_renderer.device->CreateTexture2D(&targetDesc,nullptr,&texture)))
        { Fail("STAGING ALLOCATION FAILED"); return false; }
    const D3D11_QUERY_DESC query{D3D11_QUERY_EVENT,0};
    if (FAILED(g_renderer.device->CreateQuery(&query,&event)))
    { Fail("EVENT ALLOCATION FAILED"); return false; }
    return true;
}
inline void SaveMetadata(uint64_t candidateDraws, uint64_t referenceDraws)
{
    XMFLOAT4X4 light{}; XMStoreFloat4x4(&light,g_renderLightViewProjection);
    const WeatherState weather = WeatherStateAtTime(GameClockSeconds());
    std::ostringstream out; out.imbue(std::locale::classic()); out << std::setprecision(9);
    out << ",\"exe_sha256\":" << std::quoted(exeHash) << ",\"frame\":" << TownShadowXYCull::frame
        << ",\"world_seed\":" << g_game.worldSeed << ",\"world_generation\":" << worldGeneration
        << ",\"lighting_source_sha256\":" << std::quoted(g_townWorldLighting.gridAudit.sourceSha256)
        << ",\"game_time\":" << g_game.timeSeconds << ",\"test_clock_s\":" << g_townGameplayTestClock
        << ",\"weather_revision\":" << g_game.weatherRevision << ",\"weather_field_revision\":" << g_game.weatherFieldRevision
        << ",\"weather\":[" << weather.cloudCover << ',' << weather.rain << ',' << weather.fog << ',' << weather.wind << ']'
        << ",\"player\":[" << g_game.captainPosition.x << ',' << g_game.captainPosition.y << ',' << g_game.captainPosition.z << ']'
        << ",\"camera\":[" << g_renderCameraPosition.x << ',' << g_renderCameraPosition.y << ',' << g_renderCameraPosition.z
        << ',' << g_game.camera.yaw << ',' << g_game.camera.pitch << ']'
        << ",\"width\":" << desc.Width << ",\"height\":" << desc.Height
        << ",\"resource_format\":" << static_cast<unsigned>(desc.Format)
        << ",\"dsv_format\":" << static_cast<unsigned>(DXGI_FORMAT_D24_UNORM_S8_UINT)
        << ",\"sample_count\":1,\"valid_pixels\":" << uint64_t(desc.Width)*desc.Height
        << ",\"depth_encoding\":\"D24 little endian, 3 bytes per pixel, stencil ignored\""
        << ",\"scene_uses_original_shadow\":true,\"candidate_town_draws\":" << candidateDraws
        << ",\"reference_town_draws\":" << referenceDraws
        << ",\"guard_world\":" << TownShadowXYCull::projection.texelGuard
        << ",\"candidate_invalid_bounds\":" << TownShadowXYCull::counts.invalid << ",\"light_vp\":[";
    for (unsigned r=0; r<4; ++r) for (unsigned c=0; c<4; ++c)
    { if (r || c) out << ','; out << light.m[r][c]; }
    out << "],\"loaded_buildings\":[";
    bool first = true;
    for (const auto& building : g_goldenwakeWorld.buildings)
    {
        if (!first) out << ','; first = false;
        out << "{\"id\":" << std::quoted(building.id) << ",\"path\":" << std::quoted(building.path)
            << ",\"signature\":" << building.signature << '}';
    }
    out << ']'; metadata = out.str();
}
inline void QueueCopies(uint64_t candidateDraws, uint64_t referenceDraws)
{
    candidateSkipped = TownShadowXYCull::counts.skipped;
    candidateIndices = TownShadowXYCull::counts.skippedIndices;
    submissionsMatch = candidateDraws+candidateSkipped == referenceDraws;
    SaveMetadata(candidateDraws,referenceDraws);
    g_renderer.context->OMSetRenderTargets(0,nullptr,nullptr);
    g_renderer.context->CopyResource(staging[0].Get(),candidate.Get());
    g_renderer.context->CopyResource(staging[1].Get(),original.Get());
    g_renderer.context->End(event.Get());
    // Match the normal shadow pass's output binding on return.
    g_renderer.context->OMSetRenderTargets(0,nullptr,g_renderer.shadowDepthView.Get());
    state = State::Pending; status = "READBACK PENDING"; Report();
}
inline void Poll()
{
    if (!TownShadowXYCull::captureRequested || (state != State::Armed && state != State::Pending)) return;
    if (!StillValid() || state != State::Pending) return;
    BOOL complete = FALSE;
    const HRESULT hr = g_renderer.context->GetData(event.Get(),&complete,sizeof(complete),D3D11_ASYNC_GETDATA_DONOTFLUSH);
    if (FAILED(hr)) { Fail("EVENT READBACK FAILED"); return; }
    if (hr != S_OK || !complete) return;
    for (size_t i=0; i<2; ++i)
    {
        if (!depth[i].empty()) continue;
        std::vector<uint8_t> decoded;
        try { decoded.resize(static_cast<size_t>(desc.Width)*desc.Height*3); }
        catch (const std::bad_alloc&) { Fail("CPU READBACK ALLOCATION FAILED"); return; }
        D3D11_MAPPED_SUBRESOURCE mapped{};
        const HRESULT result = g_renderer.context->Map(staging[i].Get(),0,D3D11_MAP_READ,D3D11_MAP_FLAG_DO_NOT_WAIT,&mapped);
        if (result == DXGI_ERROR_WAS_STILL_DRAWING) return;
        if (FAILED(result)) { Fail("DEPTH MAP FAILED"); return; }
        if (mapped.RowPitch < desc.Width*4u)
        { g_renderer.context->Unmap(staging[i].Get(),0); Fail("INVALID ROW PITCH"); return; }
        for (UINT y=0; y<desc.Height; ++y) for (UINT x=0; x<desc.Width; ++x)
        {
            const auto* src = static_cast<const uint8_t*>(mapped.pData)+static_cast<size_t>(y)*mapped.RowPitch+x*4u;
            auto* dst = decoded.data()+(static_cast<size_t>(y)*desc.Width+x)*3;
            std::memcpy(dst,src,3); // D24 low bits only; never hash stencil/padding.
        }
        g_renderer.context->Unmap(staging[i].Get(),0);
        depth[i] = std::move(decoded);
    }
    mismatch = 0; maxDelta = 0; minX = desc.Width; minY = desc.Height; maxX = maxY = 0;
    for (size_t pixel=0; pixel<static_cast<size_t>(desc.Width)*desc.Height; ++pixel)
    {
        const auto read = [&](size_t i) { const auto* p=depth[i].data()+pixel*3;
            return uint32_t(p[0]) | uint32_t(p[1])<<8 | uint32_t(p[2])<<16; };
        const uint32_t a=read(0), b=read(1);
        if (a == b) continue;
        ++mismatch; maxDelta = std::max(maxDelta,a>b ? a-b : b-a);
        const UINT x=static_cast<UINT>(pixel%desc.Width), y=static_cast<UINT>(pixel/desc.Width);
        minX=std::min(minX,x); minY=std::min(minY,y); maxX=std::max(maxX,x); maxY=std::max(maxY,y);
    }
    if (!mismatch) minX=minY=maxX=maxY=0;
    for (size_t i=0; i<2; ++i)
    {
        const char* label = i ? "original" : "candidate";
        const std::string hash = TownLightGridSha256(depth[i]);
        std::ofstream out(TownPerformanceDirectory()/(std::string("shadow_xy_")+label+".d24"),std::ios::binary);
        out.write(reinterpret_cast<const char*>(depth[i].data()),static_cast<std::streamsize>(depth[i].size()));
        if (!out || hash.empty()) { Fail("DEPTH WRITE OR HASH FAILED"); return; }
        metadata += std::string(",\"")+label+"_depth_sha256\":\""+hash+"\"";
    }
    positiveExact = mismatch == 0 && candidateSkipped > 0 && submissionsMatch;
    state = State::Complete;
    status = !submissionsMatch ? "SUBMISSION COUNT MISMATCH" :
        (mismatch ? "DEPTH MISMATCH" : (positiveExact ? "EXACT POSITIVE MATCH" : "EXACT BUT NO SKIPPED DRAWS"));
    Report(); Release();
}
}
