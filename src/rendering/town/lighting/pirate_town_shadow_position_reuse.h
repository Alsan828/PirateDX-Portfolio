#pragma once
#include <unordered_map>
#include <limits>
#include <new>

// Included by the authored loader after RenderMesh and the immutable town
// index uploader. Only the position-only opaque shadow pass may use this IB.
namespace TownShadowPositionReuse
{
inline const int requestOverride = TownFeatureEnvironmentOverride(L"PIRATEDX_TOWN_SHADOW_POSITION_REUSE");
inline bool Requested() { return TownFeatureRequested(requestOverride, g_townGameplayTestActive); }
inline const bool captureRequested = TownEnvironmentFlag(L"PIRATEDX_TOWN_SHADOW_POSITION_CAPTURE", false);
// Capture processes always display original shadows, including before F3 and
// after failures. Only the extra candidate pass temporarily changes this.
inline bool forceOriginal = captureRequested;
struct OriginalScope
{
    bool previous = forceOriginal;
    explicit OriginalScope(bool original) { forceOriginal = original; }
    ~OriginalScope() { forceOriginal = previous; }
    OriginalScope(const OriginalScope&) = delete;
    OriginalScope& operator=(const OriginalScope&) = delete;
};
struct DrawIdentity
{
    uintptr_t vertex = 0, originalIndex = 0, surface = 0;
    UINT count = 0;
    DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN;
    std::array<uint32_t, 16> world{};
    uintptr_t selectedIndex = 0;
    DXGI_FORMAT selectedFormat = DXGI_FORMAT_UNKNOWN;
    UINT indexOffset = 0, vertexStride = 0, vertexOffset = 0;
    bool aliased = false;
    bool operator==(const DrawIdentity& other) const
    {
        // Compare canonical caster order. The separately recorded actual IB is
        // intentionally different between candidate and original passes.
        return vertex == other.vertex && originalIndex == other.originalIndex && surface == other.surface &&
            count == other.count && format == other.format && world == other.world;
    }
};
struct PassTrace
{
    std::vector<DrawIdentity> sequence;
    uint64_t draws = 0, indices = 0, aliasedDraws = 0, aliasedIndices = 0;
    bool failed = false;
};
inline PassTrace* trace = nullptr;
struct TraceScope
{
    PassTrace* previous = trace;
    explicit TraceScope(PassTrace& value) { trace = &value; }
    ~TraceScope() { trace = previous; }
    TraceScope(const TraceScope&) = delete;
    TraceScope& operator=(const TraceScope&) = delete;
};
inline void RecordSubmission(const RenderMesh& mesh, const XMMATRIX& world, bool aliased)
{
    if (!trace) return;
    ++trace->draws; trace->indices += mesh.indexCount;
    if (aliased) { ++trace->aliasedDraws; trace->aliasedIndices += mesh.indexCount; }
    if (trace->failed) return;
    try
    {
        if (trace->sequence.size() >= 200000) { trace->failed = true; return; }
        DrawIdentity value;
        // The position-only comparison holds the effective full-vertex GWALK
        // stream fixed in both passes, just as the former instance selection did.
        const auto baseIndex = ResolveMeshIndexBinding(mesh);
        value.vertex = reinterpret_cast<uintptr_t>(mesh.vertexBuffer.Get());
        value.originalIndex = reinterpret_cast<uintptr_t>(baseIndex.buffer);
        value.surface = reinterpret_cast<uintptr_t>(mesh.authoredSurface.get());
        value.count = mesh.indexCount; value.format = baseIndex.format;
        value.aliased = aliased;
        ComPtr<ID3D11Buffer> selectedIndex, selectedVertex;
        g_renderer.context->IAGetIndexBuffer(&selectedIndex, &value.selectedFormat, &value.indexOffset);
        g_renderer.context->IAGetVertexBuffers(0, 1, &selectedVertex, &value.vertexStride, &value.vertexOffset);
        value.selectedIndex = reinterpret_cast<uintptr_t>(selectedIndex.Get());
        if (aliased && !mesh.authoredSurface) { trace->failed = true; return; }
        ID3D11Buffer* expectedIndex = aliased ? mesh.authoredSurface->shadowPositionIndexBuffer.Get() : baseIndex.buffer;
        const DXGI_FORMAT expectedFormat = aliased ? mesh.authoredSurface->shadowPositionIndexFormat : baseIndex.format;
        if (selectedIndex.Get() != expectedIndex || value.selectedFormat != expectedFormat || value.indexOffset != 0 ||
            selectedVertex.Get() != mesh.vertexBuffer.Get() || value.vertexStride != sizeof(Vertex) || value.vertexOffset != 0)
        { trace->failed = true; return; }
        XMFLOAT4X4 matrix; XMStoreFloat4x4(&matrix, world);
        for (const auto& row : matrix.m) for (float element : row)
            if (!std::isfinite(element)) { trace->failed = true; return; }
        static_assert(sizeof(matrix) == sizeof(value.world));
        std::memcpy(value.world.data(), &matrix, sizeof(matrix));
        if (aliased && (!mesh.authoredSurface ||
            mesh.authoredSurface->shadowPositionIndexBuffer.Get() == mesh.indexBuffer.Get()))
        { trace->failed = true; return; }
        trace->sequence.push_back(value);
    }
    catch (const std::exception&) { trace->failed = true; }
}
inline bool Scope(); // Defined with the town rendering scope helpers.
struct Statistics
{
    uint64_t considered = 0, proven = 0, uploaded = 0, unchanged = 0, failed = 0;
    uint64_t originalReferenced = 0, aliasedReferenced = 0, comparedCorners = 0;
    uint64_t changedIndices = 0, uploadedBytes = 0;
    double prepareMs = 0.0;
};
inline Statistics stats;
inline uint64_t drawCount = 0, drawIndices = 0;

inline void Prepare(AuthoredMeshSurface& surface, const std::vector<Vertex>& vertices,
    const std::vector<uint32_t>& indices, ID3D11Device* device, bool verifiedHomeportSource)
{
    if (!Requested() || !verifiedHomeportSource || !surface.townBuilding ||
        !surface.townStaticZeroFlags || surface.baseAlpha != 1.0f || surface.thinGlass ||
        surface.surface.w != 0.0f || surface.emission.w != 0.0f || surface.shipBreachCutout) return;
    ++stats.considered;
    const auto started = TownPerfClock::now();
    try
    {
        if (!device || vertices.empty() || vertices.size() > std::numeric_limits<uint32_t>::max() ||
            indices.empty() || indices.size() % 3 || indices.size() > std::numeric_limits<UINT>::max() / sizeof(uint32_t))
            throw std::runtime_error("Unsupported opaque town shadow stream");
        static_assert(sizeof(XMFLOAT3) == 12, "Position proof covers exactly three float words");
        using Key = std::array<uint32_t, 3>;
        struct Hash
        {
            size_t operator()(const Key& key) const
            {
                uint64_t hash = 14695981039346656037ull;
                for (uint32_t word : key) hash = (hash ^ word) * 1099511628211ull;
                return static_cast<size_t>(hash);
            }
        };
        std::unordered_map<Key, uint32_t, Hash> first;
        first.reserve(vertices.size());
        std::vector<uint32_t> remapped;
        remapped.reserve(indices.size());
        std::vector<unsigned char> referenced(vertices.size());
        uint64_t originalReferenced = 0, changed = 0;
        for (uint32_t index : indices)
        {
            if (index >= vertices.size()) throw std::runtime_error("Shadow index out of bounds");
            const auto& position = vertices[index].position;
            if (!std::isfinite(position.x) || !std::isfinite(position.y) || !std::isfinite(position.z))
                throw std::runtime_error("Nonfinite shadow position");
            Key key{};
            std::memcpy(key.data(), &position, sizeof(position));
            const uint32_t alias = first.emplace(key, index).first->second;
            // Resolve hash collisions with all 12 bytes; preserve +/-0 and
            // verify every original triangle corner before creating any IB.
            if (std::memcmp(&vertices[alias].position, &position, sizeof(position)))
                throw std::runtime_error("Shadow position proof failed");
            originalReferenced += !referenced[index]; referenced[index] = 1;
            changed += alias != index;
            remapped.push_back(alias);
        }
        ++stats.proven;
        stats.originalReferenced += originalReferenced;
        stats.aliasedReferenced += first.size();
        stats.comparedCorners += indices.size();
        stats.changedIndices += changed;
        if (!changed) ++stats.unchanged;
        else
        {
            std::vector<uint16_t> packed;
            const bool use16 = pirate::town::TryPackTownIndices16(remapped, packed);
            D3D11_BUFFER_DESC desc{};
            desc.Usage = D3D11_USAGE_IMMUTABLE;
            desc.BindFlags = D3D11_BIND_INDEX_BUFFER;
            desc.ByteWidth = static_cast<UINT>(indices.size() * (use16 ? sizeof(uint16_t) : sizeof(uint32_t)));
            D3D11_SUBRESOURCE_DATA data{};
            data.pSysMem = use16 ? static_cast<const void*>(packed.data()) : static_cast<const void*>(remapped.data());
            ComPtr<ID3D11Buffer> candidate;
            if (FAILED(device->CreateBuffer(&desc, &data, &candidate)))
                throw std::runtime_error("Shadow index upload unavailable");
            surface.shadowPositionIndexBuffer = std::move(candidate);
            surface.shadowPositionIndexFormat = use16 ? DXGI_FORMAT_R16_UINT : DXGI_FORMAT_R32_UINT;
            surface.shadowPositionIndexCount = static_cast<UINT>(indices.size());
            ++stats.uploaded;
            stats.uploadedBytes += desc.ByteWidth;
        }
    }
    catch (const std::exception&)
    {
        // An optional optimization cannot make a valid authored asset fail.
        surface.shadowPositionIndexBuffer.Reset();
        surface.shadowPositionIndexCount = 0;
        ++stats.failed;
    }
    stats.prepareMs += std::chrono::duration<double, std::milli>(TownPerfClock::now() - started).count();
}

inline bool Eligible(const RenderMesh& mesh)
{
    const auto* surface = mesh.authoredSurface.get();
    return Requested() && !forceOriginal && Scope() && surface && surface->townBuilding && surface->townStaticZeroFlags &&
        surface->baseAlpha == 1.0f && !surface->thinGlass && surface->surface.w == 0.0f &&
        surface->emission.w == 0.0f && !surface->shipBreachCutout &&
        surface->shadowPositionIndexBuffer && surface->shadowPositionIndexCount == mesh.indexCount;
}
inline void RecordDraw(const RenderMesh& mesh)
{
    ++drawCount; drawIndices += mesh.indexCount;
}
inline void WriteCsvHeader(std::ostream& out)
{
    out << ",town_shadow_position_requested,town_shadow_position_scope,town_shadow_position_draws_total,town_shadow_position_indices_total"
        ",town_shadow_position_considered_total,town_shadow_position_proven_total,town_shadow_position_uploaded_total,town_shadow_position_failed_total"
        ",town_shadow_position_original_referenced_total,town_shadow_position_aliased_referenced_total,town_shadow_position_compared_corners_total"
        ",town_shadow_position_changed_indices_total,town_shadow_position_uploaded_bytes_total,town_shadow_position_prepare_ms_total"
        ",town_shadow_position_capture_process,town_shadow_position_capture_exclude_from_fps";
}
inline void WriteCsv(std::ostream& out)
{
    out << ',' << Requested() << ',' << (Requested() && Scope()) << ',' << drawCount << ',' << drawIndices
        << ',' << stats.considered << ',' << stats.proven << ',' << stats.uploaded << ',' << stats.failed
        << ',' << stats.originalReferenced << ',' << stats.aliasedReferenced << ',' << stats.comparedCorners
        << ',' << stats.changedIndices << ',' << stats.uploadedBytes << ',' << stats.prepareMs
        << ',' << captureRequested << ',' << captureRequested;
}
}
