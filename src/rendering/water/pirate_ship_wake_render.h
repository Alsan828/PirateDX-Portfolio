#pragma once

#include <unordered_set>
#include "pirate_wake_tile_membership.h"
#include "pirate_render_near_wake_shader.h"
#include "gameplay/ships/pirate_ship_forward_wave.h"

ComPtr<ID3DBlob> CompileShader(const char* source, const char* entry, const char* target);
bool BeginOceanGpuSpan(OceanGpuPass pass);
void EndOceanGpuSpan(OceanGpuPass pass);

namespace ShipWakeRender
{
// Calibrated against the project's metre-scale displaced sea. Apply once to
// the signed field, so geometry, slope, body lighting and debug views agree.
constexpr float kWaveDisplacementGain = ShipWake::kWaveDisplacementGain;
// Four wake fields plus an independent ambient-foam sweep field. Optical thickness is
// converted to bounded coverage at sampling time; overlap order is irrelevant.
struct Map
{
    std::array<ComPtr<ID3D11Texture2D>, 5> texture;
    std::array<ComPtr<ID3D11RenderTargetView>, 5> rtv;
    std::array<ComPtr<ID3D11ShaderResourceView>, 5> srv;
    XMFLOAT2 center{};
    float extent = 128;
    UINT resolution = 0;
};
struct Instance
{
    XMFLOAT4 centerAxes; // centre xy, half extents zw
    XMFLOAT4 directionAge; // direction xy, age, lifetime
    XMFLOAT4 material; // energy, aeration, shear, seed
    XMFLOAT4 wave; // k, phase at packet centre, amplitude, angular frequency
    XMFLOAT4 flow; // current + local velocity xy, birth dimensions zw
};
static_assert(sizeof(Instance) == 80, "Wake instance / HLSL layout mismatch");
struct InstanceBounds
{
    double minX, minZ, maxX, maxZ;
};
struct MapRange
{
    UINT first = 0, count = 0;
};
struct MrtMapRanges
{
    MapRange wave,surface;
    bool grouped=false;
};
struct TileIndexNode
{
    InstanceBounds bounds;
    size_t begin = 0, end = 0;
    size_t left = 0, right = 0;
};
struct MapConstants
{
    XMFLOAT4 params;
    UINT indexOffset = 0;
    UINT padding[3]{};
};
static_assert(sizeof(MapConstants) == 32, "Wake map / HLSL constants mismatch");
// Recording-only observations. Missing phases stay -1; no per-particle clocks.
struct FrameDetails
{
    bool observed = false;
    bool farCoreCullEnabled = false;
    bool islandInteractionObserved=false,islandInteractionIgnored=false;
    bool mrtSplitObserved=false,mrtSplitEnabled=false;
    bool mrtAppendMasksEnabled=false;
    uint64_t mrtClassifications=0,mrtMaskCapacity=0;
    uint64_t mrtGroupedMaps=0,mrtFallbackMaps=0,mrtWaveInstances=0,mrtSurfaceInstances=0;
    uint64_t mrtBaselineInstances=0,mrtActualDrawInstances=0,mrtRadialDuplicateInstances=0;
    uint64_t visited = 0, expired = 0, suppressed = 0, zeroContribution = 0;
    uint64_t foam = 0, wave = 0, sweep = 0, radial = 0, explosion = 0;
    uint64_t nearSubmitted = 0, farSubmitted = 0, swimmerSubmitted = 0;
    uint64_t farCoreCulledInstances = 0, farCoreSkippedSubmissions = 0;
    double particlesMs = -1, mapsMs = -1, indicesMs = -1, uploadMs = -1, drawMs = -1;
    double spatialIndexMs = -1, mrtGroupMs = -1; // Nested children of indicesMs.
};
struct Resources
{
    Map nearMap, farMap, swimmerMap;
    ComPtr<ID3D11VertexShader> vs;
    ComPtr<ID3D11PixelShader> ps;
    ComPtr<ID3D11Buffer> instances, indices, constants;
    ComPtr<ID3D11ShaderResourceView> instanceSrv, indexSrv;
    ComPtr<ID3D11BlendState> blend;
    ComPtr<ID3D11RasterizerState> raster;
    size_t capacity = 0;
    size_t indexCapacity = 0;
    uint64_t revision = 0;
    bool active = false;
    bool swimmerActive = false;
    bool stormTrailsSuppressed = false;
    bool farCoreCullEnabled = false;
    bool mrtSplitEnabled=false;
    bool segmentedSweepWake=false;
    bool mrtAppendMasksEnabled=false;
    bool smallTileDedupEnabled=false;
    std::vector<uint8_t> mrtMasks;
    std::vector<uint32_t> mrtGroupedIndices;
    MrtMapRanges mrtNear,mrtSwimmer;
    std::vector<MrtMapRanges> mrtTiles;
    std::vector<Instance> upload;
    std::vector<InstanceBounds> bounds;
    std::vector<uint32_t> mapIndices;
    MapRange nearRange, swimmerRange;
    std::vector<MapRange> tileRanges;
    std::vector<TileIndexNode> tileIndex;
    std::vector<std::vector<uint32_t>> tileIndices;
    std::vector<std::pair<int, int>> tiles;
    std::unordered_set<uint64_t> tileMembership;
    SmallTileMembership smallTileMembership;
    std::vector<uint32_t> pageUpload;
    std::vector<std::array<ComPtr<ID3D11RenderTargetView>, 5>> tileTargets;
    ComPtr<ID3D11Texture2D> pageTable;
    ComPtr<ID3D11ShaderResourceView> pageSrv;
    UINT tileCapacity = 0, pageSize = 0;
    uint64_t activeParticles = 0;
    uint64_t submittedInstances = 0;
    uint32_t drawCalls = 0;
    uint32_t bufferUploads = 0;
    uint64_t uploadedBytes = 0;
    uint64_t indexLeafChecks = 0;
    uint64_t tileCandidateVisits = 0, tileDuplicateVisits = 0;
    float indexCpuMs = 0.0f;
    FrameDetails frameDetails;
};
inline Resources resources;
// Transient automatic-comparison controls; never serialized or enabled at startup.
inline bool deduplicateTiles=true,forceComparisonRebuild=false,optimizeSmallTilePreparation=true;
// Explicit baseline/candidate control. Keep the existing hash-only path as the
// default until the same-build background comparison has been reviewed.
inline bool smallTileDedupEnabled=false;
// Rendering-only: preserve source history and near/swimmer maps. The UI can
// restore full far-map submission for a same-build visual comparison.
inline constexpr bool kCullFarCoveredByNearDefault = false;
inline bool cullFarCoveredByNear = kCullFarCoveredByNearDefault;
inline constexpr bool kFreshWakeFoamDefault = true;
inline bool freshWakeFoam = kFreshWakeFoamDefault;
inline constexpr bool kSegmentedSweepWakeDefault = true;
inline bool segmentedSweepWake = kSegmentedSweepWakeDefault;
// User policy: wake history/rendering does not clip against islands.
inline constexpr bool ignoreIslandInteraction = true;
// Independent GPU experiment; never persisted and never combined by the suite.
inline bool mrtSplitEnabled = true;
// P02: output identity checked; sailing ABBA reduced complete Wake CPU cost.
// User accepted default on 2026-11-09. Keep the original scan for comparison.
inline bool mrtAppendMasksEnabled = true;

inline void Release() { resources = {}; }

inline void MakeMap(Map& map, UINT resolution)
{
    if (map.resolution == resolution && map.texture[0]) return;
    for (size_t i = 0; i < map.texture.size(); ++i)
    {
        map.texture[i].Reset(); map.rtv[i].Reset(); map.srv[i].Reset();
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = desc.Height = resolution;
        desc.MipLevels = desc.ArraySize = 1;
        desc.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
        desc.SampleDesc.Count = 1;
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        ThrowIfFailed(g_renderer.device->CreateTexture2D(&desc, nullptr, &map.texture[i]), "Wake cache texture allocation failed.");
        ThrowIfFailed(g_renderer.device->CreateRenderTargetView(map.texture[i].Get(), nullptr, &map.rtv[i]), "Wake cache RTV allocation failed.");
        ThrowIfFailed(g_renderer.device->CreateShaderResourceView(map.texture[i].Get(), nullptr, &map.srv[i]), "Wake cache SRV allocation failed.");
    }
    map.resolution = resolution;
}

inline void MakeFarTiles()
{
    constexpr UINT resolution = 258; // 256 core + two halo texels, 0.5 m/texel
    UINT count = 1;
    while (count < resources.tiles.size()) count *= 2;
    if (count > D3D11_REQ_TEXTURE2D_ARRAY_AXIS_DIMENSION)
        throw std::runtime_error("Wake active tile count exceeds D3D11 array limits; no history discarded.");
    if (count <= resources.tileCapacity) return;
    auto& map = resources.farMap;
    resources.tileTargets.clear();
    resources.tileTargets.resize(count);
    for (size_t field = 0; field < map.texture.size(); ++field)
    {
        map.texture[field].Reset(); map.srv[field].Reset();
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = desc.Height = resolution;
        desc.MipLevels = 1; desc.ArraySize = count;
        desc.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
        desc.SampleDesc.Count = 1;
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        ThrowIfFailed(g_renderer.device->CreateTexture2D(&desc, nullptr, &map.texture[field]), "Wake tile allocation failed.");
        D3D11_SHADER_RESOURCE_VIEW_DESC srv{};
        srv.Format = desc.Format; srv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
        srv.Texture2DArray.MipLevels = 1; srv.Texture2DArray.ArraySize = count;
        ThrowIfFailed(g_renderer.device->CreateShaderResourceView(map.texture[field].Get(), &srv, &map.srv[field]), "Wake tile SRV creation failed.");
        for (UINT tile = 0; tile < count; ++tile)
        {
            D3D11_RENDER_TARGET_VIEW_DESC rtv{};
            rtv.Format = desc.Format; rtv.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2DARRAY;
            rtv.Texture2DArray.FirstArraySlice = tile; rtv.Texture2DArray.ArraySize = 1;
            ThrowIfFailed(g_renderer.device->CreateRenderTargetView(map.texture[field].Get(), &rtv,
                &resources.tileTargets[tile][field]), "Wake tile RTV creation failed.");
        }
    }
    map.resolution = resolution;
    resources.tileCapacity = count;
}

inline void UpdatePageTable()
{
    int minX = 0, minZ = 0, maxX = 0, maxZ = 0;
    if (!resources.tiles.empty())
    {
        minX = maxX = resources.tiles.front().first;
        minZ = maxZ = resources.tiles.front().second;
        for (auto tile : resources.tiles)
        {
            minX = std::min(minX, tile.first); maxX = std::max(maxX, tile.first);
            minZ = std::min(minZ, tile.second); maxZ = std::max(maxZ, tile.second);
        }
    }
    const UINT size = static_cast<UINT>(std::max(maxX - minX, maxZ - minZ) + 1);
    if (size > D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION)
        throw std::runtime_error("Wake page table exceeds D3D11 dimensions.");
    if (size != resources.pageSize)
    {
        resources.pageTable.Reset(); resources.pageSrv.Reset();
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = desc.Height = size; desc.MipLevels = desc.ArraySize = 1;
        desc.Format = DXGI_FORMAT_R32_UINT; desc.SampleDesc.Count = 1;
        desc.Usage = D3D11_USAGE_DEFAULT; desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        ThrowIfFailed(g_renderer.device->CreateTexture2D(&desc, nullptr, &resources.pageTable), "Wake page table creation failed.");
        ThrowIfFailed(g_renderer.device->CreateShaderResourceView(resources.pageTable.Get(), nullptr, &resources.pageSrv), "Wake page table SRV creation failed.");
        resources.pageSize = size;
    }
    // Bound retained CPU scratch to 256 KiB. Larger tables keep the original
    // temporary allocation. Rebuild every texel, including zero holes.
    const size_t pageCount = static_cast<size_t>(size) * size;
    const bool reusePages = optimizeSmallTilePreparation && pageCount <= 64 * 1024;
    std::vector<uint32_t> localPages(reusePages ? 0 : pageCount, 0);
    auto& pages = reusePages ? resources.pageUpload : localPages;
    if (reusePages)
    {
        // Construct at the requested size when growing; vector::assign can
        // otherwise geometrically over-allocate past the retained limit.
        if (pageCount > pages.capacity()) std::vector<uint32_t>(pageCount, 0).swap(pages);
        else pages.assign(pageCount, 0);
    }
    for (size_t i = 0; i < resources.tiles.size(); ++i)
        pages[(resources.tiles[i].second - minZ) * size + resources.tiles[i].first - minX] = static_cast<uint32_t>(i + 1);
    g_renderer.context->UpdateSubresource(resources.pageTable.Get(), 0, nullptr, pages.data(), size * sizeof(uint32_t), 0);
    resources.farMap.extent = size * 128.0f;
    resources.farMap.center = {minX * 128.0f + resources.farMap.extent * 0.5f,
        minZ * 128.0f + resources.farMap.extent * 0.5f};
}

inline void Initialize()
{
    if (resources.vs) return;
    const char* shader = PirateRender::kNearWakeShaderSource;
    const auto vs = CompileShader(shader, "VSMain", "vs_5_0");
    const auto ps = CompileShader(shader, "PSMain", "ps_5_0");
    ThrowIfFailed(g_renderer.device->CreateVertexShader(vs->GetBufferPointer(), vs->GetBufferSize(), nullptr, &resources.vs), "Wake VS creation failed.");
    ThrowIfFailed(g_renderer.device->CreatePixelShader(ps->GetBufferPointer(), ps->GetBufferSize(), nullptr, &resources.ps), "Wake PS creation failed.");
    D3D11_BUFFER_DESC cb{};
    cb.ByteWidth = sizeof(MapConstants); cb.Usage = D3D11_USAGE_DEFAULT; cb.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    ThrowIfFailed(g_renderer.device->CreateBuffer(&cb, nullptr, &resources.constants), "Wake constants creation failed.");
    D3D11_BLEND_DESC blend{};
    blend.RenderTarget[0].BlendEnable = TRUE;
    blend.RenderTarget[0].SrcBlend = blend.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
    blend.RenderTarget[0].DestBlend = blend.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE;
    blend.RenderTarget[0].BlendOp = blend.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    blend.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    ThrowIfFailed(g_renderer.device->CreateBlendState(&blend, &resources.blend), "Wake blend creation failed.");
    D3D11_RASTERIZER_DESC raster{};
    raster.FillMode = D3D11_FILL_SOLID; raster.CullMode = D3D11_CULL_NONE; raster.DepthClipEnable = TRUE;
    ThrowIfFailed(g_renderer.device->CreateRasterizerState(&raster, &resources.raster), "Wake rasterizer creation failed.");
}

inline InstanceBounds BoundsForInstance(const Instance& p)
{
    // Bound the VS quad, not just the smaller PS ellipse. Do not assume the
    // supplied direction is normalized: use precisely the VS basis lengths.
    const double x = p.centerAxes.x, z = p.centerAxes.y;
    const double along = std::abs(static_cast<double>(p.centerAxes.z));
    const double across = std::abs(static_cast<double>(p.centerAxes.w));
    const double dx = std::abs(static_cast<double>(p.directionAge.x));
    const double dz = std::abs(static_cast<double>(p.directionAge.y));
    const double halfX = dx * along + dz * across;
    const double halfZ = dz * along + dx * across;
    // Outward padding covers float VS multiply/add rounding at world scale.
    // Map overlap below additionally retains a whole raster texel at edges.
    constexpr double floatEpsilon = 1.1920928955078125e-7;
    const double padX = (std::abs(x) + halfX + 1.0) * (16.0 * floatEpsilon);
    const double padZ = (std::abs(z) + halfZ + 1.0) * (16.0 * floatEpsilon);
    return {x - halfX - padX, z - halfZ - padZ,
        x + halfX + padX, z + halfZ + padZ};
}

inline InstanceBounds MapSelectionBounds(const Map& map)
{
    const double halfExtent = static_cast<double>(map.extent) * 0.5;
    const double guard = static_cast<double>(map.extent) / map.resolution +
        (std::abs(static_cast<double>(map.center.x)) +
            std::abs(static_cast<double>(map.center.y)) + halfExtent + 1.0) *
            (16.0 * 1.1920928955078125e-7);
    const double minX = map.center.x - halfExtent - guard;
    const double maxX = map.center.x + halfExtent + guard;
    const double minZ = map.center.y - halfExtent - guard;
    const double maxZ = map.center.y + halfExtent + guard;
    return {minX, minZ, maxX, maxZ};
}

// Use the same geometry for selection and drawing, including each tile's halo.
inline Map FarTileMap(size_t i)
{
    Map map;
    map.resolution = 258;
    map.extent = 129.0f;
    map.center = {resources.tiles[i].first * 128.0f + 64,
        resources.tiles[i].second * 128.0f + 64};
    map.rtv = resources.tileTargets[i];
    return map;
}

inline bool BoundsOverlap(const InstanceBounds& a, const InstanceBounds& b)
{
    return !(a.maxX < b.minX || a.minX > b.maxX || a.maxZ < b.minZ || a.minZ > b.maxZ);
}

inline bool NearOnlyFarCullBounds(InstanceBounds& bounds)
{
    const auto& nearMap = resources.nearMap;
    // SampleRebuiltWakeLookup reads no far texture at nearWeight == 1:
    // max(abs(nearUv - .5)) <= .36. Keep the complete raster quad, not
    // merely its centre, inside that region. Two metres cover the 0.5 m
    // far texel's raster/filter footprint plus the one-texel tile halo.
    // Additional world-scale padding covers float address/VS rounding.
    // Changed layouts and non-finite coordinates conservatively retain work.
    if (!cullFarCoveredByNear || nearMap.extent != 128.0f || nearMap.resolution != 512 ||
        resources.farMap.resolution != 258 ||
        !std::isfinite(nearMap.center.x) || !std::isfinite(nearMap.center.y)) return false;
    const double coordinateScale = std::abs(static_cast<double>(nearMap.center.x)) +
        std::abs(static_cast<double>(nearMap.center.y)) + nearMap.extent + 1.0;
    const double core = static_cast<double>(nearMap.extent) * 0.36 - 2.0 -
        coordinateScale * (64.0 * 1.1920928955078125e-7);
    if (core <= 0.0) return false;
    bounds = {nearMap.center.x - core, nearMap.center.y - core,
        nearMap.center.x + core, nearMap.center.y + core};
    return true;
}

// Existing tile order is spatial (x, then z). A balanced hierarchy rejects
// whole ranges without visiting their leaves; leaf bounds are identical to
// the previous per-map selection, including halo and rounding guards.
inline size_t BuildTileIndex(size_t begin, size_t end)
{
    const size_t index = resources.tileIndex.size();
    resources.tileIndex.push_back({});
    TileIndexNode node{};
    node.begin = begin;
    node.end = end;
    if (end - begin == 1)
        node.bounds = MapSelectionBounds(FarTileMap(begin));
    else
    {
        const size_t middle = begin + (end - begin) / 2;
        node.left = BuildTileIndex(begin, middle);
        node.right = BuildTileIndex(middle, end);
        const auto& a = resources.tileIndex[node.left].bounds;
        const auto& b = resources.tileIndex[node.right].bounds;
        node.bounds = {std::min(a.minX, b.minX), std::min(a.minZ, b.minZ),
            std::max(a.maxX, b.maxX), std::max(a.maxZ, b.maxZ)};
    }
    resources.tileIndex[index] = node;
    return index;
}

inline void AppendTileIndex(size_t tile, uint32_t instance, size_t& total, bool coveredByNear)
{
    if (coveredByNear)
    {
        if (resources.frameDetails.observed) ++resources.frameDetails.farCoreSkippedSubmissions;
        return;
    }
    if (total >= static_cast<size_t>(0xffffffffu) / sizeof(uint32_t))
        throw std::runtime_error("Wake index buffer exceeds D3D11 buffer size; no sources discarded.");
    resources.tileIndices[tile].push_back(instance);
    ++total;
}

inline void AssignTileIndex(size_t nodeIndex, uint32_t instance, bool finite, size_t& total, bool coveredByNear)
{
    const auto& node = resources.tileIndex[nodeIndex];
    const bool leaf = node.end - node.begin == 1;
    if (leaf) ++resources.indexLeafChecks;
    // Non-finite instances follow the former fail-open rule at every level.
    if (finite && !BoundsOverlap(resources.bounds[instance], node.bounds)) return;
    if (leaf)
    {
        AppendTileIndex(node.begin, instance, total, coveredByNear);
        return;
    }
    AssignTileIndex(node.left, instance, finite, total, coveredByNear);
    AssignTileIndex(node.right, instance, finite, total, coveredByNear);
}

inline void BuildMapIndices()
{
    if (resources.upload.size() > static_cast<size_t>(0xffffffffu) / sizeof(Instance))
        throw std::runtime_error("Wake history buffer exceeds D3D11 buffer size; no sources discarded.");
    resources.mapIndices.clear();
    resources.tileRanges.clear();
    resources.tileIndex.clear();
    resources.tileIndices.resize(resources.tiles.size());
    for (auto& indices : resources.tileIndices) indices.clear();
    resources.indexLeafChecks = 0;
    // For up to four tiles, visit the same leaves in tile order without building
    // or traversing their parent hierarchy. Leaf bounds and per-map source order
    // remain identical; larger layouts retain the tree's broad-phase rejection.
    std::array<InstanceBounds, 4> directBounds{};
    const bool directTiles = optimizeSmallTilePreparation && resources.tiles.size() <= directBounds.size();
    if (directTiles)
    {
        for (size_t tile = 0; tile < resources.tiles.size(); ++tile)
            directBounds[tile] = MapSelectionBounds(FarTileMap(tile));
    }
    else if (!resources.tiles.empty()) BuildTileIndex(0, resources.tiles.size());
    const auto nearBounds = MapSelectionBounds(resources.nearMap);
    InstanceBounds nearOnlyBounds{};
    const bool hasNearOnlyBounds = NearOnlyFarCullBounds(nearOnlyBounds);
    size_t total = 0;
    // Outer loop remains in source order, preserving each map's FP16 blend order.
    for (size_t i = 0; i < resources.upload.size(); ++i)
    {
        const auto& b = resources.bounds[i];
        const bool finite = std::isfinite(b.minX) && std::isfinite(b.maxX) &&
            std::isfinite(b.minZ) && std::isfinite(b.maxZ);
        const bool coveredByNear = hasNearOnlyBounds && finite &&
            b.minX < b.maxX && b.minZ < b.maxZ &&
            b.minX > nearOnlyBounds.minX && b.maxX < nearOnlyBounds.maxX &&
            b.minZ > nearOnlyBounds.minZ && b.maxZ < nearOnlyBounds.maxZ;
        const auto skippedBefore = resources.frameDetails.farCoreSkippedSubmissions;
        ++resources.indexLeafChecks;
        if (!finite || BoundsOverlap(b, nearBounds))
        {
            if (total >= static_cast<size_t>(0xffffffffu) / sizeof(uint32_t))
                throw std::runtime_error("Wake index buffer exceeds D3D11 buffer size; no sources discarded.");
            resources.mapIndices.push_back(static_cast<uint32_t>(i));
            ++total;
        }
        if (directTiles)
        {
            for (size_t tile = 0; tile < resources.tiles.size(); ++tile)
            {
                ++resources.indexLeafChecks;
                if (!finite || BoundsOverlap(b, directBounds[tile]))
                    AppendTileIndex(tile, static_cast<uint32_t>(i), total, coveredByNear);
            }
        }
        else if (!resources.tileIndex.empty()) AssignTileIndex(0, static_cast<uint32_t>(i), finite, total, coveredByNear);
        if (resources.frameDetails.observed && resources.frameDetails.farCoreSkippedSubmissions != skippedBefore)
            ++resources.frameDetails.farCoreCulledInstances;
    }
    resources.nearRange = {0, static_cast<UINT>(resources.mapIndices.size())};
    if (total > resources.mapIndices.capacity())
        resources.mapIndices.reserve(std::max(total, std::min(
            static_cast<size_t>(0xffffffffu) / sizeof(uint32_t),
            resources.mapIndices.capacity() * 2 + 1024)));
    const UINT swimmerStart = static_cast<UINT>(resources.mapIndices.size());
    const auto swimmerBounds = MapSelectionBounds(resources.swimmerMap);
    for (size_t i = 0; resources.swimmerActive && i < resources.upload.size(); ++i)
        if (BoundsOverlap(resources.bounds[i], swimmerBounds))
        {
            if (total + resources.mapIndices.size() - swimmerStart >= static_cast<size_t>(0xffffffffu) / sizeof(uint32_t))
                throw std::runtime_error("Swimmer wake index buffer exceeds D3D11 limits; no history discarded.");
            resources.mapIndices.push_back(static_cast<uint32_t>(i));
        }
    resources.swimmerRange = {swimmerStart, static_cast<UINT>(resources.mapIndices.size()) - swimmerStart};
    for (size_t i = 0; i < resources.tiles.size(); ++i)
    {
        const auto& indices = resources.tileIndices[i];
        resources.tileRanges.push_back({static_cast<UINT>(resources.mapIndices.size()), static_cast<UINT>(indices.size())});
        resources.mapIndices.insert(resources.mapIndices.end(), indices.begin(), indices.end());
    }
}

inline bool MrtValueDomain(const XMFLOAT4& v)
{
    return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z)&&std::isfinite(v.w)&&
        std::abs(v.x)<=65536.0f&&std::abs(v.y)<=65536.0f&&
        std::abs(v.z)<=65536.0f&&std::abs(v.w)<=65536.0f;
}

