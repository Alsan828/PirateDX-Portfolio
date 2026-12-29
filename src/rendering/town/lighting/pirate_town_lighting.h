#pragma once
#include "resources/town/pirate_town_texture_library.h"
#include "rendering/town/pirate_render_town_probe_cpu.h"
#include "rendering/town/pirate_render_town_world_light_cpu.h"
#include <cstddef>

#include "rendering/town/pirate_render_town_preview_scale_original_cpu.h"

inline int TownShadowEnvironmentQuality()
{
    // An absent/invalid override must not mask the normal settings selection.
    static const int environmentQuality = [] {
        wchar_t value[8]{};
        const DWORD size = GetEnvironmentVariableW(L"PIRATEDX_TOWN_SHADOW_QUALITY", value, 8);
        if (size == 1 && value[0] >= L'0' && value[0] <= L'2') return value[0] - L'0';
        return -1;
    }();
    return environmentQuality;
}
inline bool TownShadowTestOverrideActive()
{
    return g_townGameplayTestActive && !g_townFormalPerformanceValidation &&
        ((g_townGameplayTestShadowQuality >= 0 && g_townGameplayTestShadowQuality <= 2) ||
            TownShadowEnvironmentQuality() >= 0);
}
inline int TownShadowRequestedQuality()
{
    if (g_townGameplayTestActive && !g_townFormalPerformanceValidation &&
        g_townGameplayTestShadowQuality >= 0 && g_townGameplayTestShadowQuality <= 2)
        return g_townGameplayTestShadowQuality;
    if (g_townGameplayTestActive && !g_townFormalPerformanceValidation && TownShadowEnvironmentQuality() >= 0)
        return TownShadowEnvironmentQuality();
    return std::clamp(g_game.townQuality, 0, 2);
}

// Model-derived visibility data, independent of collision/gameplay state.
using TownLightingConstants=PirateRender::TownProbeConstantsCpu;
static_assert(sizeof(TownLightingConstants) == 192, "Town lighting CB layout");

struct TownLightingRuntime
{
    ComPtr<ID3D11Buffer> constants;
    ComPtr<ID3D11ShaderResourceView> sky, shadows, roof;
    ComPtr<ID3D11SamplerState> linearSampler, pointSampler;
    TownLightingConstants data{};
    // Native-only immutable full reader output. DX11 retains its original
    // GPU resources/roof data and does not keep another full CPU copy.
    std::shared_ptr<const PirateRender::TownProbeSourceCpu> nativeCpuSource;
    std::vector<float> roofHeights;
    uint32_t roofWidth = 0, roofDepth = 0;
    XMFLOAT3 position{};
    float yaw = 0;
    uint32_t worldSeed = 0;
    uint64_t sourceSignature = 0;
    int islandIndex = -1;
    bool active = false;
    bool effectsEnabled = true;
};
inline TownLightingRuntime g_townLighting;


// Whole-town lighting uses world-position candidate lists. The accepted central
// tavern data above remains an independent calibration, not a legacy fallback.
using TownWorldLight=PirateRender::TownWorldLightCpu;
using TownWorldZone=PirateRender::TownWorldZoneCpu;
using TownWorldCell=PirateRender::TownWorldCellCpu;
using TownWorldLightingConstants=PirateRender::TownWorldLightingConstantsCpu;
static_assert(sizeof(TownWorldLight)==48 && sizeof(TownWorldZone)==48 &&
    sizeof(TownWorldLightingConstants)==96, "Town world lighting layouts");
static_assert(offsetof(TownWorldLightingConstants, shadowQuality)==80,
    "Town world shadow quality must occupy the sixth 16-byte CB vector");
#include "pirate_town_light_grid.h"
#include "pirate_town_light_height_grid.h"
#include "pirate_town_shadow_bounds.h"
inline const bool g_townShadowBoundsRequested=TownEnvironmentFlag(L"PIRATEDX_TOWN_SHADOW_BOUNDS",false);
struct TownWorldLightingRuntime
{
    ComPtr<ID3D11Buffer> constants;
    std::array<ComPtr<ID3D11ShaderResourceView>,8> resources;
    ComPtr<ID3D11ShaderResourceView> shadowMaxima;
    TownWorldLightingConstants data{};
    std::shared_ptr<const PirateRender::TownWorldLightSourceCpu> nativeCpuSource;
    std::vector<TownWorldZone> zones;
    std::vector<TownWorldCell> cells;
    std::vector<uint32_t> zoneIndices;
    std::vector<float> roof;
    TownLightGridAudit gridAudit;
    TownLightHeightGrid::Audit heightGridAudit;
    std::filesystem::path cpuSourcePath;
    uint64_t cpuGeometryGeneration=0;
    uint32_t worldSeed=0;
    int islandIndex=-1;
    bool cpuLoaded=false, loaded=false, active=false; // loaded still means DX11 resources are ready.
};
inline TownWorldLightingRuntime g_townWorldLighting;
inline const bool g_townShadowGather = TownEnvironmentFlag(L"PIRATEDX_TOWN_SHADOW_GATHER", false);

// Updated before any scene bindings in Render; independent labs use High.
inline bool g_townShadowIndependentLab = false;
// Defined after the Goldenwake world asset, whose readiness is also required.
inline bool TownQualityAppliesToCurrentGoldenwake();
inline int TownShadowQuality()
{
    return TownQualityAppliesToCurrentGoldenwake() ? TownShadowRequestedQuality() : 0;
}

inline const char* TownShadowQualityName(int quality)
{
    return quality == 2 ? "PERFORMANCE" : (quality == 1 ? "BALANCED" : "HIGH");
}

namespace TownShadowAudit
{
enum class Pass : size_t { MainOpaque, ReflectionOpaque, MainGlass, ReflectionGlass };
struct Binding { unsigned int binds = 0; int enabled = -1, quality = -1; };
inline std::array<Binding, 4> bindings{};
inline bool historyCut = false;
inline uint64_t historyCuts = 0;
inline int previousQuality = 0;
inline void BeginFrame(bool independentLab)
{
    bindings = {};
    g_townShadowIndependentLab = independentLab;
    historyCut = false;
    const int quality = TownShadowQuality();
    if (quality != previousQuality)
    {
        g_renderer.cloudHistoryValid = false;
        historyCut = true;
        ++historyCuts;
        previousQuality = quality;
    }
}
inline void Record(Pass pass, const TownWorldLightingConstants& data)
{
    auto& binding = bindings[static_cast<size_t>(pass)];
    ++binding.binds;
    binding.enabled = data.gridMinimumCellEnabled.w > .5f ? 1 : 0;
    binding.quality = static_cast<int>(data.shadowQuality.x);
}
inline void WriteCsvHeader(std::ostream& stream)
{
    stream << ",town_shadow_requested_latest,town_shadow_effective_latest,town_shadow_history_cut_latest,town_shadow_history_cuts_total";
    for (const char* pass : {"main_opaque", "reflection_opaque", "main_glass", "reflection_glass"})
        stream << ",town_shadow_" << pass << "_binds_latest,town_shadow_" << pass
            << "_enabled_latest,town_shadow_" << pass << "_quality_latest";
}
inline void WriteCsv(std::ostream& stream)
{
    stream << ',' << TownShadowRequestedQuality() << ',' << TownShadowQuality() << ',' << historyCut << ',' << historyCuts;
    for (const auto& binding : bindings)
        stream << ',' << binding.binds << ',' << binding.enabled << ',' << binding.quality;
}
}

