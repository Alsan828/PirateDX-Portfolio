#pragma once
#include "rendering/water/generated/pirate_goldenwake_coast_shader.generated.h"
#include <cstring>
#include <memory>
#include <new>
#include <cmath>
#include <iomanip>
#include <locale>
#include <optional>
#include <string>
#include <vector>
#include "resources/world/pirate_goldenwake_gwalk_original_cpu.h"
#include "rendering/town/pirate_render_goldenwake_gwalk_object_cpu65.h"
#include "rendering/town/pirate_render_goldenwake_gbuild_object_cpu66.h"
#include "rendering/town/pirate_render_goldenwake_gref_object_cpu67.h"
#include "resources/world/pirate_goldenwake_street_original_cpu.h"
#include "rendering/town/pirate_render_goldenwake_street_object_cpu64.h"
#include "resources/world/pirate_goldenwake_building_data.h"
#include "resources/world/pirate_goldenwake_building_instance_source_cpu76b.h"
#include "rendering/town/geometry/pirate_town_ground_visibility.h"
#include "rendering/town/geometry/pirate_town_vertex_index_reuse.h"
#include "rendering/town/geometry/pirate_town_solid_merge.h"
#include "rendering/effects/pirate_render_fire_volume_cpu.h"
#include "rendering/presentation/pirate_render_post_policy_original_cpu.h"

inline const int g_goldenwakeIndexReuseOverride = TownFeatureEnvironmentOverride(L"PIRATEDX_TOWN_GWALK_INDEX_REUSE");
inline bool GoldenwakeIndexReuseRequested()
{
    return TownFeatureRequested(g_goldenwakeIndexReuseOverride, g_townGameplayTestActive);
}

inline MeshIndexBinding ResolveMeshIndexBinding(const RenderMesh& mesh)
{
    if (mesh.goldenwakePerformanceIndexBuffer && GoldenwakeIndexReuseRequested() &&
        (TownPerformanceFeatureScope() || TownSeaViewGoldenwakeOptimizationScope()))
        return {mesh.goldenwakePerformanceIndexBuffer.Get(), DXGI_FORMAT_R16_UINT};
    return {mesh.indexBuffer.Get(), mesh.indexFormat};
}

// v4 composed with the approved buildings registered in buildings.gbuild. This instance
// participates in normal world streaming, movement, interactions and saves.
struct GoldenwakeWorldBuilding
{
    std::string id;
    std::string path;
    XMFLOAT3 position{};
    float yaw=0,scale=1;
    uint64_t signature=0;
    std::vector<RenderMesh> meshes;
    uint64_t meshOpeningBatchSignature=0;
    bool meshPerformancePrepared=false;
};
struct GoldenwakeWorldSolid
{
    XMFLOAT3 minimum{}, maximum{};
    bool walkStep = false;
};
struct GoldenwakeWorldCheckpoint
{
    std::string name;
    XMFLOAT3 feet{}; // Island-local runtime units; GWALK already baked the scale.
};
inline constexpr int kGoldenwakeHeightGridSize = 128;
struct GoldenwakeWorldTerrainCpuPreparation
{
    uint64_t geometryGeneration = 0;
    std::vector<TownVertexIndexReuse::Plan> indexPlans;
    std::vector<uint8_t> zeroSailFlags;
};

inline GoldenwakeGwalkOriginalCpuPrefix BuildGoldenwakeGwalkOriginalCpuPrefix(
    const std::vector<CpuMesh>& meshes,
    const std::vector<std::string>& names,
    const std::vector<uint8_t>& zeroSailFlags, uint64_t geometryGeneration)
{
    if (!geometryGeneration || meshes.empty() || meshes.size() != names.size() ||
        meshes.size() != zeroSailFlags.size())
        throw std::runtime_error("Goldenwake GWALK original CPU source is incomplete");
    GoldenwakeGwalkOriginalCpuPrefix result;
    result.geometryGeneration = geometryGeneration;
    result.rows.reserve(meshes.size());
    for (size_t ordinal = 0; ordinal < meshes.size(); ++ordinal)
    {
        const auto& mesh = meshes[ordinal];
        result.rows.push_back(DescribeGoldenwakeGwalkOriginalCpuRow(
            ordinal, names[ordinal], mesh.vertices.size(), mesh.indices.size(),
            [&mesh](size_t i) {
                const auto& p = mesh.vertices[i].position;
                return std::array<float, 3>{p.x, p.y, p.z};
            },
            [&mesh](size_t i) { return mesh.indices[i]; },
            zeroSailFlags[ordinal] != 0));
    }
    return result;
}
struct GoldenwakeWorldAsset
{
    bool loaded = false;
    // Native CPU collision/lighting preparation must match the actual GPU
    // scene, including a cached world whose disk files have since changed.
    std::filesystem::path gwalkSourcePath,gbuildSourcePath;
    uint64_t gwalkSourceSignature=0,gbuildSourceSignature=0;
    std::vector<CpuMesh> cpuMeshes;
    // Retained until the first terrain upload, so a formal scene can prepare
    // the complete CPU stream before asking either backend to create buffers.
    std::optional<GoldenwakeWorldTerrainCpuPreparation> terrainCpuPreparation;
    // Retained after DX11 consumes cpuMeshes; DX12 may independently place
    // the same original prefix but must prove its own live GPU resources.
    std::optional<GoldenwakeGwalkOriginalCpuPrefix> gwalkOriginalCpuPrefix;
    std::vector<std::string> chunkNames;
    std::vector<RenderMesh> meshes;
    std::vector<RenderMesh> streetMeshes; // Independent 8 m chunks; never building HLOD.
    // Device-free PTOWN part order and placement shared with native CSM.
    // DX11 uploads the same owned Asset before publishing this description.
    std::optional<PirateRender::GoldenwakeStreetOriginalCpuSource> streetOriginalCpuSource;
    // Canonical meshes retain their original VB/IB. Actual Performance draws
    // select these separately prepared buffers without changing the objects.
    std::vector<Microsoft::WRL::ComPtr<ID3D11Buffer>> aliasedIndexBuffers;
    std::vector<TownVertexIndexReuse::Statistics> indexReuseStats;
    bool indexReusePrepared = false;
    int indexReuseLastAuditedSelection = -1;
    uint32_t indexReuseLastAuditedSeed = 0;
    std::string indexReuseStatus = "not_prepared";
    double indexReusePrepareMs = 0;
    // Authoritative CPU GBUILD input; buildings below caches DX11 meshes by index.
    std::vector<PirateWorldData::GoldenwakeBuildingRecord> buildingRecords;
    std::vector<GoldenwakeWorldBuilding> buildings;
    std::vector<FireVolume> fireSources;
    // Native identity comes from the original GWFIRE reader before publication.
    std::filesystem::path fireSourcePath;
    uint64_t fireSourceSignature=0;
    std::vector<SceneTerrainTriangle> support;
    std::vector<GoldenwakeWorldSolid> boxes;
    size_t sourceSolidCount = 0;
    std::vector<GoldenwakeWorldCheckpoint> checkpoints;
    std::array<std::vector<uint32_t>, kGoldenwakeHeightGridSize * kGoldenwakeHeightGridSize> cells;
    std::array<float,512> coastRadii{};
    XMFLOAT3 minimum{1e20f,1e20f,1e20f}, maximum{-1e20f,-1e20f,-1e20f};
    XMFLOAT3 tavernPosition{};
    float tavernYaw = 0;
    uint64_t tavernSignature = 0;
};
// Preserve the original default-empty object even if the NEW shared control/storage allocation fails.
// Only ONE of these storages is ever selected/published; no geometry Read/clone is added.
inline GoldenwakeWorldAsset g_originalGoldenwakeAllocationFallbackCpu;
inline std::shared_ptr<GoldenwakeWorldAsset> MakeOriginalGoldenwakeWorldStorageOwnerCpu()
{
    try {return std::make_shared<GoldenwakeWorldAsset>();}
    catch(const std::bad_alloc&)
    {
        // Aliasing an empty owner is allocation-free. Default DX11 retains the original
        // empty-object/load behavior; native strong-source capture explicitly stays Missing.
        return std::shared_ptr<GoldenwakeWorldAsset>(
            std::shared_ptr<GoldenwakeWorldAsset>{},&g_originalGoldenwakeAllocationFallbackCpu);
    }
}
inline const std::shared_ptr<GoldenwakeWorldAsset> g_originalGoldenwakeWorldStorageOwnerCpu =
    MakeOriginalGoldenwakeWorldStorageOwnerCpu();
inline GoldenwakeWorldAsset& g_goldenwakeWorld = *g_originalGoldenwakeWorldStorageOwnerCpu;

// Opted in only by an ordinary DX11 NEW resource transaction. Native, LOAD,
// editor and direct test entries keep their existing complete preparation.
inline bool g_deferGoldenwakeBuildingModelsDx11 = false;
inline void EnqueueGoldenwakeBuildingModelsDx11(WorldIslandInstance& instance, size_t insertionOffset);
class DeferGoldenwakeBuildingModelsScopeDx11
{
public:
    explicit DeferGoldenwakeBuildingModelsScopeDx11(bool enabled)
        : previous_(g_deferGoldenwakeBuildingModelsDx11)
    { g_deferGoldenwakeBuildingModelsDx11 = enabled; }
    ~DeferGoldenwakeBuildingModelsScopeDx11()
    { g_deferGoldenwakeBuildingModelsDx11 = previous_; }
private:
    bool previous_;
};

