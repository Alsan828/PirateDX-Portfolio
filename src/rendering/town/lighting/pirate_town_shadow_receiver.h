#pragma once

// Receiver-only visual candidate. PS b13 is reserved here; no material-cache keys
// or shadow-caster state are changed. Include before ConfigureRenderSceneLighting.
namespace TownShadowReceiver
{
inline const int requestOverride = TownFeatureEnvironmentOverride(L"PIRATEDX_TOWN_SHADOW_RECEIVER_PLANE");
inline bool Requested() { return TownFeatureRequested(requestOverride, true); }
inline const bool diagnostic = TownEnvironmentFlag(L"PIRATEDX_TOWN_SHADOW_RECEIVER_VIEW", false);
inline const bool incompatiblePrepass = TownEnvironmentFlag(L"PIRATEDX_TOWN_DEPTH_PREPASS", false);
inline const unsigned epsilonPreset = [] {
    wchar_t value[8]{};
    const DWORD size=GetEnvironmentVariableW(L"PIRATEDX_TOWN_SHADOW_RECEIVER_EPSILON",value,8);
    return size==1 && value[0]>=L'0' && value[0]<=L'2' ? static_cast<unsigned>(value[0]-L'0') : 1u;
}();
inline constexpr float kEpsilonWorld[] = {.001f,.002f,.003f};
inline constexpr float kMaxCorrectionWorld = .5f;
inline constexpr UINT kConstantSlot = 13;
struct FrameRecord
{
    uint64_t frame=0, draws[2]{};
    bool effective=false;
    const char* reason="off";
    float depthSpan=0, mapSize=0;
};
inline FrameRecord record;
inline uint64_t frameSerial=0;
inline ComPtr<ID3D11Buffer> constants;
inline ID3D11Device* device=nullptr;
inline XMFLOAT4 uploaded{};
inline bool uploadedValid=false, failed=false, previousEffective=false;
inline const char* ScopeReason()
{
    if (!Requested()) return "off";
    if (incompatiblePrepass) return "depth_prepass_conflict";
    if (g_game.flow!=GameFlow::Playing || g_game.pauseMenuOpen) return "not_playing_or_paused";
    if (!g_game.debugSceneLightingEnabled || !g_game.debugSceneShadowsEnabled) return "lighting_or_shadows_off";
    if (g_townMaterialDiagnostic!=0) return "material_diagnostic";
    if (!TownQualityAppliesToCurrentGoldenwake()) return "outside_homeport";
    if (!g_authoredMaterial.townReceiverPs) return g_authoredMaterial.townReceiverShaderStatus;
    return "ready";
}
inline void Observe(bool enabled)
{
    if (enabled==previousEffective) return;
    previousEffective=enabled;
    g_renderer.cloudHistoryValid=false;
}
inline void BeginFrame()
{
    record={}; record.frame=++frameSerial;
    record.reason=ScopeReason();
    if (std::strcmp(record.reason,"ready")!=0) Observe(false);
}
inline void Configure(float depthSpan, UINT mapSize)
{
    if (!Requested()) return;
    record.depthSpan=depthSpan; record.mapSize=static_cast<float>(mapSize);
    record.reason=ScopeReason();
    if (std::strcmp(record.reason,"ready")!=0) { Observe(false); return; }
    if (!std::isfinite(depthSpan) || depthSpan<=0 || !mapSize || !g_renderer.device || !g_renderer.context)
    { record.reason="invalid_projection_or_device"; Observe(false); return; }
    if (device!=g_renderer.device.Get())
    { constants.Reset(); device=g_renderer.device.Get(); failed=false; uploadedValid=false; }
    const XMFLOAT4 payload{diagnostic?2.0f:1.0f,kEpsilonWorld[epsilonPreset]/depthSpan,
        kMaxCorrectionWorld/depthSpan,static_cast<float>(mapSize)};
    if (!constants && !failed)
    {
        const D3D11_BUFFER_DESC desc{sizeof(XMFLOAT4),D3D11_USAGE_DEFAULT,D3D11_BIND_CONSTANT_BUFFER,0,0,0};
        const D3D11_SUBRESOURCE_DATA initial{&payload,0,0};
        failed=FAILED(g_renderer.device->CreateBuffer(&desc,&initial,&constants));
        if (!failed) { uploaded=payload; uploadedValid=true; }
    }
    if (failed || !constants) { record.reason="constant_buffer_failed"; Observe(false); return; }
    if (!uploadedValid || std::memcmp(&uploaded,&payload,sizeof(payload))!=0)
    {
        g_renderer.context->UpdateSubresource(constants.Get(),0,nullptr,&payload,0,0);
        uploaded=payload; uploadedValid=true;
    }
    record.effective=true; Observe(true);
}
inline bool Eligible(const Object& object)
{
    const auto& source=object.mesh.authoredSurface;
    if (!record.effective || !source || !source->townBuilding || !source->townStaticZeroFlags ||
        !source->physicalLighting || source->baseAlpha!=1.0f || source->surface.w!=0.0f ||
        source->thinGlass || source->shipBreachCutout || source->shipTimberWeathering || source->shipRopeWeathering ||
        object.collisionOnly || object.useWorldOverride || object.windResponsive || object.foliageSurface ||
        object.firstPersonViewmodel || object.renderAfterWeather || object.stylizedEffectKind!=0.0f ||
        object.sailOpen!=1.0f || object.effectOpacity!=1.0f || object.alphaBlended || object.additiveBlended ||
        object.softWaterParticle || object.waterSpray || object.explosionTransparent || g_renderWaterClip.x!=0.0f)
        return false;
    if (g_authoredMaterial.reflectionPass)
    {
        // Generic reflected PS clips against y=0. Keep intersecting receivers
        // on the old path; only complete above-water bounds are eligible.
        const auto& lo=source->localBoundsMinimum; const auto& hi=source->localBoundsMaximum;
        if (!(lo.x<=hi.x && lo.y<=hi.y && lo.z<=hi.z)) return false;
        const XMMATRIX world=ObjectWorld(object);
        for (unsigned corner=0;corner<8;++corner)
        {
            const XMFLOAT3 local{corner&1?hi.x:lo.x,corner&2?hi.y:lo.y,corner&4?hi.z:lo.z};
            XMFLOAT3 p{}; XMStoreFloat3(&p,XMVector3TransformCoord(XMLoadFloat3(&local),world));
            if (!std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.z)||p.y<=.05f) return false;
        }
    }
    return true;
}
class DrawScope
{
public:
    explicit DrawScope(const Object& object)
    {
        if (!Requested() || !Eligible(object)) return;
        // Local ownership avoids assumptions about either authored run caches
        // or uninstrumented draws. Restore the exact previous b13 on every exit.
        g_renderer.context->PSGetConstantBuffers(kConstantSlot,1,previous_.GetAddressOf());
        ID3D11Buffer* buffer=constants.Get();
        g_renderer.context->PSSetConstantBuffers(kConstantSlot,1,&buffer);
        active_=true;
    }
    ~DrawScope()
    {
        if (!active_) return;
        ID3D11Buffer* buffer=previous_.Get();
        g_renderer.context->PSSetConstantBuffers(kConstantSlot,1,&buffer);
    }
    DrawScope(const DrawScope&)=delete;
    DrawScope& operator=(const DrawScope&)=delete;
    bool Active() const { return active_; }
private:
    bool active_=false;
    ComPtr<ID3D11Buffer> previous_;
};
inline void RecordDraw(bool receiverActive)
{
    if (!receiverActive || !record.effective || !g_townAuthoredBinding.bound || g_townAuthoredBinding.shadow) return;
    const auto* shader = g_townAuthoredBinding.pixelShader;
    if (shader && (shader == g_authoredMaterial.townReceiverPs.Get() ||
        shader == g_authoredMaterial.townReceiverOpaquePs.Get() ||
        shader == g_authoredMaterial.townReceiverSharedSurfacePs.Get()))
        ++record.draws[g_authoredMaterial.reflectionPass ? 1 : 0];
}
inline void WriteCsvHeader(std::ostream& out)
{
    out << ",town_shadow_receiver_requested,town_shadow_receiver_view,town_shadow_receiver_effective_latest,"
        "town_shadow_receiver_main_draws_latest,town_shadow_receiver_reflection_draws_latest,"
        "town_shadow_receiver_epsilon_world,town_shadow_receiver_depth_span,town_shadow_receiver_reason";
}
inline void WriteCsv(std::ostream& out)
{
    out << ',' << Requested() << ',' << (Requested()&&diagnostic) << ',' << record.effective
        << ',' << record.draws[0] << ',' << record.draws[1] << ',' << kEpsilonWorld[epsilonPreset]
        << ',' << record.depthSpan << ',' << record.reason;
}
inline void Publish()
{
    if (!Requested() || (!g_townPerfEnabled && !diagnostic)) return;
    static auto last=TownPerfClock::time_point{};
    const auto now=TownPerfClock::now();
    if (now-last<std::chrono::seconds(1)) return;
    last=now;
    std::ofstream out(TownPerformanceDirectory()/"shadow_receiver_status.json",std::ios::trunc);
    out << "{\"schema\":1,\"pid\":" << GetCurrentProcessId() << ",\"requested\":true,\"diagnostic_view\":"
        << (diagnostic?"true":"false") << ",\"exclude_from_fps\":" << (diagnostic?"true":"false")
        << ",\"frame\":" << record.frame << ",\"effective\":"
        << (record.effective?"true":"false") << ",\"reason\":\"" << record.reason << "\",\"main_draws\":"
        << record.draws[0] << ",\"reflection_draws\":" << record.draws[1] << ",\"epsilon_preset\":" << epsilonPreset
        << ",\"epsilon_world\":" << kEpsilonWorld[epsilonPreset] << ",\"max_correction_world\":" << kMaxCorrectionWorld
        << ",\"depth_span\":" << record.depthSpan << ",\"map_size\":" << record.mapSize
        << ",\"snap_requested\":" << TownShadowSnap::requested << ",\"snap_effective\":" << TownShadowSnap::record.effective
        << ",\"town_test\":" << g_townGameplayTestActive << ",\"visual_lab\":" << g_townVisualLab.enabled
        << ",\"night\":" << g_townVisualLab.night << ",\"test_clock\":" << g_townGameplayTestClock
        << ",\"quality\":" << TownShadowRequestedQuality() << ",\"camera\":[" << g_game.camera.position.x << ','
        << g_game.camera.position.y << ',' << g_game.camera.position.z << "],\"caster_modified\":false}\n";
}
struct FrameScope
{
    FrameScope() { BeginFrame(); }
    ~FrameScope() { Publish(); }
};
}
