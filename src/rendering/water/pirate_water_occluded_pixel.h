#pragma once
#include "pirate_render_water_pixel_policy_original_cpu.h"

// Never infer visibility from shore distance/history. The original town
// policy is retained; ordinary sailing validates the actual main draw below.
namespace WaterOccludedPixel
{
inline bool requested = TownEnvironmentFlag(L"PIRATEDX_WATER_OCCLUDED_PIXEL", true);
inline const bool seaViewRequested = TownEnvironmentFlag(L"PIRATEDX_WATER_OCCLUDED_SEA_VIEW", false);
inline bool mainSeaRequested = TownEnvironmentFlag(L"PIRATEDX_SEA_OPAQUE_WATER_CULL", true);
inline bool mainSeaActive = false;
inline const char* mainSeaReason = "not_drawn";
inline bool active = false;
inline const char* reason = "not_started";
inline void BeginFrame()
{
    mainSeaActive = false;
    mainSeaReason = "not_drawn";
    active = false;
    reason = "off";
    using Reason55=PirateRender::OriginalWaterPixelReasonCpu55;
    using Inputs55=PirateRender::OriginalWaterPixelScopeObservationCpu55;
    const auto result=PirateRender::ResolveOriginalWaterPixelPolicyCpu79a(
        [&](auto field)->std::optional<bool> {
            if(field==&Inputs55::requested)return requested;
            if(field==&Inputs55::townQualityApplies)return TownQualityAppliesToCurrentGoldenwake();
            if(field==&Inputs55::seaViewRequested)return seaViewRequested;
            if(field==&Inputs55::seaViewScope)return TownSeaViewGoldenwakeOptimizationScope();
            if(field==&Inputs55::pauseMenuOpen)return g_game.pauseMenuOpen;
            if(field==&Inputs55::townVisualLab)return g_townVisualLab.enabled;
            if(field==&Inputs55::townWorldLightLab)return g_townWorldLightLab.enabled;
            if(field==&Inputs55::goldenwakeWalkLab)return g_goldenwakeWalkLab.enabled;
            if(field==&Inputs55::waterOcclusionEnabled)return TownWaterOcclusion::enabled;
            if(field==&Inputs55::reflectionDeferRequested)return TownReflectionDefer::requested;
            throw std::runtime_error("Unknown original water pixel-policy operand.");
        },[&]()->std::optional<bool> {
            const auto eye=g_game.camera.position;
            return std::isfinite(eye.x) && std::isfinite(eye.y) && std::isfinite(eye.z) &&
                eye.y > PlayerWaterSurfaceY(eye) + 0.05f;
        },[&]()->std::optional<bool> {
            if(!g_renderer.depthTexture || !g_renderer.waterDepthTexture)return false;
            D3D11_TEXTURE2D_DESC source{},copy{};
            g_renderer.depthTexture->GetDesc(&source);g_renderer.waterDepthTexture->GetDesc(&copy);
            return source.Format==DXGI_FORMAT_R24G8_TYPELESS && copy.Format==source.Format &&
                source.Width==copy.Width && source.Height==copy.Height &&
                source.SampleDesc.Count==1 && copy.SampleDesc.Count==1 &&
                source.MipLevels==1 && copy.MipLevels==1 && source.ArraySize==1 && copy.ArraySize==1;
        });
    if(!result)throw std::runtime_error("Original DX11 water pixel-policy operands unexpectedly unresolved.");
    active=*result==Reason55::CurrentOpaqueDepth;
    reason=PirateRender::OriginalWaterPixelReasonNameCpu79a(*result);
}

// Called only by the main DrawWaterObjects, after its existing opaque-depth
// CopyResource. Reflection generation never enters this draw path. Retain the
// existing PS and its strict four-D24-step guard; no silhouette/shore masks.
inline void PrepareMainSea(const XMFLOAT3& eye, bool hasPreparedWater)
{
    mainSeaActive = false;
    mainSeaReason = "off";
    if (!requested || !mainSeaRequested) return;
    mainSeaReason = "outside_sea";
    if (active || g_game.flow != GameFlow::Playing || g_game.scene != SceneKind::WorldMap ||
        (g_game.mode != PlayerMode::ShipSteering && g_game.mode != PlayerMode::DeckWalk) ||
        g_game.pauseMenuOpen || g_townGameplayTestActive || g_townVisualLab.enabled ||
        g_townWorldLightLab.enabled || g_goldenwakeWalkLab.enabled || PirateControlledCreature::OwnsPlayer() ||
        g_authoredMaterial.reflectionPass) return;
    // Release also requests the town predicate globally. It cannot run in
    // ordinary steering/deck mode: only reject its actual observation scope
    // or this draw's deferred/prepared state, not a process-wide request.
    mainSeaReason = "prepared_water";
    if (hasPreparedWater) return;
    mainSeaReason = "deferred_reflection";
    if (TownWaterOcclusion::runtime.stageB || TownReflectionDefer::deferred) return;
    mainSeaReason = "other_water_experiment";
    if (TownWaterOcclusion::enabled && TownWaterOcclusion::ObservationSession()) return;
    mainSeaReason = "external_predicate";
    ComPtr<ID3D11Predicate> externalPredicate;
    BOOL predicateValue = FALSE;
    g_renderer.context->GetPredication(&externalPredicate, &predicateValue);
    if (externalPredicate) return;
    const auto& show = PirateGraphics::showcase;
    mainSeaReason = "nonstandard_water";
    if (show.wireframe || show.waterWireframe || !show.waterShading || show.tessellation != 0 ||
        show.displacement != 1.0f || show.meshView != 0 || show.screenView != 0 ||
        g_townMaterialDiagnostic != 0 || g_game.debugCloudDiagnosticView != 0) return;
    mainSeaReason = "camera_at_or_below_water";
    if (!std::isfinite(eye.x) || !std::isfinite(eye.y) || !std::isfinite(eye.z)) return;
    const float surface = PlayerWaterSurfaceY(eye);
    if (!std::isfinite(surface) || eye.y <= surface + 0.05f) return;

    mainSeaReason = "depth_resource";
    if (!g_renderer.depthTexture || !g_renderer.waterDepthTexture || !g_renderer.depthView ||
        !g_renderer.waterDepthSrv || g_renderer.depthTexture.Get() == g_renderer.waterDepthTexture.Get()) return;
    D3D11_TEXTURE2D_DESC source{}, copy{};
    g_renderer.depthTexture->GetDesc(&source); g_renderer.waterDepthTexture->GetDesc(&copy);
    if (source.Format != DXGI_FORMAT_R24G8_TYPELESS || copy.Format != source.Format ||
        !source.Width || !source.Height || source.Width != copy.Width || source.Height != copy.Height ||
        source.SampleDesc.Count != 1 || copy.SampleDesc.Count != 1 ||
        source.SampleDesc.Quality != 0 || copy.SampleDesc.Quality != 0 ||
        source.MipLevels != 1 || copy.MipLevels != 1 || source.ArraySize != 1 || copy.ArraySize != 1) return;
    ComPtr<ID3D11Resource> depthResource, sampledResource;
    g_renderer.depthView->GetResource(&depthResource);
    g_renderer.waterDepthSrv->GetResource(&sampledResource);
    if (depthResource.Get() != g_renderer.depthTexture.Get() ||
        sampledResource.Get() != g_renderer.waterDepthTexture.Get()) return;
    D3D11_DEPTH_STENCIL_VIEW_DESC dsv{};
    D3D11_SHADER_RESOURCE_VIEW_DESC srv{};
    g_renderer.depthView->GetDesc(&dsv); g_renderer.waterDepthSrv->GetDesc(&srv);
    if (dsv.Format != DXGI_FORMAT_D24_UNORM_S8_UINT || dsv.ViewDimension != D3D11_DSV_DIMENSION_TEXTURE2D ||
        dsv.Texture2D.MipSlice != 0 || srv.Format != DXGI_FORMAT_R24_UNORM_X8_TYPELESS ||
        srv.ViewDimension != D3D11_SRV_DIMENSION_TEXTURE2D || srv.Texture2D.MostDetailedMip != 0 ||
        srv.Texture2D.MipLevels != 1) return;

    mainSeaReason = "viewport";
    UINT count = 1;
    D3D11_VIEWPORT viewport{};
    g_renderer.context->RSGetViewports(&count, &viewport);
    if (count != 1 || viewport.TopLeftX != 0 || viewport.TopLeftY != 0 ||
        viewport.Width != static_cast<float>(source.Width) || viewport.Height != static_cast<float>(source.Height) ||
        viewport.MinDepth != 0 || viewport.MaxDepth != 1) return;
    mainSeaReason = "depth_state";
    if (!g_renderer.depthState) return;
    D3D11_DEPTH_STENCIL_DESC state{};
    g_renderer.depthState->GetDesc(&state);
    if (!state.DepthEnable || state.DepthFunc != D3D11_COMPARISON_LESS ||
        state.DepthWriteMask != D3D11_DEPTH_WRITE_MASK_ALL || state.StencilEnable) return;
    mainSeaActive = true;
    mainSeaReason = "current_opaque_depth";
}
inline void WriteCsvHeader(std::ostream& out)
{
    out << ",water_occluded_pixel_schema,water_occluded_pixel_requested,water_occluded_pixel_active_latest,water_occluded_pixel_reason";
}
inline void WriteCsv(std::ostream& out)
{
    out << ",1," << requested << ',' << active << ',' << reason;
}
}