// Raw terrain results only: no actor support, door state or continuity here.
// Successful world publication changes the generation, even if storage is reused.
inline uint64_t g_goldenwakeRawHeightGeneration = 0;
inline const bool g_goldenwakeRawHeightCacheEnabled = TownEnvironmentFlag(L"PIRATEDX_TOWN_RAW_HEIGHT_CACHE", true);
struct GoldenwakeRawHeightCache
{
    struct Entry { uint64_t key = 0; float height = 0; bool valid = false; };
    struct Bucket { std::array<Entry, 2> entries{}; unsigned next = 0; };
    std::array<Bucket, 64> buckets{};
    uint64_t generation = 0;

    void Reset(uint64_t value)
    {
        buckets = {};
        generation = value;
    }
    static uint64_t Key(float x, float z)
    {
        uint32_t xb = 0, zb = 0;
        static_assert(sizeof(xb) == sizeof(x), "Height cache requires binary32 coordinates");
        std::memcpy(&xb, &x, sizeof(xb));
        std::memcpy(&zb, &z, sizeof(zb));
        return (static_cast<uint64_t>(xb) << 32) | zb;
    }
    static size_t Index(uint64_t key)
    {
        key = (key ^ (key >> 33)) * 0xff51afd7ed558ccdULL;
        return static_cast<size_t>((key ^ (key >> 33)) & 63);
    }
    bool Find(uint64_t worldGeneration, uint64_t key, float& height)
    {
        if (generation != worldGeneration) Reset(worldGeneration);
        for (const auto& entry : buckets[Index(key)].entries)
            if (entry.valid && entry.key == key) { height = entry.height; return true; }
        return false;
    }
    void Store(uint64_t key, float height)
    {
        auto& bucket = buckets[Index(key)];
        bucket.entries[bucket.next] = {key, height, true};
        bucket.next ^= 1u;
    }
};
inline thread_local GoldenwakeRawHeightCache g_goldenwakeRawHeightCache;

// The scene predicate is shared, but each backend supplies its OWN resource
// readiness. A native CPU source must never set the DX11 runtime's loaded bit.
inline PirateRender::OriginalTownPostPolicyInputsCpu CaptureOriginalTownPostScenePolicyInputsCpu(
    std::optional<bool> lightingReady, bool independentLab)
{
    PirateRender::OriginalTownPostPolicyInputsCpu input;
    const auto& lighting = g_townWorldLighting;
    const int island = g_game.activeWorldIslandIndex;
    input.townTestActive = g_townGameplayTestActive;
    input.playing = g_game.flow == GameFlow::Playing;
    input.worldMap = g_game.scene == SceneKind::WorldMap;
    input.islandWalk = g_game.mode == PlayerMode::IslandWalk;
    input.activeIslandIndex = island;input.landedIslandIndex = g_game.landedIslandIndex;
    input.islandCount = g_game.islands.size();
    input.activeIslandGoldenwake = island >= 0 && static_cast<size_t>(island) < input.islandCount &&
        IsRebuiltGoldenwake(g_game.islands[static_cast<size_t>(island)]);
    input.goldenwakeWorldLoaded = g_goldenwakeWorld.loaded;
    input.worldLightingLoaded = lightingReady;input.worldLightingActive = lighting.active;
    input.worldSeed = g_game.worldSeed;input.worldLightingWorldSeed = lighting.worldSeed;
    input.worldLightingIslandIndex = lighting.islandIndex;input.independentShadowLab = independentLab;
    input.requestedShadowQuality = TownShadowRequestedQuality();
    input.townCloudPrecision = g_game.townCloudPrecision;
    return input;
}
inline bool TownQualityAppliesToCurrentGoldenwakeWithReadiness(bool lightingReady, bool independentLab)
{
    // The supplied bool remains this caller's own readiness. This shared CPU
    // predicate does not turn a native CPU package into a retired GPU owner.
    return *PirateRender::ResolveOriginalTownQualityAppliesCpu(
        CaptureOriginalTownPostScenePolicyInputsCpu(lightingReady, independentLab));
}
inline bool TownQualityAppliesToCurrentGoldenwake()
{
    return TownQualityAppliesToCurrentGoldenwakeWithReadiness(g_townWorldLighting.loaded, g_townShadowIndependentLab);
}

inline std::filesystem::path GoldenwakeWorldDataPath(const char* filename)
{
    // Resolve once: coastline shaders may request geometry before lab startup.
    // Explicit lab or main-menu candidate runs may read an isolated world.
    static const std::filesystem::path directory=[]()
    {
        if (TownWorldSourceOverrideEnabled())
        {
            std::vector<wchar_t> stage(32768);
            const DWORD count=GetEnvironmentVariableW(L"PIRATEDX_TOWN_WORLD_LIGHT_WORLD_DIR",stage.data(),static_cast<DWORD>(stage.size()));
            if (count>=stage.size()) throw std::runtime_error("Town light lab world directory is too long");
            if (count) return std::filesystem::absolute(std::filesystem::path(stage.data()));
        }
        return std::filesystem::u8path(ResolveCubeRigAssetPath(
            "assets/models/town_kit/goldenwake_island_rebuild/world/goldenwake_walk.gwalk")).parent_path();
    }();
    return directory/filename;
}

inline int GoldenwakeCell(float value, float minimum, float maximum)
{
    return std::clamp(static_cast<int>((value-minimum) / std::max(.001f,maximum-minimum) * kGoldenwakeHeightGridSize),0,kGoldenwakeHeightGridSize-1);
}

inline SceneTerrainTriangle GoldenwakeTriangle(XMFLOAT3 a,XMFLOAT3 b,XMFLOAT3 c)
{
    SceneTerrainTriangle t; t.a=a;t.b=b;t.c=c;
    t.minX=std::min({a.x,b.x,c.x});t.maxX=std::max({a.x,b.x,c.x});
    t.minZ=std::min({a.z,b.z,c.z});t.maxZ=std::max({a.z,b.z,c.z});
    return t;
}

#include "pirate_town_stair_ramps.h"

inline std::filesystem::path GoldenwakeStreetPath(const char* suffix)
{
    return std::filesystem::u8path(ResolveCubeRigAssetPath(
        (std::string("assets/models/town_kit/street_paving_20260924/harbor_main_church_paving.")+suffix).c_str()));
}
inline void AppendGoldenwakeStreetSupport(GoldenwakeWorldAsset& asset)
{
    if (TownWorldSourceOverrideEnabled()) return;
    pirate::town::Reader reader(GoldenwakeStreetPath("support"), 4ull*1024*1024);
    reader.header("GSTSUP01");
    const auto count=reader.count(1000000);
    if(count!=40977) throw std::runtime_error("Street support package mismatch");
    auto xyz=[&]() -> XMFLOAT3 {
        const float x=reader.scalar<float>(),y=reader.scalar<float>(),z=reader.scalar<float>();
        pirate::town::RequireFinite(x);pirate::town::RequireFinite(y);pirate::town::RequireFinite(z);
        if(x<asset.minimum.x || x>asset.maximum.x || z<asset.minimum.z || z>asset.maximum.z)
            throw std::runtime_error("Street support outside current town bounds");
        return {x,y,z};
    };
    // The world is still private until all input and cell construction succeeds.
    for(uint32_t i=0;i<count;++i){const auto a=xyz(),b=xyz(),c=xyz();asset.support.push_back(GoldenwakeTriangle(a,b,c));}
    reader.finish();
}