inline uint64_t TownLightingFileSignature(const std::filesystem::path& path)
{
    TownLoadObservation::Scope observation("lighting_signature_read_fnv",path);
    std::ifstream file(path,std::ios::binary);
    if (!file) throw std::runtime_error("Town lighting dependency is missing: "+path.string());
    uint64_t hash=14695981039346656037ull;std::array<char,65536> bytes{};
    while (file.read(bytes.data(),bytes.size()) || file.gcount()){
        observation.bytes+=file.gcount();
        for (std::streamsize i=0;i<file.gcount();++i)
            hash=(hash^static_cast<uint8_t>(bytes[static_cast<size_t>(i)]))*1099511628211ull;
    }
    if (file.bad()) throw std::runtime_error("Cannot hash town lighting dependency");
    observation.Finish(true,hash);return hash;
}
inline size_t TownLightingProduct(uint32_t a,uint32_t b,uint32_t c,size_t limit)
{
    const uint64_t n=static_cast<uint64_t>(a)*b*c;
    if (!a || !b || !c || n>limit) throw std::runtime_error("Town lighting allocation exceeds validated bounds");
    return static_cast<size_t>(n);
}
template<class T> inline ComPtr<ID3D11ShaderResourceView> TownLightingStructured(const std::vector<T>& values)
{
    const T zero{};const size_t count=std::max<size_t>(1,values.size());
    if (count>0x7fffffffu/sizeof(T)) throw std::runtime_error("Town lighting buffer is too large");
    D3D11_BUFFER_DESC desc{};desc.ByteWidth=static_cast<UINT>(count*sizeof(T));
    desc.Usage=D3D11_USAGE_IMMUTABLE;desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    desc.MiscFlags=D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;desc.StructureByteStride=sizeof(T);
    D3D11_SUBRESOURCE_DATA initial{};initial.pSysMem=values.empty()?&zero:values.data();
    ComPtr<ID3D11Buffer> buffer;
    ThrowIfFailed(g_renderer.device->CreateBuffer(&desc,&initial,&buffer),"Town lighting structured buffer failed");
    D3D11_SHADER_RESOURCE_VIEW_DESC view{};view.Format=DXGI_FORMAT_UNKNOWN;
    view.ViewDimension=D3D11_SRV_DIMENSION_BUFFER;view.Buffer.NumElements=static_cast<UINT>(count);
    ComPtr<ID3D11ShaderResourceView> result;
    ThrowIfFailed(g_renderer.device->CreateShaderResourceView(buffer.Get(),&view,&result),"Town lighting structured view failed");
    return result;
}
inline ComPtr<ID3D11ShaderResourceView> TownLightingArray(uint32_t width,uint32_t height,uint32_t layers,
    DXGI_FORMAT format,const void* bytes,uint32_t pixelBytes)
{
    D3D11_TEXTURE2D_DESC desc{};desc.Width=width;desc.Height=height;desc.ArraySize=layers;
    desc.MipLevels=1;desc.Format=format;desc.SampleDesc.Count=1;
    desc.Usage=D3D11_USAGE_IMMUTABLE;desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
    std::vector<D3D11_SUBRESOURCE_DATA> initial(layers);
    for (uint32_t i=0;i<layers;++i)
    {
        initial[i].pSysMem=static_cast<const uint8_t*>(bytes)+static_cast<size_t>(i)*width*height*pixelBytes;
        initial[i].SysMemPitch=width*pixelBytes;
    }
    ComPtr<ID3D11Texture2D> texture;
    ThrowIfFailed(g_renderer.device->CreateTexture2D(&desc,initial.data(),&texture),"Town lighting texture array failed");
    D3D11_SHADER_RESOURCE_VIEW_DESC view{};view.Format=format;view.ViewDimension=D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
    view.Texture2DArray.MipLevels=1;view.Texture2DArray.ArraySize=layers;
    ComPtr<ID3D11ShaderResourceView> result;
    ThrowIfFailed(g_renderer.device->CreateShaderResourceView(texture.Get(),&view,&result),"Town lighting array view failed");
    return result;
}
struct TownWorldLightingCpuSource : PirateRender::TownWorldLightSourceCpu
{
    TownLightGridAudit gridAudit;
    TownLightHeightGrid::Audit heightGridAudit;
};
inline TownWorldLightingCpuSource ReadTownWorldLightingCpuSource(
    const std::filesystem::path& path,const std::filesystem::path& worldDirectory={})
{
    // Full-town radial shadows exceed the single-building 256 MiB budget.
    // Keep the complete 192px faces and validate every payload below.
    pirate::town::Reader reader(path,1024ull*1024*1024);reader.header("GWLIT001");
    const uint32_t dependencyCount=reader.count(128);
    if (!dependencyCount) throw std::runtime_error("Town lighting dependency list is empty");
    pirate::town::TextureLibrary dependencyTextures(nullptr);
    std::array<std::filesystem::path,3> geometrySourcePaths{};
    std::array<uint64_t,3> geometrySourceSignatures{};
    constexpr std::array<const char*,3> geometryNames{
        "assets/models/town_kit/goldenwake_island_rebuild/world/goldenwake_walk.gwalk",
        "assets/models/town_kit/goldenwake_island_rebuild/world/buildings.gbuild",
        "assets/models/town_kit/goldenwake_island_rebuild/world/central_tavern.gref"};
    for (uint32_t i=0;i<dependencyCount;++i)
    {
        const auto name=reader.string();const uint64_t expected=reader.scalar<uint64_t>();
        auto dependency=std::filesystem::u8path(ResolveCubeRigAssetPath(name.c_str()));
        if (!worldDirectory.empty() && (name=="assets/models/town_kit/goldenwake_island_rebuild/world/buildings.gbuild" ||
            name=="assets/models/town_kit/goldenwake_island_rebuild/world/goldenwake_walk.gwalk" ||
            name=="assets/models/town_kit/goldenwake_island_rebuild/world/central_tavern.gref"))
            dependency=worldDirectory/std::filesystem::u8path(name).filename();
        if (dependency.extension()==L".ptex")
        {
            // Omitted loose files cannot locate the install root themselves.
            // The retained shared index can, including launches from another cwd.
            const auto index=std::filesystem::u8path(ResolveCubeRigAssetPath(
                "assets/models/town_kit/shared_runtime/textures.ptshare"));
            const auto relative=std::filesystem::u8path(name).lexically_relative(
                std::filesystem::path("assets/models/town_kit"));
            if (std::filesystem::exists(index) && !relative.empty() && *relative.begin()!=L"..")
                dependency=index.parent_path().parent_path()/relative;
            dependency=dependencyTextures.resolve(dependency);
        }
        if (TownLightingFileSignature(dependency)!=expected)
            throw std::runtime_error("Town lighting is stale for dependency: "+name);
        for(size_t ordinal=0;ordinal<geometryNames.size();++ordinal)if(name==geometryNames[ordinal]) {
            const auto actualPath=std::filesystem::absolute(dependency).lexically_normal();
            if(geometrySourceSignatures[ordinal] &&
                (geometrySourceSignatures[ordinal]!=expected || geometrySourcePaths[ordinal]!=actualPath))
                throw std::runtime_error("Town lighting repeats a changed geometry dependency");
            geometrySourcePaths[ordinal]=actualPath;geometrySourceSignatures[ordinal]=expected;
        }
    }
    if (TownLightingFileSignature(path.parent_path()/"world_light_sources.json")!=reader.scalar<uint64_t>())
        throw std::runtime_error("Town lighting source manifest is stale");
    const uint32_t lightCount=reader.count(4096),zoneCount=reader.count(40);
    const uint32_t gx=reader.count(4096),gz=reader.count(4096);
    const uint32_t lightIndexCount=reader.count(16000000),zoneIndexCount=reader.count(16000000);
    const uint32_t cube=reader.count(1024),skyW=reader.count(2048),skyD=reader.count(2048),skyLayers=reader.count(2048);
    const uint32_t roofW=reader.count(2048),roofD=reader.count(2048);
    if (!lightCount || !zoneCount || cube!=192) throw std::runtime_error("Invalid high-quality town lighting dimensions");
    TownWorldLightingCpuSource source;
    source.geometrySourcePaths=std::move(geometrySourcePaths);
    source.geometrySourceSignatures=geometrySourceSignatures;
    source.cube=cube;source.skyWidth=skyW;source.skyDepth=skyD;source.skyLayers=skyLayers;
    source.roofWidth=roofW;source.roofDepth=roofD;
    auto scalar=[&]() { float v=reader.scalar<float>();pirate::town::RequireFinite(v);return v; };
    const float minX=scalar(),minZ=scalar(),cell=scalar(),step=scalar();
    if (cell<=0 || step!=.5f) throw std::runtime_error("Invalid town lighting grid spacing");
    source.data.gridMinimumCellEnabled={minX,minZ,1/cell,0};
    source.data.gridDimensionsCounts={gx,gz,lightCount,zoneCount};
    source.data.atlasDimensions={skyW,skyD,skyLayers,cube};
    source.data.shadowRoofDimensions={cube*8,8,roofW,roofD};
    source.lights.resize(lightCount);
    for (auto& l:source.lights)
    {
        float v[12];for (float& x:v)x=scalar();
        if (v[3]<=0 || v[7]<0 || v[8]<0 || v[9]<0 || v[10]<0 || v[11]<0 ||
            (v[11]>6 && (v[11]<1024 || v[11]>66559)) || v[11]!=floorf(v[11]))
            throw std::runtime_error("Invalid town fixture parameters");
        l={{v[0],v[1],v[2],v[3]},{v[4],v[5],v[6],v[7]},{v[8],v[9],v[10],v[11]}};
    }
    source.zones.resize(zoneCount);
    for (auto& z:source.zones)
    {
        const float x=scalar(),y=scalar(),zz=scalar(),spacing=scalar();z.minimumStep={x,y,zz,spacing};
        uint32_t v[8];for (auto& a:v)a=reader.scalar<uint32_t>();
        if (spacing!=step || !v[0] || !v[1] || !v[2] || v[0]>skyW || v[2]>skyD ||
            v[3]>skyLayers || v[1]>skyLayers-v[3] || !v[4] || !v[5] || v[4]>roofW || v[5]>roofD || v[6]>=zoneCount)
            throw std::runtime_error("Invalid town sky/roof region");
        z.dimensionsBase={v[0],v[1],v[2],v[3]};z.roofDimensions={v[4],v[5],v[6],v[7]};
    }
    source.cells.resize(TownLightingProduct(gx,gz,1,4000000));
    reader.bytes(source.cells.data(),source.cells.size()*sizeof(TownWorldCell));
    source.lightIndices.resize(lightIndexCount);source.zoneIndices.resize(zoneIndexCount);
    reader.bytes(source.lightIndices.data(),source.lightIndices.size()*4);reader.bytes(source.zoneIndices.data(),source.zoneIndices.size()*4);
    for (auto i:source.lightIndices)if(i>=lightCount)throw std::runtime_error("Invalid town light index");
    for (auto i:source.zoneIndices)if(i>=zoneCount)throw std::runtime_error("Invalid town zone index");
    for (const auto& c:source.cells)
        if (c.lightOffset>lightIndexCount || c.lightCount>lightIndexCount-c.lightOffset ||
            c.zoneOffset>zoneIndexCount || c.zoneCount>zoneIndexCount-c.zoneOffset)
            throw std::runtime_error("Invalid town cell list range");
    source.sky.resize(TownLightingProduct(skyW,skyD,skyLayers,256000000));
    std::vector<float> shadows(TownLightingProduct(cube,cube,lightCount*6,256000000));
    source.roof.resize(TownLightingProduct(roofW,roofD,zoneCount,64000000));
    reader.bytes(source.sky.data(),source.sky.size());reader.bytes(shadows.data(),shadows.size()*4);
    reader.bytes(source.roof.data(),source.roof.size()*4);reader.finish();
    for (float v:shadows){pirate::town::RequireFinite(v);if(v<0)throw std::runtime_error("Invalid radial depth");}
    for (float v:source.roof)pirate::town::RequireFinite(v);
    source.gridAudit = DeriveTownLightGrid4m(source.data, source.cells, source.lightIndices, source.lights, cell, reader.sourceBytes());
    source.heightGridAudit = TownLightHeightGrid::Derive(
        TownEnvironmentFlag(L"PIRATEDX_TOWN_LIGHT_HEIGHT_GRID",false),source.data,source.cells,source.lightIndices,source.lights);
    source.shadowLayers=(lightCount*6+63)/64;source.shadowWidth=cube*8;
    source.packedShadows.resize(TownLightingProduct(source.shadowWidth,source.shadowWidth,source.shadowLayers,270000000),0);
    for (uint32_t face=0;face<lightCount*6;++face)
        for (uint32_t y=0;y<cube;++y)
            std::copy_n(shadows.data()+(static_cast<size_t>(face)*cube+y)*cube,cube,
                source.packedShadows.data()+(static_cast<size_t>(face/64)*source.shadowWidth+(face/8%8)*cube+y)*source.shadowWidth+(face%8)*cube);
    return source;
}
inline void LoadTownWorldLighting(const std::filesystem::path& path,const std::filesystem::path& worldDirectory={})
{
    auto source=ReadTownWorldLightingCpuSource(path,worldDirectory);
    TownWorldLightingRuntime pending;
    pending.data=source.data;
    pending.resources[0]=TownLightingStructured(source.lights);pending.resources[1]=TownLightingStructured(source.zones);
    pending.resources[2]=TownLightingStructured(source.cells);pending.resources[3]=TownLightingStructured(source.lightIndices);
    pending.resources[4]=TownLightingStructured(source.zoneIndices);
    pending.resources[5]=TownLightingArray(source.skyWidth,source.skyDepth,source.skyLayers,DXGI_FORMAT_R8_UNORM,source.sky.data(),1);
    pending.resources[6]=TownLightingArray(source.shadowWidth,source.shadowWidth,source.shadowLayers,DXGI_FORMAT_R32_FLOAT,source.packedShadows.data(),4);
    pending.resources[7]=TownLightingArray(source.roofWidth,source.roofDepth,static_cast<uint32_t>(source.zones.size()),DXGI_FORMAT_R32_FLOAT,source.roof.data(),4);
    if(g_townShadowBoundsRequested)
    {
        const auto pyramid=TownShadowBounds::Build(source.packedShadows,source.cube,source.shadowLayers);
        D3D11_TEXTURE2D_DESC desc{};desc.Width=desc.Height=pyramid.width;desc.MipLevels=4;desc.ArraySize=source.shadowLayers;
        desc.Format=DXGI_FORMAT_R32_FLOAT;desc.SampleDesc.Count=1;desc.Usage=D3D11_USAGE_IMMUTABLE;desc.BindFlags=D3D11_BIND_SHADER_RESOURCE;
        std::vector<D3D11_SUBRESOURCE_DATA> initial(source.shadowLayers*4);
        size_t bytes=0;
        for(uint32_t layer=0;layer<source.shadowLayers;++layer)for(uint32_t mip=0;mip<4;++mip)
        {
            const uint32_t width=pyramid.width>>mip;auto& data=initial[layer*4+mip];
            data.pSysMem=pyramid.levels[mip].data()+size_t(layer)*width*width;data.SysMemPitch=width*4;
            bytes+=size_t(width)*width*4;
        }
        ComPtr<ID3D11Texture2D> texture;
        HRESULT result=g_renderer.device->CreateTexture2D(&desc,initial.data(),&texture);
        if(SUCCEEDED(result))result=g_renderer.device->CreateShaderResourceView(texture.Get(),nullptr,&pending.shadowMaxima);
        if(g_townPerfEnabled)
        {
            std::ofstream audit(TownPerformanceDirectory()/"shadow_bounds.json");
            audit<<"{\"requested\":true,\"ready\":"<<(pending.shadowMaxima?"true":"false")
                <<",\"bytes\":"<<bytes<<",\"layers\":"<<source.shadowLayers<<",\"hresult\":"<<uint32_t(result)<<"}";
        }
    }
    D3D11_BUFFER_DESC cb{};cb.ByteWidth=sizeof(TownWorldLightingConstants);cb.Usage=D3D11_USAGE_DEFAULT;cb.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
    ThrowIfFailed(g_renderer.device->CreateBuffer(&cb,nullptr,&pending.constants),"Town world lighting constants failed");
    pending.zones=std::move(source.zones);pending.cells=std::move(source.cells);
    pending.zoneIndices=std::move(source.zoneIndices);pending.roof=std::move(source.roof);
    pending.gridAudit=std::move(source.gridAudit);pending.heightGridAudit=std::move(source.heightGridAudit);
    pending.cpuLoaded=true;pending.loaded=true;g_townWorldLighting=std::move(pending);
    WriteTownLightGridAudit(g_townWorldLighting.gridAudit);
    if(g_townPerfEnabled)
    {
        const auto& audit=g_townWorldLighting.heightGridAudit;
        std::ofstream out(TownPerformanceDirectory()/"world_light_height_grid.json");
        out<<"{\"requested\":"<<audit.requested<<",\"applied\":"<<audit.applied
            <<",\"reason\":\""<<audit.reason<<"\",\"references\":"<<audit.references
            <<",\"rejected\":"<<audit.rejected<<",\"layers\":"<<g_townWorldLighting.data.shadowQuality.z<<"}";
    }
}
inline void ActivateTownWorldLighting(const XMFLOAT2& islandXZ,uint32_t worldSeed,int islandIndex)
{
    if (!g_townWorldLighting.cpuLoaded && !g_townWorldLighting.loaded)
        throw std::runtime_error("Town world lighting must be loaded before activation");
    auto& r=g_townWorldLighting;r.data.originInverseScale={islandXZ.x,0,islandXZ.y,1/kTownPreviewScale};
    r.worldSeed=worldSeed;r.islandIndex=islandIndex;r.active=true;
}
inline void DeactivateTownWorldLighting(){g_townWorldLighting.active=false;}
// Current b7 binding only, not the historical per-frame shadow audit or r.data.
inline bool g_townSharedSurfaceWorldBindingReady = false;
inline bool TownSharedSurfaceWorldBindingReady() { return g_townSharedSurfaceWorldBindingReady; }
inline void UnbindTownWorldLighting();
inline void BindTownWorldLighting(bool enabled, TownShadowAudit::Pass pass)
{
    g_townSharedSurfaceWorldBindingReady = false;
    auto& r=g_townWorldLighting;
    if (!r.loaded || !PirateTownContent::Enabled()) { UnbindTownWorldLighting();return; }
    auto data=r.data;data.gridMinimumCellEnabled.w=enabled && r.active && g_townLighting.effectsEnabled &&
        r.worldSeed==g_game.worldSeed ? 1.f:0.f;
    data.shadowQuality={static_cast<uint32_t>(TownShadowQuality()),g_townShadowGather?1u:0u,r.data.shadowQuality.z,r.shadowMaxima?1u:0u};
    g_renderer.context->UpdateSubresource(r.constants.Get(),0,nullptr,&data,0,0);
    ID3D11Buffer* cb=r.constants.Get();g_renderer.context->PSSetConstantBuffers(7,1,&cb);
    TownShadowAudit::Record(pass, data);
    ID3D11ShaderResourceView* maps[8];for(size_t i=0;i<8;++i)maps[i]=r.resources[i].Get();
    g_renderer.context->PSSetShaderResources(24,8,maps);
    ID3D11ShaderResourceView* maximum=r.shadowMaxima.Get();g_renderer.context->PSSetShaderResources(32,1,&maximum);
    g_townSharedSurfaceWorldBindingReady = pass == TownShadowAudit::Pass::MainOpaque &&
        data.gridMinimumCellEnabled.w == 1.0f;
}
inline void UnbindTownWorldLighting()
{
    g_townSharedSurfaceWorldBindingReady = false;
    ID3D11Buffer* cb=nullptr;g_renderer.context->PSSetConstantBuffers(7,1,&cb);
    ID3D11ShaderResourceView* maps[8]{};g_renderer.context->PSSetShaderResources(24,8,maps);
    ID3D11ShaderResourceView* maximum=nullptr;g_renderer.context->PSSetShaderResources(32,1,&maximum);
}
inline bool TownWorldHasRainCover(const XMFLOAT3& worldPosition)
{
    const auto& r=g_townWorldLighting;
    if ((!r.cpuLoaded && !r.loaded) || !r.active || !g_townLighting.effectsEnabled || !IsWorldIslandWalk() ||
        r.worldSeed!=g_game.worldSeed || r.islandIndex!=g_game.activeWorldIslandIndex)return false;
    const float x=(worldPosition.x-r.data.originInverseScale.x)/kTownPreviewScale;
    const float y=worldPosition.y/kTownPreviewScale;
    const float z=(worldPosition.z-r.data.originInverseScale.z)/kTownPreviewScale;
    const auto& grid=r.data.gridMinimumCellEnabled;const auto dims=r.data.gridDimensionsCounts;
    const int ix=static_cast<int>(std::floor((x-grid.x)*grid.z)),iz=static_cast<int>(std::floor((z-grid.y)*grid.z));
    if(ix<0 || iz<0 || ix>=static_cast<int>(dims.x) || iz>=static_cast<int>(dims.y))return false;
    const auto& cell=r.cells[static_cast<size_t>(iz)*dims.x+ix];
    for(uint32_t n=0;n<cell.zoneCount;++n)
    {
        const auto& zone=r.zones[r.zoneIndices[cell.zoneOffset+n]];
        const float px=(x-zone.minimumStep.x)/.25f,pz=(z-zone.minimumStep.z)/.25f;
        if(px<0 || pz<0 || px>=zone.roofDimensions.x || pz>=zone.roofDimensions.y || y<zone.minimumStep.y)continue;
        const size_t index=(static_cast<size_t>(zone.roofDimensions.z)*r.data.shadowRoofDimensions.w+static_cast<uint32_t>(pz))*r.data.shadowRoofDimensions.z+static_cast<uint32_t>(px);
        if(y+.12f<r.roof[index])return true;
    }
    return false;
}