// This test only picks a group of render targets. Compare the same 20
// components against the original inclusive limit in four-wide registers.
// Ordered bounds checks fail on NaN and both infinities as in the scalar test.
inline bool GroupDomain(const Instance& p)
{
    if(!Frame45::plan.on)
        return MrtValueDomain(p.centerAxes) && MrtValueDomain(p.directionAge) &&
            MrtValueDomain(p.material) && MrtValueDomain(p.wave) && MrtValueDomain(p.flow);
    const auto limit=XMVectorReplicate(65536.f);
    const auto valid=[&](const XMFLOAT4& v){
        return XMVectorLessOrEqual(XMVectorAbs(XMLoadFloat4(&v)),limit);
    };
    const auto left=XMVectorAndInt(valid(p.centerAxes),valid(p.directionAge));
    const auto right=XMVectorAndInt(valid(p.material),valid(p.wave));
    const auto all=XMVectorAndInt(XMVectorAndInt(left,right),valid(p.flow));
    const bool inside=XMVector4EqualInt(all,XMVectorTrueInt());
    return inside;
}

// In the signed tile range C++ truncation differs from floor by exactly
// one for non-integral negative values, including either side of zero.
inline int CellCoordinate(double value)
{
    if(!Frame45::plan.on)return static_cast<int>(std::floor(value));
    if(!(value>=-2147483648. && value<2147483647.))
        throw std::runtime_error("Wake tile exceeds the signed map range");
    const int truncated=static_cast<int>(value);
    const int result=truncated-int(double(truncated)>value);
    return result;
}
inline uint8_t MrtOutputGroups(const Instance& p)
{
    // The original shader remains authoritative. Unusual or unsafe inputs
    // retain the complete original draw, rather than guessing an output mask.
    if(!GroupDomain(p)||
       p.centerAxes.z<.0001f||p.centerAxes.w<.0001f||p.directionAge.w<.0001f||
       p.directionAge.z<0||p.directionAge.z>=p.directionAge.w)return 0;
    const float kind=p.wave.x;
    if(kind==-3.0f)return 1; // Original x < -2.5: translating ridge, target 0.
    if(kind==-2.0f)return p.wave.z>=.0001f?3:0; // Radial: targets 0 and 1/2/3.
    if(kind==-1.0f)return p.wave.w>=.0001f&&p.wave.y>=0&&p.material.y>=0&&
        p.material.z>=0&&p.flow.w>=0?1:0; // Sweep: targets 0/4.
    if(kind>0)return 1; // Ordinary wave: target 0.
    if(kind==0)return 2; // Ordinary foam: targets 1/2/3.
    return 0; // Unknown sentinels use the original full-MRT draw.
}
inline bool MrtMapDomain(const Map& map)
{
    return std::isfinite(map.center.x)&&std::isfinite(map.center.y)&&
        std::abs(map.center.x)<=65536.0f&&std::abs(map.center.y)<=65536.0f&&
        std::isfinite(map.extent)&&map.extent>=.0001f&&map.extent<=65536.0f&&map.resolution>0;
}
inline void BuildMrtGroups()
{
    resources.mrtNear={};resources.mrtSwimmer={};
    resources.mrtTiles.clear();
    if(!resources.frameDetails.mrtSplitEnabled)return;
    resources.mrtTiles.resize(resources.tiles.size());
    if(!resources.mrtAppendMasksEnabled) {
        resources.mrtMasks.resize(resources.upload.size());
        for(size_t i=0;i<resources.upload.size();++i)
            resources.mrtMasks[i]=MrtOutputGroups(resources.upload[i]);
    } else if(resources.mrtMasks.size()!=resources.upload.size()) {
        throw std::runtime_error("Wake MRT masks escaped the final instance stream.");
    }
    if(resources.frameDetails.observed) {
        resources.frameDetails.mrtClassifications=resources.upload.size();
        resources.frameDetails.mrtMaskCapacity=resources.mrtMasks.capacity();
    }
    resources.mrtGroupedIndices.clear();
    resources.mrtGroupedIndices.reserve(resources.mapIndices.size());
    constexpr size_t maximum=static_cast<size_t>(0xffffffffu)/sizeof(uint32_t);
    const auto append=[&](uint32_t index){
        if(resources.mrtGroupedIndices.size()>=maximum)
            throw std::runtime_error("Grouped wake index buffer exceeds D3D11 limits; no sources discarded.");
        resources.mrtGroupedIndices.push_back(index);
    };
    const auto group=[&](const Map& map,MapRange& range,MrtMapRanges& groups){
        const size_t first=range.first,count=range.count;
        if(first>resources.mapIndices.size()||count>resources.mapIndices.size()-first)
            throw std::runtime_error("Wake map range escaped the original index buffer.");
        bool safe=MrtMapDomain(map);
        size_t waveCount=0,surfaceCount=0;
        for(size_t j=0;safe&&j<count;++j){
            const uint32_t index=resources.mapIndices[first+j];
            safe=index<resources.mrtMasks.size()&&resources.mrtMasks[index]!=0;
            if(safe){
                const uint8_t mask=resources.mrtMasks[index];
                waveCount+=(mask&1)!=0;surfaceCount+=(mask&2)!=0;
            }
        }
        const size_t destination=resources.mrtGroupedIndices.size();
        if(!safe){
            // One unsafe instance falls back the ENTIRE map, preserving all
            // original zero/nonzero writes and their original source order.
            for(size_t j=0;j<count;++j)append(resources.mapIndices[first+j]);
            range.first=static_cast<UINT>(destination);return;
        }
        // Count during the safety pass, then scatter once in original order.
        // Radial packets enter both ranges without changing either RT's order.
        if(waveCount>maximum||surfaceCount>maximum-waveCount||
           destination>maximum-(waveCount+surfaceCount))
            throw std::runtime_error("Grouped wake index buffer exceeds D3D11 limits; no sources discarded.");
        const size_t surfaceStart=destination+waveCount;
        resources.mrtGroupedIndices.resize(surfaceStart+surfaceCount);
        groups.grouped=true;
        groups.wave={static_cast<UINT>(destination),static_cast<UINT>(waveCount)};
        groups.surface={static_cast<UINT>(surfaceStart),static_cast<UINT>(surfaceCount)};
        size_t waveCursor=destination,surfaceCursor=surfaceStart;
        for(size_t j=0;j<count;++j){
            const uint32_t index=resources.mapIndices[first+j];
            const uint8_t mask=resources.mrtMasks[index];
            if(mask&1)resources.mrtGroupedIndices[waveCursor++]=index;
            if(mask&2)resources.mrtGroupedIndices[surfaceCursor++]=index;
        }
        // count stays the logical original particle count. The actual GPU
        // submission count includes radial instances drawn into both groups.
        range.first=static_cast<UINT>(destination);
    };
    group(resources.nearMap,resources.nearRange,resources.mrtNear);
    if(resources.swimmerActive)group(resources.swimmerMap,resources.swimmerRange,resources.mrtSwimmer);
    for(size_t i=0;i<resources.tiles.size();++i){
        const Map map=FarTileMap(i);
        group(map,resources.tileRanges[i],resources.mrtTiles[i]);
    }
    resources.mapIndices.swap(resources.mrtGroupedIndices);
}