struct GoldenwakeWorldGeometryCpuPreparation
{
    std::unique_ptr<GoldenwakeWorldAsset> asset;
    unsigned int taggedGroundMeshes=0;
    std::uint64_t taggedGroundVertices=0;
    std::array<TownGroundStepMatch,kTownGroundExteriorStepNames.size()> stepMatches{};
    decltype(TownStepSideFillPlan{}.audit) stepSideAudit{};
};
inline std::unique_ptr<GoldenwakeWorldGeometryCpuPreparation> ReadGoldenwakeWorldGeometryOriginalCpu(bool nativeSourceIdentity)
{
    const auto gwalkPath=GoldenwakeWorldDataPath("goldenwake_walk.gwalk");
    pirate::town::Reader reader(gwalkPath);
    reader.header("GWALK001");
    // Whole-town bounds: the previous lab-sized limits reject later accepted
    // buildings. These only validate file counts; geometry is not reduced.
    const uint32_t meshes=reader.count(16384), triangles=reader.count(16000000);
    const uint32_t boxes=reader.count(1000000), points=reader.count(128);
    if (!meshes || !triangles || !points) throw std::runtime_error("Empty Goldenwake world bundle");
    auto scalar=[&]() { const float v=reader.scalar<float>(); pirate::town::RequireFinite(v); return v; };
    auto xyz=[&]() -> XMFLOAT3 { const float x=scalar(),y=scalar(),z=scalar(); return {x,y,z}; };
    // Build on the heap: the spatial grid alone is too large for a stack temporary.
    auto prepared=std::make_unique<GoldenwakeWorldGeometryCpuPreparation>();
    prepared->asset=std::make_unique<GoldenwakeWorldAsset>();
    auto& asset=*prepared->asset;
    asset.gwalkSourcePath=std::filesystem::absolute(gwalkPath).lexically_normal();
    // No extra full-world hash on the unchanged DX11 path. The native reader
    // hashes its already-loaded original bytes once, before cache publication.
    if(nativeSourceIdentity)asset.gwalkSourceSignature=pirate::town::SourceBytesFnv64(reader.sourceBytes());
    asset.tavernPosition=xyz(); asset.tavernYaw=scalar();
    if (std::abs(scalar()-kTownPreviewScale)>.00001f)
        throw std::runtime_error("Goldenwake world/tavern scale mismatch");
    asset.tavernSignature=reader.scalar<uint64_t>();
    std::vector<SceneTerrainTriangle> seabed;
    unsigned int taggedGroundMeshes = 0;
    uint64_t taggedGroundVertices = 0;
    std::array<TownGroundStepMatch, kTownGroundExteriorStepNames.size()> stepMatches{};
    std::array<size_t, kTownGroundExteriorStepNames.size()> stepMeshIndices{};
    for (uint32_t i=0;i<meshes;++i)
    {
        const std::string name=reader.string(); const uint32_t count=reader.count(65535);
        if (!count || count%3) throw std::runtime_error("Invalid Goldenwake world mesh");
        asset.chunkNames.push_back(name);
        const size_t exteriorStepIndex = TownGroundExteriorStepIndex(name);
        const bool exteriorStep = exteriorStepIndex < stepMatches.size();
        const bool visibilityGround = name == "GI1_closed_terrain_and_roads" || exteriorStep;
        auto cpu = DecodeGoldenwakeGwalkChunkMeshCpu<CpuMesh>(
            count, visibilityGround, kTownGroundVertexTag, scalar);
        for (const auto& v : cpu.vertices)
        {
            asset.minimum.x=std::min(asset.minimum.x,v.position.x);
            asset.minimum.y=std::min(asset.minimum.y,v.position.y);
            asset.minimum.z=std::min(asset.minimum.z,v.position.z);
            asset.maximum.x=std::max(asset.maximum.x,v.position.x);
            asset.maximum.y=std::max(asset.maximum.y,v.position.y);
            asset.maximum.z=std::max(asset.maximum.z,v.position.z);
        }
        if (name=="GI1_closed_terrain_and_roads")
        {
            for (size_t j=0;j<cpu.vertices.size();j+=3)
            {
                const XMFLOAT3 p[3]={cpu.vertices[j].position,cpu.vertices[j+1].position,cpu.vertices[j+2].position};
                if (std::max({p[0].y,p[1].y,p[2].y})<=0)
                    seabed.push_back(GoldenwakeTriangle(p[0],p[1],p[2]));
                // Extract the visible terrain's waterline, not the old procedural outline.
                XMFLOAT2 crossings[3]{};int n=0;
                for (int e=0;e<3;++e)
                {
                    const auto a=p[e],b=p[(e+1)%3];
                    if ((a.y>0)==(b.y>0)) continue;
                    const float t=-a.y/(b.y-a.y);
                    crossings[n++]={a.x+(b.x-a.x)*t,a.z+(b.z-a.z)*t};
                }
                if (n!=2) continue;
                const auto a=crossings[0],b=crossings[1];
                const XMFLOAT2 edge{b.x-a.x,b.y-a.y};
                for (size_t k=0;k<asset.coastRadii.size();++k)
                {
                    const float angle=static_cast<float>(k)*XM_2PI/asset.coastRadii.size();
                    const XMFLOAT2 ray{std::cos(angle),std::sin(angle)};
                    const float denominator=ray.x*edge.y-ray.y*edge.x;
                    if (std::abs(denominator)<.000001f) continue;
                    const float distance=(a.x*edge.y-a.y*edge.x)/denominator;
                    const float u=(a.x*ray.y-a.y*ray.x)/denominator;
                    if (distance>0 && u>=0 && u<=1) asset.coastRadii[k]=std::max(asset.coastRadii[k],distance);
                }
            }
        }
        asset.cpuMeshes.push_back(std::move(cpu));
        if (visibilityGround)
        {
            ++taggedGroundMeshes;
            taggedGroundVertices += count;
        }
        if (exteriorStep)
        {
            ++stepMatches[exteriorStepIndex].meshes;
            stepMatches[exteriorStepIndex].vertices += count;
            stepMeshIndices[exteriorStepIndex] = asset.cpuMeshes.size() - 1;
        }
    }
    asset.support.reserve(triangles);
    for (uint32_t i=0;i<triangles;++i)
    {
        const XMFLOAT3 a=xyz(),b=xyz(),c=xyz();
        asset.support.push_back(GoldenwakeTriangle(a,b,c));
    }
    for (uint32_t i=0;i<boxes;++i)
    {
        const std::string name=reader.string(); const XMFLOAT3 lo=xyz(),hi=xyz();
        if (lo.x>=hi.x || lo.y>=hi.y || lo.z>=hi.z) throw std::runtime_error("Invalid Goldenwake world collider");
        const bool walkStep=name.rfind("tower_step_",0)==0 || name.rfind("stair_tread_",0)==0 ||
            name.rfind("GW12_stair_tread",0)==0 || name.rfind("GW12_stair_nosing",0)==0 ||
            name.rfind("GW12_stair_riser",0)==0 || name.rfind("GW07_stair_tread",0)==0 ||
            name.rfind("GW07_stair_riser",0)==0 || name.rfind("GW08_stair_tread",0)==0 ||
            name.rfind("GW08_stair_riser",0)==0 || name.rfind("GW08_upper_stair_landing",0)==0 ||
            name.rfind("GW09_stair_tread",0)==0 || name.rfind("GW09_stair_half_landing",0)==0 ||
            name.rfind("GW09_stair_top_transition",0)==0 || name.rfind("GW11_stair_tread",0)==0 ||
            name.rfind("GW11_stair_riser",0)==0 || name.rfind("GW11_upper_stair_landing",0)==0 ||
            name.rfind("GW04_stair_tread",0)==0 || name.rfind("GW04_stair_riser",0)==0 ||
            name.rfind("GW04_entry_step",0)==0 || name.rfind("GW05_stair_first_tread",0)==0 ||
            name.rfind("GW05_stair_second_tread",0)==0 || name.rfind("GW17_spiral_tread",0)==0 ||
            name.rfind("GW17_floor_landing",0)==0 || name.rfind("GW17_white_entry_step",0)==0 ||
            name.rfind("GW21_stair_tread",0)==0 || name.rfind("GW21_stair_riser",0)==0 ||
            name.rfind("GW25_stair_tread",0)==0 || name.rfind("GW25_stair_riser",0)==0 ||
            name.rfind("GW27_stair_tread",0)==0 || name.rfind("GW27_stair_riser",0)==0 ||
            name.rfind("GW18_stair_first_tread",0)==0 || name.rfind("GW18_stair_first_riser",0)==0 ||
            name.rfind("GW18_stair_second_tread",0)==0 || name.rfind("GW18_stair_second_riser",0)==0 ||
            name.rfind("GW29_stair_tread",0)==0 || name.rfind("GW29_stair_riser",0)==0 ||
            name.rfind("GW31_stair_tread",0)==0 || name.rfind("GW31_stair_riser",0)==0 ||
            name.rfind("GW33_lower_stair_tread",0)==0 || name.rfind("GW33_lower_stair_riser",0)==0 ||
            name.rfind("GW33_upper_stair_tread",0)==0 || name.rfind("GW33_upper_stair_riser",0)==0 ||
            name.rfind("GW33_middle_landing",0)==0 ||
            name.rfind("GW35_lower_stair_tread",0)==0 || name.rfind("GW35_lower_stair_riser",0)==0 ||
            name.rfind("GW35_upper_stair_tread",0)==0 || name.rfind("GW35_upper_stair_riser",0)==0 ||
            name.rfind("GW35_middle_landing",0)==0 ||
            name.rfind("GW30_lower_stair_tread",0)==0 || name.rfind("GW30_lower_stair_riser",0)==0 ||
            name.rfind("GW30_upper_stair_tread",0)==0 || name.rfind("GW30_upper_stair_riser",0)==0 ||
            name.rfind("GW30_middle_landing",0)==0 ||
            name.rfind("GW22_stair_tread",0)==0 || name.rfind("GW22_stair_riser",0)==0 ||
            name.rfind("GW24_stair_tread",0)==0 || name.rfind("GW24_stair_riser",0)==0 ||
            name.rfind("GW39_stair_tread",0)==0 || name.rfind("GW39_stair_riser",0)==0 ||
            name.rfind("GW28_stair_tread",0)==0 || name.rfind("GW28_stair_riser",0)==0 ||
            name.rfind("GW32_stair_tread",0)==0 || name.rfind("GW32_stair_riser",0)==0 ||
            name.rfind("GW40_stair_tread",0)==0 || name.rfind("GW40_stair_riser",0)==0 ||
            name.rfind("GW38_stair_tread",0)==0 || name.rfind("GW38_stair_riser",0)==0 ||
            name.rfind("GW36_stair_tread",0)==0 || name.rfind("GW36_stair_riser",0)==0 ||
            name.rfind("GW34_stair_tread",0)==0 || name.rfind("GW34_stair_riser",0)==0 ||
            name.rfind("GW37_lower_stair_tread",0)==0 || name.rfind("GW37_lower_stair_riser",0)==0 ||
            name.rfind("GW37_upper_stair_tread",0)==0 || name.rfind("GW37_upper_stair_riser",0)==0 ||
            name.rfind("GW37_middle_landing",0)==0;
        asset.boxes.push_back({lo,hi,walkStep});
    }
    ApplyGoldenwakeStairRamps(asset);
    AppendGoldenwakeStreetSupport(asset);
    asset.support.insert(asset.support.end(),seabed.begin(),seabed.end());
    for (uint32_t i=0;i<asset.support.size();++i)
    {
        const auto& t=asset.support[i];
        for (int z=GoldenwakeCell(t.minZ,asset.minimum.z,asset.maximum.z);z<=GoldenwakeCell(t.maxZ,asset.minimum.z,asset.maximum.z);++z)
            for (int x=GoldenwakeCell(t.minX,asset.minimum.x,asset.maximum.x);x<=GoldenwakeCell(t.maxX,asset.minimum.x,asset.maximum.x);++x)
                asset.cells[static_cast<size_t>(z*kGoldenwakeHeightGridSize+x)].push_back(i);
    }
    asset.sourceSolidCount = asset.boxes.size();
    MergeTownStaticSolids(asset.boxes);
    asset.checkpoints.reserve(points);
    for (uint32_t i=0;i<points;++i)
    {
        GoldenwakeWorldCheckpoint point;
        point.name=reader.string(); point.feet=xyz();
        asset.checkpoints.push_back(std::move(point));
    }
    reader.finish(); asset.loaded=true;
    asset.gbuildSourcePath=std::filesystem::absolute(GoldenwakeWorldDataPath("buildings.gbuild")).lexically_normal();
    asset.buildingRecords=PirateWorldData::ReadGoldenwakeBuildingRecords(asset.gbuildSourcePath,
        nativeSourceIdentity?&asset.gbuildSourceSignature:nullptr);
    for (const auto& record : asset.buildingRecords)
    {
        GoldenwakeWorldBuilding b;b.id=record.id;b.path=record.path;
        b.position={record.position[0],record.position[1],record.position[2]};b.yaw=record.yaw;b.scale=record.scale;
        if (std::abs(b.scale-kTownPreviewScale)>.00001f) throw std::runtime_error("Goldenwake building scale mismatch");
        b.signature=record.signature;asset.buildings.push_back(std::move(b));
    }
    const auto firePath=GoldenwakeWorldDataPath("chapel.gfire");
    pirate::town::Reader fires(firePath);
    // Bound file allocation without reusing the standalone tavern's fixture
    // count. Forty authored buildings can legitimately exceed 128 anchors.
    fires.header("GWFIRE01");const uint32_t fireCount=fires.count(1024);
    for (uint32_t i=0;i<fireCount;++i)
    {
        float v[7]{};for (float& value:v) { value=fires.scalar<float>();pirate::town::RequireFinite(value); }
        if (v[3]<=0 || v[4]<=0 || v[5]<=0) throw std::runtime_error("Invalid Goldenwake fire dimensions");
        FireVolume fire;fire.position={v[0],v[1],v[2]};fire.radius=v[3];fire.height=v[4];fire.intensity=v[5];fire.seed=v[6];
        fire.townFixture=true;fire.extinction=1.2f/fire.radius;fire.desiredStepLength=fire.radius*.12f;
        fire.minimumStepLength=fire.radius*.04f;fire.maxSteps=64;fire.smokeIntensity=0;
        fire.wind={fire.radius*.008f,fire.radius*.003f};asset.fireSources.push_back(fire);
    }
    fires.finish();
    if(nativeSourceIdentity) {
        asset.fireSourcePath=std::filesystem::absolute(firePath).lexically_normal();
        asset.fireSourceSignature=pirate::town::SourceBytesFnv64(fires.sourceBytes());
    }
    for (float radius:asset.coastRadii)
        if (radius<=0) throw std::runtime_error("Goldenwake terrain has an incomplete waterline");
    TownStepSideFillPlan stepSidePlan;
    const bool applyStepSideFill = PrepareTownStepSideFillPlan(asset.cpuMeshes, stepMeshIndices, stepMatches, stepSidePlan);
    if (applyStepSideFill)
    {
        // All 19 layouts and roles are validated before the first flags write.
        // A rejected plan leaves the complete pending group at its original -16.
        for (size_t i = 0; i < stepMeshIndices.size(); ++i)
        {
            auto& vertices = asset.cpuMeshes[stepMeshIndices[i]].vertices;
            for (size_t triangle = 0; triangle < stepSidePlan.faces[i].size(); ++triangle)
            {
                const float tag = kTownStepFaceTags[static_cast<size_t>(stepSidePlan.faces[i][triangle])];
                for (size_t corner = 0; corner < 3; ++corner)
                    vertices[triangle * 3 + corner].flags.y = tag;
            }
        }
    }
    prepared->taggedGroundMeshes=taggedGroundMeshes;
    prepared->taggedGroundVertices=taggedGroundVertices;
    prepared->stepMatches=stepMatches;
    stepSidePlan.audit.applied=applyStepSideFill;
    if(applyStepSideFill)stepSidePlan.audit.reason="applied";
    prepared->stepSideAudit=stepSidePlan.audit;
    return prepared;
}
inline void PublishGoldenwakeWorldGeometryOriginalCpu(GoldenwakeWorldGeometryCpuPreparation&& prepared)
{
    if(!prepared.asset || !prepared.asset->loaded)
        throw std::runtime_error("Goldenwake original geometry publication lost its complete parsed source.");
    g_goldenwakeWorld=std::move(*prepared.asset);
    ++g_goldenwakeRawHeightGeneration;
    // Also clear on generation wrap; other threads lazily clear on first use.
    g_goldenwakeRawHeightCache.Reset(g_goldenwakeRawHeightGeneration);
    g_townGroundTaggedMeshes=prepared.taggedGroundMeshes;
    g_townGroundTaggedVertices=prepared.taggedGroundVertices;
    g_townGroundStepMatches=prepared.stepMatches;
    g_townStepSideFillAudit=std::move(prepared.stepSideAudit);
    g_townGroundGeometryLoaded=true;
}
inline void LoadGoldenwakeWorldGeometry()
{
    if (!PirateTownContent::Enabled())
        throw std::runtime_error("Town geometry is available only in the town test.");
    if(g_goldenwakeWorld.loaded)return;
    auto prepared=ReadGoldenwakeWorldGeometryOriginalCpu(!g_renderer.device);
    PublishGoldenwakeWorldGeometryOriginalCpu(std::move(*prepared));
}

