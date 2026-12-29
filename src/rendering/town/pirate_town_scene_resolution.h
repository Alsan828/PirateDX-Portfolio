#pragma once
#include "rendering/passes/pirate_render_opaque_pass.h"
#include <locale>
#include "rendering/water/pirate_crest_spray_depth.h"

// Scene resources only: reflection targets, shadow maps, weather, wake and
// swap-chain/HUD resources keep their independent lifetime and dimensions.
namespace TownSceneResolution
{
struct Resources
{
    decltype(g_renderer.atmosphereRtv) atmosphereRtv{};
    decltype(g_renderer.atmosphereSrv) atmosphereSrv{};
    decltype(g_renderer.atmosphereTexture) atmosphereTexture{};
    decltype(g_renderer.debugCenterDepthReadback) debugCenterDepthReadback{};
    decltype(g_renderer.depthSrv) depthSrv{};
    decltype(g_renderer.depthTexture) depthTexture{};
    decltype(g_renderer.depthView) depthView{};
    decltype(g_renderer.depthView) crestReadOnlyDepthView{};
    decltype(g_renderer.fireBloomRtvs) fireBloomRtvs{};
    decltype(g_renderer.fireBloomSrvs) fireBloomSrvs{};
    decltype(g_renderer.fireBloomTextures) fireBloomTextures{};
    decltype(g_renderer.fireHeatRtv) fireHeatRtv{};
    decltype(g_renderer.fireHeatSrv) fireHeatSrv{};
    decltype(g_renderer.fireHeatTexture) fireHeatTexture{};
    decltype(g_renderer.fireVolumeRtv) fireVolumeRtv{};
    decltype(g_renderer.fireVolumeSrv) fireVolumeSrv{};
    decltype(g_renderer.fireVolumeTexture) fireVolumeTexture{};
    decltype(g_renderer.lowResRtv) lowResRtv{};
    decltype(g_renderer.lowResSrv) lowResSrv{};
    decltype(g_renderer.lowResTexture) lowResTexture{};
    decltype(g_renderer.postProcessRtv) postProcessRtv{};
    decltype(g_renderer.postProcessSrv) postProcessSrv{};
    decltype(g_renderer.postProcessTexture) postProcessTexture{};
    decltype(g_renderer.stylizedDepthSrv) stylizedDepthSrv{};
    decltype(g_renderer.stylizedDepthTexture) stylizedDepthTexture{};
    decltype(g_renderer.stylizedNormalMaskRtv) stylizedNormalMaskRtv{};
    decltype(g_renderer.stylizedNormalMaskSrv) stylizedNormalMaskSrv{};
    decltype(g_renderer.stylizedNormalMaskTexture) stylizedNormalMaskTexture{};
    decltype(g_renderer.viewmodelDepthTexture) viewmodelDepthTexture{};
    decltype(g_renderer.viewmodelDepthView) viewmodelDepthView{};
    decltype(g_renderer.waterDepthSrv) waterDepthSrv{};
    decltype(g_renderer.waterDepthTexture) waterDepthTexture{};
    decltype(g_renderer.waterSceneSrv) waterSceneSrv{};
    decltype(g_renderer.waterSceneTexture) waterSceneTexture{};
    void SwapRenderer()
    {
        std::swap(atmosphereRtv, g_renderer.atmosphereRtv);
        std::swap(atmosphereSrv, g_renderer.atmosphereSrv);
        std::swap(atmosphereTexture, g_renderer.atmosphereTexture);
        std::swap(debugCenterDepthReadback, g_renderer.debugCenterDepthReadback);
        std::swap(depthSrv, g_renderer.depthSrv);
        std::swap(depthTexture, g_renderer.depthTexture);
        std::swap(depthView, g_renderer.depthView);
        std::swap(crestReadOnlyDepthView, CrestSprayDepth::activeReadOnlyView);
        std::swap(fireBloomRtvs, g_renderer.fireBloomRtvs);
        std::swap(fireBloomSrvs, g_renderer.fireBloomSrvs);
        std::swap(fireBloomTextures, g_renderer.fireBloomTextures);
        std::swap(fireHeatRtv, g_renderer.fireHeatRtv);
        std::swap(fireHeatSrv, g_renderer.fireHeatSrv);
        std::swap(fireHeatTexture, g_renderer.fireHeatTexture);
        std::swap(fireVolumeRtv, g_renderer.fireVolumeRtv);
        std::swap(fireVolumeSrv, g_renderer.fireVolumeSrv);
        std::swap(fireVolumeTexture, g_renderer.fireVolumeTexture);
        std::swap(lowResRtv, g_renderer.lowResRtv);
        std::swap(lowResSrv, g_renderer.lowResSrv);
        std::swap(lowResTexture, g_renderer.lowResTexture);
        std::swap(postProcessRtv, g_renderer.postProcessRtv);
        std::swap(postProcessSrv, g_renderer.postProcessSrv);
        std::swap(postProcessTexture, g_renderer.postProcessTexture);
        std::swap(stylizedDepthSrv, g_renderer.stylizedDepthSrv);
        std::swap(stylizedDepthTexture, g_renderer.stylizedDepthTexture);
        std::swap(stylizedNormalMaskRtv, g_renderer.stylizedNormalMaskRtv);
        std::swap(stylizedNormalMaskSrv, g_renderer.stylizedNormalMaskSrv);
        std::swap(stylizedNormalMaskTexture, g_renderer.stylizedNormalMaskTexture);
        std::swap(viewmodelDepthTexture, g_renderer.viewmodelDepthTexture);
        std::swap(viewmodelDepthView, g_renderer.viewmodelDepthView);
        std::swap(waterDepthSrv, g_renderer.waterDepthSrv);
        std::swap(waterDepthTexture, g_renderer.waterDepthTexture);
        std::swap(waterSceneSrv, g_renderer.waterSceneSrv);
        std::swap(waterSceneTexture, g_renderer.waterSceneTexture);
    }
};

template<class T> inline bool Present(const ComPtr<T>& value) { return value.Get() != nullptr; }
template<class T, size_t N> inline bool Present(const T (&values)[N])
{
    return std::all_of(std::begin(values), std::end(values), [](const auto& value) { return Present(value); });
}
template<class T, size_t N> inline bool Present(const std::array<T, N>& values)
{
    return std::all_of(values.begin(), values.end(), [](const auto& value) { return Present(value); });
}

// Only eager resources belong here; cloud coefficients and GPU queries are lazy.
inline const char* MissingRendererResource()
{
#define PIRATE_REQUIRE_SCENE_RESOURCE(member) if (!Present(g_renderer.member)) return #member;
    PIRATE_REQUIRE_SCENE_RESOURCE(atmosphereRtv)
    PIRATE_REQUIRE_SCENE_RESOURCE(atmosphereSrv)
    PIRATE_REQUIRE_SCENE_RESOURCE(atmosphereTexture)
    PIRATE_REQUIRE_SCENE_RESOURCE(debugCenterDepthReadback)
    PIRATE_REQUIRE_SCENE_RESOURCE(depthSrv)
    PIRATE_REQUIRE_SCENE_RESOURCE(depthTexture)
    PIRATE_REQUIRE_SCENE_RESOURCE(depthView)
    PIRATE_REQUIRE_SCENE_RESOURCE(fireBloomRtvs)
    PIRATE_REQUIRE_SCENE_RESOURCE(fireBloomSrvs)
    PIRATE_REQUIRE_SCENE_RESOURCE(fireBloomTextures)
    PIRATE_REQUIRE_SCENE_RESOURCE(fireHeatRtv)
    PIRATE_REQUIRE_SCENE_RESOURCE(fireHeatSrv)
    PIRATE_REQUIRE_SCENE_RESOURCE(fireHeatTexture)
    PIRATE_REQUIRE_SCENE_RESOURCE(fireVolumeRtv)
    PIRATE_REQUIRE_SCENE_RESOURCE(fireVolumeSrv)
    PIRATE_REQUIRE_SCENE_RESOURCE(fireVolumeTexture)
    PIRATE_REQUIRE_SCENE_RESOURCE(lowResRtv)
    PIRATE_REQUIRE_SCENE_RESOURCE(lowResSrv)
    PIRATE_REQUIRE_SCENE_RESOURCE(lowResTexture)
    PIRATE_REQUIRE_SCENE_RESOURCE(postProcessRtv)
    PIRATE_REQUIRE_SCENE_RESOURCE(postProcessSrv)
    PIRATE_REQUIRE_SCENE_RESOURCE(postProcessTexture)
    PIRATE_REQUIRE_SCENE_RESOURCE(stylizedDepthSrv)
    PIRATE_REQUIRE_SCENE_RESOURCE(stylizedDepthTexture)
    PIRATE_REQUIRE_SCENE_RESOURCE(stylizedNormalMaskRtv)
    PIRATE_REQUIRE_SCENE_RESOURCE(stylizedNormalMaskSrv)
    PIRATE_REQUIRE_SCENE_RESOURCE(stylizedNormalMaskTexture)
    PIRATE_REQUIRE_SCENE_RESOURCE(viewmodelDepthTexture)
    PIRATE_REQUIRE_SCENE_RESOURCE(viewmodelDepthView)
    PIRATE_REQUIRE_SCENE_RESOURCE(waterDepthSrv)
    PIRATE_REQUIRE_SCENE_RESOURCE(waterDepthTexture)
    PIRATE_REQUIRE_SCENE_RESOURCE(waterSceneSrv)
    PIRATE_REQUIRE_SCENE_RESOURCE(waterSceneTexture)
#undef PIRATE_REQUIRE_SCENE_RESOURCE
    return nullptr;
}

inline DXGI_FORMAT OpaqueAttachmentViewFormat(PirateRender::AttachmentFormat format)
{
    switch (format)
    {
    case PirateRender::AttachmentFormat::Rgba16Float: return DXGI_FORMAT_R16G16B16A16_FLOAT;
    case PirateRender::AttachmentFormat::Rgba8Unorm: return DXGI_FORMAT_R8G8B8A8_UNORM;
    case PirateRender::AttachmentFormat::D24UnormS8Uint: return DXGI_FORMAT_D24_UNORM_S8_UINT;
    }
    throw std::runtime_error("Unsupported opaque scene attachment format.");
}

inline Resources Create(UINT width, UINT height)
{
    Resources next;
    const PirateRender::OpaqueMeshPassDescription opaquePass{float(width), float(height)};
    D3D11_TEXTURE2D_DESC depthDesc{};
    depthDesc.Width = width;
    depthDesc.Height = height;
    depthDesc.MipLevels = 1;
    depthDesc.ArraySize = 1;
    depthDesc.Format = DXGI_FORMAT_R24G8_TYPELESS;
    depthDesc.SampleDesc.Count = 1;
    depthDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
    ThrowIfFailed(g_renderer.device->CreateTexture2D(&depthDesc, nullptr, &next.depthTexture), "Failed to create depth texture.");
    D3D11_DEPTH_STENCIL_VIEW_DESC depthViewDesc{};
    depthViewDesc.Format = OpaqueAttachmentViewFormat(opaquePass.sceneDepth.format);
    depthViewDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
    ThrowIfFailed(g_renderer.device->CreateDepthStencilView(next.depthTexture.Get(), &depthViewDesc, &next.depthView), "Failed to create depth view.");
    next.crestReadOnlyDepthView = CrestSprayDepth::CreateReadOnlyView(
        g_renderer.device.Get(), next.depthTexture.Get(), depthViewDesc);
    D3D11_TEXTURE2D_DESC viewmodelDepthDesc = depthDesc;
    viewmodelDepthDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    ThrowIfFailed(
        g_renderer.device->CreateTexture2D(
            &viewmodelDepthDesc,
            nullptr,
            &next.viewmodelDepthTexture),
        "Failed to create viewmodel depth texture.");
    ThrowIfFailed(
        g_renderer.device->CreateDepthStencilView(
            next.viewmodelDepthTexture.Get(),
            &depthViewDesc,
            &next.viewmodelDepthView),
        "Failed to create viewmodel depth view.");
    D3D11_SHADER_RESOURCE_VIEW_DESC depthSrvDesc{};
    depthSrvDesc.Format = DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
    depthSrvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    depthSrvDesc.Texture2D.MipLevels = 1;
    ThrowIfFailed(g_renderer.device->CreateShaderResourceView(next.depthTexture.Get(), &depthSrvDesc, &next.depthSrv), "Failed to create depth SRV.");

    D3D11_TEXTURE2D_DESC debugDepthReadbackDesc{};
    debugDepthReadbackDesc.Width = 1;
    debugDepthReadbackDesc.Height = 1;
    debugDepthReadbackDesc.MipLevels = 1;
    debugDepthReadbackDesc.ArraySize = 1;
    debugDepthReadbackDesc.Format = DXGI_FORMAT_R24G8_TYPELESS;
    debugDepthReadbackDesc.SampleDesc.Count = 1;
    debugDepthReadbackDesc.Usage = D3D11_USAGE_STAGING;
    debugDepthReadbackDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    for (int i = 0; i < Renderer::kDebugCenterDepthReadbackCount; ++i)
    {
        ThrowIfFailed(
            g_renderer.device->CreateTexture2D(&debugDepthReadbackDesc, nullptr, &next.debugCenterDepthReadback[i]),
            "Failed to create center-depth debug readback texture.");
    }

    D3D11_TEXTURE2D_DESC stylizedDepthDesc = depthDesc;
    stylizedDepthDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    ThrowIfFailed(g_renderer.device->CreateTexture2D(&stylizedDepthDesc, nullptr, &next.stylizedDepthTexture), "Failed to create stylized solid depth texture.");
    ThrowIfFailed(g_renderer.device->CreateShaderResourceView(next.stylizedDepthTexture.Get(), &depthSrvDesc, &next.stylizedDepthSrv), "Failed to create stylized solid depth SRV.");

    D3D11_TEXTURE2D_DESC waterDepthDesc = depthDesc;
    waterDepthDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    ThrowIfFailed(g_renderer.device->CreateTexture2D(&waterDepthDesc, nullptr, &next.waterDepthTexture), "Failed to create water depth texture.");
    D3D11_SHADER_RESOURCE_VIEW_DESC waterDepthSrvDesc{};
    waterDepthSrvDesc.Format = DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
    waterDepthSrvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    waterDepthSrvDesc.Texture2D.MipLevels = 1;
    ThrowIfFailed(g_renderer.device->CreateShaderResourceView(next.waterDepthTexture.Get(), &waterDepthSrvDesc, &next.waterDepthSrv), "Failed to create water depth SRV.");

    D3D11_TEXTURE2D_DESC lowDesc{};
    lowDesc.Width = width;
    lowDesc.Height = height;
    lowDesc.MipLevels = 1;
    lowDesc.ArraySize = 1;
    // Keep lighting, reflection and refraction in linear HDR until the final
    // blit.  An 8-bit UNORM scene target clipped precisely the highlights that
    // make water read as reflective rather than painted.
    lowDesc.Format = OpaqueAttachmentViewFormat(opaquePass.sceneColor.format);
    lowDesc.SampleDesc.Count = 1;
    lowDesc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    ThrowIfFailed(g_renderer.device->CreateTexture2D(&lowDesc, nullptr, &next.lowResTexture), "Failed to create low-res texture.");
    ThrowIfFailed(g_renderer.device->CreateRenderTargetView(next.lowResTexture.Get(), nullptr, &next.lowResRtv), "Failed to create low-res RTV.");
    ThrowIfFailed(g_renderer.device->CreateShaderResourceView(next.lowResTexture.Get(), nullptr, &next.lowResSrv), "Failed to create low-res SRV.");

    D3D11_TEXTURE2D_DESC normalMaskDesc = lowDesc;
    normalMaskDesc.Format = OpaqueAttachmentViewFormat(opaquePass.stylizedNormalMask.format);
    ThrowIfFailed(g_renderer.device->CreateTexture2D(&normalMaskDesc, nullptr, &next.stylizedNormalMaskTexture), "Failed to create stylized normal-mask texture.");
    ThrowIfFailed(g_renderer.device->CreateRenderTargetView(next.stylizedNormalMaskTexture.Get(), nullptr, &next.stylizedNormalMaskRtv), "Failed to create stylized normal-mask RTV.");
    ThrowIfFailed(g_renderer.device->CreateShaderResourceView(next.stylizedNormalMaskTexture.Get(), nullptr, &next.stylizedNormalMaskSrv), "Failed to create stylized normal-mask SRV.");


    ThrowIfFailed(g_renderer.device->CreateTexture2D(&lowDesc, nullptr, &next.postProcessTexture), "Failed to create post-process texture.");
    ThrowIfFailed(g_renderer.device->CreateRenderTargetView(next.postProcessTexture.Get(), nullptr, &next.postProcessRtv), "Failed to create post-process RTV.");
    ThrowIfFailed(g_renderer.device->CreateShaderResourceView(next.postProcessTexture.Get(), nullptr, &next.postProcessSrv), "Failed to create post-process SRV.");

    D3D11_TEXTURE2D_DESC atmosphereDesc = lowDesc;
    atmosphereDesc.Width = width;
    atmosphereDesc.Height = height;
    ThrowIfFailed(g_renderer.device->CreateTexture2D(&atmosphereDesc, nullptr, &next.atmosphereTexture), "Failed to create atmosphere texture.");
    ThrowIfFailed(g_renderer.device->CreateRenderTargetView(next.atmosphereTexture.Get(), nullptr, &next.atmosphereRtv), "Failed to create atmosphere RTV.");
    ThrowIfFailed(g_renderer.device->CreateShaderResourceView(next.atmosphereTexture.Get(), nullptr, &next.atmosphereSrv), "Failed to create atmosphere SRV.");
    D3D11_TEXTURE2D_DESC fireVolumeDesc = atmosphereDesc;
    fireVolumeDesc.Width = width / 2;
    fireVolumeDesc.Height = height / 2;
    for (size_t i = 0; i < next.fireBloomTextures.size(); ++i)
    {
        ThrowIfFailed(g_renderer.device->CreateTexture2D(&fireVolumeDesc, nullptr, &next.fireBloomTextures[i]), "Failed to create fire bloom texture.");
        ThrowIfFailed(g_renderer.device->CreateRenderTargetView(next.fireBloomTextures[i].Get(), nullptr, &next.fireBloomRtvs[i]), "Failed to create fire bloom RTV.");
        ThrowIfFailed(g_renderer.device->CreateShaderResourceView(next.fireBloomTextures[i].Get(), nullptr, &next.fireBloomSrvs[i]), "Failed to create fire bloom SRV.");
    }
    ThrowIfFailed(g_renderer.device->CreateTexture2D(&fireVolumeDesc, nullptr, &next.fireVolumeTexture), "Failed to create half-resolution fire volume texture.");
    ThrowIfFailed(g_renderer.device->CreateRenderTargetView(next.fireVolumeTexture.Get(), nullptr, &next.fireVolumeRtv), "Failed to create fire volume RTV.");
    ThrowIfFailed(g_renderer.device->CreateShaderResourceView(next.fireVolumeTexture.Get(), nullptr, &next.fireVolumeSrv), "Failed to create fire volume SRV.");
    ThrowIfFailed(g_renderer.device->CreateTexture2D(&fireVolumeDesc, nullptr, &next.fireHeatTexture), "Failed to create half-resolution fire heat texture.");
    ThrowIfFailed(g_renderer.device->CreateRenderTargetView(next.fireHeatTexture.Get(), nullptr, &next.fireHeatRtv), "Failed to create fire heat RTV.");
    ThrowIfFailed(g_renderer.device->CreateShaderResourceView(next.fireHeatTexture.Get(), nullptr, &next.fireHeatSrv), "Failed to create fire heat SRV.");
    D3D11_TEXTURE2D_DESC waterSceneDesc = lowDesc;
    waterSceneDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    ThrowIfFailed(g_renderer.device->CreateTexture2D(&waterSceneDesc, nullptr, &next.waterSceneTexture), "Failed to create water scene texture.");
    ThrowIfFailed(g_renderer.device->CreateShaderResourceView(next.waterSceneTexture.Get(), nullptr, &next.waterSceneSrv), "Failed to create water scene SRV.");

    return next;
}

// Retain the original group while either low-resolution candidate is active. High/menu
// must never depend on a fresh allocation succeeding under memory pressure.
inline Resources original;
inline ID3D11Device* device = nullptr;
inline uint64_t generation = 0;
inline bool effective = false;
inline UINT failedHeight = 0;
inline bool changedFrame = false;
inline bool performanceResetPending = false;
inline const char* status = "not_initialized";
inline TownPerfClock::time_point changedAt{};
inline double prepareMs = 0;
// Logical texture payload, excluding driver alignment/residency and views.
// Full-size formats total 72 B/pixel; five half-size RGBA16F targets add 10.
// The three 1x1 depth staging textures contribute another 12 bytes.
inline uint64_t SceneTextureBytes(UINT width, UINT height)
{
    return static_cast<uint64_t>(width) * height * 82u + 12u;
}
inline uint64_t lastAuditedGeneration = ~uint64_t{};
inline uint64_t lastAuditedReflectionRevision = ~uint64_t{};
inline UINT lastAuditedRequestedHeight = 0;
inline bool lastAuditedScope = false;
inline const char* lastAuditedStatus = nullptr;

inline bool Scope()
{
    // Pause is deliberately not a size transition. F12 High and all non-town
    // states restore the baseline at the next frame boundary.
    return g_townSceneConfiguredHeight != kRenderHeight && g_townGameplayTestActive &&
        g_game.worldSeed == 0x47574B40u && TownQualityAppliesToCurrentGoldenwake() &&
        TownShadowQuality() == 2 && !g_townVisualLab.enabled &&
        !g_townWorldLightLab.enabled && !g_goldenwakeWalkLab.enabled;
}

inline bool CanToggle() { return Scope(); }

inline const char* PerformanceStatus(UINT height)
{
    if (height == 720) return "town_performance_720p";
    return height == 900 ? "town_performance_900p" : "town_performance_810p";
}

inline void ToggleRequest()
{
    if (!CanToggle()) return;
    g_townSceneRequestedHeight = g_townSceneConfiguredHeight == 720
        ? (g_townSceneRequestedHeight == 720 ? 810 : 720)
        : (g_townSceneRequestedHeight == 900 ? 810 : 900);
    failedHeight = 0;
}

inline void ResetRequestForNewTest()
{
    g_townSceneRequestedHeight = g_townSceneConfiguredHeight;
    failedHeight = 0;
}

inline void UnbindSceneResources()
{
    auto* c = g_renderer.context.Get();
    c->OMSetRenderTargets(0, nullptr, nullptr);
    c->SetPredication(nullptr, FALSE);
    ID3D11ShaderResourceView* empty[D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT]{};
    c->VSSetShaderResources(0, D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT, empty);
    c->HSSetShaderResources(0, D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT, empty);
    c->DSSetShaderResources(0, D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT, empty);
    c->GSSetShaderResources(0, D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT, empty);
    c->PSSetShaderResources(0, D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT, empty);
    c->CSSetShaderResources(0, D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT, empty);
    g_townAuthoredBinding = {};
}

// Measurement reset abandons pending results without reallocating scene/cloud targets.
inline void ResetGpuMeasurements()
{
    // A whole-Render interval may already have begun before an extent or
    // pipeline change. Close its disjoint scope before abandoning the queries;
    // the transition frame deliberately publishes no partial frame timing.
    const int active=g_renderer.oceanGpuQueryActiveIndex;
    if(active>=0&&active<Renderer::kOceanGpuQueryCount&&g_renderer.context&&g_renderer.oceanGpuDisjointQueries[active])
        g_renderer.context->End(g_renderer.oceanGpuDisjointQueries[active].Get());
    TownPipelineStatistics::ResetDevice();
    TownWaterOcclusion::Release();
    TownDepthPrepass::gpuSlots = {};
    TownDepthPrepass::activeGpuSlot = -1;
    TownDepthPrepass::gpuMs = -1;
    TownDepthPrepass::gpuFrame = TownDepthPrepass::gpuRuns = TownDepthPrepass::gpuTotalRuns = 0;
    // Abandon old query objects, not just their flags: no stale result can be
    // reused as a timing from the new extent. Existing lazy creators refill them.
    g_renderer.oceanGpuDisjointQueries = {};
    g_renderer.oceanGpuStartQueries = {}; g_renderer.oceanGpuEndQueries = {};
    g_renderer.oceanGpuQueryIssued = {}; g_renderer.oceanGpuPassMeasured = {};
    g_renderer.oceanGpuSourceFrames = {}; g_renderer.oceanGpuWaterProbeFrames = {};
    g_renderer.oceanGpuQueryActiveIndex = -1; g_renderer.oceanGpuQueryWriteIndex = 0;
    g_renderer.oceanGpuActivePass = OceanGpuPass::Count;
    g_renderer.fireGpuDisjointQueries = {}; g_renderer.fireGpuStartQueries = {}; g_renderer.fireGpuEndQueries = {};
    g_renderer.fireGpuQueryIssued = {}; g_renderer.fireGpuQueryActiveIndex = -1; g_renderer.fireGpuQueryWriteIndex = 0;
    g_game.debugOceanGpuPassTimings = {}; g_game.debugOceanGpuQueriesPending = 0;
    g_game.debugShipWaterGpuMs = g_game.debugShipWaterGpuAverageMs = g_game.debugShipWaterGpuPeakMs = 0;
    g_game.debugShipWaterGpuSamplePeakMs = g_game.debugShipWaterGpuSampleTime = 0;
    g_game.debugFireGpuMs = g_game.debugFireGpuAverageMs = g_game.debugFireGpuPeakMs = 0;
    g_game.debugFireGpuSamplePeakMs = g_game.debugFireGpuSampleTime = 0;
}

inline void InvalidateHistoryAndQueries()
{
    ResetGpuMeasurements();
    CloudVolume::ReleaseSizeResources();
    g_renderer.cloudHistoryValid = false;
    g_renderer.cloudTemporalFrameIndex = 0;
    g_renderer.previousCloudWeatherRevision = 0;
    g_renderer.previousCloudFlow = g_renderer.previousCloudScene = g_renderer.previousCloudMode = -1;
    for (auto& issued : g_renderer.debugCenterDepthReadbackIssued) issued = false;
    g_renderer.debugCenterDepthReadbackWriteIndex = 0;
    g_renderer.debugCenterDepthHit = false;
    g_renderer.debugCenterDepthLastSampleTime = -1;
}

inline void Publish(UINT width, UINT height)
{
    g_sceneRenderWidth = width; g_sceneRenderHeight = height;
    ++generation; changedFrame = true; performanceResetPending = true; changedAt = TownPerfClock::now();
    InvalidateHistoryAndQueries();
}

inline void InitializeOrResize(bool presentationResize = false)
{
    if (device == g_renderer.device.Get() && g_renderer.lowResTexture &&
        (!presentationResize || !MissingRendererResource()))
    {
        if (presentationResize) Publish(SceneRenderWidth(), SceneRenderHeight());
        return;
    }
    auto next = Create(kRenderWidth, kRenderHeight);
    UnbindSceneResources();
    next.SwapRenderer();
    original = {}; device = g_renderer.device.Get();
    effective = false; failedHeight = 0;
    status = "baseline_initialized";
    Publish(kRenderWidth, kRenderHeight);
}

inline bool Settling()
{
    return changedAt != TownPerfClock::time_point{} &&
        TownPerfClock::now() - changedAt < std::chrono::seconds(2);
}

inline void Audit()
{
    if ((g_townSceneConfiguredHeight == kRenderHeight && !g_townPerfEnabled && !TownReflectionTarget::Requested()) ||
        (lastAuditedGeneration == generation && lastAuditedStatus == status &&
            lastAuditedRequestedHeight == g_townSceneRequestedHeight && lastAuditedScope == Scope() &&
            lastAuditedReflectionRevision == TownReflectionTarget::revision)) return;
    std::ofstream out(TownPerformanceDirectory() / "scene_resolution.jsonl", std::ios::app);
    out.imbue(std::locale::classic());
    out << "{\"configured_height\":" << g_townSceneConfiguredHeight
        << ",\"requested_height\":" << g_townSceneRequestedHeight
        << ",\"actual_height\":" << SceneRenderHeight()
        << ",\"low_resolution_effective\":" << (effective ? "true" : "false")
        << ",\"scope\":" << (Scope() ? "true" : "false") << ",\"generation\":" << generation
        << ",\"scene_width\":" << SceneRenderWidth() << ",\"scene_height\":" << SceneRenderHeight()
        << ",\"fire_width\":" << SceneFireWidth() << ",\"fire_height\":" << SceneFireHeight()
        << ",\"presentation_width\":" << g_renderer.width << ",\"presentation_height\":" << g_renderer.height
        << ",\"reflection_width\":" << ActiveWaterReflectionWidth() << ",\"reflection_height\":" << ActiveWaterReflectionHeight()
        << ",\"world_seed\":" << g_game.worldSeed << ",\"status\":" << std::quoted(status)
        << ",\"prepare_ms\":" << prepareMs << ",\"original_scene_retained\":" << (original.lowResTexture ? "true" : "false")
        << ",\"active_scene_texture_payload_bytes\":" << SceneTextureBytes(SceneRenderWidth(), SceneRenderHeight())
        << ",\"retained_original_texture_payload_bytes\":" << (original.lowResTexture ? SceneTextureBytes(kRenderWidth, kRenderHeight) : 0)
        << ",\"texture_bytes_are_logical_not_driver_residency\":true";
    TownReflectionTarget::WriteJson(out);
    out << ",\"quality_accepted\":false,\"fps_accepted\":false}\n";
    out.flush();
    if (out)
    {
        lastAuditedGeneration = generation; lastAuditedStatus = status;
        lastAuditedRequestedHeight = g_townSceneRequestedHeight; lastAuditedScope = Scope();
        lastAuditedReflectionRevision = TownReflectionTarget::revision;
    }
}

inline bool FinishFrameChanges(bool reflectionChanged)
{
    if (reflectionChanged && !changedFrame)
    {
        // Reuse invalidation and warmup, never allocate or swap scene resources
        // for a reflection-only choice. A combined scene change already did it.
        UnbindSceneResources();
        Publish(SceneRenderWidth(), SceneRenderHeight());
    }
    Audit();
    return std::exchange(performanceResetPending, false);
}

// Change the voyage scene extent only after sustained GPU pressure. The swap
// chain and interface keep their display resolution. Fixed-size captures and
// the town's independent quality selection retain ownership of their targets.
inline UINT VoyageHeight()
{
    // Only fixed-clock isolated visual comparisons may pin the scene texture.
    static const bool meter=PiratePrologue::Veil::Metered();
    if(meter && !Frame45::plan.on){
        static const bool full=TownEnvironmentFlag(L"PIRATEDX_STUDIO_LARGE",false);
        return full?kRenderHeight:720;
    }
    constexpr UINT heights[] = {kRenderHeight, 900, 810, 720};
    constexpr UINT pressureBudget = 8, recoveryBudget = 240;
    constexpr uint64_t maxSampleAge = 64;
    static UINT tier = 0, pressure = 0, slowSamples = 0, recovery = 0;
    static uint64_t pressureStart = 0, lastFrame = 0, lastGeneration = 0;
    static uint32_t worldSeed = 0, weatherSeed = 0;
    static bool active = false;
    const auto& gpu = g_game.debugOceanGpuPassTimings[static_cast<size_t>(OceanGpuPass::FrameTotal)];
    if (g_game.flow != GameFlow::Playing ||
        g_game.scene != SceneKind::WorldMap || PirateTownContent::Enabled() ||
        g_townVisualLab.enabled || g_townWorldLightLab.enabled || g_goldenwakeWalkLab.enabled ||
        PiratePerformanceSuite::Active() || CloudComparison::running || CloudComparison::resolutionOverride != 0 ||
        g_townFormalPerformanceValidation)
    {
        active = false;
        Frame45::budget.Reset();
        return kRenderHeight;
    }
    if(Frame45::plan.on){
        active=false;
        const auto& surface=g_game.debugOceanGpuPassTimings[static_cast<size_t>(OceanGpuPass::Ocean)];
        return Frame45::budget.Choose(TownGraphicsSettings::frame,generation,g_game.worldSeed,
            gpu.hasTiming && gpu.executed,gpu.sourceFrame,gpu.ms,surface.hasTiming && surface.executed);
    }
    if (!RenderSampling::adaptiveVoyageResolution)
    {
        active = false;
        // Optional 1:1 scene rendering for a QHD panel or for sampling the
        // sea at 1440p before the normal presentation pass. This is not
        // a change to the UI canvas, scaled towns or the automatic tiers.
        static const bool fineSea = [] {
            wchar_t value[4]{};
            return GetEnvironmentVariableW(L"PIRATEDX_SEALIGHT_FINE",value,4)==1 && value[0]==L'1';
        }();
        return fineSea ? 1440u : kRenderHeight;
    }
    const uint64_t frame = TownGraphicsSettings::frame;
    const bool newVoyage = !active || worldSeed != g_game.worldSeed || weatherSeed != g_game.weatherSeed;
    if (newVoyage || lastGeneration != generation)
    {
        if (newVoyage) tier = 0;
        active = true;
        worldSeed = g_game.worldSeed;
        weatherSeed = g_game.weatherSeed;
        lastGeneration = generation;
        // Queries from a prior voyage or extent can arrive several frames late.
        lastFrame = frame;
        pressure = slowSamples = recovery = 0;
    }
    if (!gpu.hasTiming || !gpu.executed || gpu.sourceFrame <= lastFrame || gpu.sourceFrame > frame ||
        frame - gpu.sourceFrame > maxSampleAge || gpu.ms <= 0 || !std::isfinite(gpu.ms))
        return heights[tier];
    const uint64_t gap = gpu.sourceFrame - lastFrame;
    lastFrame = gpu.sourceFrame;
    if (gap > maxSampleAge) pressure = slowSamples = recovery = 0;
    // DX11 can deliver a burst of consecutive results after a gap. One result
    // can represent a few source frames, but never an entire unsampled interval.
    const UINT weight = gap > maxSampleAge ? 1u : static_cast<UINT>(std::min<uint64_t>(gap, 4));
    const bool canReduce = tier + 1 < std::size(heights);
    if (canReduce && gpu.ms > 14.f)
    {
        if (!pressure) pressureStart = gpu.sourceFrame;
        pressure = std::min(pressure + weight, pressureBudget);
        slowSamples = std::min(slowSamples + 1, 4u);
    }
    else
    {
        pressure = pressure > 2 * weight ? pressure - 2 * weight : 0;
        slowSamples = pressure && slowSamples ? slowSamples - 1 : 0;
    }
    const float recoveryRatio = tier ? static_cast<float>(heights[tier - 1]) / SceneRenderHeight() : 1.f;
    recovery = tier && gpu.ms * recoveryRatio * recoveryRatio < 12.5f
        ? std::min(recovery + weight, recoveryBudget) : 0;
    if (canReduce && pressure == pressureBudget && slowSamples == 4 && gpu.sourceFrame - pressureStart >= 20)
    {
        ++tier;
        pressure = slowSamples = recovery = 0;
    }
    else if (tier && recovery == recoveryBudget)
    {
        --tier;
        pressure = slowSamples = recovery = 0;
    }
    return heights[tier];
}

inline bool BeginFrame(bool reflectionChanged = false)
{
    changedFrame = false;
    InitializeOrResize();
    const UINT voyageHeight = VoyageHeight();
    const bool town = Scope();
    const UINT targetHeight = town ? g_townSceneRequestedHeight : voyageHeight;
    const bool wanted = town || targetHeight != kRenderHeight;
    if (!wanted)
    {
        failedHeight = 0;
        if (effective)
        {
            if (!original.lowResTexture) throw std::runtime_error("Town scene baseline restore is unavailable");
            UnbindSceneResources(); original.SwapRenderer(); original = {};
            effective = false; prepareMs = 0; status = "baseline_restored";
            Publish(kRenderWidth, kRenderHeight);
        }
    }
    else if (SceneRenderHeight() != targetHeight && failedHeight != targetHeight)
    {
        const UINT height = targetHeight;
        const UINT width = height * 16 / 9;
        const auto start = TownPerfClock::now();
        Resources next;
        try
        {
            next = Create(width, height);
        }
        catch (const std::exception&)
        {
            // Keep the currently allocated group (native or low) and the saved
            // native group intact. Retry only on a new request/run or scope entry.
            failedHeight = height; status = "allocation_failed_current_retained";
            prepareMs = std::chrono::duration<double, std::milli>(TownPerfClock::now() - start).count();
            performanceResetPending = true; changedAt = TownPerfClock::now();
            return FinishFrameChanges(reflectionChanged);
        }
        prepareMs = std::chrono::duration<double, std::milli>(TownPerfClock::now() - start).count();
        UnbindSceneResources();
        if (!effective) original.SwapRenderer();
        next.SwapRenderer();
        effective = true; failedHeight = 0;
        status = town ? PerformanceStatus(height) : "voyage_adaptive";
        Publish(width, height);
    }
    else if (SceneRenderHeight() == targetHeight)
    {
        // Cancelling a failed alternate request requires no resource swap.
        status = town ? PerformanceStatus(targetHeight) : "voyage_adaptive";
    }
    return FinishFrameChanges(reflectionChanged);
}

inline void WriteCsvHeader(std::ostream& out)
{
    out << ",town_scene_configured_height,town_scene_requested_height,town_scene_actual_height,scene_width,scene_height,scene_generation,scene_settling,scene_reflection_width,scene_reflection_height,scene_original_retained,scene_active_texture_payload_bytes,scene_retained_texture_payload_bytes";
    TownReflectionTarget::WriteCsvHeader(out);
}
inline void WriteCsv(std::ostream& out)
{
    out << ',' << g_townSceneConfiguredHeight << ',' << g_townSceneRequestedHeight << ',' << SceneRenderHeight()
        << ',' << SceneRenderWidth() << ',' << SceneRenderHeight()
        << ',' << generation << ',' << Settling() << ',' << ActiveWaterReflectionWidth() << ',' << ActiveWaterReflectionHeight()
        << ',' << static_cast<bool>(original.lowResTexture)
        << ',' << SceneTextureBytes(SceneRenderWidth(), SceneRenderHeight())
        << ',' << (original.lowResTexture ? SceneTextureBytes(kRenderWidth, kRenderHeight) : 0);
    TownReflectionTarget::WriteCsv(out);
}
}