template<typename T>
inline void UploadStructuredBuffer(const std::vector<T>& data, size_t& capacity,
    ComPtr<ID3D11Buffer>& buffer, ComPtr<ID3D11ShaderResourceView>& view)
{
    if (data.empty()) return;
    const size_t maxElements = static_cast<size_t>(0xffffffffu) / sizeof(T);
    if (data.size() > maxElements)
        throw std::runtime_error("Wake buffer exceeds D3D11 buffer size; no sources discarded.");
    if (data.size() > capacity)
    {
        const size_t newCapacity = std::max(data.size(), std::min(maxElements, capacity * 2 + 1024));
        const size_t bytes = newCapacity * sizeof(T);
        ComPtr<ID3D11Buffer> newBuffer;
        ComPtr<ID3D11ShaderResourceView> newView;
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = static_cast<UINT>(bytes);
        desc.Usage = D3D11_USAGE_DYNAMIC;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
        desc.StructureByteStride = sizeof(T);
        ThrowIfFailed(g_renderer.device->CreateBuffer(&desc, nullptr, &newBuffer), "Wake buffer allocation failed.");
        D3D11_SHADER_RESOURCE_VIEW_DESC srv{};
        srv.Format = DXGI_FORMAT_UNKNOWN; srv.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
        srv.Buffer.NumElements = static_cast<UINT>(newCapacity);
        ThrowIfFailed(g_renderer.device->CreateShaderResourceView(newBuffer.Get(), &srv, &newView), "Wake buffer SRV creation failed.");
        buffer = newBuffer;
        view = newView;
        capacity = newCapacity;
    }
    D3D11_MAPPED_SUBRESOURCE mapped{};
    ThrowIfFailed(g_renderer.context->Map(buffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped), "Wake buffer upload failed.");
    std::memcpy(mapped.pData, data.data(), data.size() * sizeof(T));
    g_renderer.context->Unmap(buffer.Get(), 0);
    ++resources.bufferUploads;
    resources.uploadedBytes += data.size() * sizeof(T);
}

