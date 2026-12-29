#pragma once

// Stage A only changes scheduling. Separate, default-off Stage B is restricted
// to Performance; its draw-only consumers live in pirate_town_water_occlusion.h.
namespace TownReflectionDefer
{
inline const bool requested = TownEnvironmentFlag(L"PIRATEDX_TOWN_REFLECTION_DEFER", false);
inline const bool stageBRequested = TownEnvironmentFlag(L"PIRATEDX_TOWN_REFLECTION_PREDICATION", false);
inline const bool captureRequested = TownEnvironmentFlag(L"PIRATEDX_TOWN_REFLECTION_DEFER_CAPTURE", false);
inline const bool earlyRepeatRequested = TownEnvironmentFlag(L"PIRATEDX_TOWN_REFLECTION_DEFER_EARLY_REPEAT", false);
inline const bool earlyTargetSwapRequested = TownEnvironmentFlag(L"PIRATEDX_TOWN_REFLECTION_DEFER_EARLY_TARGET_SWAP", false);
inline const bool srvAuditRequested = TownEnvironmentFlag(L"PIRATEDX_TOWN_REFLECTION_DEFER_SRV_AUDIT", false);
inline const bool srvEntryRestoreRequested = TownEnvironmentFlag(L"PIRATEDX_TOWN_REFLECTION_DEFER_SRV_ENTRY_RESTORE", false);
inline const bool queryOnlyConflict = TownEnvironmentFlag(L"PIRATEDX_TOWN_WATER_OCCLUSION_QUERY", false);
inline const bool queryConflict = queryOnlyConflict ||
    TownEnvironmentFlag(L"PIRATEDX_TOWN_WATER_PREDICATION", false);
inline const bool diagnosticConflict = TownEnvironmentFlag(L"PIRATEDX_TOWN_PIPELINE_STATISTICS", false) ||
    TownEnvironmentFlag(L"PIRATEDX_TOWN_SHADOW_XY_OBSERVE", false) ||
    TownEnvironmentFlag(L"PIRATEDX_TOWN_SHADOW_XY_CAPTURE", false) ||
    TownEnvironmentFlag(L"PIRATEDX_TOWN_SHADOW_RECEIVER_VIEW", false) ||
    TownEnvironmentFlag(L"PIRATEDX_TOWN_DEPTH_PREPASS", false);
inline bool deferred = false;
inline uint64_t frame = 0, fullDynamic = 0, retainedDynamic = 0;
inline const char* reason = "off";
inline double environmentCpuMs = 0;

// Capture actual scalar/vector values, never padding or a pointer to mutable CB data.
struct Environment
{
    XMFLOAT3 camera = g_renderCameraPosition;
    XMFLOAT2 waterClip = g_renderWaterClip;
    bool reflection = g_authoredMaterial.reflectionPass;
    std::array<XMFLOAT4, 18> values = {
        g_renderFogColor, g_renderFogParams, g_renderFogSunDirection, g_renderFogSunColorIntensity,
        g_renderFogAmbientColor, g_renderFogNoiseParams, g_renderFogShadowParams, g_renderFogPhysicalParams,
        g_renderLocalLightPositionRadius, g_renderLocalLightColorIntensity, g_renderLocalLightParams,
        g_renderVolumetricLightParams, g_renderVolumetricCloudParams0, g_renderVolumetricCloudParams1,
        g_renderSceneCloudShadowParams, g_renderSceneLightDirection,
        g_renderSceneLightColorIntensity, g_renderSceneLightingParams};
    void Apply() const
    {
        g_renderCameraPosition = camera; g_renderWaterClip = waterClip;
        g_authoredMaterial.reflectionPass = reflection;
        XMFLOAT4* targets[] = {&g_renderFogColor, &g_renderFogParams, &g_renderFogSunDirection,
            &g_renderFogSunColorIntensity, &g_renderFogAmbientColor, &g_renderFogNoiseParams,
            &g_renderFogShadowParams, &g_renderFogPhysicalParams, &g_renderLocalLightPositionRadius,
            &g_renderLocalLightColorIntensity, &g_renderLocalLightParams, &g_renderVolumetricLightParams,
            &g_renderVolumetricCloudParams0, &g_renderVolumetricCloudParams1, &g_renderSceneCloudShadowParams,
            &g_renderSceneLightDirection, &g_renderSceneLightColorIntensity, &g_renderSceneLightingParams};
        for (size_t i = 0; i < values.size(); ++i) *targets[i] = values[i];
    }
    bool Same(const Environment& other) const
    {
        return std::memcmp(&camera, &other.camera, sizeof(camera)) == 0 &&
            std::memcmp(&waterClip, &other.waterClip, sizeof(waterClip)) == 0 && reflection == other.reflection &&
            std::memcmp(values.data(), other.values.data(), sizeof(XMFLOAT4) * values.size()) == 0;
    }
    std::vector<uint8_t> Bytes() const
    {
        std::vector<uint8_t> bytes;
        const auto append = [&](const void* data, size_t size)
        {
            const auto* p = static_cast<const uint8_t*>(data); bytes.insert(bytes.end(), p, p + size);
        };
        append(&camera, sizeof(camera)); append(&waterClip, sizeof(waterClip));
        bytes.push_back(reflection ? 1 : 0);
        append(values.data(), sizeof(XMFLOAT4) * values.size());
        return bytes;
    }
    bool Finite() const
    {
        if (!std::isfinite(camera.x) || !std::isfinite(camera.y) || !std::isfinite(camera.z) ||
            !std::isfinite(waterClip.x) || !std::isfinite(waterClip.y)) return false;
        for (const auto& v : values)
            if (!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z) || !std::isfinite(v.w)) return false;
        return true;
    }
};

