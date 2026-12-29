#pragma once
#include "pirate_town_baked_grid.h"

// Town-wide fixed diffuse atlas. Dynamic lights and near surfaces stay realtime.
namespace TownBakedLighting
{
struct Chart { XMFLOAT4 originTolerance, uExtent, vExtent, normalLayer, dayUV, nightUV, layers; };
struct Cell { uint32_t offset, count; };
struct Constants { XMFLOAT4 control, gridMinimumInverseStep, gridDimensions; };
static_assert(sizeof(Chart)==112 && sizeof(Cell)==8 && sizeof(Constants)==48,"Town lightmap layout");
inline Constants data{};
inline std::array<ComPtr<ID3D11ShaderResourceView>,4> resources;
inline ComPtr<ID3D11Buffer> constants;
inline ComPtr<ID3D11SamplerState> sampler;
inline std::string sourceSha,indexSha;
inline int mode=TownEnvironmentFlag(L"PIRATEDX_TOWN_BAKED_LIGHTING",true)?1:0;
inline bool loaded=false,active=false;
inline uint32_t chartCount=0,atlasPages=0;
inline uint64_t textureBytes=0;
inline const char* status="not_loaded";
inline bool auditWritten=false;
inline TownBakedGrid::Audit gridAudit;
inline void Release()
{
    resources={};constants.Reset();sampler.Reset();data={};
    sourceSha.clear();indexSha.clear();gridAudit={};
    loaded=false;active=false;auditWritten=false;
    chartCount=atlasPages=0;textureBytes=0;status="town_test_only";
}
inline void Initialize()
{
    if (!PirateTownContent::Enabled()) { status="town_test_only";return; }
    wchar_t path[32768]{};
    const DWORD length=GetEnvironmentVariableW(L"PIRATEDX_TOWN_LIGHTMAP_FILE",path,32768);
    if(length>=32768){status="invalid_path";return;}
    const auto packagePath=length?std::filesystem::path(path):std::filesystem::u8path(
        ResolveCubeRigAssetPath("assets/models/town_kit/goldenwake_island_rebuild/world/lighting/goldenwake.tlmap"));
    try
    {
        if(!std::filesystem::is_regular_file(packagePath)){status="no_file";return;}
        pirate::town::Reader reader(packagePath,1400ull*1024*1024);
        char magic[8]{};reader.bytes(magic,8);
        if(std::memcmp(magic,"TLMP0002",8)!=0 || reader.scalar<uint32_t>()!=2)
            throw std::runtime_error("Unsupported whole-town lightmap version");
        const uint32_t count=reader.count(200000),size=reader.count(2048),pages=reader.count(128);
        const uint32_t cellCount=reader.count(16000000),indexCount=reader.count(64000000);
        uint32_t gx=reader.count(2048),gy=reader.count(2048),gz=reader.count(2048);
        XMFLOAT4 grid{};reader.bytes(&grid,sizeof(grid));
        if(!count || size<16 || !pages || !gx || !gy || !gz ||
            static_cast<uint64_t>(gx)*gy*gz*6!=cellCount || !indexCount)
            throw std::runtime_error("Invalid lightmap dimensions");
        const auto* gridValues=reinterpret_cast<const float*>(&grid);
        for(int i=0;i<4;++i)pirate::town::RequireFinite(gridValues[i]);
        if(grid.w<.1f || grid.w>32)throw std::runtime_error("Invalid lightmap grid step");
        const auto readHash=[&](std::string& hash)
        {
            hash.resize(64);reader.bytes(hash.data(),64);
            if(!std::all_of(hash.begin(),hash.end(),[](char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f');}))
                throw std::runtime_error("Invalid lightmap source hash");
        };
        readHash(sourceSha);readHash(indexSha);
        std::vector<Chart> charts(count);reader.bytes(charts.data(),charts.size()*sizeof(Chart));
        for(const auto& chart:charts)
        {
            const float* values=reinterpret_cast<const float*>(&chart);
            for(int n=0;n<28;++n)pirate::town::RequireFinite(values[n]);
            const auto length2=[](const XMFLOAT4& v){return v.x*v.x+v.y*v.y+v.z*v.z;};
            const auto dot=[](const XMFLOAT4& a,const XMFLOAT4& b){return a.x*b.x+a.y*b.y+a.z*b.z;};
            const auto layerValid=[&](float n){return n>=0 && n<float(pages) && n==std::floor(n);};
            const auto uvValid=[](const XMFLOAT4& uv){return uv.x>0 && uv.y>0 && uv.z>0 && uv.w>0 && uv.x+uv.z<1 && uv.y+uv.w<1;};
            if(chart.originTolerance.w<=0 || chart.originTolerance.w>.02f || chart.uExtent.w<=0 || chart.vExtent.w<=0 ||
                !layerValid(chart.normalLayer.w) || !layerValid(chart.layers.x) || !uvValid(chart.dayUV) || !uvValid(chart.nightUV) ||
                std::abs(length2(chart.uExtent)-1)>1e-5f || std::abs(length2(chart.vExtent)-1)>1e-5f ||
                std::abs(length2(chart.normalLayer)-1)>1e-5f || std::abs(dot(chart.uExtent,chart.vExtent))>1e-5f ||
                std::abs(dot(chart.uExtent,chart.normalLayer))>1e-5f || std::abs(dot(chart.vExtent,chart.normalLayer))>1e-5f)
                throw std::runtime_error("Invalid lightmap chart");
        }
        std::vector<Cell> cells(cellCount);reader.bytes(cells.data(),cells.size()*sizeof(Cell));
        std::vector<uint32_t> indices(indexCount);reader.bytes(indices.data(),indices.size()*sizeof(uint32_t));
        for(const auto& cell:cells)
            if(cell.offset>indexCount || cell.count>indexCount-cell.offset)throw std::runtime_error("Invalid lightmap cell");
        for(uint32_t index:indices)if(index>=count)throw std::runtime_error("Invalid lightmap chart index");
        const size_t texels=static_cast<size_t>(size)*size*pages;
        if(texels>128ull*1024*1024)throw std::runtime_error("Lightmap texture exceeds limit");
        std::vector<uint32_t> pixels(texels);reader.bytes(pixels.data(),pixels.size()*4);reader.finish();
        for(uint32_t value:pixels)
            if(((value>>6)&31)==31 || ((value>>17)&31)==31 || ((value>>27)&31)==31)
                throw std::runtime_error("Invalid lightmap radiance");
        std::array<ComPtr<ID3D11ShaderResourceView>,4> pending;
        gridAudit=TownBakedGrid::Refine(TownEnvironmentFlag(L"PIRATEDX_TOWN_BAKED_FINE_GRID",false),
            gx,gy,gz,grid,charts,cells,indices);
        pending[0]=TownLightingArray(size,size,pages,DXGI_FORMAT_R11G11B10_FLOAT,pixels.data(),4);
        pending[1]=TownLightingStructured(charts);pending[2]=TownLightingStructured(cells);pending[3]=TownLightingStructured(indices);
        D3D11_BUFFER_DESC cb{};cb.ByteWidth=sizeof(Constants);cb.Usage=D3D11_USAGE_DEFAULT;cb.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        ThrowIfFailed(g_renderer.device->CreateBuffer(&cb,nullptr,&constants),"Lightmap constants failed");
        D3D11_SAMPLER_DESC sd{};sd.Filter=D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;
        sd.AddressU=sd.AddressV=sd.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;sd.MaxLOD=0;
        ThrowIfFailed(g_renderer.device->CreateSamplerState(&sd,&sampler),"Lightmap sampler failed");
        resources=std::move(pending);data.control={float(count),0,4,8};
        data.gridMinimumInverseStep={grid.x,grid.y,grid.z,1/grid.w};data.gridDimensions={float(gx),float(gy),float(gz),0};
        chartCount=count;atlasPages=pages;textureBytes=pixels.size()*4;loaded=true;status="ready";
    }
    catch(const std::exception&)
    {
        loaded=false;resources={};constants.Reset();sampler.Reset();data={};chartCount=atlasPages=0;textureBytes=0;status="invalid_file";
    }
}
inline void Bind(bool eligiblePass)
{
    const bool goldenwakeScope=TownQualityAppliesToCurrentGoldenwake() ||
        TownSeaViewGoldenwakeOptimizationScope();
    active=loaded && eligiblePass && mode!=0 && (mode!=2 || g_townGameplayTestActive) &&
        goldenwakeScope && g_townMaterialDiagnostic==0 &&
        sourceSha==g_townWorldLighting.gridAudit.sourceSha256 && g_townWorldLighting.active && g_townLighting.effectsEnabled;
    status=!loaded?status:sourceSha!=g_townWorldLighting.gridAudit.sourceSha256?"source_mismatch":active?"active":"inactive";
    if(constants)
    {
        data.control.y=active?float(mode):0;
        g_renderer.context->UpdateSubresource(constants.Get(),0,nullptr,&data,0,0);
    }
    ID3D11Buffer* cb=constants.Get();g_renderer.context->PSSetConstantBuffers(10,1,&cb);
    ID3D11ShaderResourceView* srvs[]={resources[0].Get(),resources[1].Get(),resources[2].Get(),resources[3].Get()};
    g_renderer.context->PSSetShaderResources(47,4,srvs);
    ID3D11SamplerState* ss=sampler.Get();g_renderer.context->PSSetSamplers(12,1,&ss);
    if(g_townPerfEnabled && eligiblePass && !auditWritten && goldenwakeScope)
    {
        ComPtr<IDXGIDevice> dxgiDevice;ComPtr<IDXGIAdapter> adapter;DXGI_ADAPTER_DESC desc{};
        if(SUCCEEDED(g_renderer.device.As(&dxgiDevice)) && SUCCEEDED(dxgiDevice->GetAdapter(&adapter)) && SUCCEEDED(adapter->GetDesc(&desc)))
        {
            char name[512]{};WideCharToMultiByte(CP_UTF8,0,desc.Description,-1,name,sizeof(name),nullptr,nullptr);
            std::ofstream out(TownPerformanceDirectory()/"town_baked_device.json");
            out << "{\"adapter\":" << std::quoted(name) << ",\"vendor_id\":" << desc.VendorId
                << ",\"dedicated_video_bytes\":" << desc.DedicatedVideoMemory << ",\"shared_system_bytes\":" << desc.SharedSystemMemory
                << ",\"baked_status\":" << std::quoted(status) << ",\"chart_count\":" << chartCount
                << ",\"atlas_pages\":" << atlasPages << ",\"texture_bytes\":" << textureBytes
                << ",\"fine_grid\":" << (gridAudit.applied?"true":"false")
                << ",\"grid_references\":" << gridAudit.references << ",\"grid_rejected\":" << gridAudit.rejected
                << ",\"light_package_sha256\":" << std::quoted(sourceSha) << ",\"building_index_sha256\":" << std::quoted(indexSha) << "}\n";
            auditWritten=static_cast<bool>(out);
        }
    }
}
inline const char* Hud()
{
    if(!PirateTownContent::Enabled())return "TOWN TEST ONLY";
    if(!loaded)return std::strcmp(status,"no_file")==0?"NO FILE":"INVALID";
    if(mode==0)return "OFF";
    if(std::strcmp(status,"source_mismatch")==0)return "STALE";
    return !active?"INACTIVE":mode==2?"MASK":"MIX";
}
}

inline constexpr const char* kTownBakedLightingShader=R"(
struct TBChart { float4 originTolerance; float4 uExtent; float4 vExtent; float4 normalLayer; float4 dayUV; float4 nightUV; float4 layers; };
cbuffer TownBakedLightingCB : register(b10) { float4 tbControl; float4 tbGridMinimumInverseStep; float4 tbGridDimensions; };
Texture2DArray<float4> tbIrradiance : register(t47);
StructuredBuffer<TBChart> tbCharts : register(t48);
StructuredBuffer<uint2> tbCells : register(t49);
StructuredBuffer<uint> tbIndices : register(t50);
SamplerState tbSampler : register(s12);
float TownBakedSample(float3 local,float3 geometricNormal,float distanceToCamera,float night,out float3 irradiance)
{
    irradiance=0;
    if(tbControl.y<.5)return 0;
    float blend=smoothstep(tbControl.z,tbControl.w,distanceToCamera);
    if(tbControl.y>1.5)blend=1;
    if(blend<=0)return 0;
    int3 grid=(int3)floor((local-tbGridMinimumInverseStep.xyz)*tbGridMinimumInverseStep.w);
    int3 dims=(int3)tbGridDimensions.xyz;
    if(any(grid<0)||any(grid>=dims))return 0;
    float3 absoluteNormal=abs(geometricNormal);
    uint axis=absoluteNormal.x>=absoluteNormal.y && absoluteNormal.x>=absoluteNormal.z?0: absoluteNormal.y>=absoluteNormal.z?1:2;
    uint direction=axis*2+(geometricNormal[axis]<0?1:0);
    uint2 cell=tbCells[((grid.z*dims.y+grid.y)*dims.x+grid.x)*6+direction];
    float result=0;
    [loop]for(uint i=0;i<cell.y;++i)
    {
        TBChart chart=tbCharts[tbIndices[cell.x+i]];float3 delta=local-chart.originTolerance.xyz;
        if(abs(dot(delta,chart.normalLayer.xyz))>chart.originTolerance.w || dot(geometricNormal,chart.normalLayer.xyz)<.999)continue;
        float2 p=float2(dot(delta,chart.uExtent.xyz),dot(delta,chart.vExtent.xyz));
        float2 extent=float2(chart.uExtent.w,chart.vExtent.w);
        if(any(p<0)||any(p>extent))continue;
        float edgeWidth=min(.2,.1*min(extent.x,extent.y));
        float edge=saturate(min(min(p.x,extent.x-p.x),min(p.y,extent.y-p.y))/edgeWidth);
        float2 uv=p/extent;
        float3 day=tbIrradiance.SampleLevel(tbSampler,float3(chart.dayUV.xy+uv*chart.dayUV.zw,chart.normalLayer.w),0).rgb;
        float3 dark=day;
        if(chart.layers.x!=chart.normalLayer.w || any(chart.dayUV!=chart.nightUV))
            dark=tbIrradiance.SampleLevel(tbSampler,float3(chart.nightUV.xy+uv*chart.nightUV.zw,chart.layers.x),0).rgb;
        irradiance=lerp(day,dark,saturate(night));result=blend*edge;break;
    }
    return result;
}
)";
