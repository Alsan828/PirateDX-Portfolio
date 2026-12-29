#pragma once
#include "pirate_render_inventory_chart_view_cpu.h"
#include "pirate_render_inventory_chart_original_cpu.h"
#include "pirate_render_inventory_chart_resources_cpu.h"
namespace PirateRender
{
// A named original palette quad is distinct from one of the 12 complete
// authored geometry pairs. No fake empty indexCount admits a map glyph.
struct OriginalChartDrawMeshCpu
{
    OriginalChartPaletteCpu palette=OriginalChartPaletteCpu::Dark;
    std::uint32_t meshOrdinal=UINT32_MAX,indexCount=6;
};
struct OriginalInventoryChartMeshDrawCpu { std::size_t ordinal=0;std::uint32_t meshOrdinal=UINT32_MAX; };
struct OriginalInventoryWeatherRasterCpu
{
    OriginalChartViewCpu view;
    std::uint32_t worldSeed=0,viewportWidth=0,viewportHeight=0,fieldRevision=0;
    int originalLayer=0;
    float simulationTime=0,daylightTime=0,fieldInterpolation=0;
    std::vector<std::uint8_t> rgba;
    std::uint64_t contentSignature=0;
};
inline std::uint64_t OriginalInventoryWeatherRasterSignatureCpu(const OriginalInventoryWeatherRasterCpu& source)
{
    constexpr auto size=kOriginalWeatherChartRasterSizeCpu;
    const auto& view=source.view;
    if(!source.worldSeed||!source.viewportWidth||!source.viewportHeight||source.originalLayer<0||source.originalLayer>2||
        source.rgba.size()!=std::size_t(size)*size*4||view.aspect!=float(source.viewportHeight)/float(source.viewportWidth)||
        view.minZoom<=0||view.maxZoom<view.minZoom||view.gridStep<=0)
        throw std::runtime_error("Inventory weather raster lacks its complete original physical view/pixels.");
    std::uint64_t hash=14695981039346656037ull;
    const auto value=[&](const auto& v){SceneHumanHashBytesCpu(hash,&v,sizeof(v));};
    for(float f:{view.shipPosition.x,view.shipPosition.y,view.shipPosition.z,view.offsetX,view.offsetZ,view.zoom,
        view.aspect,view.minZoom,view.maxZoom,view.gridStep,source.simulationTime,source.daylightTime,source.fieldInterpolation}) {
        if(!std::isfinite(f))throw std::runtime_error("Inventory weather raster original field/view is nonfinite.");
        value(f);
    }
    value(source.worldSeed);value(source.viewportWidth);value(source.viewportHeight);
    value(source.fieldRevision);value(source.originalLayer);
    SceneHumanHashBytesCpu(hash,source.rgba.data(),source.rgba.size());
    return hash?hash:1;
}
inline DirectX::XMFLOAT4 OriginalChartColorCpu(const OriginalChartDrawMeshCpu& mesh,bool unicode)
{
    if(mesh.meshOrdinal!=UINT32_MAX)throw std::runtime_error("Authored Chart geometry cannot impersonate a palette.");
    using P=OriginalChartPaletteCpu;
    if(unicode) {
        switch(mesh.palette) {
        case P::Dark:return {.17f,.095f,.035f,1};
        case P::Gold:return {.96f,.68f,.20f,1};
        case P::Enemy:return {.94f,.24f,.18f,1};
        case P::Crew:return {.26f,.76f,.94f,1};
        case P::Hull:return {.20f,.82f,.48f,1};
        case P::Stamina:return {.18f,.72f,.92f,1};
        case P::Hunger:return {.96f,.56f,.28f,1};
        case P::BrassDim:return {.52f,.38f,.17f,1};
        default:return {.88f,.86f,.76f,1};
        }
    }
    switch(mesh.palette) {
    case P::ChartInk:return {.82f,.93f,.90f,1};
    case P::Gold:return {.96f,.68f,.20f,1};
    case P::ChartSea:return {.075f,.25f,.30f,1};
    case P::Hull:return {.12f,.72f,.38f,1};
    case P::Panel:return {.035f,.055f,.064f,1};
    case P::Enemy:return {.90f,.20f,.12f,1};
    case P::BrassDim:return {.48f,.32f,.12f,1};
    case P::Reload:return {.86f,.84f,.74f,1};
    case P::ChartFoam:return {.22f,.86f,.88f,1};
    case P::Hunger:return {.94f,.52f,.34f,1};
    case P::Crew:return {.24f,.60f,.78f,1};
    case P::GridCell:return {.082f,.108f,.112f,1};
    case P::Dark:return {.012f,.020f,.026f,1};
    case P::ChartSeaDeep:return {.018f,.055f,.082f,1};
    case P::FogDim:return {.07f,.08f,.11f,1};
    case P::Stamina:return {.12f,.68f,.84f,1};
    }
    throw std::runtime_error("Original Chart palette is unknown.");
}
}