#include "pirate_goldenwake_terrain_original_cpu.h"

inline float GoldenwakeCoastRadius(float angle)
{
    return GoldenwakeCoastRadiusOriginalTerrainCpu(GoldenwakeTerrainDefaultSourcesCpu{}, angle);
}

inline std::string GoldenwakeCoastShaderSource()
{
    return kGoldenwakeCoastShaderSource;
}

inline float GoldenwakeLocalHeightAt(float x,float z)
{
    return GoldenwakeLocalHeightAtOriginalTerrainCpu(GoldenwakeTerrainDefaultSourcesCpu{}, x,z);
}

inline bool GoldenwakeContainsLocal(float x,float z,float margin)
{
    if (GoldenwakeLocalHeightAt(x,z)>.02f) return true;
    if (margin<=0) return false;
    return GoldenwakeLocalHeightAt(x+margin,z)>.02f || GoldenwakeLocalHeightAt(x-margin,z)>.02f ||
        GoldenwakeLocalHeightAt(x,z+margin)>.02f || GoldenwakeLocalHeightAt(x,z-margin)>.02f;
}

inline XMFLOAT3 GoldenwakeWorldPoint(const Island& island,float sourceX,float sourceZ)
{
    const float x=sourceX*kTownPreviewScale,z=sourceZ*kTownPreviewScale;
    return {island.position.x+x,GoldenwakeLocalHeightAt(x,z),island.position.z+z};
}

inline std::filesystem::path GoldenwakeWorldLightingPackagePath()
{
    auto package=GoldenwakeWorldDataPath("lighting/goldenwake.gwlit");
    const bool lightLab=TownWorldSourceOverrideEnabled();
    if (lightLab)
    {
        std::vector<wchar_t> overridePath(32768);
        const DWORD count=GetEnvironmentVariableW(L"PIRATEDX_TOWN_WORLD_LIGHT_PACKAGE",
            overridePath.data(),static_cast<DWORD>(overridePath.size()));
        if (count>=overridePath.size()) throw std::runtime_error("Town light lab package path is too long");
        if (count) package=std::filesystem::path(overridePath.data());
    }
    return package;
}

inline void LoadGoldenwakeWorldLighting()
{
    if (!PirateTownContent::Enabled())
        throw std::runtime_error("Town lighting is available only in the town test.");
    if (g_townWorldLighting.loaded) return;
    const auto package=GoldenwakeWorldLightingPackagePath();
    const bool lightLab=TownWorldSourceOverrideEnabled();
    // The published town can precede its whole-town lighting package. Its
    // existing tavern lighting remains independent. Explicit lab inputs and
    // any present package must still pass every dependency/format check.
    if (!lightLab && !std::filesystem::exists(package)) return;
    LoadTownWorldLighting(package,GoldenwakeWorldDataPath("buildings.gbuild").parent_path());
}

