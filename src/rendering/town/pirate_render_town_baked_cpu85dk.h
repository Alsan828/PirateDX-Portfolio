#pragma once

// Backend-neutral complete original decoder; GPU residency is owned separately.
// Complete original TLMP0002 decoding. No DX11/DX12 device or gameplay writes.
#include "resources/town/pirate_town_asset_reader.h"
#include <DirectXMath.h>
#include <algorithm>
#include <cmath>
#include <memory>
#include <utility>
#include "rendering/town/lighting/pirate_town_baked_grid.h"

namespace PirateRender
{
using DirectX::XMFLOAT4;
struct TownBakedChartCpu85dk { XMFLOAT4 originTolerance, uExtent, vExtent, normalLayer, dayUV, nightUV, layers; };
struct TownBakedCellCpu85dk { uint32_t offset, count; };
struct TownBakedConstantsCpu85dk { XMFLOAT4 control, gridMinimumInverseStep, gridDimensions; };
static_assert(sizeof(TownBakedChartCpu85dk)==112 && sizeof(TownBakedCellCpu85dk)==8 &&
    sizeof(TownBakedConstantsCpu85dk)==48,"Original complete town lightmap ABI");

struct TownBakedSourceCpu85dk
{
    std::filesystem::path packagePath;
    std::uint64_t packageSignature=0,packageBytes=0;
    std::string sourceSha,indexSha; // Original embedded GWLIT/building-index hashes.
    TownBakedConstantsCpu85dk data{};
    std::vector<TownBakedChartCpu85dk> charts;
    std::vector<TownBakedCellCpu85dk> cells;
    std::vector<std::uint32_t> indices,pixels;
    std::uint32_t width=0,pages=0;
    TownBakedGrid::Audit gridAudit{};
};
inline void RequireTownBakedFiniteCpu85dk(float value)
{
    if(!std::isfinite(value))throw std::runtime_error("Nonfinite original lightmap value");
}

inline TownBakedSourceCpu85dk ReadTownBakedSourceCpu85dk(
    const std::filesystem::path& packagePath,bool fineGridRequested)
{
    // Runtime caller must preserve original optional absent/invalid status.
    // A thrown/absent source is never replaced with an enabled empty payload.
    using Chart=TownBakedChartCpu85dk;
    using Cell=TownBakedCellCpu85dk;
    std::string sourceSha,indexSha;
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
    for(int i=0;i<4;++i)RequireTownBakedFiniteCpu85dk(gridValues[i]);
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
        for(int n=0;n<28;++n)RequireTownBakedFiniteCpu85dk(values[n]);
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

    TownBakedSourceCpu85dk result;
    result.gridAudit=TownBakedGrid::Refine(fineGridRequested,
        gx,gy,gz,grid,charts,cells,indices);
    result.packagePath=packagePath;
    // Identity of the very bytes just decoded, never a reopened disk file.
    result.packageSignature=pirate::town::SourceBytesFnv64(reader.sourceBytes());
    result.packageBytes=reader.sourceBytes().size();
    result.sourceSha=std::move(sourceSha);result.indexSha=std::move(indexSha);
    result.data.control={float(count),0,4,8};
    result.data.gridMinimumInverseStep={grid.x,grid.y,grid.z,1/grid.w};
    result.data.gridDimensions={float(gx),float(gy),float(gz),0};
    result.width=size;result.pages=pages;
    result.charts=std::move(charts);result.cells=std::move(cells);
    result.indices=std::move(indices);result.pixels=std::move(pixels);
    return result;
}

enum class TownBakedLoadStateCpu85dl : std::uint8_t { NotLoaded,Ready,NoFile,InvalidPath,InvalidFile };
struct TownBakedMainFrameCpu85dl
{
    bool captured=false,eligiblePass=false,qualityScope=false,seaViewScope=false;
    bool gameplayTest=false,earlyDepthEnabled=false,canonicalShaderVariant=true;
    bool sharedSurfaceRequested85ds=false,directGameplaySession85ds=false,shadowLoopRequested85ds=false;
    bool materialRunEnabled85ds=false,receiverPlaneRequested85ds=false;
    int mode=0,materialDiagnostic=0;
    TownBakedLoadStateCpu85dl loadState=TownBakedLoadStateCpu85dl::NotLoaded;
    std::shared_ptr<const TownBakedSourceCpu85dk> source;
    std::string worldLightingSourceSha;
};
inline std::uint64_t TownBakedMainFrameSignatureCpu85dl(const TownBakedMainFrameCpu85dl& frame)
{
    if(!frame.captured)return 0;
    if(frame.mode<0 || frame.mode>2 || frame.materialDiagnostic<0 ||
        frame.loadState==TownBakedLoadStateCpu85dl::NotLoaded ||
        bool(frame.source)!=(frame.loadState==TownBakedLoadStateCpu85dl::Ready))
        throw std::runtime_error("Original TLMP frame lost its actual optional initialization state.");
    std::uint64_t hash=14695981039346656037ull;
    const auto bytes=[&](const void* data,std::size_t count) {
        const auto* p=static_cast<const unsigned char*>(data);
        for(std::size_t i=0;i<count;++i)hash=(hash^p[i])*1099511628211ull;
    };
    const auto add=[&](const auto& value){bytes(&value,sizeof(value));};
    add(frame.eligiblePass);add(frame.qualityScope);add(frame.seaViewScope);
    add(frame.gameplayTest);add(frame.earlyDepthEnabled);add(frame.canonicalShaderVariant);
    add(frame.sharedSurfaceRequested85ds);add(frame.directGameplaySession85ds);add(frame.shadowLoopRequested85ds);
    add(frame.materialRunEnabled85ds);add(frame.receiverPlaneRequested85ds);
    add(frame.mode);add(frame.materialDiagnostic);add(frame.loadState);
    add(reinterpret_cast<std::uintptr_t>(frame.source.get()));
    bytes(frame.worldLightingSourceSha.data(),frame.worldLightingSourceSha.size());
    if(frame.source) {
        const auto& source=*frame.source;
        if(!source.packageSignature || !source.packageBytes || source.sourceSha.size()!=64 || source.indexSha.size()!=64)
            throw std::runtime_error("Original TLMP frame lost the actual decoded package identity.");
        add(source.packageSignature);add(source.packageBytes);add(source.width);add(source.pages);
        bytes(source.sourceSha.data(),source.sourceSha.size());bytes(source.indexSha.data(),source.indexSha.size());
        bytes(&source.data,sizeof(source.data));
        add(source.charts.size());add(source.cells.size());add(source.indices.size());add(source.pixels.size());
    }
    return hash?hash:1;
}
inline TownBakedConstantsCpu85dk ResolveTownBakedMainConstantsCpu85dl(
    const TownBakedMainFrameCpu85dl& frame,bool usableBakedResources,
    bool usableWorldLightingResources,bool worldLightingActive,bool effectsEnabled)
{
    if(!TownBakedMainFrameSignatureCpu85dl(frame) ||
        usableBakedResources!=bool(frame.source) ||
        ((frame.qualityScope || worldLightingActive) && !usableWorldLightingResources))
        throw std::runtime_error("Original baked binding has no real native copy/read resource witness.");
    if(!usableBakedResources)return {};
    auto data=frame.source->data;
    // Full original Bind formula, not b7.w or a CPU allocation as active proof.
    const bool active=frame.eligiblePass && frame.mode!=0 && (frame.mode!=2 || frame.gameplayTest) &&
        (frame.qualityScope || frame.seaViewScope) && frame.materialDiagnostic==0 &&
        frame.source->sourceSha==frame.worldLightingSourceSha && worldLightingActive && effectsEnabled;
    data.control.y=active?float(frame.mode):0;
    return data;
}
} // namespace PirateRender