inline void InitializeTownLighting()
{
    if (!PirateTownContent::Enabled() || g_townLighting.constants) return;
    g_townLighting = {};
    g_townWorldLighting = {};
    D3D11_BUFFER_DESC cb{};
    cb.ByteWidth = sizeof(TownLightingConstants);
    cb.Usage = D3D11_USAGE_DEFAULT;
    cb.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    ThrowIfFailed(g_renderer.device->CreateBuffer(&cb, nullptr, &g_townLighting.constants), "Town lighting constants failed");
    D3D11_SAMPLER_DESC sampler{};
    sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sampler.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sampler.ComparisonFunc = D3D11_COMPARISON_NEVER;
    sampler.MaxLOD = 0;
    ThrowIfFailed(g_renderer.device->CreateSamplerState(&sampler, &g_townLighting.linearSampler), "Town probe sampler failed");
    sampler.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
    ThrowIfFailed(g_renderer.device->CreateSamplerState(&sampler, &g_townLighting.pointSampler), "Town shadow sampler failed");
}

// Validated PTLIT data remains owned by the caller until a graphics backend
// uploads it. Rain-cover queries can use the roof data without a DX11 device.
using TownLightingCpuSource=PirateRender::TownProbeSourceCpu;

inline TownLightingCpuSource ReadTownLightingCpuSource(const std::filesystem::path& path)
{
    pirate::town::Reader reader(path);
    reader.header("PTLIT001");
    const uint32_t nx = reader.count(128), ny = reader.count(128), nz = reader.count(128);
    const uint32_t face = reader.count(1024);
    const uint32_t rx = reader.count(512), rz = reader.count(512), lights = reader.count(3);
    if (!nx || !ny || !nz || !face || !rx || !rz || lights != 3)
        throw std::runtime_error("Invalid town lighting dimensions");
    const uint64_t expectedSignature = reader.scalar<uint64_t>();
    auto sourcePath = path;
    sourcePath.replace_extension(".ptown");
    std::ifstream source(sourcePath, std::ios::binary);
    if (!source) throw std::runtime_error("Town lighting source bundle is missing");
    uint64_t signature = 14695981039346656037ull;
    std::array<char, 16384> chunk{};
    while (source.read(chunk.data(), chunk.size()) || source.gcount())
        for (std::streamsize i = 0; i < source.gcount(); ++i)
            signature = (signature ^ static_cast<uint8_t>(chunk[static_cast<size_t>(i)])) * 1099511628211ull;
    if (source.bad() || signature != expectedSignature)
        throw std::runtime_error("Town lighting is stale; rebake it for the current PTOWN bundle");
    TownLightingConstants data{};
    float bounds[4]{};
    for (auto& value : bounds) { value = reader.scalar<float>(); pirate::town::RequireFinite(value); }
    if (bounds[3] <= 0) throw std::runtime_error("Invalid town probe spacing");
    data.minimumEnabled = {bounds[0], bounds[1], bounds[2], 0};
    data.inverseExtent = {1.0f / (nx * bounds[3]), 1.0f / (ny * bounds[3]), 1.0f / (nz * bounds[3]), 0};
    for (uint32_t i = 0; i < lights; ++i)
    {
        float values[8]{};
        for (auto& value : values) { value = reader.scalar<float>(); pirate::town::RequireFinite(value); }
        if (values[3] <= 0 || values[7] < 0) throw std::runtime_error("Invalid town emitter");
        data.lightPositionRadius[i] = {values[0], values[1], values[2], values[3]};
        data.lightColorIntensity[i] = {values[4], values[5], values[6], values[7]};
    }
    TownLightingCpuSource result;
    result.data = data;
    result.sourceSignature = expectedSignature;
    result.probeWidth = nx; result.probeHeight = ny; result.probeDepth = nz;
    result.shadowFaceSize = face;
    result.roofWidth = rx; result.roofDepth = rz;
    result.probes.resize(static_cast<size_t>(nx) * ny * nz);
    result.distances.resize(static_cast<size_t>(face) * face * 18);
    result.roofHeights.resize(static_cast<size_t>(rx) * rz);
    reader.bytes(result.probes.data(), result.probes.size());
    reader.bytes(result.distances.data(), result.distances.size() * sizeof(float));
    reader.bytes(result.roofHeights.data(), result.roofHeights.size() * sizeof(float));
    reader.finish();
    for (float value : result.distances)
    {
        pirate::town::RequireFinite(value);
        if (value < 0 || value > 80.001f) throw std::runtime_error("Invalid town shadow distance");
    }
    for (float value : result.roofHeights) pirate::town::RequireFinite(value);
    return result;
}

