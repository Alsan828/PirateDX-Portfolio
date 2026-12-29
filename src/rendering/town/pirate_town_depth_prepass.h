#pragma once
#include <climits>
#include <optional>
#include "rendering/mesh/pirate_empty_vector_storage.h"
#include "rendering/mesh/pirate_render_authored_draw_packet.h"
#include "diagnostics/town/pirate_town_cpu_cycle_probe.h"
#include "pirate_town_depth_color_cull.h"

// Included after scenes/authored material and before the static town traversal.
// Integration contract:
// - BeginFrame once per Render; BeginGpuFrame/ResolveGpuFrame follow the existing
//   ocean disjoint slot lifetime, before that slot can be reused.
// - Collect only an uninterrupted, already-visible static-town run in its
//   original order, under TownEarlyDepthMainScope + TownAuthoredDrawScope.
// - Append prepares but NEVER draws. If any Append/Execute fails, replay ALL
//   original objects normally. Execute returning true drew the color run too.
//   Fallback may repeat preparation/query counters; color draws remain single.
// - Resource failures checked here precede depth writes. This is not a general
//   out-of-memory recovery layer for the engine's C++ allocations.
// - Never cross an ineligible visible object, an instance, or interactionObjects.
namespace TownDepthPrepass
{
inline const bool packetReserveRequested = TownEnvironmentFlag(L"PIRATEDX_TOWN_PREPASS_RESERVE_PACKETS", false);
inline const bool compactLodRequested = TownEnvironmentFlag(L"PIRATEDX_TOWN_PREPASS_COMPACT_LOD", false);
// Adopted for the direct Goldenwake walking entry after multi-view validation.
// Explicit 0 still provides the original-path comparison. Other experimental
// geometry scopes keep ownership when they were requested independently.
inline const bool requested = TownEnvironmentFlag(L"PIRATEDX_TOWN_DEPTH_PREPASS", true);
inline const bool staticVertexRequested = TownEnvironmentFlag(L"PIRATEDX_TOWN_PREPASS_STATIC_VERTEX", true);
inline const bool stateReuseRequested = TownEnvironmentFlag(L"PIRATEDX_TOWN_PREPASS_STATE_REUSE", true);
inline const bool reflectionRequested = TownEnvironmentFlag(L"PIRATEDX_TOWN_REFLECTION_PREPASS", false);
inline const bool reflectionPacketsRequested=TownEnvironmentFlag(L"PIRATEDX_TOWN_REFLECTION_PACKETS",false);
inline const bool captureOnlyRequested=TownEnvironmentFlag(L"PIRATEDX_TOWN_PREPASS_CAPTURE_ONLY",false);
inline const bool sceneReuseRequested=TownEnvironmentFlag(L"PIRATEDX_TOWN_PREPASS_SCENE_REUSE",false);
inline const bool aboardRequested=TownEnvironmentFlag(L"PIRATEDX_TOWN_ABOARD_PACKETS",false);
inline const bool aboardColorOnlyRequested=TownEnvironmentFlag(L"PIRATEDX_TOWN_ABOARD_COLOR_ONLY",false);
inline int instanceIsland=-1;
struct InstanceScope
{
    int previous=instanceIsland;
    explicit InstanceScope(int island){instanceIsland=island;}
    ~InstanceScope(){instanceIsland=previous;}
    InstanceScope(const InstanceScope&)=delete;
    InstanceScope& operator=(const InstanceScope&)=delete;
};
inline bool AboardMode()
{
    // Historical option/counter names say "aboard", but these packets belong
    // to the streamed town, not to the player's ship. Swimming uses the same
    // main-view geometry and lighting; keep all instance/resource guards below.
    return aboardRequested && TownGameplayRenderSession() && g_game.flow==GameFlow::Playing &&
        g_game.scene==SceneKind::WorldMap && !g_game.pauseMenuOpen &&
        (g_game.mode==PlayerMode::ShipSteering || g_game.mode==PlayerMode::DeckWalk ||
         g_game.mode==PlayerMode::Swimming);
}
inline bool AboardInstanceEligible(int island)
{
    return AboardMode() && island>=0 && static_cast<size_t>(island)<g_game.islands.size() &&
        IsRebuiltGoldenwake(g_game.islands[static_cast<size_t>(island)]) &&
        g_goldenwakeWorld.loaded && g_townWorldLighting.loaded && g_townWorldLighting.active &&
        g_townWorldLighting.worldSeed==g_game.worldSeed && g_townWorldLighting.islandIndex==island;
}
inline constexpr size_t kMaxDraws = 4096;
inline constexpr size_t kMaxTimedRuns = 64;

enum class Fallback : size_t
{
    Scope, Eligibility, Capacity, MutableResource, Constants, Pipeline, Allocation, Count
};
struct FrameRecord
{
    uint64_t packetReserveRuns = 0, packetReservedSlots = 0;
    std::array<uint64_t, 2> compactLodColorDraws{}, compactLodColorIndices{};
    uint64_t frame = 0, runs = 0, depthDraws = 0, depthTriangles = 0, colorDraws = 0;
    uint64_t snapshotUploads = 0, timedRuns = 0, untimedRuns = 0, stateBindsAvoided = 0;
    uint64_t reflectionDepthDraws=0,reflectionColorDraws=0;
    uint64_t cpuOnlyPackets=0;
    uint64_t sceneUploadsAvoided=0;
    uint64_t sceneValidationReuses=0,materialValidationReuses=0;
    uint64_t compactPackets=0;
    uint64_t aboardMainPackets=0,aboardReflectionPackets=0;
    uint64_t aboardMainColorOnlyPackets=0;
    // Traversal identity is independent of packet enablement, so the control
    // run can prove it viewed the same streamed town while sailing.
    int visibleTownIsland=-1;
    bool ambiguousTownIsland=false;
    uint64_t townMainTraversalObjects=0,townReflectionTraversalObjects=0;
    double cpuMs = 0, captureCpuMs = 0;
    std::array<uint64_t, static_cast<size_t>(Fallback::Count)> fallback{};
};
inline FrameRecord record;
inline void ObserveTownTraversal(const WorldIslandInstance& instance, bool reflection)
{
    const int island=instance.islandIndex;
    if(!instance.streamed || !instance.assetsBuilt || instance.objects.empty() ||
        island<0 || static_cast<size_t>(island)>=g_game.islands.size() ||
        !IsRebuiltGoldenwake(g_game.islands[static_cast<size_t>(island)]))return;
    if(record.visibleTownIsland>=0 && record.visibleTownIsland!=island)record.ambiguousTownIsland=true;
    record.visibleTownIsland=island;
    (reflection?record.townReflectionTraversalObjects:record.townMainTraversalObjects)+=instance.objects.size();
}
inline uint64_t frameSerial = 0;
inline void ResetDevice();
struct CpuScope
{
    double& total;
    TownPerfClock::time_point start = TownPerfClock::now();
    ~CpuScope() { total += std::chrono::duration<double, std::milli>(TownPerfClock::now() - start).count(); }
};
inline bool Reject(Fallback reason)
{
    ++record.fallback[static_cast<size_t>(reason)];
    return false;
}
inline bool Enabled()
{
    const bool reflection=g_authoredMaterial.reflectionPass;
    if (!(reflection?(reflectionRequested||reflectionPacketsRequested):requested) || (!g_townGameplayTestActive && !TownGameplayRenderSession()) || g_game.flow != GameFlow::Playing ||
        g_game.scene != SceneKind::WorldMap || (g_game.mode != PlayerMode::IslandWalk && !AboardInstanceEligible(instanceIsland)) ||
        !g_townEarlyDepthEnabled || !g_townMaterialRunEnabled || !g_townMaterialCacheEnabled ||
        !(reflection?g_townEarlyDepthReflectionScope:g_townEarlyDepthMainScope) || g_renderWaterClip.x != 0.0f ||
        g_townMaterialDiagnostic != 0 || !g_authoredMaterial.townOpaquePs ||
        g_townVisualLab.enabled || g_townWorldLightLab.enabled || g_goldenwakeWalkLab.enabled ||
        TownPerformanceFeatureScope() || TownLandGeometryOptimizationScope()) return false;
    // Sailing clears interaction ownership. Only the currently traversed,
    // streamed town instance may supply its renderer/lighting identity.
    if(AboardInstanceEligible(instanceIsland))return true;
    const int island = g_game.activeWorldIslandIndex;
    return island >= 0 && static_cast<size_t>(island) < g_game.islands.size() &&
        island == g_game.landedIslandIndex && IsRebuiltGoldenwake(g_game.islands[static_cast<size_t>(island)]) &&
        g_goldenwakeWorld.loaded && g_townWorldLighting.loaded && g_townWorldLighting.active &&
        g_townWorldLighting.worldSeed == g_game.worldSeed && g_townWorldLighting.islandIndex == island;
}
inline bool Eligible(const Object& object)
{
    return g_authoredMaterial.reflectionPass ? CanUseTownReflectionEarlyDepth(object,ObjectWorld(object)) : CanUseTownEarlyDepth(object);
}
inline void BeginFrame()
{
    record = {};
    record.frame = ++frameSerial;
    if (requested) ResetDevice();
}

struct TimestampPair
{
    ComPtr<ID3D11Query> begin, end, colorEnd;
};
struct GpuSlot
{
    std::array<TimestampPair, kMaxTimedRuns> pairs;
    size_t count = 0;
    size_t totalRuns = 0;
    uint64_t frame = 0;
};
inline std::array<GpuSlot, Renderer::kOceanGpuQueryCount> gpuSlots;
inline int activeGpuSlot = -1;
inline double gpuMs = -1;
inline double colorGpuMs = -1;
// Latest successful historical result, not necessarily this frame. Consumers
// must match gpuFrame and compare gpuRuns/gpuTotalRuns before interpreting it.
inline uint64_t gpuFrame = 0, gpuRuns = 0, gpuTotalRuns = 0, gpuInvalid = 0;
inline void BeginGpuFrame(int slot)
{
    activeGpuSlot = slot;
    if (slot < 0 || static_cast<size_t>(slot) >= gpuSlots.size()) { activeGpuSlot = -1; return; }
    auto& data = gpuSlots[static_cast<size_t>(slot)];
    data.count = 0;
    data.totalRuns = 0;
    data.frame = record.frame;
}
// Called when the parent's disjoint query is ready, including disjoint frames.
// GetData never flushes or waits; failed/incomplete intervals are not reported.
inline void ResolveGpuFrame(int slot, const D3D11_QUERY_DATA_TIMESTAMP_DISJOINT& disjoint)
{
    if (slot < 0 || static_cast<size_t>(slot) >= gpuSlots.size()) return;
    auto& data = gpuSlots[static_cast<size_t>(slot)];
    if (!data.count) return;
    bool valid = !disjoint.Disjoint && disjoint.Frequency != 0;
    double ticks = 0,colorTicks=0;
    for (size_t i = 0; i < data.count && valid; ++i)
    {
        UINT64 begin = 0, end = 0,colorEnd=0;
        valid = g_renderer.context->GetData(data.pairs[i].begin.Get(), &begin, sizeof(begin), D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK &&
            g_renderer.context->GetData(data.pairs[i].end.Get(), &end, sizeof(end), D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK && end >= begin &&
            g_renderer.context->GetData(data.pairs[i].colorEnd.Get(),&colorEnd,sizeof(colorEnd),D3D11_ASYNC_GETDATA_DONOTFLUSH)==S_OK && colorEnd>=end;
        if (valid) {ticks += static_cast<double>(end - begin);colorTicks+=static_cast<double>(colorEnd-end);}
    }
    if (valid && data.frame >= gpuFrame)
    {
        gpuMs = ticks * 1000.0 / static_cast<double>(disjoint.Frequency);
        colorGpuMs=colorTicks*1000.0/static_cast<double>(disjoint.Frequency);
        gpuFrame = data.frame;
        gpuRuns = data.count;
        gpuTotalRuns = data.totalRuns;
    }
    else if (!valid) ++gpuInvalid;
    data.count = 0;
}
inline TimestampPair* BeginGpuRun()
{
    if (!g_townPerfEnabled || activeGpuSlot < 0) { ++record.untimedRuns; return nullptr; }
    auto& data = gpuSlots[static_cast<size_t>(activeGpuSlot)];
    if (data.frame != record.frame) { ++record.untimedRuns; return nullptr; }
    ++data.totalRuns;
    if (data.count == kMaxTimedRuns) { ++record.untimedRuns; return nullptr; }
    auto& pair = data.pairs[data.count];
    D3D11_QUERY_DESC desc{};
    desc.Query = D3D11_QUERY_TIMESTAMP;
    if ((!pair.begin && FAILED(g_renderer.device->CreateQuery(&desc, &pair.begin))) ||
        (!pair.end && FAILED(g_renderer.device->CreateQuery(&desc, &pair.end))) ||
        (!pair.colorEnd && FAILED(g_renderer.device->CreateQuery(&desc,&pair.colorEnd))))
    { ++record.untimedRuns; return nullptr; }
    ++data.count;
    ++record.timedRuns;
    g_renderer.context->End(pair.begin.Get());
    return &pair;
}

template<class T, size_t N, class Getter>
inline void ReadArray(std::array<ComPtr<T>, N>& out, Getter getter)
{
    std::array<T*, N> raw{};
    getter(raw.data());
    for (size_t i = 0; i < N; ++i) out[i].Attach(raw[i]);
}
template<class T, size_t N>
inline std::array<T*, N> Raw(const std::array<ComPtr<T>, N>& input)
{
    std::array<T*, N> result{};
    for (size_t i = 0; i < N; ++i) result[i] = input[i].Get();
    return result;
}

// Only this set of bindings is changed by Execute. Capture happens AFTER all
// packets were prepared, so the original shared b0 payload is never overwritten
// during either replay. Restoring the bindings restores the matching cache too.
struct PipelineSnapshot
{
    std::array<ComPtr<ID3D11RenderTargetView>, 8> targets;
    ComPtr<ID3D11DepthStencilView> depth;
    ComPtr<ID3D11DepthStencilState> depthState;
    UINT stencilRef = 0;
    ComPtr<ID3D11VertexShader> vs;
    ComPtr<ID3D11PixelShader> ps;
    ComPtr<ID3D11InputLayout> layout;
    std::array<ComPtr<ID3D11Buffer>, 2> vertices;
    std::array<UINT, 2> strides{}, offsets{};
    ComPtr<ID3D11Buffer> indices;
    DXGI_FORMAT indexFormat = DXGI_FORMAT_UNKNOWN;
    UINT indexOffset = 0;
    std::array<ComPtr<ID3D11Buffer>, 5> vsConstants, psConstants;
    ComPtr<ID3D11Buffer> compactColor;
    std::array<ComPtr<ID3D11ShaderResourceView>, 13> resources;
    std::array<ComPtr<ID3D11SamplerState>, 4> samplers;
    TownAuthoredBindingState authored;

    bool Capture()
    {
        auto* c = g_renderer.context.Get();
        ComPtr<ID3D11Predicate> predicate; BOOL value = FALSE;
        c->GetPredication(&predicate, &value);
        if (predicate) return false;
        // FL 11.1 permits 64 OM UAV slots; FL 11.0 permits eight.
        std::array<ComPtr<ID3D11UnorderedAccessView>, 64> uavs;
        const UINT uavCount = g_renderer.device->GetFeatureLevel() >= D3D_FEATURE_LEVEL_11_1 ? 64u : 8u;
        ReadArray(uavs, [&](auto** out) { c->OMGetRenderTargetsAndUnorderedAccessViews(0, nullptr, nullptr, 0, uavCount, out); });
        for (const auto& uav : uavs) if (uav) return false;
        ReadArray(targets, [&](auto** out) { c->OMGetRenderTargets(8, out, &depth); });
        UINT expectedWidth=SceneRenderWidth(),expectedHeight=SceneRenderHeight();
        if(g_authoredMaterial.reflectionPass)
        {
            bool matched=false;
            for(size_t i=0;i<g_renderer.waterReflectionRtv.size();++i)
                if(targets[0].Get()==g_renderer.waterReflectionRtv[i].Get() && depth.Get()==g_renderer.waterReflectionDepthView[i].Get() && depth)
                {
                    D3D11_TEXTURE2D_DESC desc{};g_renderer.waterReflectionDepthTexture[i]->GetDesc(&desc);
                    expectedWidth=desc.Width;expectedHeight=desc.Height;matched=true;break;
                }
            if(!matched||targets[1])return false;
        }
        else if (targets[0].Get() != g_renderer.lowResRtv.Get() ||
            targets[1].Get() != g_renderer.stylizedNormalMaskRtv.Get() || depth.Get() != g_renderer.depthView.Get()) return false;
        for (size_t i = 2; i < targets.size(); ++i) if (targets[i]) return false;
        D3D11_DEPTH_STENCIL_VIEW_DESC viewDesc{}; depth->GetDesc(&viewDesc);
        if (viewDesc.Format != DXGI_FORMAT_D24_UNORM_S8_UINT || viewDesc.ViewDimension != D3D11_DSV_DIMENSION_TEXTURE2D || viewDesc.Flags != 0) return false;
        c->OMGetDepthStencilState(&depthState, &stencilRef);
        if (depthState.Get() != g_renderer.depthState.Get()) return false;
        D3D11_DEPTH_STENCIL_DESC ds{}; depthState->GetDesc(&ds);
        if (!ds.DepthEnable || ds.DepthWriteMask != D3D11_DEPTH_WRITE_MASK_ALL || ds.DepthFunc != D3D11_COMPARISON_LESS || ds.StencilEnable) return false;
        ComPtr<ID3D11BlendState> blend; FLOAT factors[4]{}; UINT mask = 0;
        c->OMGetBlendState(&blend, factors, &mask);
        if (mask != 0xffffffffu) return false;
        if (blend)
        {
            D3D11_BLEND_DESC desc{}; blend->GetDesc(&desc);
            if (desc.AlphaToCoverageEnable) return false;
            for (size_t i = 0; i < 2; ++i)
            {
                const auto& rt = desc.RenderTarget[desc.IndependentBlendEnable ? i : 0];
                if (rt.BlendEnable || rt.RenderTargetWriteMask != D3D11_COLOR_WRITE_ENABLE_ALL) return false;
            }
        }
        ComPtr<ID3D11RasterizerState> raster; c->RSGetState(&raster);
        if (raster.Get() != g_renderer.rasterState.Get()) return false;
        D3D11_RASTERIZER_DESC rs{}; raster->GetDesc(&rs);
        if (rs.FillMode != D3D11_FILL_SOLID || rs.CullMode != D3D11_CULL_NONE || !rs.DepthClipEnable ||
            rs.DepthBias || rs.SlopeScaledDepthBias != 0 || rs.DepthBiasClamp != 0 || rs.ScissorEnable || rs.MultisampleEnable) return false;
        UINT viewportCount = 1; D3D11_VIEWPORT viewport{};
        c->RSGetViewports(&viewportCount, &viewport);
        if (viewportCount != 1 || viewport.TopLeftX != 0 || viewport.TopLeftY != 0 ||
            viewport.Width != expectedWidth || viewport.Height != expectedHeight || viewport.MinDepth != 0 || viewport.MaxDepth != 1) return false;
        D3D11_PRIMITIVE_TOPOLOGY topology{}; c->IAGetPrimitiveTopology(&topology);
        if (topology != D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST) return false;
        ComPtr<ID3D11GeometryShader> gs; c->GSGetShader(&gs, nullptr, nullptr);
        ComPtr<ID3D11HullShader> hs; c->HSGetShader(&hs, nullptr, nullptr);
        ComPtr<ID3D11DomainShader> dsShader; c->DSGetShader(&dsShader, nullptr, nullptr);
        if (gs || hs || dsShader) return false;
        std::array<ComPtr<ID3D11Buffer>, 4> streamOutput;
        ReadArray(streamOutput, [&](auto** out) { c->SOGetTargets(4, out); });
        for (const auto& buffer : streamOutput) if (buffer) return false;
        UINT classes = 0; c->VSGetShader(&vs, nullptr, &classes);
        if (classes) return false;
        c->PSGetShader(&ps, nullptr, &classes);
        // CPU-only preparation leaves the preceding object's shaders/layout
        // bound. Replay owns and restores these bindings, so their identities
        // need not match an authored draw; class instances still are excluded.
        if (classes || (!captureOnlyRequested && (vs.Get() != g_authoredMaterial.vs.Get() ||
            (ps.Get() != g_authoredMaterial.townOpaquePs.Get() &&
             (!g_authoredMaterial.townSharedSurfacePs || ps.Get() != g_authoredMaterial.townSharedSurfacePs.Get()))))) return false;
        c->IAGetInputLayout(&layout);
        if (!captureOnlyRequested && layout.Get() != g_authoredMaterial.layout.Get()) return false;
        ReadArray(vertices, [&](auto** out) { c->IAGetVertexBuffers(0, 2, out, strides.data(), offsets.data()); });
        c->IAGetIndexBuffer(&indices, &indexFormat, &indexOffset);
        ReadArray(vsConstants, [&](auto** out) { c->VSGetConstantBuffers(0, 5, out); });
        c->VSGetConstantBuffers(13,1,&compactColor);
        ReadArray(psConstants, [&](auto** out) { c->PSGetConstantBuffers(0, 5, out); });
        ReadArray(resources, [&](auto** out) { c->PSGetShaderResources(0, 13, out); });
        ReadArray(samplers, [&](auto** out) { c->PSGetSamplers(0, 4, out); });
        authored = g_townAuthoredBinding;
        return true;
    }
    void Restore()
    {
        auto* c = g_renderer.context.Get();
        auto rt = Raw(targets); c->OMSetRenderTargets(8, rt.data(), depth.Get());
        c->OMSetDepthStencilState(depthState.Get(), stencilRef);
        c->VSSetShader(vs.Get(), nullptr, 0); c->PSSetShader(ps.Get(), nullptr, 0);
        c->IASetInputLayout(layout.Get());
        auto vb = Raw(vertices); c->IASetVertexBuffers(0, 2, vb.data(), strides.data(), offsets.data());
        c->IASetIndexBuffer(indices.Get(), indexFormat, indexOffset);
        auto vcb = Raw(vsConstants); c->VSSetConstantBuffers(0, 5, vcb.data());
        auto* color=compactColor.Get();c->VSSetConstantBuffers(13,1,&color);
        auto pcb = Raw(psConstants); c->PSSetConstantBuffers(0, 5, pcb.data());
        auto srv = Raw(resources); c->PSSetShaderResources(0, 13, srv.data());
        auto ss = Raw(samplers); c->PSSetSamplers(0, 4, ss.data());
        g_townAuthoredBinding = authored;
    }
};

inline ComPtr<ID3D11Device> ownerDevice;
inline ComPtr<ID3D11DepthStencilState> writeDepth, consumeDepth;
inline std::vector<ComPtr<ID3D11Buffer>> sceneBuffers;
inline void ResetDevice()
{
    if (ownerDevice.Get() != g_renderer.device.Get())
    {
        ownerDevice = g_renderer.device;
        writeDepth.Reset(); consumeDepth.Reset(); sceneBuffers.clear();
        gpuSlots = {}; activeGpuSlot = -1; gpuMs = colorGpuMs = -1; gpuFrame = gpuRuns = gpuTotalRuns = 0;
    }
}
inline bool EnsureResources(size_t count)
{
    ResetDevice();
    D3D11_DEPTH_STENCIL_DESC desc{};
    desc.DepthEnable = TRUE; desc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL; desc.DepthFunc = D3D11_COMPARISON_LESS;
    desc.StencilEnable = TRUE; desc.StencilReadMask = 1; desc.StencilWriteMask = 1;
    desc.FrontFace = {D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_KEEP, D3D11_STENCIL_OP_REPLACE, D3D11_COMPARISON_ALWAYS};
    desc.BackFace = desc.FrontFace;
    if (!writeDepth && FAILED(g_renderer.device->CreateDepthStencilState(&desc, &writeDepth))) return false;
    desc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO; desc.DepthFunc = D3D11_COMPARISON_EQUAL;
    desc.FrontFace.StencilPassOp = D3D11_STENCIL_OP_ZERO; desc.FrontFace.StencilFunc = D3D11_COMPARISON_EQUAL;
    desc.BackFace = desc.FrontFace;
    if (!consumeDepth && FAILED(g_renderer.device->CreateDepthStencilState(&desc, &consumeDepth))) return false;
    while (sceneBuffers.size() < count)
    {
        D3D11_BUFFER_DESC cb{}; cb.ByteWidth = sizeof(ConstantBuffer); cb.Usage = D3D11_USAGE_DEFAULT;
        cb.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        ComPtr<ID3D11Buffer> buffer;
        if (FAILED(g_renderer.device->CreateBuffer(&cb, nullptr, &buffer))) return false;
        sceneBuffers.push_back(std::move(buffer));
    }
    return true;
}
inline bool ImmutableBuffer(ID3D11Buffer* buffer, UINT bind, UINT minimumBytes)
{
    if (!buffer) return false;
    D3D11_BUFFER_DESC desc{}; buffer->GetDesc(&desc);
    return desc.Usage == D3D11_USAGE_IMMUTABLE && (desc.BindFlags & bind) == bind && desc.ByteWidth >= minimumBytes;
}
inline DXGI_FORMAT Dx11IndexFormat(PirateRender::AuthoredIndexFormat format)
{
    return format == PirateRender::AuthoredIndexFormat::UInt16 ? DXGI_FORMAT_R16_UINT : DXGI_FORMAT_R32_UINT;
}
struct Packet
{
    PirateRender::AuthoredOpaqueDrawPacket draw;
    ComPtr<ID3D11Buffer> baselineMaterial;
    std::shared_ptr<const AuthoredMeshSurface> probeSource;
    ComPtr<ID3D11Buffer> vertex, basis, index, material;
    ComPtr<ID3D11Buffer> compactColor;
    ComPtr<ID3D11PixelShader> pixelShader;
    std::array<ComPtr<ID3D11ShaderResourceView>, 3> textures;
    bool modelLod = false;
    size_t sceneSlot = 0;
};
// Startup/audit-before-scene selection only: never change while a Run exists.
inline bool packetStorageReuseRequested=TownEnvironmentFlag(L"PIRATEDX_TOWN_PACKET_STORAGE_REUSE",false);
inline PirateRender::BoundedEmptyVectorStorage<Packet,kMaxDraws> packetStorage;
class Run
{
public:
    Run(const Run&)=delete;
    Run& operator=(const Run&)=delete;
    ~Run(){
        if(packetStorageReuseRequested&&packetReserveRequested)packetStorage.Return(packets_);
    }
    explicit Run(size_t expectedPackets = 0)
    {
        if(packetStorageReuseRequested&&packetReserveRequested)packetStorage.Take(packets_);
        if (packetReserveRequested && expectedPackets)
        {
            // The visible run is already known. Reserve its bounded size once
            // without copying packets again as the vector grows during Append.
            packets_.reserve(std::min(expectedPackets, kMaxDraws));
            ++record.packetReserveRuns;
            record.packetReservedSlots += packets_.capacity();
        }
    }
    bool Append(const Object& object, const XMMATRIX& view, const XMMATRIX& projection)
    {
        if (failed_) return false;
        const auto fail = [&](Fallback reason) { failed_ = true; return Reject(reason); };
        if (!Enabled()) return fail(Fallback::Scope);
        if (!Eligible(object)) return fail(Fallback::Eligibility);
        if (packets_.size() == kMaxDraws) return fail(Fallback::Capacity);
        const auto& mesh = object.mesh;
        const auto& source = *mesh.authoredSurface;
        const UINT indexSize = mesh.indexFormat == DXGI_FORMAT_R16_UINT ? 2u : 4u;
        if ((mesh.indexFormat != DXGI_FORMAT_R16_UINT && mesh.indexFormat != DXGI_FORMAT_R32_UINT) ||
            !mesh.indexCount || mesh.indexCount % 3 || mesh.indexCount > UINT_MAX / indexSize ||
            mesh.vertexCount > UINT_MAX / sizeof(AuthoredNormalTangent) || mesh.vertexCount > UINT_MAX / sizeof(Vertex) ||
            !ImmutableBuffer(mesh.vertexBuffer.Get(), D3D11_BIND_VERTEX_BUFFER, mesh.vertexCount * sizeof(Vertex)) ||
            !ImmutableBuffer(source.normalTangentBuffer.Get(), D3D11_BIND_VERTEX_BUFFER, mesh.vertexCount * sizeof(AuthoredNormalTangent)) ||
            !ImmutableBuffer(mesh.indexBuffer.Get(), D3D11_BIND_INDEX_BUFFER, mesh.indexCount * indexSize)) return fail(Fallback::MutableResource);
        struct CaptureState
        {
            TownAuthoredBindingState previous=g_townAuthoredBinding;
            bool previousCapture=g_townAuthoredCaptureOnly;
            CaptureState(){g_townAuthoredCaptureOnly=true;}
            ~CaptureState(){g_townAuthoredBinding=previous;g_townAuthoredCaptureOnly=previousCapture;}
        };
        std::optional<CaptureState> capture;
        Packet packet;
        XMMATRIX preparedWorld;
        if(captureOnlyRequested)
        {
            capture.emplace();
            preparedWorld=PrepareMeshObjectDraw(object,view,projection,false,nullptr,&g_townAuthoredBinding.sceneConstants);
            g_townAuthoredBinding.sceneConstantsValid=true;
        }
        else preparedWorld=PrepareMeshObjectDraw(object, view, projection);
        CaptureAuthoredMaterialConstants(source,preparedWorld,packet.draw.materialConstants);
        BindAuthoredMaterial(source,preparedWorld,true,false,false,false,nullptr,&packet.draw.materialConstants);
        const auto& state = g_townAuthoredBinding;
        if (!state.scoped || !state.sceneConstantsValid || !state.bound ||
            (state.pixelShader != g_authoredMaterial.townOpaquePs.Get() &&
             (!g_authoredMaterial.townSharedSurfacePs || state.pixelShader != g_authoredMaterial.townSharedSurfacePs.Get())))
            return fail(Fallback::Constants);
        // A published packet has already passed these checks. Its ComPtr pins
        // the buffer, so a matching pointer cannot be a recycled resource.
        // Buffer descriptors cannot change; all other draw checks still run.
        const Packet* previous = packets_.empty() ? nullptr : &packets_.back();
        if (previous && (previous->baselineMaterial ? previous->baselineMaterial.Get() : previous->material.Get()) == state.constants)
            ++record.materialValidationReuses;
        else if (!ImmutableBuffer(state.constants, D3D11_BIND_CONSTANT_BUFFER, sizeof(AuthoredMaterialConstants)))
            return fail(Fallback::MutableResource);
        // Compare the complete current payload, including time, camera and
        // lighting. This skips only a duplicate finite scan, never preparation
        // or an upload. A different payload retains the original validation.
        if (previous && std::memcmp(&previous->draw.meshConstants, &state.sceneConstants, sizeof(ConstantBuffer)) == 0)
            ++record.sceneValidationReuses;
        else
        {
            std::array<float, sizeof(ConstantBuffer) / sizeof(float)> values{};
            std::memcpy(values.data(), &state.sceneConstants, sizeof(ConstantBuffer));
            for (float value : values) if (!std::isfinite(value)) return fail(Fallback::Constants);
        }
        packet.draw.meshConstants = state.sceneConstants;
        packet.vertex = mesh.vertexBuffer; packet.basis = source.normalTangentBuffer;
        packet.index = mesh.indexBuffer; packet.material = state.constants;
        packet.draw.textures = source.worldTextures;
        for (std::uint32_t kind = 0; kind < 3; ++kind)
            packet.textures[kind] = ResolveAuthoredTextureDX11(source, kind);
        packet.draw.indexFormat = mesh.indexFormat == DXGI_FORMAT_R16_UINT ?
            PirateRender::AuthoredIndexFormat::UInt16 : PirateRender::AuthoredIndexFormat::UInt32;
        packet.draw.indexCount = mesh.indexCount;
        packet.draw.geometryOrdinal = static_cast<std::uint32_t>(packets_.size());
        packet.modelLod = mesh.townLodIndexBuffer && mesh.indexBuffer.Get() == mesh.townLodIndexBuffer.Get();
        packet.pixelShader = state.pixelShader;
        packet.draw.pixelVariant = state.pixelShader == g_authoredMaterial.townSharedSurfacePs.Get() ?
            PirateRender::AuthoredPixelVariant::SharedSurface : PirateRender::AuthoredPixelVariant::Opaque;
        packet.draw.vertexVariant = staticVertexRequested && g_authoredMaterial.townStaticVs ?
            PirateRender::AuthoredVertexVariant::Static : PirateRender::AuthoredVertexVariant::Standard;
        const auto& compact=source.townCompact;
        // LOD changes only the verified index stream. Vertex/color/basis
        // identity and immutable-buffer checks remain mandatory below/above.
        const bool verifiedCompactLod = compactLodRequested && compact &&
            compact->originalIndices && mesh.townLodIndexBuffer &&
            mesh.townLodSourceIndexBuffer.Get() == compact->originalIndices.Get() &&
            mesh.indexBuffer.Get() == mesh.townLodIndexBuffer.Get() &&
            mesh.indexCount == mesh.townLodIndexCount && mesh.indexCount <= compact->indexCount;
        if(TownCompactVertex::requested && TownCompactVertex::packetRequested &&
            staticVertexRequested && TownCompactVertex::ObjectEligible(object) &&
            compact && compact->vertices && compact->color && compact->basisUploadSourceVerified &&
            compact->device==g_renderer.device.Get() && compact->vertexCount==mesh.vertexCount &&
            (compact->indexCount==mesh.indexCount || verifiedCompactLod) && compact->indexFormat==mesh.indexFormat &&
            compact->originalVertices.Get()==mesh.vertexBuffer.Get() &&
            compact->originalBasis.Get()==source.normalTangentBuffer.Get() &&
            (compact->originalIndices.Get()==mesh.indexBuffer.Get() || verifiedCompactLod) &&
            g_authoredMaterial.townCompactVs && g_authoredMaterial.townCompactLayout)
        {
            packet.vertex=compact->vertices;packet.compactColor=compact->color;
            packet.draw.vertexVariant=PirateRender::AuthoredVertexVariant::Compact;
            ++record.compactPackets;
        }
        if(TownPixelCostProbe::requested)
        {
            packet.draw.diagnosticMaterialOverrideRequested=true;
            packet.probeSource=mesh.authoredSurface;packet.baselineMaterial=packet.material;
            auto* finalVs=packet.compactColor?g_authoredMaterial.townCompactVs.Get():
                (staticVertexRequested && g_authoredMaterial.townStaticVs?g_authoredMaterial.townStaticVs.Get():g_authoredMaterial.vs.Get());
            packet.material=TownPixelCostProbe::Override(packet.material.Get(),source,packet.pixelShader.Get(),finalVs,false);
        }
        packets_.push_back(std::move(packet));
        if(captureOnlyRequested)++record.cpuOnlyPackets;
        return true;
    }
    // Diagnostic only: validate CPU-hidden geometry against the completed
    // current main depth. Null PS plus LESS_EQUAL is a superset of its opaque
    // pixel coverage; no color, depth or stencil is written.
    bool ProbeHidden(ID3D11Query* query)
    {
        if(failed_||packets_.empty()||!query||!Enabled()||!g_renderer.fogDepthState)return false;
        D3D11_DEPTH_STENCIL_DESC ds{};g_renderer.fogDepthState->GetDesc(&ds);
        if(!ds.DepthEnable||ds.DepthWriteMask!=D3D11_DEPTH_WRITE_MASK_ZERO||
            ds.DepthFunc!=D3D11_COMPARISON_LESS_EQUAL||ds.StencilEnable)return false;
        PipelineSnapshot saved;if(!saved.Capture()||!PrepareSceneBuffers())return false;
        auto* c=g_renderer.context.Get();
        geometryPipelineKnown_=false;compactColorKnown_=false;lastVertex_=lastBasis_=lastIndex_=lastVertexMaterial_=nullptr;
        lastVertexScene_=nullptr;
        lastIndexFormat_=DXGI_FORMAT_UNKNOWN;
        c->OMSetRenderTargets(0,nullptr,saved.depth.Get());
        c->OMSetDepthStencilState(g_renderer.fogDepthState.Get(),0);c->PSSetShader(nullptr,nullptr,0);
        c->Begin(query);
        for(size_t i=0;i<packets_.size();++i){BindGeometry(i);c->DrawIndexed(packets_[i].draw.indexCount,0,0);}
        c->End(query);saved.Restore();return true;
    }
    bool Execute()
    {
        if (failed_ || packets_.empty()) return false;
        CpuScope replayTime{record.cpuMs};
        if (!Enabled()) return Reject(Fallback::Scope);
        const auto probePass = g_authoredMaterial.reflectionPass ?
            TownCpuCycleProbe::Pass::Reflection : TownCpuCycleProbe::Pass::Main;
        auto executePrepareProbe = TownCpuCycleProbe::Measure(
            probePass, TownCpuCycleProbe::Region::ExecutePrepare);
        // The CPU ordinal is the sole link to this run's backend geometry pins.
        // Reject before any depth/stencil writes if a packet loses that link.
        for(size_t i=0;i<packets_.size();++i)
        {
            const auto& packet=packets_[i];
            const auto* selectedPs=packet.draw.pixelVariant==PirateRender::AuthoredPixelVariant::SharedSurface ?
                g_authoredMaterial.townSharedSurfacePs.Get() : g_authoredMaterial.townOpaquePs.Get();
            if(packet.draw.geometryOrdinal!=i || packet.pixelShader.Get()!=selectedPs ||
                (packet.draw.vertexVariant==PirateRender::AuthoredVertexVariant::Compact)!=static_cast<bool>(packet.compactColor))
                return Reject(Fallback::Pipeline);
        }
        PipelineSnapshot saved;
        if (!saved.Capture()) return Reject(Fallback::Pipeline);
        if (!PrepareSceneBuffers()) return Reject(Fallback::Allocation);
        executePrepareProbe.Finish();
        // An explicit prepass experiment takes precedence over the Release
        // packet-only preset. Otherwise the requested prepass never executes.
        const bool reflection=g_authoredMaterial.reflectionPass;
        const bool mainColorOnly=aboardColorOnlyRequested && !reflection && AboardInstanceEligible(instanceIsland);
        const bool depthReplay=!mainColorOnly && (!reflection || reflectionRequested || !reflectionPacketsRequested);
        geometryPipelineKnown_ = false;
        compactColorKnown_=false;
        lastVertex_ = lastBasis_ = lastIndex_ = lastVertexMaterial_ = nullptr;
        lastVertexScene_=nullptr;
        lastIndexFormat_ = DXGI_FORMAT_UNKNOWN;
        auto* c = g_renderer.context.Get();
        std::vector<size_t> groupStarts,groupDraws;
        int colorCullSlot=-1;
        if(TownDepthColorCull::Enabled(g_authoredMaterial.reflectionPass) && sceneReuseRequested && depthReplay)
        {
            for(size_t i=0;i<packets_.size();++i)
                if(i==0||packets_[i].sceneSlot!=packets_[i-1].sceneSlot ||
                    (TownDepthColorCull::maxGroupDraws && i-groupStarts.back()>=TownDepthColorCull::maxGroupDraws))groupStarts.push_back(i);
            for(size_t group=0;group<groupStarts.size();++group)
                groupDraws.push_back((group+1<groupStarts.size()?groupStarts[group+1]:packets_.size())-groupStarts[group]);
            colorCullSlot=TownDepthColorCull::Acquire(groupDraws,g_authoredMaterial.reflectionPass);
        }
        TimestampPair* timing = BeginGpuRun();
        if(depthReplay)
        {
        c->OMSetRenderTargets(0, nullptr, saved.depth.Get());
        // Stencil is reserved scratch storage only in this validated path.
        // Never clear depth: earlier objects must retain equal-depth ownership.
        c->ClearDepthStencilView(saved.depth.Get(), D3D11_CLEAR_STENCIL, 1.0f, 0);
        c->OMSetDepthStencilState(writeDepth.Get(), 1);
        c->PSSetShader(nullptr, nullptr, 0);
        size_t depthGroup=0;
        auto depthLoopProbe = TownCpuCycleProbe::Measure(
            probePass, TownCpuCycleProbe::Region::DepthLoop);
        for (size_t i = 0; i < packets_.size(); ++i)
        {
            if(colorCullSlot>=0 && i==groupStarts[depthGroup])
                c->Begin(TownDepthColorCull::slots[colorCullSlot].predicates[depthGroup].Get());
            BindGeometry(i);
            c->DrawIndexed(packets_[i].draw.indexCount, 0, 0);
            TownSubmissionObservation::Add(TownSubmissionObservation::Counter::DepthDraws);
            TownSubmissionObservation::Add(TownSubmissionObservation::Counter::DepthIndices,packets_[i].draw.indexCount);
            ++record.depthDraws; record.depthTriangles += packets_[i].draw.indexCount / 3;
            if(g_authoredMaterial.reflectionPass)++record.reflectionDepthDraws;
            if(colorCullSlot>=0 && i+1==groupStarts[depthGroup]+groupDraws[depthGroup])
            {c->End(TownDepthColorCull::slots[colorCullSlot].predicates[depthGroup].Get());++depthGroup;}
        }
        }
        if (timing) c->End(timing->end.Get());
        auto rt = Raw(saved.targets); c->OMSetRenderTargets(8, rt.data(), saved.depth.Get());
        c->OMSetDepthStencilState(depthReplay?consumeDepth.Get():saved.depthState.Get(),depthReplay?1:saved.stencilRef);
        c->PSSetShader(g_authoredMaterial.townOpaquePs.Get(), nullptr, 0);
        ID3D11ShaderResourceView* scene[] = {g_renderer.shadowDepthSrv.Get(), nullptr, g_renderer.weatherFieldSrv.Get()};
        c->PSSetShaderResources(0, 3, scene);
        ID3D11SamplerState* samplers[] = {g_renderer.shadowSampler.Get(), g_renderer.linearSampler.Get(),
            g_renderer.weatherFieldSampler.Get(), g_authoredMaterial.sampler.Get()};
        c->PSSetSamplers(0, 4, samplers);
        // This run owns every intervening bind. Keep caches local to Execute:
        // no pointer identity is trusted across another run or Restore().
        ID3D11PixelShader* lastPixelShader = g_authoredMaterial.townOpaquePs.Get();
        ID3D11Buffer* lastPixelMaterial = nullptr;
        ID3D11Buffer* lastPixelScene = nullptr;
        std::array<ID3D11ShaderResourceView*, 3> lastTextures{};
        bool texturesKnown = false;
        size_t colorGroup=0;
        const auto replayColor=[&] {
        for (size_t i = 0; i < packets_.size(); ++i)
        {
            // Only state bindings and DrawIndexed occur inside this group.
            // All uploads, clears, Begin/End and the final restore stay outside.
            if(colorCullSlot>=0 && colorGroup<groupStarts.size() && i==groupStarts[colorGroup])
            {c->SetPredication(TownDepthColorCull::slots[colorCullSlot].predicates[colorGroup].Get(),FALSE);++colorGroup;}
            BindGeometry(i);
            auto* sceneCb = sceneBuffers[packets_[i].sceneSlot].Get();
            if(!sceneReuseRequested||lastPixelScene!=sceneCb)c->PSSetConstantBuffers(0,1,&sceneCb);
            else ++record.stateBindsAvoided;
            lastPixelScene=sceneCb;
            auto* pixelShader = packets_[i].draw.pixelVariant==PirateRender::AuthoredPixelVariant::SharedSurface ?
                g_authoredMaterial.townSharedSurfacePs.Get() : g_authoredMaterial.townOpaquePs.Get();
            if (!stateReuseRequested || lastPixelShader != pixelShader)
                c->PSSetShader(pixelShader, nullptr, 0);
            else ++record.stateBindsAvoided;
            lastPixelShader = pixelShader;
            auto* material = packets_[i].material.Get();
            if (!stateReuseRequested || lastPixelMaterial != material)
                c->PSSetConstantBuffers(4, 1, &material);
            else ++record.stateBindsAvoided;
            lastPixelMaterial = material;
            auto textures = Raw(packets_[i].textures);
            if (!stateReuseRequested || !texturesKnown || lastTextures != textures)
                c->PSSetShaderResources(10, 3, textures.data());
            else ++record.stateBindsAvoided;
            lastTextures = textures; texturesKnown = true;
            c->DrawIndexed(packets_[i].draw.indexCount, 0, 0);
            TownSubmissionObservation::Draw(packets_[i].draw.indexCount);
            TownSubmissionObservation::Add(TownSubmissionObservation::Counter::PacketColors);
            if(TownPixelCostProbe::requested && packets_[i].probeSource)
            {
                const auto& p=packets_[i];
                auto* finalVs=p.compactColor?g_authoredMaterial.townCompactVs.Get():
                    (staticVertexRequested && g_authoredMaterial.townStaticVs?g_authoredMaterial.townStaticVs.Get():g_authoredMaterial.vs.Get());
                TownPixelCostProbe::Draw(*p.probeSource,p.draw.indexCount,true,p.draw.meshConstants,p.material.Get(),p.pixelShader.Get(),finalVs,
                    {p.vertex.Get(),p.basis.Get(),p.index.Get(),p.compactColor.Get()},Dx11IndexFormat(p.draw.indexFormat));
            }
            TownPerformanceDraw(g_authoredMaterial.reflectionPass?1u:0u, packets_[i].draw.indexCount);
            if (packets_[i].modelLod)
            {
                ++TownModelLod::submitted[g_authoredMaterial.reflectionPass?1:0];
                TownModelLod::submittedIndices[g_authoredMaterial.reflectionPass?1:0] += packets_[i].draw.indexCount;
                if (packets_[i].compactColor)
                {
                    const size_t lodPass = g_authoredMaterial.reflectionPass ? 1u : 0u;
                    ++record.compactLodColorDraws[lodPass];
                    record.compactLodColorIndices[lodPass] += packets_[i].draw.indexCount;
                }
            }
            if (packets_[i].draw.pixelVariant==PirateRender::AuthoredPixelVariant::SharedSurface) ++g_townSharedSurfaceDraws;
            if (g_townPerfEnabled) ++g_townPerf.earlyDepthDraws[g_authoredMaterial.reflectionPass?1:0];
            if(g_authoredMaterial.reflectionPass)++record.reflectionColorDraws;
            ++record.colorDraws;
        }
        };
        {
            auto colorLoopProbe = TownCpuCycleProbe::Measure(
                probePass, TownCpuCycleProbe::Region::ColorLoop);
            if(depthReplay || !reflection)replayColor();
            else DrawReflectionPacketRun(replayColor,packets_.size());
        }
        if(colorCullSlot>=0){c->SetPredication(nullptr,FALSE);TownDepthColorCull::Seal(colorCullSlot);}
        if(timing)c->End(timing->colorEnd.Get());
        if(depthReplay)c->ClearDepthStencilView(saved.depth.Get(), D3D11_CLEAR_STENCIL, 1.0f, 0);
        saved.Restore();
        ++record.runs;
        if(mainColorOnly)record.aboardMainColorOnlyPackets+=packets_.size();
        if(AboardInstanceEligible(instanceIsland))
            (g_authoredMaterial.reflectionPass?record.aboardReflectionPackets:record.aboardMainPackets)+=packets_.size();
        return true;
    }
private:
    // Share only byte-identical b0 payloads inside this uninterrupted run.
    // Hash collisions are checked with memcmp; draw order and shader inputs
    // remain unchanged. No world/time/lighting state is reused across frames.
    bool PrepareSceneBuffers()
    {
        std::vector<size_t> representatives;
        std::unordered_multimap<uint64_t,size_t> slots;
        representatives.reserve(packets_.size());
        size_t previous=SIZE_MAX;
        for(size_t i=0;i<packets_.size();++i)
        {
            const auto& cb=packets_[i].draw.meshConstants;
            size_t slot=SIZE_MAX;
            if(sceneReuseRequested)
            {
                if(previous!=SIZE_MAX&&std::memcmp(&cb,&packets_[representatives[previous]].draw.meshConstants,sizeof(cb))==0)slot=previous;
                else
                {
                    uint64_t hash=14695981039346656037ull;
                    const auto* bytes=reinterpret_cast<const unsigned char*>(&cb);
                    static_assert(sizeof(cb)%sizeof(uint64_t)==0);
                    for(size_t offset=0;offset<sizeof(cb);offset+=sizeof(uint64_t))
                    {uint64_t word;std::memcpy(&word,bytes+offset,sizeof(word));hash=(hash^word)*1099511628211ull;}
                    const auto range=slots.equal_range(hash);
                    for(auto it=range.first;it!=range.second;++it)
                        if(std::memcmp(&cb,&packets_[representatives[it->second]].draw.meshConstants,sizeof(cb))==0){slot=it->second;break;}
                    if(slot==SIZE_MAX){slot=representatives.size();representatives.push_back(i);slots.emplace(hash,slot);}
                }
            }
            else {slot=representatives.size();representatives.push_back(i);}
            packets_[i].sceneSlot=slot;previous=slot;
        }
        if(!EnsureResources(representatives.size()))return false;
        for(size_t slot=0;slot<representatives.size();++slot)
            g_renderer.context->UpdateSubresource(sceneBuffers[slot].Get(),0,nullptr,&packets_[representatives[slot]].draw.meshConstants,0,0);
        record.snapshotUploads+=representatives.size();
        record.sceneUploadsAvoided+=packets_.size()-representatives.size();
        return true;
    }
    void BindGeometry(size_t i)
    {
        auto* c = g_renderer.context.Get();
        const auto& packet = packets_[i];
        ID3D11Buffer* vertices[] = {packet.vertex.Get(), packet.basis.Get()};
        const bool compact=packet.draw.vertexVariant==PirateRender::AuthoredVertexVariant::Compact;
        const UINT strides[] = {compact?TownCompactVertex::kNewVertexStride:static_cast<UINT>(sizeof(Vertex)), sizeof(AuthoredNormalTangent)}, offsets[] = {0, 0};
        if (!stateReuseRequested || lastVertex_ != vertices[0] || lastBasis_ != vertices[1])
            c->IASetVertexBuffers(0, 2, vertices, strides, offsets);
        else ++record.stateBindsAvoided;
        lastVertex_ = vertices[0]; lastBasis_ = vertices[1];
        const DXGI_FORMAT indexFormat=Dx11IndexFormat(packet.draw.indexFormat);
        if (!stateReuseRequested || lastIndex_ != packet.index.Get() || lastIndexFormat_ != indexFormat)
            c->IASetIndexBuffer(packet.index.Get(), indexFormat, 0);
        else ++record.stateBindsAvoided;
        lastIndex_ = packet.index.Get(); lastIndexFormat_ = indexFormat;
        // Both replays use exactly the same VS. Packet eligibility already
        // proves zero sail flags and no foliage/world-override animation.
        if (!stateReuseRequested || !geometryPipelineKnown_ || lastCompact_!=compact)
        {
            c->IASetInputLayout(compact?g_authoredMaterial.townCompactLayout.Get():g_authoredMaterial.layout.Get());
            c->VSSetShader(compact?g_authoredMaterial.townCompactVs.Get():
                (packet.draw.vertexVariant==PirateRender::AuthoredVertexVariant::Static ?
                g_authoredMaterial.townStaticVs.Get() : g_authoredMaterial.vs.Get()), nullptr, 0);
        }
        else record.stateBindsAvoided += 2;
        geometryPipelineKnown_ = true;
        auto* color=packet.compactColor.Get();
        if(!stateReuseRequested || !compactColorKnown_ || lastCompactColor_!=color)
            c->VSSetConstantBuffers(13,1,&color);
        lastCompact_=compact;lastCompactColor_=color;compactColorKnown_=true;
        auto* scene = sceneBuffers[packet.sceneSlot].Get();
        if(!sceneReuseRequested||lastVertexScene_!=scene)c->VSSetConstantBuffers(0,1,&scene);
        else ++record.stateBindsAvoided;
        lastVertexScene_=scene;
        auto* material = packet.material.Get();
        if (!stateReuseRequested || lastVertexMaterial_ != material)
            c->VSSetConstantBuffers(4, 1, &material);
        else ++record.stateBindsAvoided;
        lastVertexMaterial_ = material;
    }
    bool failed_ = false;
    bool geometryPipelineKnown_ = false;
    bool lastCompact_=false,compactColorKnown_=false;
    ID3D11Buffer* lastCompactColor_=nullptr;
    ID3D11Buffer *lastVertex_ = nullptr, *lastBasis_ = nullptr, *lastIndex_ = nullptr, *lastVertexMaterial_ = nullptr;
    ID3D11Buffer* lastVertexScene_=nullptr;
    DXGI_FORMAT lastIndexFormat_ = DXGI_FORMAT_UNKNOWN;
    std::vector<Packet> packets_;
};

inline void WriteCsvHeader(std::ostream& out)
{
    out << ",town_prepass_compact_lod_requested,town_compact_lod_main_color_draws,town_compact_lod_reflection_color_draws,town_compact_lod_main_color_indices,town_compact_lod_reflection_color_indices";
    out << ",town_prepass_packet_reserve_requested,town_prepass_packet_reserve_runs,town_prepass_packet_reserved_slots";
    out << ",town_depth_prepass_requested,town_depth_prepass_effective_latest,town_depth_prepass_frame_latest,town_depth_prepass_runs_latest,town_depth_prepass_draws_latest,town_depth_prepass_triangles_latest,town_depth_prepass_color_draws_latest,town_depth_prepass_snapshot_uploads_latest,town_depth_prepass_capture_cpu_latest_ms,town_depth_prepass_replay_cpu_latest_ms,town_depth_prepass_timed_runs_latest,town_depth_prepass_untimed_runs_latest,town_depth_prepass_gpu_latest_ms,town_depth_prepass_gpu_frame,town_depth_prepass_gpu_runs,town_depth_prepass_gpu_invalid_total,town_depth_prepass_cb_pool_size";
    out << ",town_depth_prepass_gpu_total_runs,town_depth_prepass_fallback_scope_latest,town_depth_prepass_fallback_eligibility_latest,town_depth_prepass_fallback_capacity_latest,town_depth_prepass_fallback_resource_latest,town_depth_prepass_fallback_constants_latest,town_depth_prepass_fallback_pipeline_latest,town_depth_prepass_fallback_allocation_latest";
    out << ",town_depth_prepass_state_reuse_requested,town_depth_prepass_state_binds_avoided_latest";
    out << ",town_reflection_prepass_requested,town_reflection_prepass_depth_draws,town_reflection_prepass_color_draws";
    out << ",town_depth_prepass_color_gpu_latest_ms";
    out << ",town_depth_prepass_capture_only_requested,town_depth_prepass_cpu_only_packets";
    out << ",town_depth_prepass_scene_reuse_requested,town_depth_prepass_scene_uploads_avoided";
    TownDepthColorCull::WriteCsvHeader(out);
    out<<",town_reflection_packets_requested,town_prepass_compact_requested,town_prepass_compact_packets,town_aboard_packets_requested,town_aboard_main_packets,town_aboard_reflection_packets";
    out<<",town_aboard_color_only_requested,town_aboard_color_only_packets,town_main_depth_draws";
    out<<",town_prepass_scene_validation_reuses,town_prepass_material_validation_reuses";
    TownAboardEnvironment::WriteHeader(out);
}
inline void WriteCsv(std::ostream& out)
{
    out << ',' << compactLodRequested << ',' << record.compactLodColorDraws[0] << ',' << record.compactLodColorDraws[1]
        << ',' << record.compactLodColorIndices[0] << ',' << record.compactLodColorIndices[1];
    out << ',' << packetReserveRequested << ',' << record.packetReserveRuns << ',' << record.packetReservedSlots;
    out << ',' << requested << ',' << (record.runs != 0) << ',' << record.frame << ',' << record.runs
        << ',' << record.depthDraws << ',' << record.depthTriangles << ',' << record.colorDraws
        << ',' << record.snapshotUploads << ',' << record.captureCpuMs << ',' << record.cpuMs
        << ',' << record.timedRuns << ',' << record.untimedRuns << ',' << gpuMs << ',' << gpuFrame
        << ',' << gpuRuns << ',' << gpuInvalid << ',' << sceneBuffers.size() << ',' << gpuTotalRuns;
    for (uint64_t count : record.fallback) out << ',' << count;
    out << ',' << stateReuseRequested << ',' << record.stateBindsAvoided;
    out << ',' << reflectionRequested << ',' << record.reflectionDepthDraws << ',' << record.reflectionColorDraws;
    out << ',' << colorGpuMs;
    out << ',' << captureOnlyRequested << ',' << record.cpuOnlyPackets;
    out << ',' << sceneReuseRequested << ',' << record.sceneUploadsAvoided;
    TownDepthColorCull::WriteCsv(out);
    out<<','<<reflectionPacketsRequested<<','<<TownCompactVertex::packetRequested<<','<<record.compactPackets;
    out<<','<<aboardRequested<<','<<record.aboardMainPackets<<','<<record.aboardReflectionPackets;
    out<<','<<aboardColorOnlyRequested<<','<<record.aboardMainColorOnlyPackets<<','<<(record.depthDraws-record.reflectionDepthDraws);
    out<<','<<record.sceneValidationReuses<<','<<record.materialValidationReuses;
    TownAboardEnvironment::Write(out);
}
}