inline void DrawMap(Map& map, MapRange range)
{
    const float zero[4] = {};
    ID3D11RenderTargetView* targets[5] = {};
    for (size_t i = 0; i < map.rtv.size(); ++i)
    {
        targets[i] = map.rtv[i].Get();
        g_renderer.context->ClearRenderTargetView(targets[i], zero);
    }
    g_renderer.context->OMSetRenderTargets(5, targets, nullptr);
    D3D11_VIEWPORT viewport{0, 0, static_cast<float>(map.resolution), static_cast<float>(map.resolution), 0, 1};
    g_renderer.context->RSSetViewports(1, &viewport);
    MapConstants params{};
    params.params = {map.center.x, map.center.y, 1.0f / map.extent, 1.0f / map.resolution};
    params.indexOffset = range.first;
    g_renderer.context->UpdateSubresource(resources.constants.Get(), 0, nullptr, &params, 0, 0);
    ID3D11Buffer* cb = resources.constants.Get();
    g_renderer.context->VSSetConstantBuffers(0, 1, &cb);
    if (range.count > 0)
    {
        // SV_InstanceID starts at zero; the integer CB offset selects this map.
        g_renderer.context->DrawInstanced(6, range.count, 0, 0);
        resources.submittedInstances += range.count;
        ++resources.drawCalls;
    }
    g_renderer.context->OMSetRenderTargets(0, nullptr, nullptr);
}