inline void LoadTownLighting(const std::filesystem::path& path)
{
    if (g_townLighting.sky) return;
    TownLightingCpuSource source = ReadTownLightingCpuSource(path);
    const uint32_t nx = source.probeWidth, ny = source.probeHeight, nz = source.probeDepth;
    const uint32_t face = source.shadowFaceSize;
    const uint32_t rx = source.roofWidth, rz = source.roofDepth;

    // Publish only after every texture succeeds, so a failed load can be retried.
    ComPtr<ID3D11ShaderResourceView> sky, shadows, roof;
    D3D11_TEXTURE3D_DESC volume{};
    volume.Width = nx; volume.Height = ny; volume.Depth = nz;
    volume.MipLevels = 1; volume.Format = DXGI_FORMAT_R8_UNORM;
    volume.Usage = D3D11_USAGE_IMMUTABLE; volume.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA initial{};
    initial.pSysMem = source.probes.data(); initial.SysMemPitch = nx; initial.SysMemSlicePitch = nx * ny;
    ComPtr<ID3D11Texture3D> volumeTexture;
    ThrowIfFailed(g_renderer.device->CreateTexture3D(&volume, &initial, &volumeTexture), "Town sky upload failed");
    ThrowIfFailed(g_renderer.device->CreateShaderResourceView(volumeTexture.Get(), nullptr, &sky), "Town sky view failed");
    D3D11_TEXTURE2D_DESC texture{};
    texture.Width = texture.Height = face;
    texture.MipLevels = 1; texture.ArraySize = 18;
    texture.Format = DXGI_FORMAT_R32_FLOAT; texture.SampleDesc.Count = 1;
    texture.Usage = D3D11_USAGE_IMMUTABLE; texture.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    texture.MiscFlags = D3D11_RESOURCE_MISC_TEXTURECUBE;
    std::array<D3D11_SUBRESOURCE_DATA, 18> faces{};
    for (size_t i = 0; i < faces.size(); ++i)
    {
        faces[i].pSysMem = source.distances.data() + i * face * face;
        faces[i].SysMemPitch = face * sizeof(float);
    }
    ComPtr<ID3D11Texture2D> cubeTexture;
    ThrowIfFailed(g_renderer.device->CreateTexture2D(&texture, faces.data(), &cubeTexture), "Town shadows upload failed");
    D3D11_SHADER_RESOURCE_VIEW_DESC srv{};
    srv.Format = texture.Format; srv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURECUBEARRAY;
    srv.TextureCubeArray.MipLevels = 1; srv.TextureCubeArray.NumCubes = 3;
    ThrowIfFailed(g_renderer.device->CreateShaderResourceView(cubeTexture.Get(), &srv, &shadows), "Town shadow view failed");
    texture.Width = rx; texture.Height = rz; texture.ArraySize = 1; texture.MiscFlags = 0;
    initial = {}; initial.pSysMem = source.roofHeights.data(); initial.SysMemPitch = rx * sizeof(float);
    ComPtr<ID3D11Texture2D> roofTexture;
    ThrowIfFailed(g_renderer.device->CreateTexture2D(&texture, &initial, &roofTexture), "Town roof upload failed");
    ThrowIfFailed(g_renderer.device->CreateShaderResourceView(roofTexture.Get(), nullptr, &roof), "Town roof view failed");
    g_townLighting.data = source.data;
    g_townLighting.sourceSignature = source.sourceSignature;
    g_townLighting.sky = std::move(sky); g_townLighting.shadows = std::move(shadows); g_townLighting.roof = std::move(roof);
    g_townLighting.roofHeights = std::move(source.roofHeights);
    g_townLighting.roofWidth = rx; g_townLighting.roofDepth = rz;
}

