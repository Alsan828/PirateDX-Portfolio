#pragma once

#include <d3d11shader.h>

// Historical CPU results never suppress draws. The optional cost gate may use
// them only to return to the complete original path; suppression always uses
// the GPU predicate issued by this Render, never a polled sample count.
// Included before the water draw helpers. Probe and real water share the exact
// prepared geometry; Stage B places the probe before the late reflection.
namespace TownWaterOcclusion
{
inline const bool queryRequested = TownEnvironmentFlag(L"PIRATEDX_TOWN_WATER_OCCLUSION_QUERY", false);
inline const bool predicationEnabled = TownEnvironmentFlag(L"PIRATEDX_TOWN_WATER_PREDICATION", false);
inline const bool reflectionPredicationRequested = TownEnvironmentFlag(L"PIRATEDX_TOWN_REFLECTION_PREDICATION", false);
inline const bool enabled = queryRequested || predicationEnabled || reflectionPredicationRequested;
inline bool shaderCompatible = false;
inline constexpr size_t kSlots = 6;
// Temporary direct-entry observation and the separately requested predicate
// experiment share the query machinery. Ordinary sessions stay outside it.
inline bool ObservationSession()
{
    return g_townGameplayTestActive || TownReflectionDefer::DirectScope() || (queryRequested && !predicationEnabled &&
        !reflectionPredicationRequested && g_directGameplaySession &&
        g_game.mode==PlayerMode::IslandWalk && TownQualityAppliesToCurrentGoldenwake());
}

// Inspect the actual compiled water PS once, not a substitute shader. Future
// depth/coverage/UAV changes must disable this conservative null-PS probe.
inline void InspectWaterPs(ID3DBlob* bytecode)
{
    shaderCompatible = false;
    if (!enabled || !bytecode) return;
    ComPtr<ID3D11ShaderReflection> reflection;
    if (FAILED(D3DReflect(bytecode->GetBufferPointer(), bytecode->GetBufferSize(),
        __uuidof(ID3D11ShaderReflection), reinterpret_cast<void**>(reflection.GetAddressOf())))) return;
    D3D11_SHADER_DESC shader{};
    if (FAILED(reflection->GetDesc(&shader)) || !shader.OutputParameters) return;
    for (UINT i = 0; i < shader.OutputParameters; ++i)
    {
        D3D11_SIGNATURE_PARAMETER_DESC output{};
        if (FAILED(reflection->GetOutputParameterDesc(i, &output)) || output.SystemValueType != D3D_NAME_TARGET) return;
    }
    for (UINT i = 0; i < shader.BoundResources; ++i)
    {
        D3D11_SHADER_INPUT_BIND_DESC resource{};
        if (FAILED(reflection->GetResourceBindingDesc(i, &resource))) return;
        if (resource.Type != D3D_SIT_CBUFFER && resource.Type != D3D_SIT_TBUFFER &&
            resource.Type != D3D_SIT_TEXTURE && resource.Type != D3D_SIT_SAMPLER &&
            resource.Type != D3D_SIT_STRUCTURED && resource.Type != D3D_SIT_BYTEADDRESS) return;
    }
    shaderCompatible = true;
}
struct Slot
{
    ComPtr<ID3D11Query> samples, start, end, disjoint;
    ComPtr<ID3D11Predicate> predicate;
    ComPtr<ID3D11Query> consumersDone;
    bool pending = false;
    bool consumersMarked = true;
    bool probeEnded = false;
    bool externalTiming = false; // Stage B uses the frame's independent WaterProbe interval.
    uint64_t frame = 0, draws = 0;
    float clock = 0;
    XMFLOAT3 eye{};
};
struct Runtime
{
    std::array<Slot, kSlots> slots;
    ID3D11Device* device = nullptr;
    uint64_t frame = 0, resultFrame = 0, samples = 0, resultDraws = 0;
    uint64_t skippedBusy = 0, errors = 0, externalPredicateFallbacks = 0;
    uint64_t normalSubmitted = 0, predicatedSubmitted = 0;
    std::array<uint64_t, 2> reflectionSubmitted{}, reflectionPredicated{}; // background, objects
    uint64_t seals = 0, unsealedErrors = 0, preparedDraws = 0, preparedIndices = 0, prepareCount = 0;
    uint64_t probeDraws = 0, consumerFrame = 0, sealedFrame = 0;
    uint64_t probeGpuFrame = 0;
    bool stageB = false, lateReflectionConsumer = false, probeAttempted = false;
    bool probeGpuMeasured = false;
    const char* fallback = "off";
    size_t next = 0;
    int active = -1;
    int currentSlot = -1;
    bool hasResult = false, eligible = false, issued = false, failed = false;
    double gpuMs = -1;
    double prepareCpuMs = 0, probeCpuMs = 0;
    float resultClock = 0;
    XMFLOAT3 resultEye{};
};
inline Runtime runtime;

#include "pirate_town_reflection_cost_gate.h"
#include "diagnostics/town/pirate_town_water_current_result.h"

inline void Release() { runtime = {}; CostGate::Release(); }

inline void Poll()
{
    if (!g_renderer.context || runtime.failed) return;
    for (auto& slot : runtime.slots)
    {
        if (!slot.pending) continue;
        UINT64 samples = 0, start = 0, end = 0;
        D3D11_QUERY_DATA_TIMESTAMP_DISJOINT disjoint{};
        const UINT flags = D3D11_ASYNC_GETDATA_DONOTFLUSH;
        // Do not reuse a predicate merely because its measurement is ready:
        // all downstream draws that consume it must have completed too.
        if (slot.consumersDone)
        {
            if (!slot.consumersMarked) continue;
            BOOL done = FALSE;
            const HRESULT completion = g_renderer.context->GetData(slot.consumersDone.Get(), &done, sizeof(done), flags);
            if (FAILED(completion)) { runtime.failed = true; ++runtime.errors; return; }
            if (completion != S_OK || !done) continue;
        }
        // One bounded poll per slot per Render; S_FALSE is never retried here.
        const HRESULT a = g_renderer.context->GetData(slot.samples.Get(), &samples, sizeof(samples), flags);
        const HRESULT b = slot.externalTiming ? S_OK : g_renderer.context->GetData(slot.start.Get(), &start, sizeof(start), flags);
        const HRESULT c = slot.externalTiming ? S_OK : g_renderer.context->GetData(slot.end.Get(), &end, sizeof(end), flags);
        const HRESULT d = slot.externalTiming ? S_OK : g_renderer.context->GetData(slot.disjoint.Get(), &disjoint, sizeof(disjoint), flags);
        if (FAILED(a) || FAILED(b) || FAILED(c) || FAILED(d))
        {
            runtime.failed = true;
            ++runtime.errors;
            return; // Quarantine in-flight slots until reset; normal draws continue.
        }
        if (a != S_OK || b != S_OK || c != S_OK || d != S_OK) continue;
        slot.pending = false;
        CostGate::Observe(slot, samples);
        if (!runtime.hasResult || slot.frame > runtime.resultFrame)
        {
            runtime.hasResult = true;
            runtime.resultFrame = slot.frame;
            runtime.samples = samples;
            runtime.resultDraws = slot.draws;
            runtime.resultClock = slot.clock;
            runtime.resultEye = slot.eye;
            runtime.gpuMs = !slot.externalTiming && !disjoint.Disjoint && disjoint.Frequency && end >= start
                ? static_cast<double>(end - start) * 1000.0 / static_cast<double>(disjoint.Frequency) : -1.0;
        }
    }
}

inline void BeginFrame()
{
    CurrentResult::BeginFrame();
    if (runtime.currentSlot >= 0 && !runtime.slots[static_cast<size_t>(runtime.currentSlot)].consumersMarked)
    {
        // Never silently reuse an unsealed previous-frame predicate.
        runtime.failed = true; ++runtime.errors; ++runtime.unsealedErrors;
    }
    runtime.currentSlot = -1;
    runtime.normalSubmitted = runtime.predicatedSubmitted = 0;
    runtime.reflectionSubmitted = {}; runtime.reflectionPredicated = {};
    runtime.stageB = runtime.lateReflectionConsumer = runtime.probeAttempted = false;
    runtime.seals = runtime.preparedDraws = runtime.preparedIndices = runtime.prepareCount = 0;
    runtime.probeDraws = runtime.consumerFrame = runtime.sealedFrame = 0;
    runtime.prepareCpuMs = runtime.probeCpuMs = 0;
    runtime.fallback = "not_attempted";
    if (!enabled) return;
    if (!ObservationSession() || g_game.flow != GameFlow::Playing)
    {
        // Never carry a test result into a normal save or a different test run.
        if (runtime.device || runtime.frame) Release();
        return;
    }
    if (runtime.device && runtime.device != g_renderer.device.Get()) Release();
    ++runtime.frame;
    runtime.eligible = runtime.issued = false;
    // Reset only the optimization history, never the pending query owners.
    if (CostGate::requested && reflectionPredicationRequested &&
        (!TownReflectionDefer::Scope() || !TownReflectionDefer::StageBQualityAllowed())) CostGate::LeaveScope();
    CostGate::BeginFrame();
    Poll();
}

inline bool EnsureQueries()
{
    if (runtime.failed || !g_renderer.device || !g_renderer.context) return false;
    if (runtime.slots[0].samples) return true;
    std::array<Slot, kSlots> slots;
    const auto create = [&](D3D11_QUERY type, ComPtr<ID3D11Query>& query) {
        const D3D11_QUERY_DESC desc{type, 0};
        return SUCCEEDED(g_renderer.device->CreateQuery(&desc, &query));
    };
    for (auto& slot : slots)
    {
        if (!create(D3D11_QUERY_OCCLUSION, slot.samples) ||
            !create(D3D11_QUERY_TIMESTAMP, slot.start) || !create(D3D11_QUERY_TIMESTAMP, slot.end) ||
            !create(D3D11_QUERY_TIMESTAMP_DISJOINT, slot.disjoint))
        {
            runtime.failed = true;
            ++runtime.errors;
            return false; // A failed diagnostic cannot prevent the normal draw.
        }
        if (predicationEnabled || reflectionPredicationRequested)
        {
            const D3D11_QUERY_DESC desc{D3D11_QUERY_OCCLUSION_PREDICATE, 0}; // No approximate predicate hint.
            if (FAILED(g_renderer.device->CreatePredicate(&desc, &slot.predicate)) ||
                !create(D3D11_QUERY_EVENT, slot.consumersDone))
            {
                runtime.failed = true;
                ++runtime.errors;
                return false;
            }
        }
    }
    runtime.slots = std::move(slots);
    runtime.device = g_renderer.device.Get();
    return true;
}

inline void RecordDraw()
{
    if (runtime.active >= 0) ++runtime.slots[static_cast<size_t>(runtime.active)].draws;
}

// Its lifetime contains exactly one normal water DrawIndexed, with all buffer
// uploads, resource copies, query Begin/End and state preparation outside it.
enum class Consumer { Water, ReflectionBackground, ReflectionObject };
class DrawPredicateScope
{
public:
    explicit DrawPredicateScope(Consumer consumer = Consumer::Water, size_t drawCount = 1)
    {
        if (runtime.active >= 0 || !ObservationSession() || g_game.flow != GameFlow::Playing) return;
        const bool water = consumer == Consumer::Water;
        const size_t reflectionKind = consumer == Consumer::ReflectionBackground ? 0u : 1u;
        if (!water && !runtime.lateReflectionConsumer) return;
        if (water) runtime.normalSubmitted+=drawCount;
        else runtime.reflectionSubmitted[reflectionKind]+=drawCount;
        const bool requestedForFrame = reflectionPredicationRequested ? runtime.stageB : (water && predicationEnabled);
        if (!requestedForFrame || !shaderCompatible || runtime.failed || !runtime.eligible ||
            runtime.currentSlot < 0 || (water && g_authoredMaterial.reflectionPass) || g_renderWaterClip.x != 0.0f) return;
        const auto& slot = runtime.slots[static_cast<size_t>(runtime.currentSlot)];
        if (slot.frame != runtime.frame || !slot.pending || !slot.probeEnded || !slot.predicate || !slot.draws || slot.consumersMarked) return;
        g_renderer.context->GetPredication(&previous_, &previousValue_);
        // Combining an unrelated predicate would require AND semantics. Leave
        // an existing predicate untouched and fall back to its original draw.
        if (previous_) { ++runtime.externalPredicateFallbacks; runtime.fallback = "external_draw_predicate"; return; }
        g_renderer.context->SetPredication(slot.predicate.Get(), FALSE); // Skip iff this frame had no passing samples.
        changed_ = true;
        runtime.consumerFrame = slot.frame;
        if (water) runtime.predicatedSubmitted+=drawCount;
        else runtime.reflectionPredicated[reflectionKind]+=drawCount;
    }
    ~DrawPredicateScope()
    {
        if (changed_) g_renderer.context->SetPredication(previous_.Get(), previousValue_);
    }
    DrawPredicateScope(const DrawPredicateScope&) = delete;
    DrawPredicateScope& operator=(const DrawPredicateScope&) = delete;
private:
    ComPtr<ID3D11Predicate> previous_;
    BOOL previousValue_ = FALSE;
    bool changed_ = false;
};

inline void CompleteWaterPass()
{
    if (runtime.currentSlot < 0) return;
    auto& slot = runtime.slots[static_cast<size_t>(runtime.currentSlot)];
    if (slot.consumersMarked) { runtime.currentSlot = -1; return; }
    ComPtr<ID3D11Predicate> external; BOOL value = FALSE;
    g_renderer.context->GetPredication(&external, &value);
    if (external || runtime.active >= 0 || !slot.probeEnded || !slot.consumersDone)
    {
        // End is invalid under predication. Preserve foreign state and retire
        // all slots rather than treating an unissued EVENT as completion.
        runtime.failed = true; ++runtime.errors; ++runtime.unsealedErrors;
        runtime.fallback = "consumer_seal_failed"; runtime.currentSlot = -1;
        return;
    }
    // Called after both reflection and Ocean End timestamps, outside any draw scope.
    g_renderer.context->End(slot.consumersDone.Get());
    slot.consumersMarked = true;
    ++runtime.seals;
    runtime.sealedFrame = slot.frame;
    runtime.currentSlot = -1;
}

struct ConsumerFrameScope
{
    void (*endActiveTiming)() = nullptr;
    explicit ConsumerFrameScope(void (*finishTiming)() = nullptr) : endActiveTiming(finishTiming) {}
    void Seal()
    {
        if (runtime.currentSlot < 0) return;
        ComPtr<ID3D11Predicate> external; BOOL value = FALSE;
        g_renderer.context->GetPredication(&external, &value);
        if (!external && endActiveTiming) endActiveTiming();
        CompleteWaterPass();
    }
    ~ConsumerFrameScope() { Seal(); }
    ConsumerFrameScope(const ConsumerFrameScope&) = delete;
    ConsumerFrameScope& operator=(const ConsumerFrameScope&) = delete;
};
struct LateReflectionScope
{
    bool previous = runtime.lateReflectionConsumer;
    LateReflectionScope() { runtime.lateReflectionConsumer = runtime.stageB; }
    ~LateReflectionScope() { runtime.lateReflectionConsumer = previous; }
    LateReflectionScope(const LateReflectionScope&) = delete;
    LateReflectionScope& operator=(const LateReflectionScope&) = delete;
};

template<class DrawWaterPass>
inline void Probe(const XMFLOAT3& eye, const DrawWaterPass& drawWaterPass)
{
    if (reflectionPredicationRequested && !runtime.stageB) return;
    if (runtime.probeAttempted) return;
    runtime.probeAttempted = true;
    runtime.currentSlot = -1; // Never borrow a previous frame/pass predicate.
    if (!enabled || !shaderCompatible || !ObservationSession() || g_game.flow != GameFlow::Playing ||
        g_game.scene != SceneKind::WorldMap || g_authoredMaterial.reflectionPass ||
        g_renderWaterClip.x != 0.0f ||
        !g_renderer.fogDepthState || !g_renderer.depthView) return;
    const float waterY = PlayerWaterSurfaceY(eye);
    if (!std::isfinite(eye.x) || !std::isfinite(eye.y) || !std::isfinite(eye.z) ||
        !std::isfinite(waterY) || !(eye.y > waterY + 0.05f)) return;
    runtime.eligible = true;
    ComPtr<ID3D11Predicate> existingPredicate;
    BOOL existingValue = FALSE;
    g_renderer.context->GetPredication(&existingPredicate, &existingValue);
    if (existingPredicate)
    {
        ++runtime.externalPredicateFallbacks; runtime.fallback = "external_probe_predicate";
        return; // Query Begin/End must not inherit external predication.
    }
    if (!EnsureQueries()) { runtime.fallback = "query_failed"; return; }
    size_t index = runtime.next;
    size_t checked = 0;
    while (checked < kSlots && runtime.slots[index].pending)
    {
        index = (index + 1) % kSlots;
        ++checked;
    }
    if (checked == kSlots) { ++runtime.skippedBusy; runtime.fallback = "slots_busy"; return; }

    // Legacy water calls after full bindings; Stage B binds geometry only and
    // explicitly leaves the main MRT before entering this single-RT restore.
    // No RT writes, no depth/stencil writes; LESS_EQUAL is a superset of the
    // normal near-water LESS test. The current water PS has only SV_TARGET,
    // no SV_Depth/coverage/UAV outputs. A null PS ignores its hull clip, which
    // may overcount but cannot remove an actually visible water sample.
    ComPtr<ID3D11RenderTargetView> previousRtv;
    ComPtr<ID3D11DepthStencilView> previousDsv;
    ComPtr<ID3D11DepthStencilState> previousDepth;
    ComPtr<ID3D11PixelShader> previousPs;
    UINT previousStencil = 0;
    auto* context = g_renderer.context.Get();
    context->OMGetRenderTargets(1, &previousRtv, &previousDsv);
    context->OMGetDepthStencilState(&previousDepth, &previousStencil);
    context->PSGetShader(&previousPs, nullptr, nullptr);
    context->OMSetRenderTargets(0, nullptr, g_renderer.depthView.Get());
    context->OMSetDepthStencilState(g_renderer.fogDepthState.Get(), 0);
    context->PSSetShader(nullptr, nullptr, 0);

    auto& slot = runtime.slots[index];
    slot.frame = runtime.frame;
    slot.draws = 0;
    slot.probeEnded = false;
    slot.externalTiming = runtime.stageB;
    slot.consumersMarked = !slot.consumersDone;
    slot.clock = GameClockSeconds();
    slot.eye = eye;
    runtime.active = static_cast<int>(index);
    if (!slot.externalTiming) { context->Begin(slot.disjoint.Get()); context->End(slot.start.Get()); }
    context->Begin(slot.samples.Get());
    if (slot.predicate) context->Begin(slot.predicate.Get());
    const auto finishProbe = [&] {
        if (slot.predicate) context->End(slot.predicate.Get());
        context->End(slot.samples.Get());
        if (!slot.externalTiming) { context->End(slot.end.Get()); context->End(slot.disjoint.Get()); }
        slot.probeEnded = true; runtime.active = -1; slot.pending = true; runtime.issued = true;
        runtime.probeDraws = slot.draws;
        runtime.fallback = slot.draws ? "none" : "probe_no_draws";
        runtime.next = (index + 1) % kSlots;
        if (slot.predicate) runtime.currentSlot = static_cast<int>(index);
        context->OMSetRenderTargets(1, previousRtv.GetAddressOf(), previousDsv.Get());
        context->OMSetDepthStencilState(previousDepth.Get(), previousStencil);
        context->PSSetShader(previousPs.Get(), nullptr, 0);
    };
    try { drawWaterPass(true); drawWaterPass(false); }
    catch (...)
    {
        finishProbe(); runtime.failed = true; ++runtime.errors; runtime.fallback = "probe_exception";
        throw; // Render's consumer guard still seals this issued slot.
    }
    finishProbe();
    // Both following normal passes call the same DrawWaterObject again. Each
    // real draw rebinds IA/VS/HS/DS and reuploads its exact local water CB from
    // the shared immutable frame constants. No authored CB/cache is touched.
}

inline void WriteCsvHeader(std::ostream& stream)
{
    stream << ",water_occlusion_enabled,water_occlusion_ps_compatible,water_occlusion_eligible,water_occlusion_issued"
        ",water_occlusion_has_result,water_occlusion_samples,water_occlusion_result_age_frames"
        ",water_occlusion_pending,water_occlusion_query_gpu_ms,water_occlusion_result_draws"
        ",water_occlusion_frame,water_occlusion_result_frame,water_occlusion_source_clock_s"
        ",water_occlusion_source_eye_x,water_occlusion_source_eye_y,water_occlusion_source_eye_z"
        ",water_occlusion_skipped_busy_total,water_occlusion_errors_total"
        ",water_occlusion_query_requested,water_predication_enabled,water_predication_bound_this_frame"
        ",water_normal_cpu_submitted_draws,water_predicated_cpu_submitted_draws,water_predication_external_fallbacks_total"
        ",town_reflection_predication_requested,town_reflection_predication_stage_b_latest"
        ",reflection_background_cpu_submitted_draws,reflection_background_predicated_cpu_submitted_draws"
        ",reflection_object_cpu_submitted_draws,reflection_object_predicated_cpu_submitted_draws"
        ",water_predication_consumer_seals_latest,water_predication_unsealed_errors_total"
        ",water_prepared_packets_latest,water_prepared_draws_latest,water_prepared_indices_latest"
        ",water_probe_gpu_source_frame,water_probe_gpu_measured_latest,water_predication_fallback"
        ",water_probe_attempted_latest,water_probe_draws_latest,water_predication_source_frame_latest,water_predication_sealed_frame_latest"
        ",water_prepare_cpu_latest_ms,water_probe_cpu_latest_ms";
    CostGate::WriteCsvHeader(stream);
    CurrentResult::WriteCsvHeader(stream);
}

inline void WriteCsv(std::ostream& stream)
{
    size_t pending = 0;
    for (const auto& slot : runtime.slots) pending += slot.pending ? 1u : 0u;
    stream << ',' << enabled << ',' << shaderCompatible << ',' << runtime.eligible << ',' << runtime.issued << ',' << runtime.hasResult;
    if (runtime.hasResult) stream << ',' << runtime.samples << ',' << (runtime.frame - runtime.resultFrame);
    else stream << ",-1,-1";
    stream << ',' << pending << ',' << runtime.gpuMs << ',' << runtime.resultDraws
        << ',' << runtime.frame << ',' << runtime.resultFrame << ',' << runtime.resultClock
        << ',' << runtime.resultEye.x << ',' << runtime.resultEye.y << ',' << runtime.resultEye.z
        << ',' << runtime.skippedBusy << ',' << runtime.errors
        << ',' << queryRequested << ',' << predicationEnabled << ',' << (runtime.predicatedSubmitted > 0)
        << ',' << runtime.normalSubmitted << ',' << runtime.predicatedSubmitted << ',' << runtime.externalPredicateFallbacks
        << ',' << reflectionPredicationRequested << ',' << runtime.stageB
        << ',' << runtime.reflectionSubmitted[0] << ',' << runtime.reflectionPredicated[0]
        << ',' << runtime.reflectionSubmitted[1] << ',' << runtime.reflectionPredicated[1]
        << ',' << runtime.seals << ',' << runtime.unsealedErrors
        << ',' << runtime.prepareCount << ',' << runtime.preparedDraws << ',' << runtime.preparedIndices
        << ',' << runtime.probeGpuFrame << ',' << runtime.probeGpuMeasured << ',' << runtime.fallback
        << ',' << runtime.probeAttempted << ',' << runtime.probeDraws << ',' << runtime.consumerFrame << ',' << runtime.sealedFrame
        << ',' << runtime.prepareCpuMs << ',' << runtime.probeCpuMs;
    CostGate::WriteCsv(stream);
    CurrentResult::WriteCsv(stream);
}
}