inline bool GoldenwakeIndexReusePreparationScope(const Island& island)
{
    // Source verification/upload precedes Playing, lighting and quality scope.
    return TownFeaturePreparationAllowed(g_goldenwakeIndexReuseOverride) && IsRebuiltGoldenwake(island);
}

inline void AuditGoldenwakeIndexReuse(GoldenwakeWorldAsset& asset, bool effective)
{
    const int selection = static_cast<int>(effective) + (g_townGameplayTestActive ? 2 : 0) +
        (asset.indexReusePrepared ? 4 : 0) + (GoldenwakeIndexReuseRequested() ? 8 : 0);
    if ((!g_townPerfEnabled && !GoldenwakeIndexReuseRequested()) ||
        (asset.indexReuseLastAuditedSelection == selection && asset.indexReuseLastAuditedSeed == g_game.worldSeed)) return;
    std::ofstream out(TownPerformanceDirectory() / "gwalk_index_reuse.json");
    uint64_t changed = 0, corners = 0, referencedBefore = 0, referencedAfter = 0;
    size_t changedChunks = 0;
    for (const auto& s : asset.indexReuseStats)
    {
        changed += s.changedIndices; corners += s.comparedCorners;
        referencedBefore += s.originalReferenced; referencedAfter += s.aliasedReferenced;
        changedChunks += s.changedIndices != 0;
    }
    out << "{\"schema\":1,\"requested\":" << (GoldenwakeIndexReuseRequested() ? "true" : "false")
        << ",\"town_test\":" << (g_townGameplayTestActive ? "true" : "false")
        << ",\"prepared\":" << (asset.indexReusePrepared ? "true" : "false")
        << ",\"effective\":" << (effective ? "true" : "false")
        << ",\"status\":" << std::quoted(asset.indexReuseStatus)
        << ",\"world_path\":" << std::quoted(GoldenwakeWorldDataPath("goldenwake_walk.gwalk").generic_u8string())
        << ",\"world_seed\":" << g_game.worldSeed << ",\"vertex_stride\":" << sizeof(Vertex)
        << ",\"prepare_cpu_ms\":" << asset.indexReusePrepareMs
        << ",\"world_chunks\":" << asset.meshes.size() << ",\"proven_chunks\":" << asset.indexReuseStats.size()
        << ",\"changed_chunks\":" << changedChunks << ",\"changed_indices\":" << changed
        << ",\"effective_changed_indices\":" << (effective ? changed : 0)
        << ",\"compared_corners\":" << corners << ",\"original_referenced_indices\":" << referencedBefore
        << ",\"aliased_referenced_indices\":" << referencedAfter
        << ",\"fingerprint_kind\":\"fnv1a64_audit_only_full_memcmp_is_proof\",\"vertex_buffer_changed\":false"
        << ",\"triangle_order_changed\":false,\"gameplay_geometry_changed\":false,\"chunks\":[";
    for (size_t i = 0; i < asset.indexReuseStats.size(); ++i)
    {
        const auto& s = asset.indexReuseStats[i];
        if (i) out << ',';
        out << "{\"chunk\":" << i << ",\"name\":" << std::quoted(asset.chunkNames[i])
            << ",\"vertices\":" << s.vertices << ",\"indices\":" << s.indices
            << ",\"unique_vertex_bytes\":" << s.uniqueVertexBytes
            << ",\"original_referenced\":" << s.originalReferenced << ",\"aliased_referenced\":" << s.aliasedReferenced
            << ",\"changed_indices\":" << s.changedIndices << ",\"compared_corners\":" << s.comparedCorners
            << ",\"expanded_bytes_equal\":" << (s.expandedBytesEqual ? "true" : "false")
            << ",\"vb_before_fnv64\":" << std::quoted(std::to_string(s.vertexBytesBefore))
            << ",\"vb_after_fnv64\":" << std::quoted(std::to_string(s.vertexBytesAfter))
            << ",\"ib_before_fnv64\":" << std::quoted(std::to_string(s.originalIndexBytes))
            << ",\"ib_after_fnv64\":" << std::quoted(std::to_string(s.aliasedIndexBytes)) << '}';
    }
    out << "]}\n";
    out.flush();
    if (!out) throw std::runtime_error("Cannot write Goldenwake index-reuse audit");
    asset.indexReuseLastAuditedSelection = selection;
    asset.indexReuseLastAuditedSeed = g_game.worldSeed;
}

namespace GoldenwakeIndexBindingAudit
{
inline std::array<uint64_t, 3> original{}, candidate{};
inline uint64_t checks = 0, failures = 0;
inline void BeginFrame()
{
    original = {}; candidate = {};
    if (g_townPerfEnabled || g_townFormalPerformanceValidation)
        AuditGoldenwakeIndexReuse(g_goldenwakeWorld, GoldenwakeIndexReuseRequested() &&
            TownPerformanceFeatureScope() && g_goldenwakeWorld.indexReusePrepared);
}
inline void Record(const RenderMesh& mesh, unsigned pass)
{
    if ((!g_townPerfEnabled && !g_townFormalPerformanceValidation) || !mesh.goldenwakeStaticZeroSailFlags) return;
    const auto expected = ResolveMeshIndexBinding(mesh);
    const bool aliased = mesh.goldenwakePerformanceIndexBuffer && expected.buffer == mesh.goldenwakePerformanceIndexBuffer.Get();
    ++(aliased ? candidate : original)[pass];
    if (!g_townFormalPerformanceValidation) return;
    ComPtr<ID3D11Buffer> actual;
    DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN; UINT offset = 0;
    g_renderer.context->IAGetIndexBuffer(&actual, &format, &offset);
    ++checks;
    if (actual.Get() != expected.buffer || format != expected.format || offset != 0 ||
        (aliased && mesh.indexBuffer.Get() == expected.buffer)) ++failures;
}
inline void WriteCsvHeader(std::ostream& out)
{
    out << ",town_gwalk_index_requested,town_gwalk_index_scope,town_gwalk_index_prepared"
        ",town_gwalk_index_original_main_latest,town_gwalk_index_original_reflection_latest,town_gwalk_index_original_shadow_latest"
        ",town_gwalk_index_candidate_main_latest,town_gwalk_index_candidate_reflection_latest,town_gwalk_index_candidate_shadow_latest"
        ",town_gwalk_index_ia_checks_total,town_gwalk_index_ia_failures_total";
}
inline void WriteCsv(std::ostream& out)
{
    out << ',' << GoldenwakeIndexReuseRequested() << ',' << TownPerformanceFeatureScope() << ',' << g_goldenwakeWorld.indexReusePrepared;
    for (const auto count : original) out << ',' << count;
    for (const auto count : candidate) out << ',' << count;
    out << ',' << checks << ',' << failures;
}
}

// No graphics-device calls: the parsed GWALK chunks, final ground tags and
// support geometry stay in the existing world cache until a backend uploads.
// Repeated requests before upload reuse the same proof and audit result.
inline const GoldenwakeWorldTerrainCpuPreparation* PrepareGoldenwakeWorldTerrainCpu(const Island& island)
{
    LoadGoldenwakeWorldGeometry();
    auto& asset=g_goldenwakeWorld;
    if (!asset.meshes.empty()) return nullptr;
    if (asset.terrainCpuPreparation) return &*asset.terrainCpuPreparation;

    static_assert(sizeof(Vertex) == 44 && offsetof(Vertex, color) == 12 && offsetof(Vertex, uv) == 28 &&
        offsetof(Vertex, flags) == 36, "World index-reuse proof requires the complete current Vertex layout");
    GoldenwakeWorldTerrainCpuPreparation prepared;
    prepared.geometryGeneration = g_goldenwakeRawHeightGeneration;
    const bool prepareAlias = GoldenwakeIndexReusePreparationScope(island);
    const auto start = TownPerfClock::now();
    if (prepareAlias)
    {
        // Final CPU semantic tags, coast extraction and all support/collision
        // construction are already complete. Prove ALL chunks before any
        // optimized index buffer is created; keep original indices intact.
        try
        {
            prepared.indexPlans.reserve(asset.cpuMeshes.size());
            for (const auto& cpu : asset.cpuMeshes)
                prepared.indexPlans.push_back(TownVertexIndexReuse::Prepare(cpu.vertices, cpu.indices));
            for (const auto& plan : prepared.indexPlans) asset.indexReuseStats.push_back(plan.stats);
            asset.indexReuseStatus = "all_chunk_corner_bytes_proven";
        }
        catch (const std::exception&)
        {
            prepared.indexPlans.clear(); asset.indexReuseStats.clear();
            asset.indexReuseStatus = "proof_or_allocation_failed_original_indices";
        }
    }
    else asset.indexReuseStatus = GoldenwakeIndexReuseRequested() ? "outside_homeport_preparation_original_indices" : "disabled_original_indices";
    asset.indexReusePrepareMs = prepareAlias ? std::chrono::duration<double, std::milli>(TownPerfClock::now() - start).count() : 0;
    prepared.zeroSailFlags.reserve(asset.cpuMeshes.size());
    for (const CpuMesh& cpu : asset.cpuMeshes)
        prepared.zeroSailFlags.push_back(!cpu.vertices.empty() && std::all_of(cpu.vertices.begin(), cpu.vertices.end(),
            [](const Vertex& vertex) { return vertex.flags.x == 0.0f && std::isfinite(vertex.flags.y); }));
    auto originalPrefix = BuildGoldenwakeGwalkOriginalCpuPrefix(
        asset.cpuMeshes, asset.chunkNames, prepared.zeroSailFlags,
        prepared.geometryGeneration);
    asset.gwalkOriginalCpuPrefix.emplace(std::move(originalPrefix));
    asset.terrainCpuPreparation.emplace(std::move(prepared));
    return &*asset.terrainCpuPreparation;
}