inline bool TownPreviewHasRainCover(const XMFLOAT3& worldPosition)
{
    if (TownWorldHasRainCover(worldPosition)) return true;
    if (!IsWorldIslandWalk() || g_game.worldSeed != g_townLighting.worldSeed ||
        g_game.activeWorldIslandIndex != g_townLighting.islandIndex || !g_townLighting.active || !g_townLighting.effectsEnabled || g_townLighting.roofHeights.empty()) return false;
    const float x = worldPosition.x - g_townLighting.position.x;
    const float z = worldPosition.z - g_townLighting.position.z;
    const float c = std::cos(g_townLighting.yaw), s = std::sin(g_townLighting.yaw);
    const float localX = (x * c - z * s) / kTownPreviewScale;
    const float localZ = (x * s + z * c) / kTownPreviewScale;
    const float y = (worldPosition.y - g_townLighting.position.y) / kTownPreviewScale;
    const auto& data = g_townLighting.data;
    const float u = (localX - data.minimumEnabled.x) * data.inverseExtent.x;
    const float v = (localZ - data.minimumEnabled.z) * data.inverseExtent.z;
    if (u < 0 || u >= 1 || v < 0 || v >= 1 || y < data.minimumEnabled.y) return false;
    const auto ix = static_cast<uint32_t>(u * g_townLighting.roofWidth);
    const auto iz = static_cast<uint32_t>(v * g_townLighting.roofDepth);
    return y + 0.12f < g_townLighting.roofHeights[static_cast<size_t>(iz) * g_townLighting.roofWidth + ix];
}

