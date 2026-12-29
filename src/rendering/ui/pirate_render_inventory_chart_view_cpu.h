#pragma once
#include <DirectXMath.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace PirateRender
{
// Complete original map projection bodies with an explicit real viewport
// source. Neither backend borrows another renderer's aspect or camera.
struct OriginalChartViewCpu
{
    DirectX::XMFLOAT3 shipPosition{};
    float offsetX=0,offsetZ=0,zoom=0,aspect=0,minZoom=0,maxZoom=0,gridStep=0;
};
template<class Layout>
inline float OriginalWorldMapHudCellYCpu(const OriginalChartViewCpu& source,const Layout& layout)
{
    return layout.cellY * std::clamp(source.zoom, source.minZoom, source.maxZoom);
}
template<class Layout>
inline float OriginalWorldMapHudCellXCpu(const OriginalChartViewCpu& source,const Layout& layout)
{
    return (OriginalWorldMapHudCellYCpu(source,layout) * source.aspect);
}
inline DirectX::XMFLOAT3 OriginalWorldMapViewCenterWorldCpu(const OriginalChartViewCpu& source)
{
    return {
        source.shipPosition.x + source.offsetX,
        0.0f,
        source.shipPosition.z + source.offsetZ};
}
template<class Layout,class Viewport>
inline Viewport OriginalWorldMapViewportForLayoutCpu(const OriginalChartViewCpu& source,const Layout& layout)
{
    const float height = layout.cellY * layout.viewportCells;
    const float width = (height * source.aspect);
    return {
        layout.centerX - width * 0.5f,
        layout.centerY - height * 0.5f,
        width,
        height};
}
template<class Layout,class Viewport>
inline Viewport OriginalWorldMapModeButtonCpu(const OriginalChartViewCpu&, const Layout& layout, int index)
{
    return {layout.panelLeft + 0.018f + static_cast<float>(index) * 0.119f,
        layout.panelTop + 0.004f, 0.112f, 0.025f};
}
template<class Layout,class Viewport>
inline Viewport OriginalWorldMapWeatherLayerButtonCpu(const OriginalChartViewCpu& source,const Layout& layout,int index)
{
    const Viewport map = OriginalWorldMapViewportForLayoutCpu<Layout,Viewport>(source,layout);
    const float left = map.left + map.width + 0.028f;
    const float width = layout.panelLeft + layout.panelWidth - left - 0.014f;
    const float step = (width - 0.036f) / 3.0f;
    return {left + 0.018f + static_cast<float>(index) * step,
        layout.panelTop + 0.090f, step - 0.006f, 0.030f};
}
template<class Layout,class Viewport>
inline Viewport OriginalWorldMapWeatherOverviewButtonCpu(const OriginalChartViewCpu& source,const Layout& layout)
{
    const Viewport map = OriginalWorldMapViewportForLayoutCpu<Layout,Viewport>(source,layout);
    return {map.left, map.top + map.height + 0.038f, 0.132f, 0.028f};
}
template<class Layout>
inline DirectX::XMFLOAT2 OriginalWorldMapWorldToHudCpu(const OriginalChartViewCpu& source,const Layout& layout,const DirectX::XMFLOAT3& worldPosition)
{
    const float cellX = OriginalWorldMapHudCellXCpu(source,layout);
    const float cellY = OriginalWorldMapHudCellYCpu(source,layout);
    const DirectX::XMFLOAT3 viewCenter = OriginalWorldMapViewCenterWorldCpu(source);
    return {
        layout.centerX + ((worldPosition.x - viewCenter.x) / source.gridStep) * cellX,
        layout.centerY - ((worldPosition.z - viewCenter.z) / source.gridStep) * cellY};
}
template<class Layout>
inline DirectX::XMFLOAT3 OriginalWorldMapHudToWorldCpu(const OriginalChartViewCpu& source,const Layout& layout,const DirectX::XMFLOAT2& hudPosition)
{
    const float cellX = std::max(OriginalWorldMapHudCellXCpu(source,layout), 0.0001f);
    const float cellY = std::max(OriginalWorldMapHudCellYCpu(source,layout), 0.0001f);
    const DirectX::XMFLOAT3 viewCenter = OriginalWorldMapViewCenterWorldCpu(source);
    return {
        viewCenter.x + ((hudPosition.x - layout.centerX) / cellX) * source.gridStep,
        0.0f,
        viewCenter.z - ((hudPosition.y - layout.centerY) / cellY) * source.gridStep};
}
template<class Layout,class Viewport>
inline bool OriginalIsInsideWorldMapViewportCpu(const OriginalChartViewCpu& source,const Layout& layout,const DirectX::XMFLOAT2& hudPosition)
{
    const Viewport viewport = OriginalWorldMapViewportForLayoutCpu<Layout,Viewport>(source,layout);
    return hudPosition.x >= viewport.left &&
        hudPosition.x <= viewport.left + viewport.width &&
        hudPosition.y >= viewport.top &&
        hudPosition.y <= viewport.top + viewport.height;
}
}