inline void UploadGoldenwakeWorldTerrainDx11(GoldenwakeWorldAsset& asset,
    const GoldenwakeWorldTerrainCpuPreparation& prepared)
{
    if (!asset.meshes.empty()) return;
    if (prepared.geometryGeneration != g_goldenwakeRawHeightGeneration ||
        prepared.zeroSailFlags.size() != asset.cpuMeshes.size())
        throw std::runtime_error("Goldenwake terrain CPU preparation is stale");
    try
    {
        // LoadProxy also creates DX11 buffers, so it belongs after CPU preparation.
        const auto reflectionProxy=ReflectionBudget::LoadProxy(GoldenwakeWorldDataPath("goldenwake_walk.gwalk"));
        for (size_t i = 0; i < asset.cpuMeshes.size(); ++i)
        {
            auto mesh = CreateFreshRenderMesh(
                PirateRender::PrepareFreshNonemptyRenderMeshUploadCpu(std::move(asset.cpuMeshes[i])));
            // Vertex{} above leaves flags.x zero; ground/step tags only write Y.
            mesh.goldenwakeStaticZeroSailFlags = prepared.zeroSailFlags[i] != 0;
            mesh.reflectionProxy = reflectionProxy;
            asset.meshes.push_back(std::move(mesh));
        }
        asset.cpuMeshes.clear();
        if (!prepared.indexPlans.empty() && prepared.indexPlans.size() == asset.meshes.size())
        {
            try
            {
                asset.aliasedIndexBuffers.resize(prepared.indexPlans.size());
                for (size_t i = 0; i < prepared.indexPlans.size(); ++i)
                {
                    const auto& plan = prepared.indexPlans[i];
                    if (!plan.stats.changedIndices) continue;
                    D3D11_BUFFER_DESC desc{};
                    desc.ByteWidth = static_cast<UINT>(plan.indices.size() * sizeof(uint16_t));
                    desc.Usage = D3D11_USAGE_IMMUTABLE; desc.BindFlags = D3D11_BIND_INDEX_BUFFER;
                    D3D11_SUBRESOURCE_DATA data{}; data.pSysMem = plan.indices.data();
                    if (FAILED(g_renderer.device->CreateBuffer(&desc, &data, &asset.aliasedIndexBuffers[i])))
                        throw std::runtime_error("GWALK optional index upload unavailable");
                }
                asset.indexReusePrepared = true;
                for (size_t i = 0; i < asset.meshes.size(); ++i)
                    asset.meshes[i].goldenwakePerformanceIndexBuffer = asset.aliasedIndexBuffers[i];
            }
            catch (const std::exception&)
            {
                asset.aliasedIndexBuffers.clear(); asset.indexReusePrepared = false;
                asset.indexReuseStatus = "alias_upload_or_allocation_failed_original_indices";
            }
        }
        asset.terrainCpuPreparation.reset();
    }
    catch (...)
    {
        // The old local plans were discarded on a required mesh-upload failure.
        asset.terrainCpuPreparation.reset();
        throw;
    }
}