// Bound only during scene drawing, including reflection; HUD/other passes get null.
struct TownLightingPass
{
    explicit TownLightingPass(bool enabled, TownShadowAudit::Pass pass)
    {
        enabled=enabled && PirateTownContent::Enabled() && PirateGraphics::showcase.localLights;
        BindTownWorldLighting(enabled, pass);
        const auto cb=PirateRender::ResolveTownProbeConstantsCpu(g_townLighting.data,
            kTownPreviewScale,g_townLighting.yaw,g_townLighting.position,
            enabled,g_townLighting.active,g_townLighting.effectsEnabled,bool(g_townLighting.sky));
        if(g_townLighting.constants)
            g_renderer.context->UpdateSubresource(g_townLighting.constants.Get(), 0, nullptr, &cb, 0, 0);
        ID3D11Buffer* buffer = g_townLighting.constants.Get();
        g_renderer.context->PSSetConstantBuffers(5, 1, &buffer);
        ID3D11ShaderResourceView* maps[] = {g_townLighting.sky.Get(), g_townLighting.shadows.Get(), g_townLighting.roof.Get()};
        g_renderer.context->PSSetShaderResources(20, 3, maps);
        ID3D11SamplerState* samplers[] = {g_townLighting.linearSampler.Get(), g_townLighting.pointSampler.Get()};
        g_renderer.context->PSSetSamplers(5, 2, samplers);
    }
    ~TownLightingPass()
    {
        UnbindTownWorldLighting();
        ID3D11Buffer* buffer = nullptr;
        g_renderer.context->PSSetConstantBuffers(5, 1, &buffer);
        ID3D11ShaderResourceView* maps[3]{};
        g_renderer.context->PSSetShaderResources(20, 3, maps);
        ID3D11SamplerState* samplers[2]{};
        g_renderer.context->PSSetSamplers(5, 2, samplers);
    }
};

inline constexpr const char* kTownLightingShader = R"(
cbuffer TownLighting : register(b5)
{
    matrix townWorldToLocal;
    float4 townMinimumEnabled;
    float4 townInverseExtent;
    float4 townLightPositionRadius[3];
    float4 townLightColorIntensity[3];
};
Texture3D<float> townSky : register(t20);
TextureCubeArray<float> townShadows : register(t21);
Texture2D<float> townRoof : register(t22);
SamplerState townLinear : register(s5);
SamplerState townPoint : register(s6);

