#pragma once

// A separate experiment from XY culling: no skipped-draw acceptance criterion.
// Included immediately before RenderSceneShadowMap, after the capture helpers.
namespace TownShadowPositionCapture
{
inline const bool requested = TownShadowPositionReuse::captureRequested;
enum class State { Idle, Armed, Pending, Complete, Failed };
inline State state = State::Idle;
inline const char* status = "F3 CAPTURE ONCE";
inline bool positive = false, sequencesMatch = false;
inline uint64_t frame = 0, capturedFrame = 0, worldGeneration = 0, collisionVersion = 0;
inline UINT presentationWidth = 0, presentationHeight = 0;
inline ID3D11Device* device = nullptr;
inline TownPerfClock::time_point startedAt{};
inline ComPtr<ID3D11Texture2D> original, candidate, staging[2];
inline ComPtr<ID3D11DepthStencilView> candidateDsv;
inline ComPtr<ID3D11Query> event;
inline D3D11_TEXTURE2D_DESC desc{};
inline std::array<std::vector<uint8_t>, 2> depth;
inline std::array<std::string, 2> depthHashes;
inline std::array<uint64_t, 2> nonclear{};
inline uint64_t mismatch = 0;
inline uint32_t maxDelta = 0;
inline UINT minX = 0, minY = 0, maxX = 0, maxY = 0;
inline std::string metadata, inputMetadata, exeHash;
inline std::array<uint32_t, 16> lightBits{};
inline XMFLOAT3 camera{};
inline uint32_t seed = 0;
inline TownShadowPositionReuse::PassTrace candidateTrace, referenceTrace;
struct FilePin
{
    std::filesystem::path path;
    uint64_t signature = 0;
    uintmax_t size = 0;
    std::filesystem::file_time_type modified{};
};
inline std::vector<FilePin> files;
inline void Release()
{
    candidate.Reset(); candidateDsv.Reset(); original.Reset(); event.Reset();
    for (auto& resource : staging) resource.Reset();
    for (auto& bytes : depth) bytes.clear();
    candidateTrace.sequence.clear(); referenceTrace.sequence.clear();
}
inline void Report() noexcept
{
    try
    {
        std::ofstream out(TownPerformanceDirectory()/"shadow_position_capture.json");
        out.imbue(std::locale::classic());
        out << std::setprecision(9) << "{\"capture_process\":true,\"exclude_from_fps\":true,\"status\":" << std::quoted(status)
            << ",\"state\":" << static_cast<unsigned>(state) << ",\"positive_exact_match\":" << (positive ? "true" : "false")
            << ",\"same_frame_caster_sequence_match\":" << (sequencesMatch ? "true" : "false")
            << ",\"frame\":" << capturedFrame << ",\"scene_uses_original_shadow\":true"
            << ",\"candidate_draws\":" << candidateTrace.draws << ",\"reference_draws\":" << referenceTrace.draws
            << ",\"candidate_indices\":" << candidateTrace.indices << ",\"reference_indices\":" << referenceTrace.indices
            << ",\"candidate_aliased_draws\":" << candidateTrace.aliasedDraws
            << ",\"candidate_aliased_indices\":" << candidateTrace.aliasedIndices
            << ",\"reference_aliased_draws\":" << referenceTrace.aliasedDraws
            << ",\"candidate_trace_failed\":" << (candidateTrace.failed ? "true" : "false")
            << ",\"reference_trace_failed\":" << (referenceTrace.failed ? "true" : "false")
            << ",\"width\":" << desc.Width << ",\"height\":" << desc.Height
            << ",\"valid_pixels\":" << uint64_t(desc.Width)*desc.Height
            << ",\"candidate_nonclear_pixels\":" << nonclear[0] << ",\"original_nonclear_pixels\":" << nonclear[1]
            << ",\"mismatch_pixels\":" << mismatch << ",\"max_depth_code_delta\":" << maxDelta
            << ",\"mismatch_bbox\":[" << minX << ',' << minY << ',' << maxX << ',' << maxY << ']'
            << ",\"candidate_depth_sha256\":" << std::quoted(depthHashes[0])
            << ",\"original_depth_sha256\":" << std::quoted(depthHashes[1])
            << ",\"depth_encoding\":\"D24 little endian, 3 bytes per pixel; stencil and row padding ignored\""
            << ",\"resource_format\":" << static_cast<unsigned>(desc.Format)
            << ",\"dsv_format\":" << static_cast<unsigned>(DXGI_FORMAT_D24_UNORM_S8_UINT)
            << ",\"sample_count\":" << desc.SampleDesc.Count << inputMetadata << metadata << "}\n";
        out.flush();
        if (!out) { positive = false; state = State::Failed; status = "REPORT WRITE FAILED"; }
    }
    catch (...) { positive = false; state = State::Failed; status = "REPORT EXCEPTION"; }
}
inline void Fail(const char* reason) noexcept
{
    positive = false; state = State::Failed; status = reason; Release(); Report();
}
inline bool Conflict()
{
    // Independent controls cannot share F3, mutate caster selection, or issue
    // competing diagnostics. Do not weaken any existing capture's own gates.
    static const bool processConflict = [] {
        const wchar_t* flags[] = {
            L"PIRATEDX_TOWN_SHADOW_XY_CULL", L"PIRATEDX_TOWN_SHADOW_XY_CAPTURE", L"PIRATEDX_TOWN_SHADOW_XY_OBSERVE",
            L"PIRATEDX_TOWN_SHADOW_RECEIVER_VIEW", L"PIRATEDX_TOWN_PIPELINE_STATISTICS",
            L"PIRATEDX_TOWN_DEPTH_PREPASS", L"PIRATEDX_TOWN_WATER_OCCLUSION_QUERY", L"PIRATEDX_TOWN_WATER_PREDICATION",
            L"PIRATEDX_TOWN_REFLECTION_DEFER", L"PIRATEDX_TOWN_REFLECTION_DEFER_CAPTURE",
            L"PIRATEDX_TOWN_REFLECTION_DEFER_EARLY_REPEAT", L"PIRATEDX_TOWN_REFLECTION_DEFER_EARLY_TARGET_SWAP",
            L"PIRATEDX_TOWN_REFLECTION_DEFER_SRV_AUDIT", L"PIRATEDX_TOWN_REFLECTION_DEFER_SRV_ENTRY_RESTORE",
            L"PIRATEDX_TOWN_REFLECTION_PREDICATION", L"PIRATEDX_TOWN_REFLECTION_COST_GATE",
            L"PIRATEDX_TOWN_GROUND_TRIANGLE_CACHE_VALIDATE"};
        for (const auto* flag : flags) if (TownEnvironmentFlag(flag, false)) return true;
        return false;
    }();
    return processConflict || g_game.debugCloudDiagnosticView != 0 || g_townMaterialDiagnostic != 0;
}
inline bool ExternalPredicate()
{
    if (!g_renderer.context) return true;
    ComPtr<ID3D11Predicate> predicate; BOOL value = FALSE;
    g_renderer.context->GetPredication(&predicate, &value);
    return predicate.Get() != nullptr;
}
inline bool StillValid()
{
    if (Conflict()) { Fail("CONFLICTING DIAGNOSTIC"); return false; }
    if (!TownShadowPositionReuse::Requested() || !TownShadowPositionReuse::Scope()) { Fail("OUTSIDE POSITION REUSE SCOPE"); return false; }
    if (!g_renderer.context || device != g_renderer.device.Get()) { Fail("DEVICE CHANGED"); return false; }
    if (original.Get() != g_renderer.shadowDepthTexture.Get() || presentationWidth != g_renderer.width ||
        presentationHeight != g_renderer.height) { Fail("TARGET OR PRESENTATION CHANGED"); return false; }
    if (worldGeneration != g_goldenwakeRawHeightGeneration || collisionVersion != g_sceneCollisionVersion || seed != g_game.worldSeed)
    { Fail("WORLD OR COLLISION CHANGED"); return false; }
    if (TownPerfClock::now()-startedAt > std::chrono::seconds(10)) { Fail("CAPTURE TIMEOUT"); return false; }
    for (const auto& pin : files)
    {
        std::error_code error;
        const auto size = std::filesystem::file_size(pin.path, error);
        if (error || size != pin.size) { Fail("INPUT FILE SIZE CHANGED"); return false; }
        const auto modified = std::filesystem::last_write_time(pin.path, error);
        if (error || modified != pin.modified) { Fail("INPUT FILE TIME CHANGED"); return false; }
    }
    return true;
}
inline void RequestArm()
{
    if (!requested || state != State::Idle) return;
    if (Conflict() || !TownShadowPositionReuse::Requested() || !TownShadowPositionReuse::Scope() || !g_townPerfEnabled)
    { Fail("CAPTURE REQUIRES EXCLUSIVE TOWN PERFORMANCE REUSE"); return; }
    if (ExternalPredicate()) { Fail("EXTERNAL PREDICATE"); return; }
    try
    {
        wchar_t path[32768]{};
        const DWORD size = GetModuleFileNameW(nullptr, path, static_cast<DWORD>(std::size(path)));
        if (!size || size >= std::size(path)) { Fail("EXE PATH FAILED"); return; }
        std::ifstream executable(std::filesystem::path(path), std::ios::binary);
        const std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(executable)), std::istreambuf_iterator<char>());
        exeHash = executable.bad() || bytes.empty() ? std::string{} : TownLightGridSha256(bytes);
        if (exeHash.empty()) { Fail("EXE HASH FAILED"); return; }
        files.clear();
        for (const auto& input : {GoldenwakeWorldDataPath("goldenwake_walk.gwalk"),
            GoldenwakeWorldDataPath("buildings.gbuild"), GoldenwakeWorldLightingPackagePath()})
        {
            FilePin pin; pin.path = input; pin.size = std::filesystem::file_size(input);
            pin.modified = std::filesystem::last_write_time(input); pin.signature = TownLightingFileSignature(input);
            files.push_back(std::move(pin));
        }
        std::ostringstream out; out.imbue(std::locale::classic());
        out << ",\"exe_sha256\":" << std::quoted(exeHash) << ",\"input_files_at_arm\":[";
        for (size_t i = 0; i < files.size(); ++i)
        {
            if (i) out << ',';
            out << "{\"path\":" << std::quoted(files[i].path.generic_u8string())
                << ",\"bytes\":" << files[i].size << ",\"fnv1a64\":" << files[i].signature << '}';
        }
        out << ']'; inputMetadata = out.str();
        device = g_renderer.device.Get(); original = g_renderer.shadowDepthTexture;
        presentationWidth = g_renderer.width; presentationHeight = g_renderer.height;
        worldGeneration = g_goldenwakeRawHeightGeneration; collisionVersion = g_sceneCollisionVersion; seed = g_game.worldSeed;
        startedAt = TownPerfClock::now(); state = State::Armed; status = "ARMED"; Report();
    }
    catch (...) { Fail("ARM METADATA FAILED"); }
}
inline std::array<uint32_t, 16> LightWords()
{
    XMFLOAT4X4 matrix; XMStoreFloat4x4(&matrix, g_renderLightViewProjection);
    std::array<uint32_t, 16> result; static_assert(sizeof(result) == sizeof(matrix));
    std::memcpy(result.data(), &matrix, sizeof(matrix)); return result;
}
inline bool PrepareResources()
{
    if (state != State::Armed || !StillValid()) return false;
    if (ExternalPredicate()) { Fail("EXTERNAL PREDICATE"); return false; }
    if (!original || !g_renderer.shadowDepthView) { Fail("ORIGINAL SHADOW MISSING"); return false; }
    ComPtr<ID3D11Resource> originalViewResource;
    g_renderer.shadowDepthView->GetResource(&originalViewResource);
    if (originalViewResource.Get() != static_cast<ID3D11Resource*>(original.Get()))
    { Fail("ORIGINAL SHADOW VIEW RESOURCE MISMATCH"); return false; }
    original->GetDesc(&desc);
    if (desc.Format != DXGI_FORMAT_R24G8_TYPELESS || desc.SampleDesc.Count != 1 || desc.SampleDesc.Quality != 0 ||
        desc.Width != kShadowMapSize || desc.Height != kShadowMapSize || desc.MipLevels != 1 || desc.ArraySize != 1)
    { Fail("UNSUPPORTED SHADOW FORMAT"); return false; }
    D3D11_DEPTH_STENCIL_VIEW_DESC view; g_renderer.shadowDepthView->GetDesc(&view);
    if (view.Format != DXGI_FORMAT_D24_UNORM_S8_UINT || view.ViewDimension != D3D11_DSV_DIMENSION_TEXTURE2D || view.Flags)
    { Fail("UNSUPPORTED SHADOW VIEW"); return false; }
    if (FAILED(g_renderer.device->CreateTexture2D(&desc, nullptr, &candidate)) ||
        FAILED(g_renderer.device->CreateDepthStencilView(candidate.Get(), &view, &candidateDsv)))
    { Fail("CANDIDATE ALLOCATION FAILED"); return false; }
    auto readback = desc; readback.Usage = D3D11_USAGE_STAGING; readback.BindFlags = 0;
    readback.CPUAccessFlags = D3D11_CPU_ACCESS_READ; readback.MiscFlags = 0;
    for (auto& target : staging)
        if (FAILED(g_renderer.device->CreateTexture2D(&readback, nullptr, &target)))
        { Fail("READBACK ALLOCATION FAILED"); return false; }
    const D3D11_QUERY_DESC query{D3D11_QUERY_EVENT, 0};
    if (FAILED(g_renderer.device->CreateQuery(&query, &event))) { Fail("EVENT ALLOCATION FAILED"); return false; }
    capturedFrame = frame; lightBits = LightWords(); camera = g_renderCameraPosition;
    for (uint32_t bits : lightBits)
    {
        float value; std::memcpy(&value, &bits, sizeof(value));
        if (!std::isfinite(value)) { Fail("NONFINITE LIGHT MATRIX"); return false; }
    }
    if (!std::isfinite(camera.x) || !std::isfinite(camera.y) || !std::isfinite(camera.z) ||
        !std::isfinite(g_game.camera.yaw) || !std::isfinite(g_game.camera.pitch))
    { Fail("NONFINITE CAMERA"); return false; }
    candidateTrace = {}; referenceTrace = {};
    return true;
}
struct CounterIsolation
{
    decltype(g_townPerf) perf = g_townPerf;
    decltype(g_townSharedSurfaceDraws) shared = g_townSharedSurfaceDraws;
    decltype(TownShadowXYObserver::record) observer = TownShadowXYObserver::record;
    decltype(TownShadowXYCull::counts) xyCounts = TownShadowXYCull::counts;
    uint64_t draws = TownShadowPositionReuse::drawCount, indices = TownShadowPositionReuse::drawIndices;
    ~CounterIsolation()
    {
        g_townPerf = perf; g_townSharedSurfaceDraws = shared; TownShadowXYObserver::record = observer;
        TownShadowXYCull::counts = xyCounts; TownShadowXYCull::passEnabled = false;
        TownShadowPositionReuse::drawCount = draws; TownShadowPositionReuse::drawIndices = indices;
        g_townAuthoredBinding.scoped = false; EndAuthoredMaterial();
    }
};
inline std::string SaveTrace(const TownShadowPositionReuse::PassTrace& trace, const char* name, std::string& canonicalHash)
{
    std::vector<uint8_t> bytes, canonical;
    // Little-endian fields only, no compiler padding. Header: SHDIDX01,
    // uint32 version=1, uint64 record count. Each full record is 124 bytes;
    // first 96 bytes are canonical VB/IB/surface/count/format/world identity.
    const auto append = [](std::vector<uint8_t>& target, uint64_t value, unsigned count) {
        for (unsigned i = 0; i < count; ++i) target.push_back(static_cast<uint8_t>(value >> (8*i)));
    };
    bytes.insert(bytes.end(), {'S','H','D','I','D','X','0','1'});
    append(bytes, 1, 4); append(bytes, trace.sequence.size(), 8);
    for (const auto& draw : trace.sequence)
    {
        const size_t begin = bytes.size();
        append(bytes, draw.vertex, 8); append(bytes, draw.originalIndex, 8); append(bytes, draw.surface, 8);
        append(bytes, draw.count, 4); append(bytes, static_cast<unsigned>(draw.format), 4);
        for (uint32_t word : draw.world) append(bytes, word, 4);
        canonical.insert(canonical.end(), bytes.begin()+begin, bytes.end());
        append(bytes, draw.selectedIndex, 8); append(bytes, static_cast<unsigned>(draw.selectedFormat), 4);
        append(bytes, draw.indexOffset, 4); append(bytes, draw.vertexStride, 4); append(bytes, draw.vertexOffset, 4);
        append(bytes, draw.aliased ? 1 : 0, 4);
    }
    canonicalHash = TownLightGridSha256(canonical);
    const std::string hash = TownLightGridSha256(bytes);
    std::ofstream out(TownPerformanceDirectory()/name, std::ios::binary);
    out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size())); out.flush();
    if (!out || hash.empty() || canonicalHash.empty()) throw std::runtime_error("Shadow draw trace write failed");
    return hash;
}
inline void SaveMetadata()
{
    std::ostringstream out; out.imbue(std::locale::classic()); out << std::setprecision(9);
    const auto& proof = TownShadowPositionReuse::stats;
    std::string candidateCanonical, referenceCanonical;
    const std::string candidateHash = SaveTrace(candidateTrace, "shadow_position_candidate.draws", candidateCanonical);
    const std::string referenceHash = SaveTrace(referenceTrace, "shadow_position_original.draws", referenceCanonical);
    sequencesMatch = sequencesMatch && candidateCanonical == referenceCanonical;
    out << ",\"world_seed\":" << seed << ",\"world_generation\":" << worldGeneration
        << ",\"collision_version\":" << collisionVersion << ",\"lighting_source_sha256\":" << std::quoted(g_townWorldLighting.gridAudit.sourceSha256)
        << ",\"tavern_signature\":" << g_goldenwakeWorld.tavernSignature
        << ",\"candidate_draw_trace_sha256\":" << std::quoted(candidateHash)
        << ",\"original_draw_trace_sha256\":" << std::quoted(referenceHash)
        << ",\"candidate_canonical_draw_sha256\":" << std::quoted(candidateCanonical)
        << ",\"original_canonical_draw_sha256\":" << std::quoted(referenceCanonical)
        << ",\"draw_trace_encoding\":\"SHDIDX01/u32 version/u64 count; 124-byte LE records, first 96 canonical bytes; pointers identify this process only\""
        << ",\"game_time\":" << g_game.timeSeconds << ",\"test_clock_s\":" << g_townGameplayTestClock
        << ",\"weather_revision\":" << g_game.weatherRevision << ",\"weather_field_revision\":" << g_game.weatherFieldRevision
        << ",\"camera\":[" << camera.x << ',' << camera.y << ',' << camera.z << ',' << g_game.camera.yaw << ',' << g_game.camera.pitch << ']'
        << ",\"player\":[" << g_game.captainPosition.x << ',' << g_game.captainPosition.y << ',' << g_game.captainPosition.z << ']'
        << ",\"light_vp_float_bits\":[";
    for (size_t i = 0; i < lightBits.size(); ++i) { if (i) out << ','; out << lightBits[i]; }
    out << "],\"loaded_buildings\":[";
    bool first = true;
    for (const auto& building : g_goldenwakeWorld.buildings)
    {
        if (!first) out << ','; first = false;
        out << "{\"id\":" << std::quoted(building.id) << ",\"path\":" << std::quoted(building.path)
            << ",\"signature\":" << building.signature << '}';
    }
    out << "],\"position_upload_proof_totals\":{\"considered\":" << proof.considered << ",\"proven\":" << proof.proven
        << ",\"uploaded\":" << proof.uploaded << ",\"unchanged\":" << proof.unchanged << ",\"failed\":" << proof.failed
        << ",\"original_referenced\":" << proof.originalReferenced << ",\"aliased_referenced\":" << proof.aliasedReferenced
        << ",\"compared_corners\":" << proof.comparedCorners << ",\"changed_indices\":" << proof.changedIndices
        << ",\"uploaded_bytes\":" << proof.uploadedBytes << ",\"prepare_ms\":" << proof.prepareMs << '}';
    metadata = out.str();
}
inline void QueueCopies()
{
    if (state != State::Armed || !StillValid()) return;
    if (ExternalPredicate()) { Fail("EXTERNAL PREDICATE BEFORE COPY"); return; }
    if (capturedFrame != frame || lightBits != LightWords() || std::memcmp(&camera, &g_renderCameraPosition, sizeof(camera)))
    { Fail("FRAME ENVIRONMENT CHANGED"); return; }
    sequencesMatch = !candidateTrace.failed && !referenceTrace.failed &&
        candidateTrace.draws == referenceTrace.draws && candidateTrace.indices == referenceTrace.indices &&
        candidateTrace.sequence == referenceTrace.sequence && candidateTrace.draws == candidateTrace.sequence.size() &&
        referenceTrace.aliasedDraws == 0;
    SaveMetadata();
    if (!sequencesMatch || !candidateTrace.aliasedDraws || !candidateTrace.aliasedIndices)
    { Fail("NO POSITIVE MATCHING SUBMISSION SEQUENCE"); return; }
    auto* context = g_renderer.context.Get();
    context->OMSetRenderTargets(0, nullptr, nullptr);
    context->CopyResource(staging[0].Get(), candidate.Get()); context->CopyResource(staging[1].Get(), original.Get());
    context->End(event.Get());
    context->OMSetRenderTargets(0, nullptr, g_renderer.shadowDepthView.Get());
    state = State::Pending; status = "READBACK PENDING"; Report();
}
template<class DrawDepth> inline void Draw(DrawDepth&& drawDepth)
{
    TownShadowPositionReuse::OriginalScope displayOriginal(true);
    bool capture = false;
    try { capture = PrepareResources(); }
    catch (...) { Fail("CAPTURE PREPARATION EXCEPTION"); }
    if (capture)
    {
        try
        {
            CounterIsolation isolation;
            TownShadowPositionReuse::OriginalScope candidateIndices(false);
            TownShadowPositionReuse::TraceScope trace(candidateTrace);
            drawDepth(candidateDsv.Get(), false);
        }
        catch (...) { Fail("CANDIDATE PASS EXCEPTION"); capture = false; }
    }
    // Every normal shadow pass, including all error/idle/pending cases, binds
    // the original IB. The original target is cleared and redrawn normally.
    if (capture)
    {
        TownShadowPositionReuse::OriginalScope originalIndices(true);
        TownShadowPositionReuse::TraceScope trace(referenceTrace);
        drawDepth(g_renderer.shadowDepthView.Get(), false);
    }
    else drawDepth(g_renderer.shadowDepthView.Get(), TownShadowXYCull::enabled);
    if (capture)
    {
        try { QueueCopies(); }
        catch (...)
        {
            g_renderer.context->OMSetRenderTargets(0, nullptr, g_renderer.shadowDepthView.Get());
            Fail("CAPTURE QUEUE EXCEPTION");
        }
    }
}
inline void PollImpl()
{
    ++frame;
    if (state != State::Armed && state != State::Pending) return;
    if (!StillValid() || state != State::Pending) return;
    BOOL ready = FALSE;
    const HRESULT completed = g_renderer.context->GetData(event.Get(), &ready, sizeof(ready), D3D11_ASYNC_GETDATA_DONOTFLUSH);
    if (FAILED(completed)) { Fail("EVENT READBACK FAILED"); return; }
    if (completed != S_OK || !ready) return;
    for (size_t i = 0; i < 2; ++i)
    {
        if (!depth[i].empty()) continue;
        std::vector<uint8_t> decoded(static_cast<size_t>(desc.Width)*desc.Height*3);
        D3D11_MAPPED_SUBRESOURCE mapped{};
        const HRESULT result = g_renderer.context->Map(staging[i].Get(), 0, D3D11_MAP_READ, D3D11_MAP_FLAG_DO_NOT_WAIT, &mapped);
        if (result == DXGI_ERROR_WAS_STILL_DRAWING) return;
        if (FAILED(result)) { Fail("DEPTH MAP FAILED"); return; }
        if (!mapped.pData || mapped.RowPitch < desc.Width*4u)
        { g_renderer.context->Unmap(staging[i].Get(), 0); Fail("INVALID ROW PITCH"); return; }
        for (UINT y = 0; y < desc.Height; ++y) for (UINT x = 0; x < desc.Width; ++x)
        {
            const auto* source = static_cast<const uint8_t*>(mapped.pData)+static_cast<size_t>(y)*mapped.RowPitch+x*4u;
            auto* target = decoded.data()+(static_cast<size_t>(y)*desc.Width+x)*3;
            std::memcpy(target, source, 3);
        }
        g_renderer.context->Unmap(staging[i].Get(), 0); depth[i] = std::move(decoded);
    }
    minX = desc.Width; minY = desc.Height;
    for (size_t pixel = 0; pixel < static_cast<size_t>(desc.Width)*desc.Height; ++pixel)
    {
        const auto code = [&](size_t side) { const auto* p = depth[side].data()+pixel*3;
            return uint32_t(p[0]) | uint32_t(p[1])<<8 | uint32_t(p[2])<<16; };
        const uint32_t a = code(0), b = code(1);
        nonclear[0] += a != 0xffffffu; nonclear[1] += b != 0xffffffu;
        if (a == b) continue;
        ++mismatch; maxDelta = (std::max)(maxDelta, a > b ? a-b : b-a);
        const UINT x = static_cast<UINT>(pixel%desc.Width), y = static_cast<UINT>(pixel/desc.Width);
        minX = (std::min)(minX, x); minY = (std::min)(minY, y); maxX = (std::max)(maxX, x); maxY = (std::max)(maxY, y);
    }
    if (!mismatch) minX = minY = maxX = maxY = 0;
    for (size_t i = 0; i < 2; ++i)
    {
        depthHashes[i] = TownLightGridSha256(depth[i]);
        const char* name = i ? "shadow_position_original.d24" : "shadow_position_candidate.d24";
        std::ofstream out(TownPerformanceDirectory()/name, std::ios::binary);
        out.write(reinterpret_cast<const char*>(depth[i].data()), static_cast<std::streamsize>(depth[i].size())); out.flush();
        if (!out || depthHashes[i].empty()) { Fail("DEPTH WRITE OR HASH FAILED"); return; }
    }
    positive = sequencesMatch && candidateTrace.aliasedDraws > 0 && referenceTrace.aliasedDraws == 0 &&
        nonclear[0] > 0 && nonclear[1] > 0 && mismatch == 0 && depthHashes[0] == depthHashes[1];
    state = State::Complete;
    status = positive ? "EXACT POSITIVE MATCH" : (mismatch ? "DEPTH MISMATCH" : "EMPTY OR UNPROVEN DEPTH");
    Report(); Release();
}
inline void Poll() noexcept
{
    if (!requested) return;
    try { PollImpl(); } catch (...) { Fail("CAPTURE READBACK EXCEPTION"); }
}
}