inline void DrawMapWithMrtGroups(Map& map,MapRange original,const MrtMapRanges& groups)
{
    auto& details=resources.frameDetails;
    if(!groups.grouped){
        DrawMap(map,original);
        if(details.observed&&original.count){
            details.mrtBaselineInstances+=original.count;
            details.mrtActualDrawInstances+=original.count;
            if(details.mrtSplitEnabled)++details.mrtFallbackMaps;
        }
        return;
    }
    // All five original caches are cleared once, even if one group is empty.
    // Fixed SV_TARGET slots stay fixed; null slots perform no target writes.
    const float zero[4]={};
    ID3D11RenderTargetView* targets[5]={};
    for(size_t i=0;i<map.rtv.size();++i){
        targets[i]=map.rtv[i].Get();
        g_renderer.context->ClearRenderTargetView(targets[i],zero);
    }
    D3D11_VIEWPORT viewport{0,0,static_cast<float>(map.resolution),static_cast<float>(map.resolution),0,1};
    g_renderer.context->RSSetViewports(1,&viewport);
    MapConstants params{};
    params.params={map.center.x,map.center.y,1.0f/map.extent,1.0f/map.resolution};
    ID3D11Buffer* cb=resources.constants.Get();
    g_renderer.context->VSSetConstantBuffers(0,1,&cb);
    const auto draw=[&](MapRange range,bool wave){
        if(!range.count)return;
        ID3D11RenderTargetView* selected[5]={wave?targets[0]:nullptr,wave?nullptr:targets[1],
            wave?nullptr:targets[2],wave?nullptr:targets[3],wave?targets[4]:nullptr};
        g_renderer.context->OMSetRenderTargets(5,selected,nullptr);
        params.indexOffset=range.first;
        g_renderer.context->UpdateSubresource(resources.constants.Get(),0,nullptr,&params,0,0);
        g_renderer.context->DrawInstanced(6,range.count,0,0);
        resources.submittedInstances+=range.count;++resources.drawCalls;
        if(details.observed){
            if(wave)details.mrtWaveInstances+=range.count;
            else details.mrtSurfaceInstances+=range.count;
            details.mrtActualDrawInstances+=range.count;
        }
    };
    // Within each target, every contributing index retains its original
    // relative order. Radial packets contribute separately to both groups.
    draw(groups.wave,true);draw(groups.surface,false);
    if(details.observed&&original.count){
        ++details.mrtGroupedMaps;
        details.mrtRadialDuplicateInstances+=uint64_t(groups.wave.count)+groups.surface.count-original.count;
    }
    // Same postcondition as the original DrawMap; the caller restores the
    // blend state at the end of the wake pass exactly as before.
    g_renderer.context->OMSetRenderTargets(0,nullptr,nullptr);
}

