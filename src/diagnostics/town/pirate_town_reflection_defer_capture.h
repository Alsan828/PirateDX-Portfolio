#pragma once
#include <iterator>
#include <new>

// Separate, one-shot diagnostic. It proves only the explicitly named resources
// and CPU environment, not a replay of the whole main prefix or final frame.
namespace TownReflectionDeferCapture
{
enum class State { Idle, Armed, Drawing, Pending, Complete, Failed };
inline State state = State::Idle;
inline const char* status = "F3 CAPTURE ONCE";
inline constexpr std::array<const char*, 8> names{
    "reflection_color", "reflection_depth", "main_color_preservation", "main_depth_preservation", "main_normal_preservation",
    "old_stylized_depth_preservation", "reflection_color_target_swap", "reflection_depth_target_swap"};
inline size_t PairCount() { return TownReflectionDefer::earlyTargetSwapRequested ? 8u : 6u; }
inline bool EarlyControl() { return TownReflectionDefer::earlyRepeatRequested || TownReflectionDefer::earlyTargetSwapRequested; }
struct Pair
{
    ComPtr<ID3D11Texture2D> source, staging[2];
    D3D11_TEXTURE2D_DESC desc{};
    DXGI_FORMAT viewFormat = DXGI_FORMAT_UNKNOWN;
    const char* viewType = "unknown";
    UINT sourceBytes = 0, validBytes = 0;
    std::array<std::vector<uint8_t>, 2> bytes;
    std::array<std::string, 2> hashes;
    uint64_t mismatch = 0, nonClear[2]{};
    uint64_t nonFiniteColorComponents[2]{};
    uint32_t maxByteDelta = 0, maxDepthCodeDelta = 0;
    UINT minX = 0, minY = 0, maxX = 0, maxY = 0;
};
inline std::array<Pair, 8> pairs;
inline ComPtr<ID3D11Texture2D> referenceColor, referenceDepth;
inline ComPtr<ID3D11RenderTargetView> referenceRtv;
inline ComPtr<ID3D11DepthStencilView> referenceDsv;
inline ComPtr<ID3D11Query> event;
inline ID3D11Device* device = nullptr;
inline uint64_t worldGeneration = 0, sourceFrame = 0;
inline UINT presentationWidth = 0, presentationHeight = 0;
inline size_t reflectionTarget = 0;
inline TownPerfClock::time_point startedAt{};
inline TownReflectionDefer::Environment referenceExit, candidateExit, mainBefore, mainAfter;
inline TownReflectionDefer::Environment repeatExit, firstEarlyEntry, secondEarlyEntry;
inline TownReflectionDefer::Environment swapFirstEntry, swapSecondEntry, swapFirstExit, swapSecondExit;
inline bool environmentMatches = false, mainEnvironmentRestored = false, exact = false;
inline bool referenceDrawn = false, mainCopied = false;
inline bool repeatDrawn = false, repeatEnvironmentMatches = false, repeatEntryMatches = false;
inline uint64_t referenceTownDraws = 0, candidateTownDraws = 0, normalLateTownDraws = 0;
inline uint64_t swapReferenceTownDraws = 0, swapCandidateTownDraws = 0;
inline unsigned crossStages = 0;
inline bool crossEntryPending = false;
inline bool crossEntriesExact = false, crossExitsExact = false;
inline std::array<uint64_t, 4> crossColorIdentities{}, crossDepthIdentities{};
inline std::string metadata;

inline constexpr std::array<const char*, 6> srvShaderStages{"vs", "hs", "ds", "gs", "ps", "cs"};
struct SrvBindingIdentity { uint64_t view = 0, resource = 0; };
struct SrvBindingSnapshot
{
    unsigned stage = 0;
    bool afterOm = false;
    std::array<std::array<SrvBindingIdentity, D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT>, 6> bindings{};
};
inline std::array<SrvBindingSnapshot, 8> srvSnapshots{};
inline unsigned srvSnapshotCount = 0;
inline uint64_t srvAuditActualColor = 0, srvAuditActualDepth = 0;
inline constexpr std::array<UINT, 2> srvEntrySlots{0, 2};
inline std::array<ComPtr<ID3D11ShaderResourceView>, 2> firstSrvEntries;
inline bool srvEntryCaptured = false, srvEntryBindingsExact = false;
inline unsigned srvEntryRestoredStages = 0;
inline const char* SrvAlias(uint64_t resource)
{
    return resource && resource == srvAuditActualColor ? "actual_color" :
        (resource && resource == srvAuditActualDepth ? "actual_depth" : "none");
}
inline bool ActualSrvAlias(uint64_t resource)
{ return resource && (resource == srvAuditActualColor || resource == srvAuditActualDepth); }
inline void WriteSrvBinding(std::ostream& out, size_t shader, size_t slot, const SrvBindingIdentity& binding)
{
    out << "{\"shader_stage\":" << std::quoted(srvShaderStages[shader]) << ",\"slot\":" << slot
        << ",\"srv_id\":" << binding.view << ",\"resource_id\":" << binding.resource
        << ",\"actual_alias\":" << std::quoted(SrvAlias(binding.resource)) << '}';
}
inline void WriteSrvAudit(std::ostream& out)
{
    out << ",\"srv_binding_audit_requested\":" << (TownReflectionDefer::srvAuditRequested ? "true" : "false")
        << ",\"srv_binding_audit_complete\":" << (TownReflectionDefer::srvAuditRequested && srvSnapshotCount == 8 ? "true" : "false")
        << ",\"srv_entry_restore_requested\":" << (TownReflectionDefer::srvEntryRestoreRequested ? "true" : "false")
        << ",\"srv_entry_restore_captured\":" << (srvEntryCaptured ? "true" : "false")
        << ",\"srv_entry_restored_stage_count\":" << srvEntryRestoredStages
        << ",\"srv_entry_bindings_exact\":" << (srvEntryBindingsExact ? "true" : "false");
    if (!TownReflectionDefer::srvAuditRequested) return;
    out << ",\"srv_binding_audit_actual_color_resource_id\":" << srvAuditActualColor
        << ",\"srv_binding_audit_actual_depth_resource_id\":" << srvAuditActualDepth
        << ",\"srv_binding_audit_snapshots\":[";
    for (size_t i = 0; i < srvSnapshotCount; ++i)
    {
        const auto& snapshot = srvSnapshots[i];
        unsigned nonNull = 0, colorAliases = 0, depthAliases = 0;
        for (const auto& shader : snapshot.bindings) for (const auto& b : shader)
        {
            nonNull += b.view != 0;
            colorAliases += b.resource && b.resource == srvAuditActualColor;
            depthAliases += b.resource && b.resource == srvAuditActualDepth;
        }
        if (i) out << ',';
        out << "{\"stage\":" << snapshot.stage << ",\"phase\":" << std::quoted(snapshot.afterOm ? "after_om" : "before_om")
            << ",\"queried_slot_count\":" << 6u * D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT
            << ",\"non_null_count\":" << nonNull << ",\"actual_color_alias_count\":" << colorAliases
            << ",\"actual_depth_alias_count\":" << depthAliases << ",\"bindings\":[";
        bool first = true;
        for (size_t shader = 0; shader < 6; ++shader) for (size_t slot = 0; slot < snapshot.bindings[shader].size(); ++slot)
        {
            const auto& b = snapshot.bindings[shader][slot]; if (!b.view) continue;
            if (!first) out << ','; first = false; WriteSrvBinding(out, shader, slot, b);
        }
        out << "]}";
    }
    out << "],\"srv_binding_audit_transitions\":[";
    for (size_t stage = 0; stage < srvSnapshotCount / 2; ++stage)
    {
        const auto& before = srvSnapshots[stage * 2].bindings;
        const auto& after = srvSnapshots[stage * 2 + 1].bindings;
        unsigned removed = 0, otherChanges = 0;
        for (size_t shader = 0; shader < 6; ++shader) for (size_t slot = 0; slot < before[shader].size(); ++slot)
        {
            const auto& a = before[shader][slot]; const auto& b = after[shader][slot];
            if (ActualSrvAlias(a.resource) && !b.view) ++removed;
            else if (a.view != b.view || a.resource != b.resource) ++otherChanges;
        }
        if (stage) out << ',';
        out << "{\"stage\":" << stage << ",\"removed_actual_alias_count\":" << removed
            << ",\"other_changed_binding_count\":" << otherChanges << ",\"removed_actual_aliases\":[";
        bool first = true;
        for (size_t shader = 0; shader < 6; ++shader) for (size_t slot = 0; slot < before[shader].size(); ++slot)
        {
            const auto& a = before[shader][slot]; const auto& b = after[shader][slot];
            if (!ActualSrvAlias(a.resource) || b.view) continue;
            if (!first) out << ','; first = false; WriteSrvBinding(out, shader, slot, a);
        }
        out << "]}";
    }
    out << ']';
}

inline void Release()
{
    referenceColor.Reset(); referenceDepth.Reset(); referenceRtv.Reset(); referenceDsv.Reset(); event.Reset();
    for (auto& srv : firstSrvEntries) srv.Reset();
    for (auto& pair : pairs)
    {
        pair.source.Reset();
        for (auto& texture : pair.staging) texture.Reset();
        for (auto& bytes : pair.bytes) bytes.clear();
    }
}
inline void Report()
{
    std::ofstream out(TownPerformanceDirectory()/"reflection_defer_capture.json");
    out.imbue(std::locale::classic());
    out << "{\"capture_process\":true,\"exclude_from_fps\":true,\"state\":" << static_cast<unsigned>(state)
        << ",\"status\":" << std::quoted(status) << ",\"covered_checks_exact\":" << (exact ? "true" : "false")
        << ",\"comparison_mode\":" << std::quoted(TownReflectionDefer::earlyTargetSwapRequested ? "early_cross_target_swap" :
            (TownReflectionDefer::earlyRepeatRequested ? "early_repeat_same_target" : "early_late"))
        << ",\"late_comparison_validated\":" << (!EarlyControl() && exact ? "true" : "false")
        << ",\"early_repeat_control_validated\":" << (TownReflectionDefer::earlyRepeatRequested && exact ? "true" : "false")
        << ",\"cross_target_control_validated\":" << (TownReflectionDefer::earlyTargetSwapRequested && exact ? "true" : "false")
        << ",\"cross_target_stages\":" << crossStages
        << ",\"cross_target_entries_exact\":" << (crossEntriesExact ? "true" : "false")
        << ",\"cross_target_exits_exact\":" << (crossExitsExact ? "true" : "false")
        << ",\"early_repeat_entry_environment_exact\":" << (repeatEntryMatches ? "true" : "false")
        << ",\"early_repeat_exit_environment_exact\":" << (repeatEnvironmentMatches ? "true" : "false")
        << ",\"main_prefix_replay_validated\":false,\"full_frame_equivalence_validated\":false"
        << ",\"full_gpu_state_equivalence_validated\":false,\"per_draw_payloads_validated\":false"
        << ",\"early_exit_cpu_environment_exact\":" << (environmentMatches ? "true" : "false")
        << ",\"main_cpu_environment_restored_exact\":" << (mainEnvironmentRestored ? "true" : "false")
        << ",\"reference_town_reflection_draws\":" << referenceTownDraws
        << ",\"candidate_town_reflection_draws\":" << candidateTownDraws
        << ",\"normal_late_town_reflection_draws\":" << normalLateTownDraws
        << ",\"swap_reference_town_reflection_draws\":" << swapReferenceTownDraws
        << ",\"swap_candidate_town_reflection_draws\":" << swapCandidateTownDraws
        << ",\"count_scope\":\"authored town submissions only; excludes sky and non-town meshes\""
        << metadata;
    if (TownReflectionDefer::earlyTargetSwapRequested)
    {
        out << ",\"early_target_order\":[\"scratch\",\"actual\",\"actual\",\"scratch\"]"
            << ",\"actual_bound_color_resource_ids\":[";
        for (size_t i = 0; i < 4; ++i) { if (i) out << ','; out << crossColorIdentities[i]; }
        out << "],\"actual_bound_depth_resource_ids\":[";
        for (size_t i = 0; i < 4; ++i) { if (i) out << ','; out << crossDepthIdentities[i]; }
        out << ']';
    }
    WriteSrvAudit(out);
    out << ",\"resources\":[";
    for (size_t i = 0; i < PairCount(); ++i)
    {
        if (i) out << ',';
        const auto& p = pairs[i];
        out << "{\"name\":" << std::quoted(names[i]) << ",\"width\":" << p.desc.Width << ",\"height\":" << p.desc.Height
            << ",\"format\":" << static_cast<unsigned>(p.desc.Format) << ",\"sample_count\":" << p.desc.SampleDesc.Count
            << ",\"view_format\":" << static_cast<unsigned>(p.viewFormat) << ",\"view_type\":" << std::quoted(p.viewType)
            << ",\"bytes_per_pixel\":" << p.validBytes << ",\"mismatch_pixels\":" << p.mismatch
            << ",\"max_byte_delta\":" << p.maxByteDelta << ",\"max_depth_code_delta\":" << p.maxDepthCodeDelta
            << ",\"mismatch_bbox\":[" << p.minX << ',' << p.minY << ',' << p.maxX << ',' << p.maxY << ']'
            << ",\"reference_sha256\":" << std::quoted(p.hashes[0]) << ",\"candidate_sha256\":" << std::quoted(p.hashes[1]);
        out << ",\"reference_nonfinite_color_components\":" << p.nonFiniteColorComponents[0]
            << ",\"candidate_nonfinite_color_components\":" << p.nonFiniteColorComponents[1];
        if (p.validBytes == 3) out << ",\"reference_non_clear_depth_pixels\":" << p.nonClear[0]
            << ",\"candidate_non_clear_depth_pixels\":" << p.nonClear[1];
        out << '}';
    }
    out << "]}\n";
    if (!out) { exact = false; state = State::Failed; status = "REPORT WRITE FAILED"; }
}
inline void Fail(const char* why)
{
    status = why; state = State::Failed; exact = false; Release(); Report();
}
inline bool CanonicalIdentity(IUnknown* object, uint64_t& value)
{
    ComPtr<IUnknown> identity;
    if (!object || FAILED(object->QueryInterface(IID_PPV_ARGS(identity.GetAddressOf()))) || !identity) return false;
    value = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(identity.Get()));
    return value != 0;
}
inline bool PrepareSrvEntry(unsigned stage)
{
    if (!TownReflectionDefer::srvEntryRestoreRequested || !TownReflectionDefer::srvAuditRequested ||
        !TownReflectionDefer::earlyTargetSwapRequested || state != State::Drawing || crossEntryPending ||
        stage != crossStages || stage >= 4 || srvSnapshotCount != stage * 2u)
    { Fail("SRV ENTRY RESTORE STAGE INVALID"); return false; }
    auto* c = g_renderer.context.Get();
    if (FAILED(g_renderer.device->GetDeviceRemovedReason())) { Fail("SRV ENTRY RESTORE DEVICE REMOVED"); return false; }
    if (stage == 0)
    {
        if (srvEntryCaptured) { Fail("SRV ENTRY ALREADY CAPTURED"); return false; }
        for (size_t i = 0; i < srvEntrySlots.size(); ++i)
            c->PSGetShaderResources(srvEntrySlots[i], 1, firstSrvEntries[i].GetAddressOf());
        srvEntryCaptured = true;
    }
    else
    {
        if (!srvEntryCaptured || srvEntryRestoredStages != stage - 1u) { Fail("SRV ENTRY RESTORE ORDER INVALID"); return false; }
        // Replay only the two observed input slots, including real nulls.
        // The following full audit independently checks every stage and slot.
        for (size_t i = 0; i < srvEntrySlots.size(); ++i)
        {
            ID3D11ShaderResourceView* srv = firstSrvEntries[i].Get();
            c->PSSetShaderResources(srvEntrySlots[i], 1, &srv);
        }
        ++srvEntryRestoredStages;
    }
    return true;
}
inline bool ObserveSrvBindings(bool afterOm)
{
    if (!TownReflectionDefer::srvAuditRequested || !TownReflectionDefer::earlyTargetSwapRequested ||
        state != State::Drawing || !crossEntryPending || crossStages >= 4 ||
        srvSnapshotCount != crossStages * 2u + (afterOm ? 1u : 0u))
    { Fail("SRV AUDIT STAGE INVALID"); return false; }
    uint64_t color = 0, depth = 0;
    if (!CanonicalIdentity(pairs[0].source.Get(), color) || !CanonicalIdentity(pairs[1].source.Get(), depth) || color == depth)
    { Fail("SRV AUDIT TARGET IDENTITY FAILED"); return false; }
    if (srvSnapshotCount && (color != srvAuditActualColor || depth != srvAuditActualDepth))
    { Fail("SRV AUDIT TARGET CHANGED"); return false; }
    srvAuditActualColor = color; srvAuditActualDepth = depth;
    SrvBindingSnapshot snapshot{}; snapshot.stage = crossStages; snapshot.afterOm = afterOm;
    auto* c = g_renderer.context.Get();
    if (FAILED(g_renderer.device->GetDeviceRemovedReason())) { Fail("SRV AUDIT DEVICE REMOVED"); return false; }
    constexpr UINT slots = D3D11_COMMONSHADER_INPUT_RESOURCE_SLOT_COUNT;
    for (size_t shader = 0; shader < 6; ++shader)
    {
        ID3D11ShaderResourceView* raw[slots]{};
        switch (shader)
        {
        case 0: c->VSGetShaderResources(0, slots, raw); break;
        case 1: c->HSGetShaderResources(0, slots, raw); break;
        case 2: c->DSGetShaderResources(0, slots, raw); break;
        case 3: c->GSGetShaderResources(0, slots, raw); break;
        case 4: c->PSGetShaderResources(0, slots, raw); break;
        case 5: c->CSGetShaderResources(0, slots, raw); break;
        }
        // Adopt every returned reference before any possible early failure.
        std::array<ComPtr<ID3D11ShaderResourceView>, slots> views;
        for (size_t slot = 0; slot < slots; ++slot) views[slot].Attach(raw[slot]);
        for (size_t slot = 0; slot < slots; ++slot)
        {
            if (!views[slot]) continue;
            ComPtr<ID3D11Resource> resource; views[slot]->GetResource(&resource);
            auto& b = snapshot.bindings[shader][slot];
            if (!CanonicalIdentity(views[slot].Get(), b.view) || !CanonicalIdentity(resource.Get(), b.resource))
            { Fail("SRV AUDIT BINDING IDENTITY FAILED"); return false; }
        }
    }
    srvSnapshots[srvSnapshotCount++] = snapshot;
    if (TownReflectionDefer::srvEntryRestoreRequested && srvSnapshotCount == 8)
    {
        srvEntryBindingsExact = true;
        for (size_t stage = 1; stage < 4; ++stage) for (size_t shader = 0; shader < 6; ++shader)
            for (size_t slot = 0; slot < slots; ++slot)
            {
                const auto& a = srvSnapshots[0].bindings[shader][slot];
                const auto& b = srvSnapshots[stage * 2].bindings[shader][slot];
                if (a.view != b.view || a.resource != b.resource) srvEntryBindingsExact = false;
            }
    }
    return true;
}
inline bool Scope()
{
    return TownReflectionDefer::requested && TownReflectionDefer::Scope() &&
        !(TownReflectionDefer::earlyRepeatRequested && TownReflectionDefer::earlyTargetSwapRequested) &&
        (!TownReflectionDefer::srvAuditRequested || TownReflectionDefer::earlyTargetSwapRequested) &&
        (!TownReflectionDefer::srvEntryRestoreRequested || TownReflectionDefer::srvAuditRequested) &&
        !TownReflectionDefer::queryConflict && !TownReflectionDefer::diagnosticConflict &&
        g_townMaterialDiagnostic == 0 && g_game.debugCloudDiagnosticView == 0;
}
inline void RequestArm()
{
    if (!TownReflectionDefer::captureRequested || state != State::Idle) return;
    if (!Scope()) { Fail("SCOPE OR DIAGNOSTIC CONFLICT"); return; }
    if (!g_townPerfEnabled) { Fail("SUBMISSION COUNTERS REQUIRED"); return; }
    state = State::Armed; status = "ARMED"; startedAt = TownPerfClock::now(); Report();
}
inline bool Prepare(float renderTime, const XMFLOAT3& eye, const XMMATRIX& view, const XMMATRIX& projection) try
{
    if (state != State::Armed) return false;
    if (!Scope() || !TownReflectionDefer::deferred) { Fail("FRAME NOT ELIGIBLE"); return false; }
    reflectionTarget = ActiveWaterReflectionTargetIndex();
    ID3D11Texture2D* sources[] = {g_renderer.waterReflectionTexture[reflectionTarget].Get(),
        g_renderer.waterReflectionDepthTexture[reflectionTarget].Get(), g_renderer.lowResTexture.Get(),
        g_renderer.depthTexture.Get(), g_renderer.stylizedNormalMaskTexture.Get(), g_renderer.stylizedDepthTexture.Get(),
        g_renderer.waterReflectionTexture[reflectionTarget].Get(), g_renderer.waterReflectionDepthTexture[reflectionTarget].Get()};
    for (size_t i = 0; i < PairCount(); ++i)
    {
        auto& p = pairs[i]; p.source = sources[i];
        if (!p.source) { Fail("SOURCE TARGET MISSING"); return false; }
        p.source->GetDesc(&p.desc);
        if (!p.desc.Width || !p.desc.Height || p.desc.SampleDesc.Count != 1 || p.desc.SampleDesc.Quality != 0 ||
            p.desc.ArraySize != 1 || p.desc.MipLevels != 1)
        { Fail("UNSUPPORTED TARGET LAYOUT"); return false; }
        if (i == 1 || i == 3 || i == 5 || i == 7)
        {
            if (p.desc.Format != DXGI_FORMAT_R24G8_TYPELESS) { Fail("EXPECTED D24 RESOURCE"); return false; }
            p.sourceBytes = 4; p.validBytes = 3;
        }
        else if (p.desc.Format == DXGI_FORMAT_R16G16B16A16_FLOAT) p.sourceBytes = p.validBytes = 8;
        else if (p.desc.Format == DXGI_FORMAT_R8G8B8A8_UNORM) p.sourceBytes = p.validBytes = 4;
        else { Fail("UNSUPPORTED COLOR FORMAT"); return false; }
        auto desc = p.desc; desc.Usage = D3D11_USAGE_STAGING; desc.BindFlags = 0;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ; desc.MiscFlags = 0;
        for (auto& target : p.staging)
            if (FAILED(g_renderer.device->CreateTexture2D(&desc, nullptr, &target)))
            { Fail("STAGING ALLOCATION FAILED"); return false; }
    }
    if (FAILED(g_renderer.device->CreateTexture2D(&pairs[0].desc, nullptr, &referenceColor)) ||
        FAILED(g_renderer.device->CreateTexture2D(&pairs[1].desc, nullptr, &referenceDepth)))
    { Fail("REFERENCE TARGET ALLOCATION FAILED"); return false; }
    D3D11_RENDER_TARGET_VIEW_DESC rtv{};
    D3D11_DEPTH_STENCIL_VIEW_DESC dsv{}, mainDsv{};
    g_renderer.waterReflectionRtv[reflectionTarget]->GetDesc(&rtv);
    g_renderer.waterReflectionDepthView[reflectionTarget]->GetDesc(&dsv);
    g_renderer.depthView->GetDesc(&mainDsv);
    pairs[0].viewFormat = rtv.Format; pairs[0].viewType = "rtv";
    pairs[1].viewFormat = dsv.Format; pairs[1].viewType = "dsv";
    if (TownReflectionDefer::earlyTargetSwapRequested)
    {
        pairs[6].viewFormat = rtv.Format; pairs[6].viewType = "rtv";
        pairs[7].viewFormat = dsv.Format; pairs[7].viewType = "dsv";
    }
    D3D11_RENDER_TARGET_VIEW_DESC mainRtv{}, maskRtv{};
    g_renderer.lowResRtv->GetDesc(&mainRtv); g_renderer.stylizedNormalMaskRtv->GetDesc(&maskRtv);
    pairs[2].viewFormat = mainRtv.Format; pairs[2].viewType = "rtv";
    pairs[3].viewFormat = mainDsv.Format; pairs[3].viewType = "dsv";
    pairs[4].viewFormat = maskRtv.Format; pairs[4].viewType = "rtv";
    if (!g_renderer.stylizedDepthSrv) { Fail("OLD DEPTH SRV MISSING"); return false; }
    D3D11_SHADER_RESOURCE_VIEW_DESC oldDepthSrv{}; g_renderer.stylizedDepthSrv->GetDesc(&oldDepthSrv);
    pairs[5].viewFormat = oldDepthSrv.Format; pairs[5].viewType = "srv";
    if (rtv.Format != pairs[0].desc.Format || mainRtv.Format != pairs[2].desc.Format ||
        maskRtv.Format != pairs[4].desc.Format || oldDepthSrv.Format != DXGI_FORMAT_R24_UNORM_X8_TYPELESS ||
        rtv.ViewDimension != D3D11_RTV_DIMENSION_TEXTURE2D || mainRtv.ViewDimension != D3D11_RTV_DIMENSION_TEXTURE2D ||
        maskRtv.ViewDimension != D3D11_RTV_DIMENSION_TEXTURE2D || dsv.ViewDimension != D3D11_DSV_DIMENSION_TEXTURE2D ||
        mainDsv.ViewDimension != D3D11_DSV_DIMENSION_TEXTURE2D || dsv.Flags != 0 || mainDsv.Flags != 0)
    { Fail("VIEW AND RESOURCE FORMAT MISMATCH"); return false; }
    if (dsv.Format != DXGI_FORMAT_D24_UNORM_S8_UINT || mainDsv.Format != DXGI_FORMAT_D24_UNORM_S8_UINT ||
        FAILED(g_renderer.device->CreateRenderTargetView(referenceColor.Get(), &rtv, &referenceRtv)) ||
        FAILED(g_renderer.device->CreateDepthStencilView(referenceDepth.Get(), &dsv, &referenceDsv)))
    { Fail("REFERENCE VIEWS FAILED"); return false; }
    const D3D11_QUERY_DESC query{D3D11_QUERY_EVENT, 0};
    if (FAILED(g_renderer.device->CreateQuery(&query, &event))) { Fail("EVENT ALLOCATION FAILED"); return false; }
    wchar_t path[32768]{};
    const DWORD length = GetModuleFileNameW(nullptr, path, static_cast<DWORD>(std::size(path)));
    if (!length || length >= std::size(path)) { Fail("EXE PATH FAILED"); return false; }
    std::ifstream exe(std::filesystem::path(path), std::ios::binary);
    const std::vector<uint8_t> exeBytes((std::istreambuf_iterator<char>(exe)), std::istreambuf_iterator<char>());
    const std::string exeHash = !exe.bad() && !exeBytes.empty() ? TownLightGridSha256(exeBytes) : std::string{};
    if (exeHash.empty()) { Fail("EXE HASH FAILED"); return false; }
    device = g_renderer.device.Get(); worldGeneration = g_goldenwakeRawHeightGeneration;
    presentationWidth = g_renderer.width; presentationHeight = g_renderer.height;
    sourceFrame = TownReflectionDefer::frame;
    std::ostringstream out; out.imbue(std::locale::classic()); out << std::setprecision(9);
    out << ",\"exe_sha256\":" << std::quoted(exeHash) << ",\"frame\":" << sourceFrame
        << ",\"world_seed\":" << g_game.worldSeed << ",\"world_generation\":" << worldGeneration
        << ",\"lighting_source_sha256\":" << std::quoted(g_townWorldLighting.gridAudit.sourceSha256)
        << ",\"game_time\":" << g_game.timeSeconds << ",\"clock\":" << GameClockSeconds()
        << ",\"render_time\":" << renderTime << ",\"reflection_target\":" << reflectionTarget
        << ",\"town_shadow_quality\":" << TownShadowQuality()
        << ",\"early_depth\":" << (g_townEarlyDepthEnabled ? "true" : "false")
        << ",\"reflection_early_depth\":" << (g_townReflectionEarlyDepthEnabled ? "true" : "false")
        << ",\"static_vertex\":" << (TownStaticVertex::enabled ? "true" : "false")
        << ",\"weather_revision\":" << g_game.weatherRevision << ",\"weather_field_revision\":" << g_game.weatherFieldRevision
        << ",\"eye\":[" << eye.x << ',' << eye.y << ',' << eye.z << ']'
        << ",\"camera_yaw\":" << g_game.camera.yaw << ",\"camera_pitch\":" << g_game.camera.pitch;
    const auto matrix = [&](const char* name, const XMMATRIX& value)
    {
        XMFLOAT4X4 m{}; XMStoreFloat4x4(&m, value); out << ",\"" << name << "\":[";
        for (unsigned r = 0; r < 4; ++r) for (unsigned c = 0; c < 4; ++c)
        { if (r || c) out << ','; out << m.m[r][c]; }
        out << ']';
    };
    matrix("view", view); matrix("projection", projection);
    out << ",\"loaded_buildings\":["; bool first = true;
    for (const auto& building : g_goldenwakeWorld.buildings)
    {
        if (!first) out << ','; first = false;
        out << "{\"id\":" << std::quoted(building.id) << ",\"path\":" << std::quoted(building.path)
            << ",\"signature\":" << building.signature << '}';
    }
    out << ']'; metadata = out.str(); state = State::Drawing; status = "CAPTURING";
    return true;
}
catch (const std::bad_alloc&) { Fail("CAPTURE PREPARATION ALLOCATION FAILED"); return false; }