inline const bool directRequested=TownEnvironmentFlag(L"PIRATEDX_TOWN_DIRECT_WATER_PREDICATION",false);
inline bool DirectScope()
{
    return directRequested && TownGameplayRenderSession() && g_game.mode==PlayerMode::IslandWalk &&
        g_game.scene==SceneKind::WorldMap && TownQualityAppliesToCurrentGoldenwake();
}
inline bool StageBQualityAllowed() { return TownShadowQuality()==2 || DirectScope(); }
inline bool Scope()
{
    return (g_townGameplayTestActive && g_game.worldSeed == 0x47574B40u || DirectScope()) &&
        g_game.flow == GameFlow::Playing && !g_game.pauseMenuOpen &&
        g_game.scene == SceneKind::WorldMap && TownQualityAppliesToCurrentGoldenwake() &&
        !g_townVisualLab.enabled && !g_townWorldLightLab.enabled && !g_goldenwakeWalkLab.enabled;
}
inline void BeginFrame()
{
    deferred = false; fullDynamic = retainedDynamic = 0; environmentCpuMs = 0;
    reason = (requested || stageBRequested) ? "not_evaluated" : "off";
    if (requested || stageBRequested || captureRequested) ++frame;
}
inline bool Decide(const XMFLOAT3& eye, bool reflectionWillExecute, bool editor, bool map, bool stageBReady = false)
{
    if (!requested && !stageBRequested) { reason = "off"; return false; }
    // Stage B owns the scheduling decision even if legacy Stage A is also set.
    // The original lab restriction remains. Only the separately requested
    // temporary direct-entry experiment also permits original High lighting.
    if (stageBRequested && (!Scope() || !StageBQualityAllowed()))
    { reason = "stage_b_requires_town_performance"; return false; }
    if ((stageBRequested && (captureRequested || earlyRepeatRequested || earlyTargetSwapRequested ||
            srvAuditRequested || srvEntryRestoreRequested || queryOnlyConflict)) ||
        (!stageBRequested && queryConflict) || diagnosticConflict || g_townMaterialDiagnostic != 0 || g_game.debugCloudDiagnosticView != 0)
    { reason = "diagnostic_conflict"; return false; }
    if (!Scope() || editor || map) { reason = "outside_town_test"; return false; }
    if (!reflectionWillExecute) { reason = "no_ordinary_reflection"; return false; }
    if (stageBRequested && !stageBReady) { reason = "stage_b_water_preflight_failed"; return false; }
    if (!g_renderer.context || !g_renderer.lowResRtv || !g_renderer.depthView ||
        !g_renderer.stylizedNormalMaskRtv) { reason = "main_targets_missing"; return false; }
    if (g_authoredMaterial.reflectionPass || g_renderWaterClip.x != 0.0f)
    { reason = "active_reflection_or_water_clip"; return false; }
    if (!Environment{}.Finite()) { reason = "nonfinite_environment"; return false; }
    const float waterY = PlayerWaterSurfaceY(eye);
    if (!std::isfinite(eye.x) || !std::isfinite(eye.y) || !std::isfinite(eye.z) ||
        !std::isfinite(waterY) || !(eye.y > waterY + 0.05f))
    { reason = "not_air_side"; return false; }
    ComPtr<ID3D11Predicate> predicate; BOOL value = FALSE;
    g_renderer.context->GetPredication(&predicate, &value);
    if (predicate) { reason = "external_predicate"; return false; }
    deferred = true; reason = stageBRequested ? "stage_b_deferred" : "deferred_unconditional"; return true;
}

