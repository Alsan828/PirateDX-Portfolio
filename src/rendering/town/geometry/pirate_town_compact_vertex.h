#pragma once
#include "rendering/town/pirate_render_town_hlod_merge_input_cpu78f.h"

// Included after AuthoredMaterialRuntime. Only this experiment owns VS b13.
namespace TownCompactVertex
{
// Prepare the exact-float stream for the production Goldenwake asset. Runtime
// use remains limited to the distant sea-view scope and can be disabled for A/B.
inline const bool requested = !TownEnvironmentFlag(L"PIRATEDX_TOWN_COMPACT_VERTEX_DISABLE", false);
inline const bool packetRequested = TownEnvironmentFlag(L"PIRATEDX_TOWN_PREPASS_COMPACT_VERTEX", false);
inline bool desired = requested, enabled = false;
inline uint64_t revision = 0, frame = 0;
inline const char* reason = "off";
inline const bool conflict = [] {
    for (const auto* flag : {L"PIRATEDX_TOWN_DEPTH_PREPASS", L"PIRATEDX_TOWN_REFLECTION_ORDER",
        L"PIRATEDX_TOWN_REFLECTION_DEFER", L"PIRATEDX_TOWN_REFLECTION_PREDICATION",
        L"PIRATEDX_TOWN_REFLECTION_COST_GATE", L"PIRATEDX_TOWN_REFLECTION_DEFER_CAPTURE",
        L"PIRATEDX_TOWN_WATER_OCCLUSION_QUERY", L"PIRATEDX_TOWN_WATER_PREDICATION",
        L"PIRATEDX_TOWN_SHADOW_POSITION_CAPTURE", L"PIRATEDX_TOWN_SHADOW_XY_CAPTURE",
        L"PIRATEDX_TOWN_SHADOW_XY_OBSERVE", L"PIRATEDX_TOWN_SHADOW_RECEIVER_VIEW",
        L"PIRATEDX_TOWN_GROUND_TRIANGLE_CACHE_VALIDATE", L"PIRATEDX_TOWN_CLOUD_VALIDATE",
        L"PIRATEDX_TOWN_CLOUD_CLASSIFY", L"PIRATEDX_TOWN_FOG_ABBA"})
        if (TownEnvironmentFlag(flag, false)) return true;
    return false;
}();
// Layout 2: allocate only position/UV; stream 1 is the original immutable basis.
// 48 is the declared vertex input total, not additional storage or measured GPU traffic.
inline constexpr UINT kSchemaVersion = 2, kLayoutVersion = 2;
inline constexpr UINT kOriginalStride = 72, kNewVertexStride = 20, kReusedBasisStride = 28;
inline constexpr UINT kInputStride = 48, kColorBytes = 16;
struct PackedVertex { XMFLOAT3 position; XMFLOAT2 uv; };
static_assert(sizeof(float) == 4 && sizeof(XMFLOAT4) == kColorBytes);
static_assert(sizeof(Vertex) == 44 && offsetof(Vertex,position) == 0 && offsetof(Vertex,color) == 12 && offsetof(Vertex,uv) == 28 && offsetof(Vertex,flags) == 36);
static_assert(sizeof(AuthoredNormalTangent) == kReusedBasisStride && offsetof(AuthoredNormalTangent,normal) == 0 && offsetof(AuthoredNormalTangent,tangent) == 12);
static_assert(sizeof(PackedVertex) == kNewVertexStride && offsetof(PackedVertex,position) == 0 && offsetof(PackedVertex,uv) == 12);
static_assert(kInputStride == sizeof(PackedVertex) + sizeof(AuthoredNormalTangent));
static_assert(kOriginalStride == sizeof(Vertex) + sizeof(AuthoredNormalTangent));
struct Payload
{
    ComPtr<ID3D11Buffer> vertices, color;
    // Pin the exact original immutable streams/IB that the CPU proof covered.
    ComPtr<ID3D11Buffer> originalVertices, originalBasis, originalIndices;
    ID3D11Device* device = nullptr;
    UINT vertexCount = 0, indexCount = 0;
    DXGI_FORMAT indexFormat = DXGI_FORMAT_UNKNOWN;
    bool basisUploadSourceVerified = false;
};
struct LoadCounts
{
    uint64_t attempted = 0, prepared = 0, failed = 0, auditFailed = 0, proofVertices = 0, proofIndices = 0;
    uint64_t originalPayloadBytes = 0, extraPayloadBytes = 0;
    uint64_t newVertexPayloadBytes = 0, reusedBasisPayloadBytes = 0, basisSourceVerifiedParts = 0;
    double cpuMs = 0;
};
inline LoadCounts loads;
struct PassCounts { uint64_t eligible = 0, draws = 0, indices = 0, fallback = 0, layoutBinds = 0, colorBinds = 0, restores = 0; };
inline std::array<PassCounts,2> counts{};
inline bool staticWorldScope = false;
class StaticScope
{
    bool previous_;
public:
    explicit StaticScope(bool eligible) : previous_(staticWorldScope) { staticWorldScope = eligible; }
    ~StaticScope() { staticWorldScope = previous_; }
    StaticScope(const StaticScope&) = delete;
    StaticScope& operator=(const StaticScope&) = delete;
};
inline const char* ScopeReason()
{
    if (!requested) return "off";
    if (conflict) return "conflicting_experiment";
    if (!TownSeaViewGoldenwakeOptimizationScope() && !TownLandGeometryOptimizationScope()) return "outside_goldenwake_geometry_scope";
    if (!g_authoredMaterial.townCompactVs || !g_authoredMaterial.townCompactLayout)
        return g_authoredMaterial.townCompactShaderStatus;
    return nullptr;
}
inline bool CanToggle() { return ScopeReason() == nullptr; }
inline void ResetTemporary() { desired = requested; enabled = false; reason = "session_reset"; ++revision; counts = {}; }
inline bool BeginFrame()
{
    ++frame; counts = {};
    const bool previous = enabled; const char* previousReason = reason;
    reason = ScopeReason(); enabled = !reason && desired;
    if (!reason) reason = enabled ? "ready" : "runtime_off";
    const bool changed = previous != enabled || std::strcmp(previousReason,reason) != 0;
    if (changed) ++revision;
    return changed;
}
inline bool StatusChanged()
{
    static uint64_t publishedRevision = UINT64_MAX;
    static bool publishedEffective = false;
    const bool effective = counts[0].draws + counts[1].draws != 0;
    const bool changed = publishedRevision != revision || publishedEffective != effective;
    publishedRevision = revision; publishedEffective = effective;
    return changed;
}
inline bool ObjectEligible(const Object& object)
{
    const auto& s = object.mesh.authoredSurface;
    return s && PirateRender::OriginalTownHlodObjectEligibleCpu78f(*s,object,object);
}
inline bool Select(const Object& object, bool staticVertexEligible)
{
    if (!requested || !staticWorldScope || !ObjectEligible(object)) return false;
    const size_t pass = g_authoredMaterial.reflectionPass ? 1u : 0u;
    ++counts[pass].eligible;
    if (!enabled) return false;
    const auto& p = object.mesh.authoredSurface->townCompact;
    const auto activeIndex = ResolveMeshIndexBinding(object.mesh);
    const bool verifiedLod = p && object.mesh.townLodIndexBuffer &&
        object.mesh.townLodSourceIndexBuffer.Get()==p->originalIndices.Get() &&
        object.mesh.indexBuffer.Get()==object.mesh.townLodIndexBuffer.Get() &&
        object.mesh.indexCount==object.mesh.townLodIndexCount && object.mesh.indexCount<=p->indexCount &&
        activeIndex.buffer==object.mesh.townLodIndexBuffer.Get() && activeIndex.format==p->indexFormat;
    const bool valid = staticVertexEligible && g_renderWaterClip.x == 0.0f && p && p->vertices && p->color &&
        p->basisUploadSourceVerified && p->originalBasis &&
        p->device == g_renderer.device.Get() && p->vertexCount == object.mesh.vertexCount &&
        (p->indexCount == object.mesh.indexCount || verifiedLod) && p->indexFormat == object.mesh.indexFormat &&
        p->originalVertices.Get() == object.mesh.vertexBuffer.Get() &&
        p->originalBasis.Get() == object.mesh.authoredSurface->normalTangentBuffer.Get() &&
        ((p->originalIndices.Get() == object.mesh.indexBuffer.Get() &&
        p->originalIndices.Get() == activeIndex.buffer && p->indexFormat == activeIndex.format) || verifiedLod);
    if (!valid) ++counts[pass].fallback;
    return valid;
}
inline void RecordDraw(const RenderMesh& mesh, bool actual)
{
    if (!actual) return;
    auto& c = counts[g_authoredMaterial.reflectionPass ? 1u : 0u]; ++c.draws; c.indices += mesh.indexCount;
}
inline void Quoted(std::ostream& out, const std::string& value)
{
    out << '"';
    for (unsigned char c : value)
    {
        if (c == '"' || c == '\\') out << '\\' << static_cast<char>(c);
        else if (c < 32) out << "\\u00" << "0123456789abcdef"[c >> 4] << "0123456789abcdef"[c & 15];
        else out << static_cast<char>(c);
    }
    out << '"';
}
inline void WriteLayoutJson(std::ostream& out, const char* prefix = "town_compact_")
{
    out << ",\"" << prefix << "schema_version\":" << kSchemaVersion
        << ",\"" << prefix << "layout_version\":" << kLayoutVersion
        << ",\"" << prefix << "original_stride\":" << kOriginalStride
        << ",\"" << prefix << "new_vertex_stride\":" << kNewVertexStride
        << ",\"" << prefix << "reused_basis_stride\":" << kReusedBasisStride
        << ",\"" << prefix << "input_stride\":" << kInputStride
        << ",\"" << prefix << "color_bytes\":" << kColorBytes;
}
inline void Audit(const std::filesystem::path& asset, const std::string& part, const char* status,
    size_t vertices, size_t indices, double cpuMs)
{
    if (!g_townPerfEnabled) return;
    try
    {
        std::ofstream out(TownPerformanceDirectory() / "compact_vertex_loads.jsonl",std::ios::app);
        out << "{\"asset\":"; Quoted(out,asset.generic_string()); out << ",\"part\":"; Quoted(out,part);
        out << ",\"status\":"; Quoted(out,status);
        out << ",\"vertices\":" << vertices << ",\"indices\":" << indices << ",\"cpu_ms\":" << cpuMs;
        WriteLayoutJson(out, "");
        const bool prepared = std::strcmp(status,"prepared_exact") == 0;
        out << ",\"basis_upload_source_verified\":" << (prepared ? "true" : "false")
            << ",\"new_vertex_payload_bytes\":" << (prepared ? vertices*kNewVertexStride : 0)
            << ",\"reused_basis_payload_bytes\":" << (prepared ? vertices*kReusedBasisStride : 0)
            << ",\"extra_payload_bytes\":" << (prepared ? vertices*kNewVertexStride+kColorBytes : 0)
            << ",\"original_retained\":true}\n";
        out.flush(); if (!out) ++loads.auditFailed;
    }
    catch (const std::exception&) { ++loads.auditFailed; }
}
inline bool ImmutableBufferMatches(ID3D11Buffer* buffer, size_t bytes, UINT bindFlags)
{
    if (!buffer || !bytes || bytes > UINT_MAX) return false;
    D3D11_BUFFER_DESC desc{}; buffer->GetDesc(&desc);
    ComPtr<ID3D11Device> device; buffer->GetDevice(device.GetAddressOf());
    return device.Get() == g_renderer.device.Get() && desc.ByteWidth == bytes &&
        desc.Usage == D3D11_USAGE_IMMUTABLE && desc.BindFlags == bindFlags &&
        desc.CPUAccessFlags == 0 && desc.MiscFlags == 0 && desc.StructureByteStride == 0;
}
inline void Prepare(RenderMesh& mesh, const std::shared_ptr<AuthoredMeshSurface>& surface, const std::vector<Vertex>& original,
    const std::vector<AuthoredNormalTangent>& basis, const std::vector<uint32_t>& indices,
    const D3D11_SUBRESOURCE_DATA& basisUpload, const std::filesystem::path& asset, bool verifiedHomeportSource)
{
    if (!requested || (conflict && !packetRequested) || !verifiedHomeportSource || !surface || !surface->townStaticZeroFlags ||
        !surface->physicalLighting || surface->thinGlass || surface->baseAlpha != 1.0f || surface->surface.w != 0.0f) return;
    const auto start = TownPerfClock::now(); ++loads.attempted;
    const char* status = "proof_failed"; size_t vertexProof = 0, indexProof = 0;
    try
    {
        if (!g_renderer.device || !mesh.vertexBuffer || !mesh.indexBuffer || !surface->normalTangentBuffer ||
            original.empty() || original.size() != basis.size() || original.size() != mesh.vertexCount ||
            indices.size() != mesh.indexCount || indices.size() % 3 || original.size() > UINT_MAX / sizeof(Vertex))
            throw std::runtime_error("invalid_shape");
        // LoadAuthoredMeshes passes the same initial descriptor immediately after
        // successful CreateBuffer(basis.data()). No callback runs in this scope.
        // This upload provenance + immutable buffer identity is the basis proof;
        // copying basis to itself would prove nothing, and no GPU readback is claimed.
        const size_t indexStride = mesh.indexFormat == DXGI_FORMAT_R16_UINT ? sizeof(uint16_t) :
            (mesh.indexFormat == DXGI_FORMAT_R32_UINT ? sizeof(uint32_t) : 0);
        if (basisUpload.pSysMem != basis.data() || !indexStride || indices.size() > UINT_MAX/indexStride ||
            !ImmutableBufferMatches(mesh.vertexBuffer.Get(),original.size()*sizeof(Vertex),D3D11_BIND_VERTEX_BUFFER) ||
            !ImmutableBufferMatches(surface->normalTangentBuffer.Get(),basis.size()*kReusedBasisStride,D3D11_BIND_VERTEX_BUFFER) ||
            !ImmutableBufferMatches(mesh.indexBuffer.Get(),indices.size()*indexStride,D3D11_BIND_INDEX_BUFFER))
            throw std::runtime_error("original_upload_contract");
        const XMFLOAT4 color = original[0].color; const XMFLOAT2 zero{};
        std::vector<PackedVertex> packed(original.size());
        for (size_t i=0;i<original.size();++i)
        {
            if (std::memcmp(&original[i].color,&color,sizeof(color)) || std::memcmp(&original[i].flags,&zero,sizeof(zero)))
                throw std::runtime_error("nonuniform_color_or_flags");
            auto& v = packed[i];
            std::memcpy(&v.position,&original[i].position,sizeof(v.position));
            std::memcpy(&v.uv,&original[i].uv,sizeof(v.uv));
        }
        const auto equal = [&](size_t i) {
            Vertex restored{};
            std::memcpy(&restored.position,&packed[i].position,sizeof(restored.position));
            std::memcpy(&restored.color,&color,sizeof(restored.color));
            std::memcpy(&restored.uv,&packed[i].uv,sizeof(restored.uv));
            // Reconstruct all 44 changed-stream bytes; the other 28 bytes are
            // fetched unmodified from the verified original basis at this index.
            return !std::memcmp(&restored,&original[i],sizeof(restored));
        };
        for (size_t i=0;i<original.size();++i) { if (!equal(i)) throw std::runtime_error("vertex_mismatch"); ++vertexProof; }
        for (uint32_t i : indices) {
            if (i >= original.size() || (indexStride == sizeof(uint16_t) && i > UINT16_MAX) || !equal(i))
                throw std::runtime_error("index_mismatch");
            ++indexProof;
        }
        status = "upload_failed";
        auto payload = std::make_shared<Payload>();
        D3D11_BUFFER_DESC desc{}; desc.Usage = D3D11_USAGE_IMMUTABLE;
        desc.BindFlags = D3D11_BIND_VERTEX_BUFFER; desc.ByteWidth = static_cast<UINT>(packed.size()*sizeof(PackedVertex));
        D3D11_SUBRESOURCE_DATA data{}; data.pSysMem = packed.data();
        if (FAILED(g_renderer.device->CreateBuffer(&desc,&data,&payload->vertices))) throw std::runtime_error("compact_vb");
        if(TownPixelCostProbe::requested)TownPixelCostProbe::Upload(payload->vertices.Get(),data.pSysMem,desc.ByteWidth);
        desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER; desc.ByteWidth = sizeof(color); data.pSysMem = &color;
        if (FAILED(g_renderer.device->CreateBuffer(&desc,&data,&payload->color))) throw std::runtime_error("compact_color");
        if (!ImmutableBufferMatches(payload->vertices.Get(),packed.size()*kNewVertexStride,D3D11_BIND_VERTEX_BUFFER) ||
            !ImmutableBufferMatches(payload->color.Get(),kColorBytes,D3D11_BIND_CONSTANT_BUFFER))
            throw std::runtime_error("new_upload_contract");
        payload->originalVertices = mesh.vertexBuffer; payload->originalBasis = surface->normalTangentBuffer;
        payload->originalIndices = mesh.indexBuffer; payload->device = g_renderer.device.Get();
        payload->vertexCount = mesh.vertexCount; payload->indexCount = mesh.indexCount; payload->indexFormat = mesh.indexFormat;
        if(TownPixelCostProbe::requested)TownPixelCostProbe::Upload(payload->color.Get(),&color,sizeof(color));
        payload->basisUploadSourceVerified = true;
        surface->townCompact = std::move(payload); // Publish only after the complete proof and both uploads succeed.
        ++loads.prepared; ++loads.basisSourceVerifiedParts;
        loads.originalPayloadBytes += original.size()*kOriginalStride;
        loads.newVertexPayloadBytes += packed.size()*kNewVertexStride;
        loads.reusedBasisPayloadBytes += basis.size()*kReusedBasisStride;
        loads.extraPayloadBytes += packed.size()*kNewVertexStride + sizeof(color); status = "prepared_exact";
    }
    catch (const std::exception&) { surface->townCompact.reset(); ++loads.failed; }
    loads.proofVertices += vertexProof; loads.proofIndices += indexProof;
    const double cpuMs = std::chrono::duration<double,std::milli>(TownPerfClock::now()-start).count(); loads.cpuMs += cpuMs;
    Audit(asset,surface->sourceName,status,vertexProof,indexProof,cpuMs);
}
inline void InitializeShader(ID3DBlob* code)
{
    g_authoredMaterial.townCompactVs.Reset(); g_authoredMaterial.townCompactLayout.Reset();
    if (!code) return;
    constexpr D3D11_INPUT_ELEMENT_DESC input[] = {
        {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0,D3D11_INPUT_PER_VERTEX_DATA,0},
        {"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,1,0,D3D11_INPUT_PER_VERTEX_DATA,0},
        {"TANGENT",0,DXGI_FORMAT_R32G32B32A32_FLOAT,1,12,D3D11_INPUT_PER_VERTEX_DATA,0},
        {"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,12,D3D11_INPUT_PER_VERTEX_DATA,0}};
    static_assert(input[0].InputSlot == 0 && input[0].AlignedByteOffset == offsetof(PackedVertex,position));
    static_assert(input[3].InputSlot == 0 && input[3].AlignedByteOffset == offsetof(PackedVertex,uv));
    static_assert(input[1].InputSlot == 1 && input[1].AlignedByteOffset == offsetof(AuthoredNormalTangent,normal));
    static_assert(input[2].InputSlot == 1 && input[2].AlignedByteOffset == offsetof(AuthoredNormalTangent,tangent));
    const HRESULT vs = g_renderer.device->CreateVertexShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,&g_authoredMaterial.townCompactVs);
    const HRESULT layout = g_renderer.device->CreateInputLayout(input,static_cast<UINT>(std::size(input)),
        code->GetBufferPointer(),code->GetBufferSize(),&g_authoredMaterial.townCompactLayout);
    if (FAILED(vs) || FAILED(layout))
    { g_authoredMaterial.townCompactVs.Reset(); g_authoredMaterial.townCompactLayout.Reset(); g_authoredMaterial.townCompactShaderStatus = "creation_failed_original"; }
    else g_authoredMaterial.townCompactShaderStatus = "ready";
}
inline constexpr const char* kVertexAdapter = R"TCV(
cbuffer TownCompactColor : register(b13) { float4 townCompactColor; };
struct TownCompactInput { float3 position : POSITION; float3 normal : NORMAL; float4 tangent : TANGENT; float2 uv : TEXCOORD0; };
VSOut VSCompactTown(TownCompactInput packed)
{
    VSIn input;
    input.position = packed.position; input.normal = packed.normal; input.tangent = packed.tangent;
    input.uv = packed.uv; input.color = townCompactColor; input.flags = float2(0.0f,0.0f);
    return VSMain(input);
}
)TCV";
inline void WriteCsvHeader(std::ostream& out)
{
    out << ",town_compact_schema_version,town_compact_layout_version,town_compact_original_stride,town_compact_new_vertex_stride"
        ",town_compact_reused_basis_stride,town_compact_input_stride,town_compact_color_bytes"
        ",town_compact_requested,town_compact_runtime_on,town_compact_enabled,town_compact_revision,town_compact_frame,town_compact_reason"
        ",town_compact_load_attempted,town_compact_load_prepared,town_compact_load_failed,town_compact_audit_failed,town_compact_proof_vertices,town_compact_proof_indices"
        ",town_compact_original_payload_bytes_total,town_compact_extra_payload_bytes_total,town_compact_load_cpu_ms_total"
        ",town_compact_new_vertex_payload_bytes_total,town_compact_reused_basis_payload_bytes_total,town_compact_basis_source_verified_parts";
    for (const auto* pass : {"main","reflection"}) for (const auto* field : {"eligible","draws","indices","fallback","layout_binds","color_binds","restores"})
        out << ",town_compact_" << pass << '_' << field;
}
inline void WriteCsv(std::ostream& out)
{
    out << ',' << kSchemaVersion << ',' << kLayoutVersion << ',' << kOriginalStride << ',' << kNewVertexStride
        << ',' << kReusedBasisStride << ',' << kInputStride << ',' << kColorBytes
        << ',' << requested << ',' << desired << ',' << enabled << ',' << revision << ',' << frame << ',' << reason
        << ',' << loads.attempted << ',' << loads.prepared << ',' << loads.failed << ',' << loads.auditFailed << ',' << loads.proofVertices << ',' << loads.proofIndices
        << ',' << loads.originalPayloadBytes << ',' << loads.extraPayloadBytes << ',' << loads.cpuMs
        << ',' << loads.newVertexPayloadBytes << ',' << loads.reusedBasisPayloadBytes << ',' << loads.basisSourceVerifiedParts;
    for (const auto& c : counts) out << ',' << c.eligible << ',' << c.draws << ',' << c.indices << ',' << c.fallback << ',' << c.layoutBinds << ',' << c.colorBinds << ',' << c.restores;
}
inline void WriteJson(std::ostream& out)
{
    WriteLayoutJson(out);
    out << ",\"town_compact_requested\":" << requested << ",\"town_compact_runtime_on\":" << desired
        << ",\"town_compact_enabled\":" << enabled << ",\"town_compact_revision\":" << revision
        << ",\"town_compact_frame\":" << frame << ",\"town_compact_reason\":"; Quoted(out,reason);
    out << ",\"town_compact_draws\":" << counts[0].draws + counts[1].draws
        << ",\"town_compact_main_draws\":" << counts[0].draws << ",\"town_compact_reflection_draws\":" << counts[1].draws
        << ",\"town_compact_load_attempted\":" << loads.attempted << ",\"town_compact_audit_failed\":" << loads.auditFailed
        << ",\"town_compact_proof_vertices\":" << loads.proofVertices << ",\"town_compact_proof_indices\":" << loads.proofIndices
        << ",\"town_compact_original_payload_bytes_total\":" << loads.originalPayloadBytes
        << ",\"town_compact_load_cpu_ms_total\":" << loads.cpuMs
        << ",\"town_compact_load_prepared\":" << loads.prepared << ",\"town_compact_load_failed\":" << loads.failed
        << ",\"town_compact_extra_payload_bytes_total\":" << loads.extraPayloadBytes
        << ",\"town_compact_new_vertex_payload_bytes_total\":" << loads.newVertexPayloadBytes
        << ",\"town_compact_reused_basis_payload_bytes_total\":" << loads.reusedBasisPayloadBytes
        << ",\"town_compact_basis_source_verified_parts\":" << loads.basisSourceVerifiedParts;
}
}