inline void BuildGoldenwakeWorldAssets(const Island& island,WorldIslandInstance& instance)
{
    const auto* terrainPreparation = PrepareGoldenwakeWorldTerrainCpu(island);
    auto& asset=g_goldenwakeWorld;
    if (terrainPreparation) UploadGoldenwakeWorldTerrainDx11(asset,*terrainPreparation);
    AuditGoldenwakeIndexReuse(asset, GoldenwakeIndexReuseRequested() &&
        TownPerformanceFeatureScope() && asset.indexReusePrepared);
    if (!asset.gwalkOriginalCpuPrefix ||
        asset.gwalkOriginalCpuPrefix->geometryGeneration !=
            g_goldenwakeRawHeightGeneration ||
        asset.gwalkOriginalCpuPrefix->rows.size() != asset.meshes.size())
        throw std::runtime_error("Goldenwake GWALK original Object source differs from DX11 upload");
    const auto originals = PlaceGoldenwakeGwalkOriginalCpuPrefix(
        *asset.gwalkOriginalCpuPrefix,
        std::array<float, 3>{island.position.x, island.position.y, island.position.z});
    for (const auto& original : originals)
    {
        const auto& source = original.source;
        const auto& mesh = asset.meshes[source.sourceMeshOrdinal];
        if (!mesh.vertexBuffer || !mesh.indexBuffer ||
            mesh.vertexCount != source.vertexCount ||
            mesh.indexCount != source.indexCount ||
            mesh.localBoundsCenter.x != source.localBoundsCenter[0] ||
            mesh.localBoundsCenter.y != source.localBoundsCenter[1] ||
            mesh.localBoundsCenter.z != source.localBoundsCenter[2] ||
            mesh.localBoundsMinY != source.localBoundsMinY ||
            mesh.localBoundsMaxY != source.localBoundsMaxY ||
            mesh.localBoundsRadius != source.localBoundsRadius ||
            mesh.goldenwakeStaticZeroSailFlags != source.staticZeroSailFlags)
            throw std::runtime_error("Goldenwake GWALK DX11 Object differs from original CPU source");
        if(!OriginalRenderMeshPairMatchesFactory(mesh))
            throw std::runtime_error("Goldenwake GWALK Object lost its actual successful fresh loader pair.");
        Object object; object.mesh=PirateRender::CopyOriginalRenderMeshProductCpu(mesh);
        PirateRender::ApplyGoldenwakeGwalkOriginalObjectCpu65(object,original);
        instance.objects.push_back(std::move(object));
    }
    if (!TownWorldSourceOverrideEnabled())
    {
        if (asset.streetMeshes.empty())
        {
            const auto path=GoldenwakeStreetPath("ptown");
            auto file=PirateRender::VerifyGoldenwakeStreetOriginalFile(path);
            auto sourceAsset=pirate::town::LoadAsset(file.path);
            auto described=PirateRender::DescribeGoldenwakeStreetOriginalCpu(
                sourceAsset,std::move(file));
            // Preserve the normal DX11 loader path. Its preparedHlod option
            // would retain extra street CPU geometry when HLOD merge is on.
            auto uploaded=LoadAuthoredMeshes(path,nullptr,true,false);
            const auto afterUpload=PirateRender::VerifyGoldenwakeStreetOriginalFile(path);
            if (afterUpload.path!=described.file.path ||
                afterUpload.bytes!=described.file.bytes ||
                afterUpload.fnv64!=described.file.fnv64)
                throw std::runtime_error("Goldenwake street source changed during DX11 upload");
            if (uploaded.size()!=described.rows.size())
                throw std::runtime_error("Goldenwake street DX11 upload count changed");
            asset.streetMeshes=std::move(uploaded);
            asset.streetOriginalCpuSource.emplace(std::move(described));
        }
        if (!asset.streetOriginalCpuSource ||
            !asset.streetOriginalCpuSource->SourceVerified() ||
            asset.streetMeshes.size()!=asset.streetOriginalCpuSource->rows.size())
            throw std::runtime_error("Goldenwake street original source differs from DX11 cache");
        const auto streetObjects=PirateRender::PlaceGoldenwakeStreetOriginalCpu(
            *asset.streetOriginalCpuSource,instance.objects.size(),
            {island.position.x,island.position.y,island.position.z});
        for (const auto& original:streetObjects)
        {
            const auto& source=asset.streetOriginalCpuSource->rows[original.sourceMeshOrdinal];
            const auto& mesh=asset.streetMeshes[original.sourceMeshOrdinal];
            const auto& surface=mesh.authoredSurface;
            if (instance.objects.size()!=original.islandObjectOrdinal ||
                !mesh.vertexBuffer || !mesh.indexBuffer || !surface ||
                mesh.townHlod ||
                mesh.indexFormat!=DXGI_FORMAT_R32_UINT ||
                mesh.vertexCount!=source.vertexCount ||
                mesh.indexCount!=source.indexCount ||
                mesh.localBoundsCenter.x!=source.localBoundsCenter[0] ||
                mesh.localBoundsCenter.y!=source.localBoundsCenter[1] ||
                mesh.localBoundsCenter.z!=source.localBoundsCenter[2] ||
                mesh.localBoundsMinY!=source.localBoundsMinY ||
                mesh.localBoundsMaxY!=source.localBoundsMaxY ||
                mesh.localBoundsRadius!=source.localBoundsRadius ||
                surface->sourceName!=source.sourceName ||
                surface->baseAlpha!=source.baseAlpha ||
                surface->surface.w!=source.alphaCutoff ||
                surface->thinGlass!=source.thinGlass ||
                !surface->physicalLighting || surface->townBuilding ||
                surface->townStaticZeroFlags || surface->shipBreachCutout)
                throw std::runtime_error("Goldenwake street DX11 Object differs from original CPU source");
            if(!OriginalRenderMeshPairMatchesFactory(mesh))
                throw std::runtime_error("Goldenwake street Object lost its actual successful fresh loader pair.");
            Object object;object.mesh=PirateRender::CopyOriginalRenderMeshProductCpu(mesh);
            PirateRender::ApplyGoldenwakeStreetOriginalObjectCpu64(object,original);
            instance.objects.push_back(std::move(object));
        }
    }
    pirate::town::TextureLibrary sharedTextures(g_renderer.device.Get(),true);
    const PirateWorldData::GoldenwakeIslandFrame islandFrame{
        island.stableIslandId,island.seed,island.gridX,island.gridZ,
        {island.position.x,island.position.y,island.position.z}};
    auto sceneBuildings76b=PirateWorldData::ProduceGoldenwakeBuildingInstanceSourceCpu76b(
        asset.buildingRecords,islandFrame,IsRebuiltGoldenwake(island));
    const auto& sceneBuildings=sceneBuildings76b->instances;
    if (sceneBuildings.size()!=asset.buildings.size())
        throw std::runtime_error("Goldenwake scene/cache building count mismatch");
    const size_t deferredBuildingInsertionOffset = instance.objects.size();
    for (size_t buildingIndex=0;buildingIndex<sceneBuildings.size();++buildingIndex)
    {
        const auto& scene=sceneBuildings[buildingIndex];
        auto& building=asset.buildings[buildingIndex];
        if (scene.instanceId!=building.id || scene.sourceModelPath!=building.path ||
            scene.sourceSignature!=building.signature ||
            scene.parts!=PirateRender::AuthoredPartSelection::AllSourceParts ||
            scene.materialSource!=PirateRender::AuthoredMaterialSource::TownSharedTextures)
            throw std::runtime_error("Goldenwake static scene/cache identity mismatch");
        const uint64_t openingSignature=TownStaticOpeningBatchSignature(scene.sourceSignature);
        const bool preparePerformance = TownShadowPositionReuse::Requested() && IsRebuiltGoldenwake(island);
        if (building.meshOpeningBatchSignature!=openingSignature ||
            building.meshPerformancePrepared!=preparePerformance) building.meshes.clear();
        if (g_deferGoldenwakeBuildingModelsDx11) continue;
        if (building.meshes.empty())
        {
            const auto path=std::filesystem::u8path(ResolveCubeRigAssetPath(scene.sourceModelPath.c_str()));
            TownLoadObservation::Scope transaction("goldenwake_building_transaction",path);
            std::optional<PirateRender::VerifiedDecodedSourceCpu77e> verifiedDecoded;
            if(TownModelReadReuse::enabled)
                verifiedDecoded.emplace(PirateRender::VerifiedDecodedSourceCpu77e::Read(path,scene.sourceSignature,
                    scene.lodPolicy==PirateRender::AuthoredLodPolicy::TownStaticBuilding&&
                    (ReflectionBudget::requested||TownHlod::requested)));
            else
            {
                TownLoadObservation::Scope observation("goldenwake_sync_signature_read_fnv",path);
                std::ifstream source(path,std::ios::binary);
                if (!source)
                {
                    WriteRuntimeDiagnostic("town-resource-missing", "authored=" + scene.sourceModelPath + " resolved=" + std::filesystem::absolute(path).u8string());
                    throw std::runtime_error("Missing Goldenwake building: "+scene.sourceModelPath);
                }
                uint64_t signature=14695981039346656037ull;char buffer[8192];
                while(source)
                {
                    source.read(buffer,sizeof(buffer));observation.bytes+=source.gcount();
                    for (std::streamsize i=0;i<source.gcount();++i)
                        signature=(signature^static_cast<uint8_t>(buffer[i]))*1099511628211ull;
                }
                if (source.bad() || signature!=scene.sourceSignature)
                {
                    WriteRuntimeDiagnostic("town-resource-mismatch", "resolved=" + std::filesystem::absolute(path).u8string() +
                        " expected=" + std::to_string(scene.sourceSignature) + " actual=" + std::to_string(signature));
                    throw std::runtime_error("Goldenwake building/collision revision mismatch: "+scene.sourceModelPath);
                }
                observation.Finish(true,signature);
            }
            building.meshes=LoadAuthoredMeshes(path,nullptr,scene.physicalLighting,false,nullptr,
                scene.lodPolicy==PirateRender::AuthoredLodPolicy::TownStaticBuilding,
                scene.materialSource==PirateRender::AuthoredMaterialSource::TownSharedTextures?&sharedTextures:nullptr,
                scene.sourceSignature,scene.verifiedHomeportSource,nullptr,nullptr,nullptr,nullptr,nullptr,
                verifiedDecoded?&*verifiedDecoded:nullptr);
            transaction.Finish();
            building.meshOpeningBatchSignature=openingSignature;
            building.meshPerformancePrepared=preparePerformance;
        }
        for (const auto& mesh:building.meshes)
        {
            if(!OriginalRenderMeshPairMatchesFactory(mesh))
                throw std::runtime_error("Goldenwake building Object lost its actual successful post-batch loader pair.");
            Object object;object.mesh=PirateRender::CopyOriginalRenderMeshProductCpu(mesh);
            PirateRender::ApplyGoldenwakeGbuildOriginalObjectCpu66(object,scene);
            instance.objects.push_back(std::move(object));
        }
    }
    LoadTownAssetResources(&sharedTextures,asset.tavernSignature);
    // Inspection output belongs to the explicit lab, never the player message UI.
    wchar_t textureReport[4096]{};
    if (TownWorldSourceOverrideEnabled())
    {
        const DWORD length=GetEnvironmentVariableW(L"PIRATEDX_TOWN_TEXTURE_REPORT",textureReport,4096);
        if (length>=4096) throw std::runtime_error("Town texture report path is too long");
        if (length)
        {
            const auto reportPath=std::filesystem::path(textureReport);
            if (!reportPath.parent_path().empty()) std::filesystem::create_directories(reportPath.parent_path());
            std::ofstream report(reportPath);
            report << "{\"texture_references\":" << sharedTextures.requests()
                << ",\"unique_gpu_uploads\":" << sharedTextures.uploads() << "}";
            if (!report) throw std::runtime_error("Cannot write town texture inspection report");
        }
    }
    if (g_townLighting.sourceSignature!=asset.tavernSignature)
        throw std::runtime_error("Goldenwake collision/tavern revision mismatch; re-export the walk bundle");
    LoadGoldenwakeWorldLighting();
    const XMFLOAT3 tavern{island.position.x+asset.tavernPosition.x,asset.tavernPosition.y,island.position.z+asset.tavernPosition.z};
    for (const RenderMesh& mesh:g_townPreview.meshes)
    {
        if (TownNoticePartIndex(mesh)>=0) continue; // Paper and ink follow quest state.
        if(!OriginalRenderMeshPairMatchesFactory(mesh))
            throw std::runtime_error("Goldenwake tavern Object lost its actual successful post-batch loader pair.");
        Object object; object.mesh=PirateRender::CopyOriginalRenderMeshProductCpu(mesh);
        PirateRender::ApplyGoldenwakeGrefOriginalObjectCpu67(object,tavern,asset.tavernYaw);
        instance.objects.push_back(std::move(object));
    }
    instance.boundsCenter={island.position.x,(asset.minimum.y+asset.maximum.y)*.5f,island.position.z};
    instance.boundsRadius=std::max(island.radius+18.f,100.f);
    instance.goldenwakeBuildingInstances76b=std::move(sceneBuildings76b);
    instance.assetsBuilt=true;
    if (g_deferGoldenwakeBuildingModelsDx11)
        EnqueueGoldenwakeBuildingModelsDx11(instance, deferredBuildingInsertionOffset);
}

// Runtime placement/interaction identity does not require town GPU assets.
// Keep it available to a native backend while the DX11 wrapper below retains
// the existing order of visual uploads before publishing the active tavern.
inline void ActivateGoldenwakeWorldTavernCpuState(const Island& island,int islandIndex)
{
    const auto& a=g_goldenwakeWorld;
    g_townPreview.worldInstance=true;
    g_townPreview.enabled=true; g_townPreview.worldSeed=g_game.worldSeed; g_townPreview.islandIndex=islandIndex;
    g_townPreview.position={island.position.x+a.tavernPosition.x,a.tavernPosition.y,island.position.z+a.tavernPosition.z};
    g_townPreview.yaw=a.tavernYaw;
    g_townLighting.position=g_townPreview.position; g_townLighting.yaw=a.tavernYaw;
    g_townLighting.worldSeed=g_game.worldSeed; g_townLighting.islandIndex=islandIndex;
    g_townLighting.active=true; g_townLighting.effectsEnabled=true;
    if (g_townWorldLighting.cpuLoaded || g_townWorldLighting.loaded)
        ActivateTownWorldLighting({island.position.x,island.position.z},g_game.worldSeed,islandIndex);
}

inline void DeactivateGoldenwakeWorldTavernCpuState()
{
    g_townPreview.worldInstance=false;
    g_townPreview.enabled=false;
    g_townLighting.active=false;
    DeactivateTownWorldLighting();
}

