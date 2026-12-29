#pragma once
#include "rendering/ui/pirate_render_inventory_chart_view_cpu.h"
// Complete original Chart transactions; explicit physical host changes only
// the projection provider, not selection/fog/weather/pan/zoom or click timing.
namespace PirateInventoryChartInputOriginalCpu
{
struct HostCpu { HWND window=nullptr;UINT width=0,height=0; };
inline PirateRender::OriginalChartViewCpu View(const HostCpu& host)
{
    if(!host.width||!host.height)throw std::runtime_error("Chart input lost its actual physical viewport.");
    return CaptureOriginalChartViewCpu(float(host.height)/float(host.width));
}
inline float HudXFromY(const HostCpu& host,float value) { return value*View(host).aspect; }
inline float WorldMapHudCellX(const HostCpu& host,const WorldMapHudLayout& layout)
{ return PirateRender::OriginalWorldMapHudCellXCpu(View(host),layout); }
inline float WorldMapHudCellY(const HostCpu& host,const WorldMapHudLayout& layout)
{ return PirateRender::OriginalWorldMapHudCellYCpu(View(host),layout); }
inline WorldMapHudViewport WorldMapViewportForLayout(const HostCpu& host,const WorldMapHudLayout& layout)
{ return PirateRender::OriginalWorldMapViewportForLayoutCpu<WorldMapHudLayout,WorldMapHudViewport>(View(host),layout); }
inline WorldMapHudViewport WorldMapModeButton(const HostCpu& host,const WorldMapHudLayout& layout,int index)
{ return PirateRender::OriginalWorldMapModeButtonCpu<WorldMapHudLayout,WorldMapHudViewport>(View(host),layout,index); }
inline WorldMapHudViewport WorldMapWeatherLayerButton(const HostCpu& host,const WorldMapHudLayout& layout,int index)
{ return PirateRender::OriginalWorldMapWeatherLayerButtonCpu<WorldMapHudLayout,WorldMapHudViewport>(View(host),layout,index); }
inline WorldMapHudViewport WorldMapWeatherOverviewButton(const HostCpu& host,const WorldMapHudLayout& layout)
{ return PirateRender::OriginalWorldMapWeatherOverviewButtonCpu<WorldMapHudLayout,WorldMapHudViewport>(View(host),layout); }
inline XMFLOAT2 WorldMapWorldToHud(const HostCpu& host,const WorldMapHudLayout& layout,const XMFLOAT3& world)
{ return PirateRender::OriginalWorldMapWorldToHudCpu(View(host),layout,world); }
inline XMFLOAT3 WorldMapHudToWorld(const HostCpu& host,const WorldMapHudLayout& layout,const XMFLOAT2& point)
{ return PirateRender::OriginalWorldMapHudToWorldCpu(View(host),layout,point); }
inline bool IsInsideWorldMapViewport(const HostCpu& host,const WorldMapHudLayout& layout,const XMFLOAT2& point)
{ return PirateRender::OriginalIsInsideWorldMapViewportCpu<WorldMapHudLayout,WorldMapHudViewport>(View(host),layout,point); }
inline void FrameWeatherChartWorld();
inline void SetWeatherChartOpen(bool open);
inline bool HitWorldMapPanel(const HostCpu& host,const HudPoint& point);
inline bool MapGridFromHudPoint(const HostCpu& host,const HudPoint& point,int& gridX,int& gridZ);
inline int MapIslandFromHudPoint(const HostCpu& host,const HudPoint& point);
inline void HandleWorldMapClick(const HostCpu& host,const HudPoint& point);
inline bool BeginWorldMapDrag(const HostCpu& host,const HudPoint& point);
inline void UpdateWorldMapDrag(const HostCpu& host,const HudPoint& point);
inline bool EndWorldMapDrag(const HostCpu& host,const HudPoint& point);
inline bool ZoomWorldMapAtPoint(const HostCpu& host,const HudPoint& point,short wheelDelta);
inline void FrameWeatherChartWorld()
{
    g_game.mapViewOffsetX = -g_game.shipPosition.x;
    g_game.mapViewOffsetZ = -g_game.shipPosition.z;
    g_game.mapViewZoom = std::clamp(ActiveWorldMapHudLayout().viewportCells /
        static_cast<float>(kWorldGridRadius * 2 + 1), kWorldMapMinZoom, kWorldMapMaxZoom);
}
inline void SetWeatherChartOpen(bool open)
{
    if (open && !g_game.mapWeatherOpen)
        FrameWeatherChartWorld();
    g_game.mapWeatherOpen = open;
}
inline bool HitWorldMapPanel(const HostCpu&, const HudPoint& point)
{
    const WorldMapHudLayout& layout = ActiveWorldMapHudLayout();
    return HitRect(point, layout.panelLeft, layout.panelTop, layout.panelWidth, layout.panelHeight);
}
inline bool MapGridFromHudPoint(const HostCpu& host,const HudPoint& point,int& gridX,int& gridZ)
{
    if (!HitWorldMapPanel(host,point))
    {
        return false;
    }

    const WorldMapHudLayout& layout = ActiveWorldMapHudLayout();
    const XMFLOAT2 hudPosition{point.x, point.y};
    if (!IsInsideWorldMapViewport(host,layout, hudPosition))
    {
        return false;
    }

    const XMFLOAT3 worldPosition = WorldMapHudToWorld(host,layout, hudPosition);
    gridX = static_cast<int>(std::round(worldPosition.x / kWorldGridStep));
    gridZ = static_cast<int>(std::round(worldPosition.z / kWorldGridStep));
    return IsGridInsideWorld(gridX, gridZ);
}
inline int MapIslandFromHudPoint(const HostCpu& host,const HudPoint& point)
{
    const WorldMapHudLayout& layout = ActiveWorldMapHudLayout();
    const XMFLOAT2 hudPosition{point.x, point.y};
    if (!IsInsideWorldMapViewport(host,layout, hudPosition))
    {
        return -1;
    }

    const float hitRadiusY = layout.tile * 0.62f;
    const float hudXPerY = std::max(HudXFromY(host,1.0f), 0.0001f);
    const float hitRadiusSq = hitRadiusY * hitRadiusY;
    const WorldMapHudViewport viewport = WorldMapViewportForLayout(host,layout);
    const float iconMarginY = layout.tile * 0.52f;
    const float iconMarginX = HudXFromY(host,iconMarginY);
    float nearestDistanceSq = hitRadiusSq;
    int nearestIslandIndex = -1;
    for (int islandIndex = 0; islandIndex < static_cast<int>(g_game.islands.size()); ++islandIndex)
    {
        const Island& island = g_game.islands[static_cast<size_t>(islandIndex)];
        if (!IsWorldMapPositionCurrentlyVisible(island.position) &&
            !IsWorldMapPositionPreviouslyExplored(island.position) &&
            !island.charted)
        {
            continue;
        }
        const XMFLOAT2 iconCenter = WorldMapWorldToHud(host,layout, island.position);
        if (iconCenter.x < viewport.left + iconMarginX ||
            iconCenter.x > viewport.left + viewport.width - iconMarginX ||
            iconCenter.y < viewport.top + iconMarginY ||
            iconCenter.y > viewport.top + viewport.height - iconMarginY)
        {
            continue;
        }
        const float dx = (point.x - iconCenter.x) / hudXPerY;
        const float dy = point.y - iconCenter.y;
        const float distanceSq = dx * dx + dy * dy;
        if (distanceSq <= nearestDistanceSq)
        {
            nearestDistanceSq = distanceSq;
            nearestIslandIndex = islandIndex;
        }
    }
    return nearestIslandIndex;
}
inline void HandleWorldMapClick(const HostCpu& host,const HudPoint& point)
{
    if (!IsWorldMapUiOpen())
    {
        return;
    }

    const WorldMapHudLayout& activeLayout = ActiveWorldMapHudLayout();
    for (int mode = 0; mode < 2; ++mode)
    {
        const WorldMapHudViewport button = WorldMapModeButton(host,activeLayout, mode);
        if (HitRect(point, button.left, button.top, button.width, button.height))
        {
            SetWeatherChartOpen(mode == 1);
            return;
        }
    }
    if (g_game.mapWeatherOpen)
    {
        const WorldMapHudViewport overview = WorldMapWeatherOverviewButton(host,activeLayout);
        if (HitRect(point, overview.left, overview.top, overview.width, overview.height))
        {
            FrameWeatherChartWorld();
            return;
        }
        for (int layer = 0; layer < 3; ++layer)
        {
            const WorldMapHudViewport button = WorldMapWeatherLayerButton(host,activeLayout, layer);
            if (HitRect(point, button.left, button.top, button.width, button.height))
            {
                g_game.mapWeatherLayer = layer;
                return;
            }
        }
        if (IsInsideWorldMapViewport(host,activeLayout, {point.x, point.y}))
        {
            const XMFLOAT3 position = WorldMapHudToWorld(host,activeLayout, {point.x, point.y});
            if (std::abs(position.x) <= kWorldLimit && std::abs(position.z) <= kWorldLimit)
            {
                g_game.mapWeatherProbePosition = position;
                g_game.mapWeatherHasProbe = true;
            }
        }
        return;
    }

    int gridX = 0;
    int gridZ = 0;
    if (!MapGridFromHudPoint(host,point, gridX, gridZ))
    {
        return;
    }
    const int islandIndex = MapIslandFromHudPoint(host,point);
    if (islandIndex < 0)
    {
        g_game.mapHasSelection = false;
        const WorldMapHudLayout& layout = ActiveWorldMapHudLayout();
        const XMFLOAT3 clickedWorld = WorldMapHudToWorld(host,layout, XMFLOAT2{point.x, point.y});
        if (!IsWorldMapPositionCurrentlyVisible(clickedWorld) &&
            !IsWorldMapPositionPreviouslyExplored(clickedWorld))
        {
            LogMessage(L"That part of the sea is still hidden by fog.");
        }
        else
        {
            LogMessage(L"There is no island at that chart position.");
        }
        return;
    }

    const Island& island = g_game.islands[static_cast<size_t>(islandIndex)];
    g_game.mapSelectedX = island.gridX;
    g_game.mapSelectedZ = island.gridZ;
    g_game.mapHasSelection = true;
    LogMessage(L"Chart mark inspected.");
}
inline bool BeginWorldMapDrag(const HostCpu& host,const HudPoint& point)
{
    if (!IsWorldMapUiOpen())
    {
        return false;
    }
    const WorldMapHudLayout& layout = ActiveWorldMapHudLayout();
    if (!IsInsideWorldMapViewport(host,layout, XMFLOAT2{point.x, point.y}))
    {
        return false;
    }
    g_worldMapDragging = true;
    g_worldMapDragMoved = false;
    g_worldMapDragStart = point;
    g_worldMapDragLast = point;
    SetCapture(host.window);
    return true;
}
inline void UpdateWorldMapDrag(const HostCpu& host,const HudPoint& point)
{
    if (!g_worldMapDragging)
    {
        return;
    }
    if (!IsWorldMapUiOpen())
    {
        g_worldMapDragging = false;
        g_worldMapDragMoved = false;
        return;
    }
    const WorldMapHudLayout& layout = ActiveWorldMapHudLayout();
    const float cellX = std::max(WorldMapHudCellX(host,layout), 0.0001f);
    const float cellY = std::max(WorldMapHudCellY(host,layout), 0.0001f);
    const float dx = point.x - g_worldMapDragLast.x;
    const float dy = point.y - g_worldMapDragLast.y;
    g_game.mapViewOffsetX -= dx / cellX * kWorldGridStep;
    g_game.mapViewOffsetZ += dy / cellY * kWorldGridStep;
    ClampWorldMapViewCenter();
    g_worldMapDragLast = point;

    const float totalX = point.x - g_worldMapDragStart.x;
    const float totalY = point.y - g_worldMapDragStart.y;
    if (totalX * totalX + totalY * totalY >= 0.000016f)
    {
        g_worldMapDragMoved = true;
    }
}
inline bool EndWorldMapDrag(const HostCpu& host,const HudPoint& point)
{
    if (!g_worldMapDragging)
    {
        return false;
    }
    const bool moved = g_worldMapDragMoved;
    const bool mapStillOpen = IsWorldMapUiOpen();
    g_worldMapDragging = false;
    g_worldMapDragMoved = false;
    if (mapStillOpen)
    {
        ReleaseCapture();
    }
    if (mapStillOpen && !moved)
    {
        HandleWorldMapClick(host,point);
    }
    return true;
}
inline bool ZoomWorldMapAtPoint(const HostCpu& host,const HudPoint& point,short wheelDelta)
{
    if (!IsWorldMapUiOpen())
    {
        return false;
    }
    const WorldMapHudLayout& layout = ActiveWorldMapHudLayout();
    if (!IsInsideWorldMapViewport(host,layout, XMFLOAT2{point.x, point.y}))
    {
        return false;
    }

    const XMFLOAT3 anchoredWorld = WorldMapHudToWorld(host,layout, XMFLOAT2{point.x, point.y});
    const float wheelSteps = static_cast<float>(wheelDelta) / static_cast<float>(WHEEL_DELTA);
    const float nextZoom = std::clamp(
        g_game.mapViewZoom * std::pow(1.18f, wheelSteps),
        kWorldMapMinZoom,
        kWorldMapMaxZoom);
    if (std::abs(nextZoom - g_game.mapViewZoom) <= 0.0001f)
    {
        return true;
    }
    g_game.mapViewZoom = nextZoom;

    const float cellX = std::max(WorldMapHudCellX(host,layout), 0.0001f);
    const float cellY = std::max(WorldMapHudCellY(host,layout), 0.0001f);
    const float centerX = anchoredWorld.x -
        ((point.x - layout.centerX) / cellX) * kWorldGridStep;
    const float centerZ = anchoredWorld.z +
        ((point.y - layout.centerY) / cellY) * kWorldGridStep;
    g_game.mapViewOffsetX = centerX - g_game.shipPosition.x;
    g_game.mapViewOffsetZ = centerZ - g_game.shipPosition.z;
    ClampWorldMapViewCenter();
    return true;
}
template<class Capture>
inline void OpenNormal(const HostCpu&, Capture&& capture)
{
    g_game.inventoryOpen = true;
    g_game.inventoryTab = kInventoryTabChart;
    g_game.inventorySelectionReady = false;
    SyncWorldMapViewToShip();
    capture(false);
    LogMessage(L"Sea chart opened in the pack.");
}
}