inline void DrawTiles()
{
    // Every tile has a one-texel halo. The halo is reconstructed from the same
    // particles, so bilinear filtering is continuous across array slices.
    for (size_t i = 0; i < resources.tiles.size(); ++i)
    {
        Map tileMap = FarTileMap(i);
        DrawMapWithMrtGroups(tileMap,resources.tileRanges[i],
            i<resources.mrtTiles.size()?resources.mrtTiles[i]:MrtMapRanges{});
    }
}

inline void AppendWaveInstance(const Instance& instance)
{
    resources.upload.push_back(instance);
    if(resources.mrtSplitEnabled&&resources.mrtAppendMasksEnabled)
        resources.mrtMasks.push_back(MrtOutputGroups(instance));
    const InstanceBounds bounds = BoundsForInstance(instance);
    resources.bounds.push_back(bounds);
    // Generate sparse tiles from the same rotated-quad AABB used by the
    // per-tile selector. The former circumscribed circle became especially
    // wasteful for long, narrow packets and created tiles the quad could
    // never touch. Keep the 0.5 m halo on every tile boundary.
    const int minZ=CellCoordinate((bounds.minZ-.5)/128.);
    const int maxZ=CellCoordinate((bounds.maxZ+.5)/128.);
    const int minX=CellCoordinate((bounds.minX-.5)/128.);
    const int maxX=CellCoordinate((bounds.maxX+.5)/128.);
    for(int z=minZ;z<=maxZ;++z)
        for(int x=minX;x<=maxX;++x)
        {
            ++resources.tileCandidateVisits;
            if(!deduplicateTiles){resources.tiles.emplace_back(x,z);continue;}
            // Both signed coordinates retain all 32 bits. Hash collisions are
            // resolved by key equality; final tile order is still sorted below.
            const uint64_t key=(uint64_t(uint32_t(x))<<32)|uint32_t(z);
            const bool inserted = resources.smallTileDedupEnabled
                ? resources.smallTileMembership.Insert(key, resources.tileMembership)
                : resources.tileMembership.insert(key).second;
            if(inserted)resources.tiles.emplace_back(x,z);
            else ++resources.tileDuplicateVisits;
        }
}