struct GoldenwakeWorldTavernCpuPreparation
{
    std::optional<TownWorldLightingRuntime> pendingWorld;
    std::shared_ptr<const TownLightingCpuSource> frozenTavern;
    std::vector<float> frozenRoof;
    std::shared_ptr<const TownFireEmitterSourceCpu> frozenFire;
    std::vector<FireVolume> frozenFireMirror;
};

// Complete original cached-reader policy. No active scene/roof/fire package
// is published until EVERY reader succeeds; no DX11 resource is fabricated.
inline GoldenwakeWorldTavernCpuPreparation ReadGoldenwakeWorldTavernOriginalCpu(
    const GoldenwakeWorldAsset& asset, uint64_t geometryGeneration,
    const TownLightingRuntime& cachedTavern, const TownWorldLightingRuntime& cachedWorld,
    const TownPreviewRuntime& cachedPreview)
{
    if(g_renderer.device || cachedTavern.sky || cachedWorld.loaded || !asset.loaded || !geometryGeneration)
        throw std::runtime_error("Original native tavern reader needs actual full geometry and device-free cache owners.");
    GoldenwakeWorldTavernCpuPreparation pending;
    std::optional<TownLightingCpuSource> tavernSource;
    if (!cachedTavern.nativeCpuSource)
        tavernSource.emplace(ReadTownLightingCpuSource(TownAssetResourcePath(L".ptlight")));
    const uint64_t tavernSignature=tavernSource ? tavernSource->sourceSignature : cachedTavern.sourceSignature;
    if (!asset.tavernSignature || tavernSignature!=asset.tavernSignature ||
        (!tavernSource && cachedTavern.roofHeights.empty()))
        throw std::runtime_error("Goldenwake collision/tavern revision mismatch");

    // Read the same PTFIRE anchors with the validated pending model/light
    // signature, before publishing ANY prepared package. Retain identity of
    // bytes actually parsed; a later disk read cannot authenticate this cache.
    const auto firePath=std::filesystem::absolute(TownAssetResourcePath(L".ptfire")).lexically_normal();
    const auto& fireSource=cachedPreview.nativeFireSource;
    if(!fireSource || fireSource->sourcePath!=firePath ||
        fireSource->modelSourceSignature!=tavernSignature)
    {
        auto source=ReadTownFireEmitterSourceCpu(firePath,tavernSignature);
        pending.frozenFireMirror=source.volumes;
        pending.frozenFire=std::make_shared<const TownFireEmitterSourceCpu>(std::move(source));
    }

    const auto package=GoldenwakeWorldLightingPackagePath();
    const bool worldCpuReady=cachedWorld.cpuLoaded && cachedWorld.nativeCpuSource &&
        cachedWorld.cpuGeometryGeneration==geometryGeneration &&
        cachedWorld.cpuSourcePath==package;
    if (!worldCpuReady && (TownWorldSourceOverrideEnabled() || std::filesystem::exists(package)))
    {
        auto source=ReadTownWorldLightingCpuSource(package,
            GoldenwakeWorldDataPath("buildings.gbuild").parent_path());
        pending.pendingWorld.emplace();
        pending.pendingWorld->nativeCpuSource=std::make_shared<const PirateRender::TownWorldLightSourceCpu>(
            std::move(static_cast<PirateRender::TownWorldLightSourceCpu&>(source)));
        const auto& frozen=*pending.pendingWorld->nativeCpuSource;
        pending.pendingWorld->data=frozen.data;
        // Existing CPU rain/collision queries keep their own vectors; the full
        // derived lighting source remains immutable for native GPU preparation.
        pending.pendingWorld->zones=frozen.zones;
        pending.pendingWorld->cells=frozen.cells;
        pending.pendingWorld->zoneIndices=frozen.zoneIndices;
        pending.pendingWorld->roof=frozen.roof;
        pending.pendingWorld->gridAudit=std::move(source.gridAudit);
        pending.pendingWorld->heightGridAudit=std::move(source.heightGridAudit);
        pending.pendingWorld->cpuSourcePath=package;
        pending.pendingWorld->cpuGeometryGeneration=geometryGeneration;
        pending.pendingWorld->cpuLoaded=true;
    }
    else if (!worldCpuReady && cachedWorld.cpuLoaded)
    {
        // The optional package disappeared after a different world was loaded.
        // Drop its old roof instead of activating it for this island.
        pending.pendingWorld.emplace();
    }

    if (tavernSource)
    {
        pending.frozenTavern=std::make_shared<const TownLightingCpuSource>(std::move(*tavernSource));
        pending.frozenRoof=pending.frozenTavern->roofHeights;
    }
    return pending;
}
inline void PublishGoldenwakeWorldTavernOriginalCpu(GoldenwakeWorldTavernCpuPreparation&& pending)
{
    if (pending.pendingWorld) g_townWorldLighting=std::move(*pending.pendingWorld);
    if (pending.frozenTavern)
    {
        // Keep the full immutable probe/cube/roof source for native upload;
        // the existing rain-cover CPU query still owns its small roof vector.
        g_townLighting.roofHeights=std::move(pending.frozenRoof);
        g_townLighting.data=pending.frozenTavern->data;
        g_townLighting.roofWidth=pending.frozenTavern->roofWidth;
        g_townLighting.roofDepth=pending.frozenTavern->roofDepth;
        g_townLighting.sourceSignature=pending.frozenTavern->sourceSignature;
        g_townLighting.nativeCpuSource=std::move(pending.frozenTavern);
    }
    if(pending.frozenFire)
    {
        // Original Gather's vector remains in the original local order. The
        // immutable package is available even before active/streamed admission.
        g_townPreview.fireSources=std::move(pending.frozenFireMirror);
        g_townPreview.nativeFireSource=std::move(pending.frozenFire);
    }
}
inline void ActivateGoldenwakeWorldTavern(const Island& island,int islandIndex)
{
    LoadTownAssetResources(nullptr,g_goldenwakeWorld.tavernSignature);
    LoadGoldenwakeWorldLighting();
    ActivateGoldenwakeWorldTavernCpuState(island,islandIndex);
}

inline void AddGoldenwakeWorldColliders(const Island& island)
{
    LoadGoldenwakeWorldGeometry();
    const auto world=[&](XMFLOAT3 p) { p.x+=island.position.x;p.z+=island.position.z;return p; };
    for (const auto& t:g_goldenwakeWorld.support) AddSceneTerrainTriangle(world(t.a),world(t.b),world(t.c));
    for (const auto& box:g_goldenwakeWorld.boxes)
    {
        const auto lo=world(box.minimum),hi=world(box.maximum);
        AddSceneBoxCollider({(lo.x+hi.x)*.5f,(lo.y+hi.y)*.5f,(lo.z+hi.z)*.5f},
            (hi.x-lo.x)*.5f,(hi.z-lo.z)*.5f,0,false,-1,(hi.y-lo.y)*.5f,true);
        g_sceneColliders.back().authoredWalkStep=box.walkStep;
    }
    g_townCollisionIndexActive = true;
}

inline void AddGoldenwakeWorldNotices()
{
    if (!g_townPreview.worldInstance || !g_townPreview.enabled) return;
    const auto p=g_townPreview.position;
    const XMMATRIX world=XMMatrixScaling(kTownPreviewScale,kTownPreviewScale,kTownPreviewScale)*
        XMMatrixRotationY(g_townPreview.yaw)*XMMatrixTranslation(p.x,p.y,p.z);
    UpdateTownNoticeMeshes();
    const auto facts=[](const RenderMesh& mesh) {
        return PirateRender::TownNoticeMeshFactsCpu46{bool(mesh.authoredSurface),
            mesh.authoredSurface && mesh.authoredSurface->thinGlass};
    };
    const auto emit=[](std::size_t,const RenderMesh& mesh,int,const PirateRender::OriginalObjectMaterializationCpu41& full) {
        Object object;object.mesh=mesh;
        g_dynamicObjects.push_back(PirateRender::MaterializeOriginalObjectCpu41(std::move(object),full));
    };
    PirateRender::EmitTownNoticePartOriginalObjectsCpu46(g_townPreview.meshes,CaptureTownNoticeMotionCpu(),world,true,
        [](std::size_t,const RenderMesh& mesh){return TownNoticePartIndex(mesh);},facts,emit);
    PirateRender::EmitTownNoticePartOriginalObjectsCpu46(g_townNotices.meshes,CaptureTownNoticeMotionCpu(),world,false,
        [](std::size_t i,const RenderMesh&){return int(i);},facts,emit);
}

template<class Emit>
inline bool EmitGoldenwakeWorldFireVolumesOriginalCpu(Emit&& emit)
{
    if (g_townPreview.islandIndex<0 || g_townPreview.islandIndex>=static_cast<int>(g_game.islands.size())) return false;
    const auto& island=g_game.islands[static_cast<size_t>(g_townPreview.islandIndex)];
    for (auto fire:g_goldenwakeWorld.fireSources)
    {
        PirateRender::TranslateOriginalGoldenwakeFireVolumeCpu(fire,island.position);
        emit(fire);
    }
    return true;
}

inline void AppendGoldenwakeWorldFireVolumes(std::vector<FireVolume>& volumes)
{
    EmitGoldenwakeWorldFireVolumesOriginalCpu(
        [&](const FireVolume& fire) { volumes.push_back(fire); });
}