// Duplicate reference rendering may warm material caches; it must not add
// submissions to the ordinary frame or retain a false GPU binding-cache hit.
struct CounterIsolation
{
    decltype(g_townPerf) perf = g_townPerf;
    decltype(g_townSharedSurfaceDraws) shared = g_townSharedSurfaceDraws;
    decltype(TownStaticVertex::draws) staticDraws = TownStaticVertex::draws;
    decltype(TownStaticVertex::indices) staticIndices = TownStaticVertex::indices;
    decltype(TownShadowReceiver::record) receiver = TownShadowReceiver::record;
    ~CounterIsolation()
    {
        g_townPerf = perf; g_townSharedSurfaceDraws = shared;
        TownStaticVertex::draws = staticDraws; TownStaticVertex::indices = staticIndices;
        TownShadowReceiver::record = receiver;
        g_townAuthoredBinding.scoped = false; EndAuthoredMaterial();
    }
};
inline void ReferenceComplete(uint64_t townDraws)
{
    if (state != State::Drawing) return;
    referenceTownDraws = townDraws; referenceExit = {}; referenceDrawn = true;
    auto* c = g_renderer.context.Get(); c->OMSetRenderTargets(0, nullptr, nullptr);
    c->CopyResource(pairs[0].staging[0].Get(), referenceColor.Get());
    c->CopyResource(pairs[1].staging[0].Get(), referenceDepth.Get());
    c->CopyResource(pairs[5].staging[0].Get(), pairs[5].source.Get());
}
inline void RecordRepeatEntry(bool second)
{
    if (state != State::Drawing || !TownReflectionDefer::earlyRepeatRequested) return;
    if (second) secondEarlyEntry = {}; else firstEarlyEntry = {};
}
inline void RepeatComplete(uint64_t townDraws)
{
    if (state != State::Drawing || !TownReflectionDefer::earlyRepeatRequested) return;
    repeatDrawn = true; candidateTownDraws = townDraws; repeatExit = {};
    repeatEnvironmentMatches = referenceExit.Same(repeatExit);
    repeatEntryMatches = firstEarlyEntry.Same(secondEarlyEntry);
    auto* c = g_renderer.context.Get(); c->OMSetRenderTargets(0, nullptr, nullptr);
    // Both early invocations use these exact same scratch targets. First copies
    // were queued before the second invocation clears and redraws them.
    c->CopyResource(pairs[0].staging[1].Get(), referenceColor.Get());
    c->CopyResource(pairs[1].staging[1].Get(), referenceDepth.Get());
}
inline void RecordCrossEntry(unsigned stage)
{
    if (state != State::Drawing || !TownReflectionDefer::earlyTargetSwapRequested) return;
    if (stage != crossStages || stage >= 4 || crossEntryPending) { Fail("CROSS TARGET ENTRY ORDER INVALID"); return; }
    TownReflectionDefer::Environment* entries[] = {&firstEarlyEntry, &secondEarlyEntry, &swapFirstEntry, &swapSecondEntry};
    *entries[stage] = {}; crossEntryPending = true;
}
inline void CrossComplete(unsigned stage, uint64_t townDraws)
{
    if (state != State::Drawing || !TownReflectionDefer::earlyTargetSwapRequested) return;
    if (stage != crossStages || stage >= 4 || !crossEntryPending) { Fail("CROSS TARGET DRAW ORDER INVALID"); return; }
    if (TownReflectionDefer::srvAuditRequested && srvSnapshotCount != (stage + 1u) * 2u)
    { Fail("SRV AUDIT SNAPSHOT MISSING"); return; }
    auto* c = g_renderer.context.Get();
    ComPtr<ID3D11RenderTargetView> boundRtv;
    ComPtr<ID3D11DepthStencilView> boundDsv;
    c->OMGetRenderTargets(1, &boundRtv, &boundDsv);
    if (!boundRtv || !boundDsv) { Fail("CROSS TARGET BINDING MISSING"); return; }
    ComPtr<ID3D11Resource> boundColor, boundDepth;
    boundRtv->GetResource(&boundColor); boundDsv->GetResource(&boundDepth);
    const bool scratch = stage == 0 || stage == 3;
    ComPtr<ID3D11Resource> expectedColor = scratch ? referenceColor.Get() : pairs[0].source.Get();
    ComPtr<ID3D11Resource> expectedDepth = scratch ? referenceDepth.Get() : pairs[1].source.Get();
    // Canonical IUnknown identities avoid assuming interface pointer offsets.
    ComPtr<IUnknown> colorId, depthId, expectedColorId, expectedDepthId;
    if (FAILED(boundColor.As(&colorId)) || FAILED(boundDepth.As(&depthId)) ||
        FAILED(expectedColor.As(&expectedColorId)) || FAILED(expectedDepth.As(&expectedDepthId)))
    { Fail("CROSS TARGET IDENTITY QUERY FAILED"); return; }
    crossColorIdentities[stage] = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(colorId.Get()));
    crossDepthIdentities[stage] = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(depthId.Get()));
    if (colorId.Get() != expectedColorId.Get() || depthId.Get() != expectedDepthId.Get())
    { Fail("CROSS TARGET BINDING INVALID"); return; }
    if (stage == 0) ReferenceComplete(townDraws);
    else
    {
        if (stage == 1)
        {
            repeatDrawn = true; candidateTownDraws = townDraws; repeatExit = {};
            repeatEnvironmentMatches = referenceExit.Same(repeatExit);
            repeatEntryMatches = firstEarlyEntry.Same(secondEarlyEntry);
        }
        else if (stage == 2) { swapReferenceTownDraws = townDraws; swapFirstExit = {}; }
        else { swapCandidateTownDraws = townDraws; swapSecondExit = {}; }
        c->OMSetRenderTargets(0, nullptr, nullptr);
        const size_t firstPair = stage == 1 ? 0u : 6u;
        const size_t side = stage == 2 ? 0u : 1u;
        c->CopyResource(pairs[firstPair].staging[side].Get(), boundColor.Get());
        c->CopyResource(pairs[firstPair + 1].staging[side].Get(), boundDepth.Get());
    }
    crossEntryPending = false; ++crossStages;
    if (crossStages == 4)
    {
        crossEntriesExact = repeatEntryMatches && firstEarlyEntry.Same(swapFirstEntry) && firstEarlyEntry.Same(swapSecondEntry);
        crossExitsExact = repeatEnvironmentMatches && referenceExit.Same(swapFirstExit) && referenceExit.Same(swapSecondExit);
    }
}
inline void CheckEarlyEnvironment()
{
    if (state == State::Drawing)
    { candidateExit = {}; environmentMatches = referenceExit.Same(candidateExit); }
}
inline void BeforeLate()
{
    if (state != State::Drawing) return;
    mainBefore = {}; mainCopied = true;
    auto* c = g_renderer.context.Get(); c->OMSetRenderTargets(0, nullptr, nullptr);
    for (size_t i = 2; i < 5; ++i) c->CopyResource(pairs[i].staging[0].Get(), pairs[i].source.Get());
}
inline void AfterLate(uint64_t townDraws)
{
    if (state != State::Drawing) return;
    if (!referenceDrawn || !mainCopied) { Fail("CAPTURE STAGE MISSING"); return; }
    if (EarlyControl() && !repeatDrawn) { Fail("EARLY CONTROL STAGE MISSING"); return; }
    if (TownReflectionDefer::earlyTargetSwapRequested && crossStages != 4) { Fail("CROSS TARGET STAGE MISSING"); return; }
    normalLateTownDraws = townDraws;
    if (!EarlyControl()) candidateTownDraws = townDraws;
    mainAfter = {}; mainEnvironmentRestored = mainBefore.Same(mainAfter);
    auto* c = g_renderer.context.Get(); c->OMSetRenderTargets(0, nullptr, nullptr);
    // The control retains its second EARLY output, not the normal late image.
    for (size_t i = EarlyControl() ? 2u : 0u; i < 6; ++i)
        c->CopyResource(pairs[i].staging[1].Get(), pairs[i].source.Get());
    c->End(event.Get()); state = State::Pending; status = "READBACK PENDING";
    metadata += ",\"dynamic_full\":" + std::to_string(TownReflectionDefer::fullDynamic) +
        ",\"dynamic_main_retained\":" + std::to_string(TownReflectionDefer::retainedDynamic);
    Report();
}
inline bool StillValid()
{
    if (!Scope()) { Fail("CAPTURE SCOPE EXIT"); return false; }
    if (TownPerfClock::now() - startedAt > std::chrono::seconds(30)) { Fail("CAPTURE TIMEOUT"); return false; }
    if (state == State::Armed) return true;
    if (device != g_renderer.device.Get() || worldGeneration != g_goldenwakeRawHeightGeneration ||
        presentationWidth != g_renderer.width || presentationHeight != g_renderer.height ||
        reflectionTarget != ActiveWaterReflectionTargetIndex() ||
        pairs[0].source.Get() != g_renderer.waterReflectionTexture[reflectionTarget].Get() ||
        pairs[1].source.Get() != g_renderer.waterReflectionDepthTexture[reflectionTarget].Get() ||
        pairs[2].source.Get() != g_renderer.lowResTexture.Get() || pairs[3].source.Get() != g_renderer.depthTexture.Get() ||
        pairs[4].source.Get() != g_renderer.stylizedNormalMaskTexture.Get() ||
        pairs[5].source.Get() != g_renderer.stylizedDepthTexture.Get())
    { Fail("DEVICE WORLD OR TARGET CHANGED"); return false; }
    return true;
}
inline void Poll()
{
    if (state != State::Armed && state != State::Pending) return;
    if (!StillValid() || state != State::Pending) return;
    BOOL done = FALSE;
    const HRESULT ready = g_renderer.context->GetData(event.Get(), &done, sizeof(done), D3D11_ASYNC_GETDATA_DONOTFLUSH);
    if (FAILED(ready)) { Fail("EVENT READ FAILED"); return; }
    if (ready != S_OK || !done) return;
    for (size_t i = 0; i < PairCount(); ++i) for (size_t side = 0; side < 2; ++side)
    {
        auto& p = pairs[i];
        if (!p.bytes[side].empty()) continue;
        std::vector<uint8_t> decoded;
        try { decoded.resize(static_cast<size_t>(p.desc.Width) * p.desc.Height * p.validBytes); }
        catch (const std::bad_alloc&) { Fail("CPU READBACK ALLOCATION FAILED"); return; }
        D3D11_MAPPED_SUBRESOURCE mapped{};
        const HRESULT result = g_renderer.context->Map(p.staging[side].Get(), 0, D3D11_MAP_READ, D3D11_MAP_FLAG_DO_NOT_WAIT, &mapped);
        if (result == DXGI_ERROR_WAS_STILL_DRAWING) return;
        if (FAILED(result)) { Fail("TARGET MAP FAILED"); return; }
        if (mapped.RowPitch < p.desc.Width * p.sourceBytes)
        { g_renderer.context->Unmap(p.staging[side].Get(), 0); Fail("INVALID ROW PITCH"); return; }
        for (UINT y = 0; y < p.desc.Height; ++y) for (UINT x = 0; x < p.desc.Width; ++x)
        {
            const auto* src = static_cast<const uint8_t*>(mapped.pData) + static_cast<size_t>(y) * mapped.RowPitch + x * p.sourceBytes;
            std::memcpy(decoded.data() + (static_cast<size_t>(y) * p.desc.Width + x) * p.validBytes, src, p.validBytes);
        }
        g_renderer.context->Unmap(p.staging[side].Get(), 0); p.bytes[side] = std::move(decoded);
    }
    exact = environmentMatches && mainEnvironmentRestored && referenceTownDraws > 0 && referenceTownDraws == candidateTownDraws &&
        referenceExit.Finite() && candidateExit.Finite() && mainBefore.Finite() && mainAfter.Finite();
    if (EarlyControl())
        exact = exact && repeatDrawn && repeatEnvironmentMatches && repeatEntryMatches &&
            repeatExit.Finite() && firstEarlyEntry.Finite() && secondEarlyEntry.Finite() && normalLateTownDraws > 0;
    if (TownReflectionDefer::earlyTargetSwapRequested)
    {
        const auto identitiesExact = [](const std::array<uint64_t, 4>& ids)
        { return ids[0] && ids[1] && ids[0] != ids[1] && ids[0] == ids[3] && ids[1] == ids[2]; };
        exact = exact && crossStages == 4 && !crossEntryPending && crossEntriesExact && crossExitsExact &&
            swapReferenceTownDraws > 0 && swapReferenceTownDraws == swapCandidateTownDraws &&
            swapReferenceTownDraws == referenceTownDraws &&
            swapFirstEntry.Finite() && swapSecondEntry.Finite() && swapFirstExit.Finite() && swapSecondExit.Finite() &&
            identitiesExact(crossColorIdentities) && identitiesExact(crossDepthIdentities);
        if (TownReflectionDefer::srvAuditRequested)
            exact = exact && srvSnapshotCount == 8 && srvAuditActualColor == crossColorIdentities[1] &&
                srvAuditActualDepth == crossDepthIdentities[1];
        if (TownReflectionDefer::srvEntryRestoreRequested)
            exact = exact && srvEntryCaptured && srvEntryRestoredStages == 3 && srvEntryBindingsExact;
    }
    for (size_t i = 0; i < PairCount(); ++i)
    {
        auto& p = pairs[i]; p.minX = p.desc.Width; p.minY = p.desc.Height;
        for (size_t pixel = 0; pixel < static_cast<size_t>(p.desc.Width) * p.desc.Height; ++pixel)
        {
            const auto* a = p.bytes[0].data() + pixel * p.validBytes;
            const auto* b = p.bytes[1].data() + pixel * p.validBytes;
            if (p.validBytes == 8)
                for (UINT channel = 0; channel < 4; ++channel)
                {
                    const uint16_t aBits = uint16_t(a[channel * 2]) | uint16_t(a[channel * 2 + 1]) << 8;
                    const uint16_t bBits = uint16_t(b[channel * 2]) | uint16_t(b[channel * 2 + 1]) << 8;
                    p.nonFiniteColorComponents[0] += (aBits & 0x7c00u) == 0x7c00u;
                    p.nonFiniteColorComponents[1] += (bBits & 0x7c00u) == 0x7c00u;
                }
            if (p.validBytes == 3)
            {
                p.nonClear[0] += a[0] != 255 || a[1] != 255 || a[2] != 255;
                p.nonClear[1] += b[0] != 255 || b[1] != 255 || b[2] != 255;
                const uint32_t da = uint32_t(a[0]) | uint32_t(a[1]) << 8 | uint32_t(a[2]) << 16;
                const uint32_t db = uint32_t(b[0]) | uint32_t(b[1]) << 8 | uint32_t(b[2]) << 16;
                p.maxDepthCodeDelta = std::max(p.maxDepthCodeDelta, da > db ? da - db : db - da);
            }
            for (UINT byte = 0; byte < p.validBytes; ++byte)
                p.maxByteDelta = std::max(p.maxByteDelta, static_cast<uint32_t>(std::abs(int(a[byte]) - int(b[byte]))));
            if (std::memcmp(a, b, p.validBytes) == 0) continue;
            ++p.mismatch; const UINT x = static_cast<UINT>(pixel % p.desc.Width), y = static_cast<UINT>(pixel / p.desc.Width);
            p.minX = std::min(p.minX, x); p.minY = std::min(p.minY, y); p.maxX = std::max(p.maxX, x); p.maxY = std::max(p.maxY, y);
        }
        if (!p.mismatch) p.minX = p.minY = p.maxX = p.maxY = 0;
        exact = exact && p.mismatch == 0 && p.nonFiniteColorComponents[0] == 0 && p.nonFiniteColorComponents[1] == 0;
        for (size_t side = 0; side < 2; ++side)
        {
            p.hashes[side] = TownLightGridSha256(p.bytes[side]);
            const std::string file = std::string("reflection_defer_") + names[i] + (side ? "_candidate.bin" : "_reference.bin");
            std::ofstream out(TownPerformanceDirectory()/file, std::ios::binary);
            out.write(reinterpret_cast<const char*>(p.bytes[side].data()), static_cast<std::streamsize>(p.bytes[side].size()));
            if (!out || p.hashes[side].empty()) { Fail("CAPTURE WRITE OR HASH FAILED"); return; }
        }
    }
    exact = exact && pairs[1].nonClear[0] > 0 && pairs[3].nonClear[0] > 0;
    if (TownReflectionDefer::earlyTargetSwapRequested)
        exact = exact && pairs[7].nonClear[0] > 0 && pairs[7].nonClear[1] > 0;
    const TownReflectionDefer::Environment* environments[] = {&referenceExit, &candidateExit, &mainBefore, &mainAfter,
        &repeatExit, &firstEarlyEntry, &secondEarlyEntry, &swapFirstEntry, &swapSecondEntry, &swapFirstExit, &swapSecondExit};
    const char* environmentNames[] = {"early_reference", "early_candidate", "main_before", "main_after",
        "early_repeat_exit", "early_first_entry", "early_second_entry", "swap_first_entry", "swap_second_entry", "swap_first_exit", "swap_second_exit"};
    metadata += ",\"environment_encoding\":\"camera3f32,waterClip2f32,reflection1u8,18vec4f32; little endian; no padding\"";
    const size_t environmentCount = TownReflectionDefer::earlyTargetSwapRequested ? 11u : (TownReflectionDefer::earlyRepeatRequested ? 7u : 4u);
    for (size_t i = 0; i < environmentCount; ++i)
    {
        const auto bytes = environments[i]->Bytes(); const std::string hash = TownLightGridSha256(bytes);
        const std::string file = std::string("reflection_defer_environment_") + environmentNames[i] + ".bin";
        std::ofstream out(TownPerformanceDirectory()/file, std::ios::binary);
        out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!out || hash.empty()) { Fail("ENVIRONMENT WRITE OR HASH FAILED"); return; }
        metadata += std::string(",\"environment_") + environmentNames[i] + "_sha256\":\"" + hash + "\"";
    }
    state = State::Complete;
    status = TownReflectionDefer::earlyTargetSwapRequested
        ? (exact ? "CROSS TARGET CONTROL EXACT" : "CROSS TARGET CONTROL MISMATCH")
        : (TownReflectionDefer::earlyRepeatRequested
            ? (exact ? "EARLY REPEAT CONTROL EXACT" : "EARLY REPEAT CONTROL MISMATCH")
            : (exact ? "COVERED CHECKS EXACT" : "COVERED CHECK MISMATCH"));
    Report(); Release();
}
}