inline bool Update(bool visibleWater, bool observeDetails = false)
{
    resources.frameDetails = {};
    resources.frameDetails.islandInteractionObserved=true;
    resources.frameDetails.islandInteractionIgnored=ignoreIslandInteraction;
    resources.frameDetails.mrtSplitObserved=true;
    resources.frameDetails.mrtSplitEnabled=mrtSplitEnabled;
    resources.frameDetails.mrtAppendMasksEnabled=mrtAppendMasksEnabled;
    resources.tileCandidateVisits=resources.tileDuplicateVisits=0;
    if (!g_game.debugShipWakeWaveFieldEnabled || !ShipWake::Supported())
    { resources.active = false; resources.swimmerActive = false; return false; }
    if (!visibleWater) return false;
    const bool suppressStormTrails = ShipWake::StormTrailsSuppressed(g_game);
    if (!forceComparisonRebuild && resources.revision == ShipWake::state.revision &&
        resources.stormTrailsSuppressed == suppressStormTrails &&
        resources.farCoreCullEnabled == cullFarCoveredByNear &&
        resources.smallTileDedupEnabled == smallTileDedupEnabled &&
        resources.mrtAppendMasksEnabled == mrtAppendMasksEnabled &&
        resources.mrtSplitEnabled == mrtSplitEnabled &&
        resources.segmentedSweepWake == segmentedSweepWake && resources.nearMap.texture[0]) return false;
    auto& details = resources.frameDetails;
    details.observed = observeDetails;
    details.farCoreCullEnabled = cullFarCoveredByNear;
    using Clock = std::chrono::steady_clock;
    const auto particleStart = observeDetails ? Clock::now() : Clock::time_point{};
    resources.stormTrailsSuppressed = suppressStormTrails;
    resources.farCoreCullEnabled = cullFarCoveredByNear;
    resources.smallTileDedupEnabled = smallTileDedupEnabled;
    resources.mrtSplitEnabled=details.mrtSplitEnabled;
    resources.mrtAppendMasksEnabled=details.mrtAppendMasksEnabled;
    resources.segmentedSweepWake = segmentedSweepWake;
    resources.upload.clear();
    if(resources.mrtAppendMasksEnabled) {
        resources.mrtMasks.clear();
        // Reuse the previous upload high-water capacity; no resize/zero-fill
        // pass is needed, and first-growth work remains inside particlesMs.
        if(resources.mrtSplitEnabled)resources.mrtMasks.reserve(resources.upload.capacity());
    }
    resources.bounds.clear();
    resources.tiles.clear();
    if(deduplicateTiles)resources.smallTileMembership.Reset(resources.tileMembership);
    resources.activeParticles = 0;
    resources.swimmerActive = false;
    const auto& state = ShipWake::state;
    // Wrap both phases in double precision to protect the wake map's instance
    // bounds for long sessions. The rates are -dot(drift, axis) in the shader.
    constexpr double fullTurn = 6.28318530717958647692;
    const XMFLOAT2 sweepPhase = segmentedSweepWake ? XMFLOAT2{
        static_cast<float>(std::remainder(-0.1124 * state.time, fullTurn)),
        static_cast<float>(std::remainder(0.9176 * state.time, fullTurn))} : XMFLOAT2{};
    // Hull edges from one emission substep share their exact float age.
    // Keep each decay law separate when foam, waves and sweeps are interleaved.
    struct AgeDecay
    {
        float age = -1.0f, drift = 0.0f, driftIntegral = 0.0f, energy = 0.0f, sweep = 0.0f;
    };
    AgeDecay foamDecay, waveDecay, sweepAgeDecay;
    for (const auto& p : state.particles)
    {
        if (observeDetails) ++details.visited;
        // Also filter a frozen/paused history immediately on a UI/weather
        // transition. Never submit retained ship trails into a storm cache.
        if (suppressStormTrails && ShipWake::IsShipTrail(p))
        { if (observeDetails) ++details.suppressed; continue; }
        const float age = static_cast<float>(std::max(0.0, state.time - p.born));
        if (age >= p.life) { if (observeDetails) ++details.expired; continue; }
        if (p.source == SwimmerWater::kSource) resources.swimmerActive = true;
        ++resources.activeParticles;
        if (p.radialSpeed > 0.0f)
        {
            // Reuse the continuous radial wave kernel, at swimmer scale.
            // It writes displacement and slope only: no explosion or foam emission.
            ShipWake::ExplosionWave ring;
            ring.origin = p.origin; ring.radius = p.radius; ring.width = p.width;
            ring.speed = p.radialSpeed; ring.life = p.life;
            const XMFLOAT2 center{p.origin.x+state.currentOffset.x,p.origin.y+state.currentOffset.y};
            ring.amplitude = p.energy*kWaveDisplacementGain;
            const auto f = ShipWake::EvaluateExplosionWave(ring,age);
            if (f.amplitude <= 0.0f) { if (observeDetails) ++details.zeroContribution; continue; }
            Instance instance;
            const float extent = f.radius+f.width;
            instance.centerAxes = {f.center.x,f.center.y,extent,extent};
            instance.directionAge = {1.0f,0.0f,age,p.life};
            instance.wave = {-2.0f,f.radius,f.width,f.amplitude};
            instance.material = {f.amplitudeRate,0.0f,p.radialSpeed,0.10f};
            instance.flow = {state.current.x,state.current.y,0.0f,0.0f};
            AppendWaveInstance(instance);
            if (observeDetails) ++details.radial;
            continue;
        }
        if (ShipWake::ForwardWave::Applies(p))
        {
            const auto f=ShipWake::ForwardWave::Evaluate(state,p,age,kWaveDisplacementGain,0.0f,false);
            if(!f.valid) { if(observeDetails)++details.zeroContribution;continue; }
            Instance instance;
            instance.centerAxes={f.center.x,f.center.y,f.along,f.across};
            instance.directionAge={p.direction.x,p.direction.y,age,p.life};
            // Dedicated -3 mode: A/Adot, support expansion, centre velocity.
            // The ordinary wave/foam/sweep/radial layouts remain unchanged.
            instance.wave={-3.0f,f.amplitude,f.amplitudeRate,0};
            instance.material={f.alongRate,f.acrossRate,0,0};
            instance.flow={f.velocity.x,f.velocity.y,0,0};
            AppendWaveInstance(instance);
            if(observeDetails)++details.wave;
            continue;
        }
        const bool wave = p.wavelength > 0;
        const bool sweep = p.wavelength < 0;
        auto& decay = wave ? waveDecay : (sweep ? sweepAgeDecay : foamDecay);
        if (decay.age != age)
        {
            decay.age = age;
            decay.drift = std::exp(-age * 0.35f);
            decay.driftIntegral = (1 - decay.drift) / 0.35f;
            decay.energy = std::exp(-age * (wave ? 0.065f : 0.08f));
            if (sweep) decay.sweep = std::exp(-age * 0.90f);
        }
        const float driftDecay = decay.drift;
        const float driftIntegral = decay.driftIntegral;
        XMFLOAT2 center{p.origin.x + state.currentOffset.x + p.drift.x * driftIntegral,
            p.origin.y + state.currentOffset.y + p.drift.y * driftIntegral};
        const float k = p.waveNumber;
        const float omega = p.angularFrequency;
        const float groupSpeed = p.groupSpeed;
        const float sweepDecay = decay.sweep;
        const float sweepTravel = sweep ? (0.95f + p.aeration * 0.80f) * (1.0f - sweepDecay) : 0.0f;
        const float sweepSpeed = sweep ? (0.95f + p.aeration * 0.80f) * 0.90f * sweepDecay : 0.0f;
        const float sweepWidth = sweep ? 0.50f + p.aeration * 0.20f + age * 0.07f : 0.0f;
        center.x += p.direction.x * groupSpeed * age;
        center.y += p.direction.y * groupSpeed * age;
        const float along = p.radius + (sweep ? 0.0f : age * (wave ? groupSpeed * 0.16f : 0.045f + p.shear * 0.06f));
        const float across = p.width + (sweep ? sweepTravel + sweepWidth : age * (wave ? 0.18f : 0.035f));
        // Sweeps expand their bounds to contain moving crests, not their mass.
        const float expansion = sweep ? 1.0f : p.radius * p.width / (along * across);
        const float energy = p.energy * (wave ? std::sqrt(expansion) : expansion) *
            decay.energy * (wave ? kWaveDisplacementGain : 1.0f);
        if (energy == 0.0f) { if (observeDetails) ++details.zeroContribution; continue; }
        Instance instance;
        instance.centerAxes = {center.x, center.y, along, across};
        instance.directionAge = {p.direction.x, p.direction.y, age, p.life};
        if(!wave && !sweep && p.source==ShipWake::kPlaningFoamSource) {
            // Only the wide planing trail slows its fresh-white, filament and
            // residual morphology. Scale both clocks to preserve age/life and
            // the exact zero ending; transport, expansion and energy above
            // still use real time. Ship, entry and swimmer foam stay unchanged.
            constexpr float morphologyClockScale=2.0f/3.0f;
            instance.directionAge.z*=morphologyClockScale;
            instance.directionAge.w*=morphologyClockScale;
        }
        float materialEnergy = energy;
        // Strengthen only fresh surface foam carried by the ordinary ship wake.
        // The wave field, packet positions and expiry still use the original data.
        constexpr float freshSeconds = 1.35f;
        if (freshWakeFoam && !wave && !sweep && p.source == 0 && p.life == ShipWake::kFoamLifetime && age < freshSeconds)
        {
            const float t = age / freshSeconds;
            materialEnergy *= 1.0f + 0.65f * (1.0f - t * t * (3.0f - 2.0f * t));
        }
        instance.material = {materialEnergy, p.aeration, p.shear, p.seed};
        instance.wave = {sweep ? -1.0f : k, p.phase + (k * groupSpeed - omega) * age, energy, omega};
        if (sweep) instance.wave = {-1.0f, sweepTravel, sweepSpeed, sweepWidth};
        instance.flow = {state.current.x + p.drift.x * driftDecay,
            state.current.y + p.drift.y * driftDecay, p.radius, p.width};
        if (segmentedSweepWake && sweep && p.source == 0 && age > 0.85f)
        {
            // This sweep branch uses only flow.w and does not use the foam seed.
            instance.material.w = -1.0f;
            instance.flow.x = sweepPhase.x;
            instance.flow.y = sweepPhase.y;
        }
        AppendWaveInstance(instance);
        if (observeDetails)
        {
            if (wave) ++details.wave;
            else if (sweep) ++details.sweep;
            else ++details.foam;
        }
    }
    for (const ShipWake::ExplosionWave& wave : state.explosionWaves)
    {
        const float age = static_cast<float>(state.time - wave.born);
        if (age < 0.0f || age >= wave.life) continue;
        const auto f = ShipWake::EvaluateExplosionWave(wave, age);
        if (f.amplitude <= 0.0f) continue;
        Instance instance;
        const float extent = f.radius + f.width;
        instance.centerAxes = {f.center.x, f.center.y, extent, extent};
        instance.directionAge = {1.0f, 0.0f, age, wave.life};
        instance.wave = {-2.0f, f.radius, f.width, f.amplitude};
        instance.material = {f.amplitudeRate, wave.foam, wave.speed, 0.10f};
        // Birth coordinates/time are immutable event data. Rebuilding a map
        // never changes this foam pattern or re-rolls randomness per frame.
        const float foamSeed = static_cast<float>(std::fmod(std::abs(
            static_cast<double>(wave.origin.x) * 0.1031 + static_cast<double>(wave.origin.y) * 0.11369 +
            wave.born * 0.13787), 6.283185307179586));
        instance.flow = {state.current.x, state.current.y, foamSeed, 1.0f};
        AppendWaveInstance(instance);
        if (observeDetails) ++details.explosion;
        ++resources.activeParticles;
    }
    const auto particleEnd = observeDetails ? Clock::now() : Clock::time_point{};
    if (observeDetails) details.particlesMs = std::chrono::duration<double, std::milli>(particleEnd - particleStart).count();
    if (suppressStormTrails && resources.upload.empty())
    {
        // Consumers use active to disable all cache reads. Old textures may
        // stay allocated, but cannot leave a ghost trail; no maps/tiles upload
        // or MRT draws are needed. Blast/swimmer packets above still render.
        resources.active = false;
        resources.swimmerActive = false;
        resources.revision = state.revision;
        return false;
    }
    Initialize();
    auto& nearMap = resources.nearMap;
    const auto pose = ShipWake::PlayerPose();
    const XMFLOAT3 focus = PirateControlledCreature::OwnsPlayer()
        ? PirateControlledCreature::FocusPosition() : pose.p;
    nearMap.center = {std::floor(focus.x * 4) * 0.25f, std::floor(focus.z * 4) * 0.25f};
    nearMap.extent = 128;
    MakeMap(nearMap, 512);
    auto& swimmerMap = resources.swimmerMap;
    // Reconstruct the same full history: the shader blends caches, never adds duplicates.
    swimmerMap.extent = 16.0f;
    swimmerMap.center = {std::floor(g_game.captainPosition.x*32)*0.03125f,
        std::floor(g_game.captainPosition.z*32)*0.03125f};
    if (resources.swimmerActive) MakeMap(swimmerMap, 512);
    std::sort(resources.tiles.begin(), resources.tiles.end());
    if (!deduplicateTiles)
    {
        resources.tiles.erase(std::unique(resources.tiles.begin(), resources.tiles.end()), resources.tiles.end());
        resources.tileDuplicateVisits = resources.tileCandidateVisits - resources.tiles.size();
    }
    MakeFarTiles();
    UpdatePageTable();
    const auto indexStart = std::chrono::steady_clock::now();
    if (observeDetails) details.mapsMs = std::chrono::duration<double, std::milli>(indexStart - particleEnd).count();
    BuildMapIndices();
    const auto spatialIndexEnd = observeDetails ? Clock::now() : Clock::time_point{};
    BuildMrtGroups();
    const auto indexEnd = std::chrono::steady_clock::now();
    resources.indexCpuMs = std::chrono::duration<float, std::milli>(indexEnd - indexStart).count();
    if (observeDetails) {
        details.indicesMs = std::chrono::duration<double, std::milli>(indexEnd - indexStart).count();
        details.spatialIndexMs = std::chrono::duration<double, std::milli>(spatialIndexEnd - indexStart).count();
        details.mrtGroupMs = std::chrono::duration<double, std::milli>(indexEnd - spatialIndexEnd).count();
    }
    const bool uploadTiming = observeDetails && BeginOceanGpuSpan(OceanGpuPass::WakeBufferUpload);
    UploadStructuredBuffer(resources.upload, resources.capacity, resources.instances, resources.instanceSrv);
    UploadStructuredBuffer(resources.mapIndices, resources.indexCapacity, resources.indices, resources.indexSrv);
    if (uploadTiming) EndOceanGpuSpan(OceanGpuPass::WakeBufferUpload);
    const auto uploadEnd = observeDetails ? Clock::now() : Clock::time_point{};
    if (observeDetails) details.uploadMs = std::chrono::duration<double, std::milli>(uploadEnd - indexEnd).count();
    const bool drawTiming = observeDetails && BeginOceanGpuSpan(OceanGpuPass::WakeMapDraw);
    g_renderer.context->HSSetShader(nullptr, nullptr, 0);
    g_renderer.context->DSSetShader(nullptr, nullptr, 0);
    g_renderer.context->GSSetShader(nullptr, nullptr, 0);
    g_renderer.context->IASetInputLayout(nullptr);
    g_renderer.context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    g_renderer.context->VSSetShader(resources.vs.Get(), nullptr, 0);
    g_renderer.context->PSSetShader(resources.ps.Get(), nullptr, 0);
    g_renderer.context->RSSetState(resources.raster.Get());
    g_renderer.context->OMSetDepthStencilState(g_renderer.hudDepthState.Get(), 0);
    g_renderer.context->OMSetBlendState(resources.blend.Get(), nullptr, 0xffffffff);
    ID3D11ShaderResourceView* srvs[] = {resources.instanceSrv.Get(), resources.indexSrv.Get()};
    g_renderer.context->VSSetShaderResources(0, 2, srvs);
    const bool nearTiming = observeDetails && BeginOceanGpuSpan(OceanGpuPass::WakeNearMapDraw);
    DrawMapWithMrtGroups(nearMap,resources.nearRange,resources.mrtNear);
    if (nearTiming) EndOceanGpuSpan(OceanGpuPass::WakeNearMapDraw);
    const bool farTiming = observeDetails && !resources.tiles.empty() && BeginOceanGpuSpan(OceanGpuPass::WakeFarMapDraw);
    DrawTiles();
    if (farTiming) EndOceanGpuSpan(OceanGpuPass::WakeFarMapDraw);
    if (resources.swimmerActive)
    {
        const bool swimmerTiming = observeDetails && BeginOceanGpuSpan(OceanGpuPass::WakeSwimmerMapDraw);
        DrawMapWithMrtGroups(resources.swimmerMap,resources.swimmerRange,resources.mrtSwimmer);
        if (swimmerTiming) EndOceanGpuSpan(OceanGpuPass::WakeSwimmerMapDraw);
    }
    if (observeDetails)
    {
        details.nearSubmitted = resources.nearRange.count;
        for (const auto& range : resources.tileRanges) details.farSubmitted += range.count;
        details.swimmerSubmitted = resources.swimmerActive ? resources.swimmerRange.count : 0;
    }
    ID3D11ShaderResourceView* nullSrvs[] = {nullptr, nullptr};
    g_renderer.context->VSSetShaderResources(0, 2, nullSrvs);
    g_renderer.context->OMSetBlendState(nullptr, nullptr, 0xffffffff);
    if (drawTiming) EndOceanGpuSpan(OceanGpuPass::WakeMapDraw);
    if (observeDetails) details.drawMs = std::chrono::duration<double, std::milli>(Clock::now() - uploadEnd).count();
    resources.active = !resources.upload.empty();
    resources.revision = state.revision;
    return true;
}
} // namespace ShipWakeRender