cbuffer TownWorldLighting : register(b7)
{
    float4 twOriginInverseScale;
    float4 twGridMinimumCellEnabled;
    uint4 twGridDimensionsCounts;
    uint4 twAtlasDimensions;
    uint4 twShadowRoofDimensions;
    uint4 twShadowQuality; // x: 0 High, 1 Balanced, 2 Performance.
};
struct TWLight { float4 positionRadius; float4 colorIntensity; float4 parameters; };
struct TWZone { float4 minimumStep; uint4 dimensionsBase; uint4 roofDimensions; };
StructuredBuffer<TWLight> twLights : register(t24);
StructuredBuffer<TWZone> twZones : register(t25);
StructuredBuffer<uint4> twCells : register(t26);
StructuredBuffer<uint> twLightIndices : register(t27);
StructuredBuffer<uint> twZoneIndices : register(t28);
Texture2DArray<float> twSky : register(t29);
Texture2DArray<float> twShadows : register(t30);
Texture2DArray<float> twRoof : register(t31);
float3 TownWorldLocal(float3 p){return (p-twOriginInverseScale.xyz)*twOriginInverseScale.w;}
uint4 TownWorldCell(float3 p)
{
    if(twGridMinimumCellEnabled.w<.5f)return uint4(0,0,0,0);
    int2 cell=(int2)floor((p.xz-twGridMinimumCellEnabled.xy)*twGridMinimumCellEnabled.z);
    if(any(cell<0) || any(cell>=int2(twGridDimensionsCounts.xy)))return uint4(0,0,0,0);
    return twCells[cell.y*twGridDimensionsCounts.x+cell.x];
}
uint4 TownWorldLightCell(float3 p)
{
    if(twShadowQuality.z==0)return TownWorldCell(p);
    if(twGridMinimumCellEnabled.w<.5f)return uint4(0,0,0,0);
    int2 cell=(int2)floor((p.xz-twGridMinimumCellEnabled.xy)*twGridMinimumCellEnabled.z);
    if(any(cell<0)||any(cell>=int2(twGridDimensionsCounts.xy)))return uint4(0,0,0,0);
    // Exact powers of two, matching TownLightHeightGrid. Outside the finite
    // domain keep the complete original XZ list, including its zone fields.
    int layer=(int)floor((p.y+16.0f)*.25f);
    uint base=cell.y*twGridDimensionsCounts.x+cell.x;
    if(layer<0||layer>=int(twShadowQuality.z))return twCells[base];
    return twCells[(layer+1)*twGridDimensionsCounts.x*twGridDimensionsCounts.y+base];
}
float TownWorldSkyVisibility(float3 worldPosition)
{
    if(twGridMinimumCellEnabled.w<.5f)return 1;
    float3 p=TownWorldLocal(worldPosition);uint4 cell=TownWorldCell(p);float result=1;
    [loop]for(uint n=0;n<cell.w;++n)
    {
        TWZone zone=twZones[twZoneIndices[cell.z+n]];
        float3 q=(p-zone.minimumStep.xyz)/zone.minimumStep.w;
        float3 dims=float3(zone.dimensionsBase.xyz);
        if(any(q<0) || any(q>=dims))continue;
        float fade=saturate(min(min(q.x,dims.x-q.x),min(min(q.y,dims.y-q.y),min(q.z,dims.z-q.z))));
        float2 uv=clamp(q.xz,float2(.5f,.5f),dims.xz-.5f)/float2(twAtlasDimensions.xy);
        float layer=clamp(q.y-.5f,0,dims.y-1);
        float y0=floor(layer),y1=min(y0+1,dims.y-1);
        float a=twSky.SampleLevel(townLinear,float3(uv,zone.dimensionsBase.w+y0),0);
        float b=twSky.SampleLevel(townLinear,float3(uv,zone.dimensionsBase.w+y1),0);
        result=min(result,lerp(1,lerp(a,b,frac(layer)),fade));
    }
    return result;
}
float TownWorldRainShelter(float3 worldPosition)
{
    if(twGridMinimumCellEnabled.w<.5f)return 0;
    float3 p=TownWorldLocal(worldPosition);uint4 cell=TownWorldCell(p);
    [loop]for(uint n=0;n<cell.w;++n)
    {
        TWZone zone=twZones[twZoneIndices[cell.z+n]];
        float2 q=(p.xz-zone.minimumStep.xz)/.25f;
        if(any(q<0) || any(q>=float2(zone.roofDimensions.xy)) || p.y<zone.minimumStep.y)continue;
        float height=twRoof.Load(int4((int2)q,zone.roofDimensions.z,0));
        if(p.y+.12f<height)return 1;
    }
    return 0;
}
void TownWorldCubeAddress(float3 ray,out uint face,out float2 uv)
{
    float3 a=abs(ray);float major;
    if(a.x>=a.y && a.x>=a.z)
    {
        major=a.x;
        if(ray.x>=0){face=0;uv=float2(-ray.z,-ray.y);}else{face=1;uv=float2(ray.z,-ray.y);}
    }
    else if(a.y>=a.z)
    {
        major=a.y;
        if(ray.y>=0){face=2;uv=float2(ray.x,ray.z);}else{face=3;uv=float2(ray.x,-ray.z);}
    }
    else
    {
        major=a.z;
        if(ray.z>=0){face=4;uv=float2(ray.x,-ray.y);}else{face=5;uv=float2(-ray.x,-ray.y);}
    }
    uv=uv/max(major,.00001f)*.5f+.5f;
}
float3 TownWorldCubeRay(uint face,float2 uv)
{
    uv=uv*2-1;float3 ray;
    if(face==0)ray=float3(1,-uv.y,-uv.x);
    else if(face==1)ray=float3(-1,-uv.y,uv.x);
    else if(face==2)ray=float3(uv.x,1,uv.y);
    else if(face==3)ray=float3(uv.x,-1,-uv.y);
    else if(face==4)ray=float3(uv.x,-uv.y,1);
    else ray=float3(-uv.x,-uv.y,-1);
    return normalize(ray);
}
float TownWorldShadowStored(float3 sampledDirection,float stored,float receiverDistance,float planeDistance,float3 planeNormal)
{
    float denominator=dot(sampledDirection,planeNormal);
    float expected=receiverDistance;
    if(abs(denominator)>.0001f && planeDistance*denominator>0)
        expected=planeDistance/denominator;
    return expected<=stored+.018f ? 1:0;
}
float TownWorldShadowTexel(uint face,int2 pixel,float receiverDistance,float planeDistance,float3 planeNormal,uint index)
{
    uint cube=twAtlasDimensions.w;
    float3 sampledDirection=TownWorldCubeRay(face,(float2(pixel)+.5f)/float(cube));
    // Continue across the cube face, never into a neighbouring light's tile.
    if(any(pixel<0) || any(pixel>=int(cube)))
    {
        float2 adjacentUv;
        TownWorldCubeAddress(sampledDirection,face,adjacentUv);
        pixel=(int2)clamp(floor(adjacentUv*cube),0,float(cube-1));
        sampledDirection=TownWorldCubeRay(face,(float2(pixel)+.5f)/float(cube));
    }
    uint tile=index*6+face;
    int2 atlasPixel=pixel+int2(tile%8,(tile/8)%8)*cube;
    float stored=twShadows.Load(int4(atlasPixel,tile/64,0));
    return TownWorldShadowStored(sampledDirection,stored,receiverDistance,planeDistance,planeNormal);
}
float TownWorldShadowCompare(float3 sampleRay,float receiverDistance,float planeDistance,float3 planeNormal,uint index)
{
    uint face;float2 uv;TownWorldCubeAddress(sampleRay,face,uv);
    float2 texel=uv*twAtlasDimensions.w-.5f;
    int2 base=(int2)floor(texel);float2 weight=frac(texel);
    [branch] if(twShadowQuality.y!=0 && all(base>=0) && all(base+1<int(twAtlasDimensions.w)))
    {
        // One unfiltered gather returns the SAME four R32_FLOAT texels. At
        // cube-face seams retain the original neighbour-face addressing.
        uint cube=twAtlasDimensions.w,tile=index*6+face;
        int2 atlasBase=base+int2(tile%8,(tile/8)%8)*cube;
        float4 depths=twShadows.GatherRed(townPoint,float3((float2(atlasBase)+1.0f)/float(cube*8),tile/64));
        float a=TownWorldShadowStored(TownWorldCubeRay(face,(float2(base)+.5f)/float(cube)),depths.w,receiverDistance,planeDistance,planeNormal);
        float b=TownWorldShadowStored(TownWorldCubeRay(face,(float2(base+int2(1,0))+.5f)/float(cube)),depths.z,receiverDistance,planeDistance,planeNormal);
        float c=TownWorldShadowStored(TownWorldCubeRay(face,(float2(base+int2(0,1))+.5f)/float(cube)),depths.x,receiverDistance,planeDistance,planeNormal);
        float d=TownWorldShadowStored(TownWorldCubeRay(face,(float2(base+int2(1,1))+.5f)/float(cube)),depths.y,receiverDistance,planeDistance,planeNormal);
        return lerp(lerp(a,b,weight.x),lerp(c,d,weight.x),weight.y);
    }
    // Interpolate visibility, never radial depth. This removes hard texel jumps
    // without blending a near blocker into a distant wall and leaking light.
    float a=TownWorldShadowTexel(face,base,receiverDistance,planeDistance,planeNormal,index);
    float b=TownWorldShadowTexel(face,base+int2(1,0),receiverDistance,planeDistance,planeNormal,index);
    float c=TownWorldShadowTexel(face,base+int2(0,1),receiverDistance,planeDistance,planeNormal,index);
    float d=TownWorldShadowTexel(face,base+int2(1,1),receiverDistance,planeDistance,planeNormal,index);
    return lerp(lerp(a,b,weight.x),lerp(c,d,weight.x),weight.y);
}
float TownWorldLightVisibility(float3 local,float3 geometricNormal,uint index)
{
    float3 ray=local+geometricNormal*.025f-twLights[index].positionRadius.xyz;
    float distanceToLight=length(ray);
    float receiverPlaneDistance=dot(ray,geometricNormal);
    // Explicit TownTest quality tradeoff: retain every light and its occlusion,
    // but use a hard nearest-texel comparison. Thin shadows may alias/flicker.
    [branch] if(twShadowQuality.x==2u)
    {
        uint face;float2 uv;TownWorldCubeAddress(ray,face,uv);
        int2 pixel=(int2)clamp(floor(uv*twAtlasDimensions.w),0,float(twAtlasDimensions.w-1));
        return TownWorldShadowTexel(face,pixel,distanceToLight,receiverPlaneDistance,geometricNormal,index);
    }
    float visibility=TownWorldShadowCompare(ray,distanceToLight,receiverPlaneDistance,geometricNormal,index);
    // Balanced retains centre bilinear occlusion, receiver-plane correction and
    // bias, but deliberately removes the four soft-radius offset comparisons.
    [branch] if(twShadowQuality.x==1u)return visibility;
    float softRadius=twLights[index].parameters.z;
    if(softRadius<=0 || distanceToLight<.001f)return visibility;
    float3 direction=ray/distanceToLight;
    float3 tangent=normalize(cross(direction,abs(direction.y)<.9f ? float3(0,1,0):float3(1,0,0)));
    float3 bitangent=cross(direction,tangent);
    visibility+=TownWorldShadowCompare(ray+tangent*softRadius,distanceToLight,receiverPlaneDistance,geometricNormal,index);
    visibility+=TownWorldShadowCompare(ray-tangent*softRadius,distanceToLight,receiverPlaneDistance,geometricNormal,index);
    visibility+=TownWorldShadowCompare(ray+bitangent*softRadius,distanceToLight,receiverPlaneDistance,geometricNormal,index);
    visibility+=TownWorldShadowCompare(ray-bitangent*softRadius,distanceToLight,receiverPlaneDistance,geometricNormal,index);
    return visibility*.2f;
}