// The original destructive cull and deferred main loop share this exact test.
inline bool KeepDynamic(const Object& object, const RenderFrustum& frustum)
{
    const XMFLOAT3 delta{object.position.x - g_game.camera.position.x,
        object.position.y - g_game.camera.position.y, object.position.z - g_game.camera.position.z};
    const float distanceSq = delta.x * delta.x + delta.y * delta.y + delta.z * delta.z;
    if (distanceSq < 6.25f) return true;
    return IsObjectVisibleInFrustum(object, frustum, 0.85f);
}
inline void MeshBaseline(const D3D11_VIEWPORT& viewport)
{
    auto* c = g_renderer.context.Get();
    g_townAuthoredBinding.scoped = false; EndAuthoredMaterial();
    c->HSSetShader(nullptr, nullptr, 0); c->DSSetShader(nullptr, nullptr, 0);
    c->RSSetViewports(1, &viewport); c->RSSetState(g_renderer.rasterState.Get());
    c->OMSetDepthStencilState(g_renderer.depthState.Get(), 0);
    c->OMSetBlendState(nullptr, nullptr, 0xffffffff);
    c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    c->IASetInputLayout(g_renderer.inputLayout.Get());
    c->VSSetShader(g_renderer.meshVs.Get(), nullptr, 0); c->PSSetShader(g_renderer.meshPs.Get(), nullptr, 0);
    ID3D11Buffer* cb = g_renderer.constants.Get();
    c->VSSetConstantBuffers(0, 1, &cb); c->PSSetConstantBuffers(0, 1, &cb);
}
inline void WriteCsvHeader(std::ostream& out)
{
    out << ",town_reflection_defer_requested,town_reflection_deferred_latest,town_reflection_defer_frame"
        ",town_reflection_defer_reason,town_reflection_defer_environment_cpu_latest_ms"
        ",town_reflection_defer_dynamic_full_latest,town_reflection_defer_dynamic_retained_latest"
        ",town_reflection_defer_capture_process,town_reflection_defer_exclude_from_fps";
}
inline void WriteCsv(std::ostream& out)
{
    out << ',' << requested << ',' << deferred << ',' << frame << ',' << reason << ',' << environmentCpuMs
        << ',' << fullDynamic << ',' << retainedDynamic << ',' << captureRequested << ',' << captureRequested;
}
}