float3 TownLocal(float3 worldPosition) { return mul(float4(worldPosition, 1), townWorldToLocal).xyz; }
float3 TownUv(float3 local) { return (local - townMinimumEnabled.xyz) * townInverseExtent.xyz; }
float TownWeight(float3 worldPosition)
{
    if (townMinimumEnabled.w < 0.5f) return 0;
    float3 uv = TownUv(TownLocal(worldPosition));
    return all(uv > 0) && all(uv < 1) ? 1 : 0;
}
float TownSkyVisibility(float3 worldPosition)
{
    float visibility = 1;
    if (TownWeight(worldPosition) == 0) visibility = TownWorldSkyVisibility(worldPosition);
    else visibility = townSky.SampleLevel(townLinear, TownUv(TownLocal(worldPosition)), 0);
    return visibility;
}
float TownRainShelter(float3 worldPosition)
{
    float shelter = 0;
    if (TownWeight(worldPosition) == 0) shelter = TownWorldRainShelter(worldPosition);
    else
    {
        float3 local = TownLocal(worldPosition);
        float height = townRoof.SampleLevel(townPoint, TownUv(local).xz, 0);
        shelter = local.y + 0.12f < height ? 1 : 0;
    }
    return shelter;
}
float TownLightVisibility(float3 local, float3 localNormal, int index)
{
    // Offset toward the receiver's visible side to suppress self-shadow acne.
    float3 ray = local + localNormal * 0.045f - townLightPositionRadius[index].xyz;
    float distanceToLight = length(ray);
    float3 direction = ray / max(distanceToLight, 0.001f);
    float depth = townShadows.SampleLevel(townPoint, float4(direction, index), 0);
    return distanceToLight <= depth + 0.035f ? 1 : 0;
}
)";
