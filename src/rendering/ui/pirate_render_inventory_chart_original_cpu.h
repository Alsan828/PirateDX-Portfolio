#pragma once
#include "pirate_voyage_folio_cpu.h"
#include <DirectXMath.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <string>
#include <iterator>
#include <vector>
#include <utility>
namespace PirateRender
{
// Complete canonical chart CPU bodies. GPU/normal callers provide their own
// actual mesh, image and Frame owners; this never constructs a renderer or
// certifies absent native resources. Shared numeric raster/legend factories
// follow below. Native Chart admission remains closed until its full consumer.
enum class OriginalChartPaletteCpu : std::uint8_t {
    ChartInk,Gold,ChartSea,Hull,Panel,Enemy,BrassDim,Reload,ChartFoam,Hunger,Crew,GridCell,Dark,ChartSeaDeep,FogDim,Stamina
};
inline constexpr int kOriginalWeatherChartRasterSizeCpu=256;
template<class Draw>
auto HandbookChartToken(Draw& draw,int index,float x,float y,float size,float angle,int)
    -> decltype(draw.HandbookToken(index,x,y,size,angle))
{ return draw.HandbookToken(index,x,y,size,angle); }
template<class Draw>
bool HandbookChartToken(Draw&,int,float,float,float,float,long){return false;}
template<class Draw>
auto ChartNameWidth(Draw& draw,const char* name,float size,float,int)
    -> decltype(draw.ChartCaptionWidth(name,size)){return draw.ChartCaptionWidth(name,size);}
template<class Draw>
float ChartNameWidth(Draw&,const char*,float,float fallback,long){return fallback;}
template<class Draw>
auto DrawSurveyWash(Draw& draw,bool sight,float x,float y,float w,float h,float u0,float v0,float u1,float v1,int)
    -> decltype(draw.SurveyWash(sight,x,y,w,h,u0,v0,u1,v1),bool())
{
    draw.SurveyWash(sight,x,y,w,h,u0,v0,u1,v1);
    return true;
}
template<class Draw>
bool DrawSurveyWash(Draw&,bool,float,float,float,float,float,float,float,float,long) { return false; }
template<class Game>
auto ChartPhrase(const Game& game,const char* text,int) -> decltype(game.ChartPhrase(text)) { return game.ChartPhrase(text); }
template<class Game>
std::string ChartPhrase(const Game&,const char* text,long) { return text; }
inline DirectX::XMFLOAT3 OriginalWeatherChartMixCpu(const DirectX::XMFLOAT3& a,const DirectX::XMFLOAT3& b,float t)
{
t = std::clamp(t,0.0f,1.0f);
    return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
}
inline DirectX::XMFLOAT3 OriginalWeatherChartRainColorCpu(float value)
{
    using namespace DirectX;
constexpr float stops[]{0.0f, 0.12f, 0.30f, 0.55f, 0.80f, 1.0f};
    constexpr XMFLOAT3 colors[]{
        {0.10f, 0.43f, 0.86f}, {0.10f, 0.78f, 0.77f}, {0.24f, 0.82f, 0.38f},
        {0.98f, 0.85f, 0.22f}, {0.98f, 0.40f, 0.15f}, {0.86f, 0.12f, 0.25f}};
    for (int i = 1; i < 6; ++i)
    {
        if (value <= stops[i])
            return OriginalWeatherChartMixCpu(colors[i - 1], colors[i], (value - stops[i - 1]) / (stops[i] - stops[i - 1]));
    }
    return colors[5];
}

template<class GameFunctions,class DrawSink>
inline void ProduceOriginalDrawChartUnknownIconCpu(const GameFunctions&, DrawSink& draw, float left, float top, float tile)
{
    const float x = left + tile * 0.50f;
    const float y = top + tile * 0.50f;
    const float unit = tile * 0.075f;
    const float unitX = draw.HudXFromY(unit);
    draw.DrawHudQuad(draw.Palette(OriginalChartPaletteCpu::ChartInk), x - unitX * 2.0f, y - unit * 3.0f, unitX * 4.0f, unit);
    draw.DrawHudQuad(draw.Palette(OriginalChartPaletteCpu::ChartInk), x + unitX, y - unit * 2.0f, unitX, unit * 2.0f);
    draw.DrawHudQuad(draw.Palette(OriginalChartPaletteCpu::ChartInk), x - unitX, y, unitX * 2.0f, unit);
    draw.DrawHudQuad(draw.Palette(OriginalChartPaletteCpu::ChartInk), x - unitX * 0.5f, y + unit * 1.4f, unitX, unit);
    draw.DrawHudQuad(draw.Palette(OriginalChartPaletteCpu::Gold), x - unitX * 0.5f, y + unit * 3.0f, unitX, unit);

}

template<class GameFunctions,class DrawSink>
inline void ProduceOriginalDrawChartOpenSeaIconCpu(const GameFunctions&, DrawSink& draw, float left, float top, float tile)
{
    const float cx = left + tile * 0.50f;
    const float cy = top + tile * 0.52f;
    const float waveY = tile * 0.040f;
    draw.DrawHudQuad(draw.Palette(OriginalChartPaletteCpu::ChartInk), cx - draw.HudXFromY(tile * 0.160f), cy - waveY, draw.HudXFromY(tile * 0.115f), waveY, 0.42f);
    draw.DrawHudQuad(draw.Palette(OriginalChartPaletteCpu::ChartInk), cx + draw.HudXFromY(tile * 0.045f), cy - waveY, draw.HudXFromY(tile * 0.115f), waveY, 0.42f);
    draw.DrawHudQuad(draw.Palette(OriginalChartPaletteCpu::ChartInk), cx - draw.HudXFromY(tile * 0.095f), cy + waveY * 1.2f, draw.HudXFromY(tile * 0.190f), waveY, 0.42f);

}

template<class GameFunctions,class DrawSink>
inline void ProduceOriginalDrawChartShipIconCpu(
    const GameFunctions&, DrawSink& draw, float centerX, float centerY, float tile, float yaw,
    const typename DrawSink::Mesh& hullMesh, const typename DrawSink::Mesh& sailMesh,
    const typename DrawSink::Mesh& noseMesh)
{
    const float bodyW = draw.HudXFromY(tile * 0.30f);
    const float bodyH = tile * 0.48f;
    const float mastW = draw.HudXFromY(tile * 0.050f);
    const float mastH = tile * 0.34f;
    const float sailW = draw.HudXFromY(tile * 0.17f);
    const float sailH = tile * 0.17f;
    const float yawToHud = -yaw;
    const float forwardX = std::sin(yaw) * draw.HudAspectX();
    const float forwardY = std::cos(yaw);
    const float rightX = std::cos(yaw) * draw.HudAspectX();
    const float rightY = -std::sin(yaw);

    draw.DrawHudQuadRotated(draw.Palette(OriginalChartPaletteCpu::ChartInk), centerX - forwardX * tile * 0.015f, centerY - forwardY * tile * 0.015f, bodyW * 1.18f, bodyH * 1.08f, yawToHud);
    draw.DrawHudQuadRotated(hullMesh, centerX, centerY, bodyW, bodyH, yawToHud);
    draw.DrawHudQuadRotated(sailMesh, centerX, centerY - tile * 0.010f, mastW, mastH, yawToHud);
    draw.DrawHudQuadRotated(sailMesh, centerX + rightX * tile * 0.095f, centerY + rightY * tile * 0.095f, sailW, sailH, yawToHud + 0.36f);
    draw.DrawHudQuadRotated(noseMesh, centerX + forwardX * tile * 0.285f, centerY + forwardY * tile * 0.285f, draw.HudXFromY(tile * 0.140f), tile * 0.090f, yawToHud);
    draw.DrawHudQuadRotated(draw.Palette(OriginalChartPaletteCpu::ChartSea), centerX - forwardX * tile * 0.235f, centerY - forwardY * tile * 0.235f, draw.HudXFromY(tile * 0.100f), tile * 0.052f, yawToHud);

}

template<class GameFunctions,class DrawSink>
inline void ProduceOriginalDrawChartIslandIconCpu(
    const GameFunctions&, DrawSink& draw, const typename GameFunctions::IslandType& island,
    float left, float top, float tile)
{
    using IslandKind = typename GameFunctions::IslandKindType;
    using WildIslandFlavor = typename GameFunctions::WildIslandFlavorType;

    const float cx = left + tile * 0.50f;
    const float cy = top + tile * 0.53f;
    size_t iconIndex = 1;
    if (island.boss) iconIndex = 5;
    else if (island.kind == IslandKind::Town) iconIndex = 0;
    else if (island.flavor == WildIslandFlavor::Wildlife) iconIndex = 2;
    else if (island.flavor == WildIslandFlavor::Tribe) iconIndex = 3;
    else if (island.flavor == WildIslandFlavor::Haunted) iconIndex = 4;

    const bool stamped=HandbookChartToken(draw,14+static_cast<int>(iconIndex),cx,cy,tile*.76f,0.f,0);
    if (!stamped && iconIndex < draw.MapIcons().size() && draw.MapIcons()[iconIndex].indexCount > 0)
    {
        const float size = tile * 0.64f;
        draw.DrawHudQuad(
            draw.MapIcons()[iconIndex],
            cx - draw.HudXFromY(size) * 0.5f,
            cy - size * 0.5f,
            draw.HudXFromY(size),
            size);
    }
    else if(!stamped)
    {
        draw.DrawHudQuad(draw.Palette(OriginalChartPaletteCpu::Gold), cx - draw.HudXFromY(tile * 0.12f), cy - tile * 0.12f, draw.HudXFromY(tile * 0.24f), tile * 0.24f);
    }
    if (island.visited)
    {
        draw.DrawHudQuad(draw.Palette(OriginalChartPaletteCpu::Hull), cx + draw.HudXFromY(tile * 0.20f), cy + tile * 0.19f, draw.HudXFromY(tile * 0.10f), tile * 0.10f);
    }

}

template<class GameFunctions,class DrawSink>
inline void ProduceOriginalDrawChartMapIconCpu(
    const GameFunctions&, DrawSink& draw, size_t iconIndex, float centerX, float centerY,
    float size, float angle = 0.0f)
{
    if(iconIndex<10 && HandbookChartToken(draw,14+static_cast<int>(iconIndex),centerX,centerY,size*1.28f,angle,0))return;
    if (iconIndex >= draw.MapIcons().size() || draw.MapIcons()[iconIndex].indexCount <= 0)
    {
        return;
    }
    if (iconIndex == 7)
    {
        draw.DrawHudSquarePhysicalRotated(
            draw.MapIcons()[iconIndex],
            centerX,
            centerY,
            size,
            angle);
    }
    else
    {
        draw.DrawHudQuadRotated(
            draw.MapIcons()[iconIndex],
            centerX,
            centerY,
            draw.HudXFromY(size),
            size,
            angle);
    }

}

template<class GameFunctions,class DrawSink>
inline const char* ProduceOriginalIslandChartDescriptionCpu(
    const GameFunctions& game, DrawSink&, const typename GameFunctions::IslandType& island)
{
    using IslandKind = typename GameFunctions::IslandKindType;
    using WildIslandFlavor = typename GameFunctions::WildIslandFlavorType;

    if(game.IsFormalExplorationIsland(island))return "EXPLORE THE SHORE, HARVEST HERBS, AND RETURN TO YOUR SHIP.";
    if (island.boss) return "A FORTIFIED CAPTAIN STRONGHOLD. EXPECT A DEADLY FIGHT.";
    if (island.kind == IslandKind::Town) return "A FRIENDLY HARBOR WITH SHOPS, SUPPLIES, AND NEW CREW.";
    switch (island.flavor)
    {
    case WildIslandFlavor::Wildlife: return "AN UNTAMED ISLAND RICH IN FOOD, BEASTS, AND NATURAL GOODS.";
    case WildIslandFlavor::Tribe: return "A TRIBAL SETTLEMENT. APPROACH READY TO TRADE OR FIGHT.";
    case WildIslandFlavor::Haunted: return "CURSED SHORES HIDE RARE LOOT AND DANGEROUS SPIRITS.";
    case WildIslandFlavor::EnemyCamp:
    default: return "A PIRATE ENCAMPMENT GUARDING SUPPLIES AND PLUNDER.";
    }

}

template<class GameFunctions,class DrawSink>
inline void ProduceOriginalDrawChartIslandDetailCardCpu(const GameFunctions& game,DrawSink& draw,const typename GameFunctions::IslandType& island,float left,float top,float width,float height)
{
    using IslandKind = typename GameFunctions::IslandKindType;
    using WildIslandFlavor = typename GameFunctions::WildIslandFlavorType;

    using P=OriginalChartPaletteCpu;
    const auto& ink=draw.Palette(P::Dark);
    const auto caption=[&](float x,float y,float available,const char* text,float heightY,bool title=false) {
        const float size=draw.FitHudTextPixelSize(text,available,heightY,heightY/10.4f,.00068f);
        PirateUi::FolioCaption(draw,x,y,text,size*10.4f,title,ink,0);
    };
    size_t iconIndex = island.boss ? 5u : (island.kind == IslandKind::Town ? 0u : 1u);
    if (!island.boss && island.kind != IslandKind::Town)
    {
        if (island.flavor == WildIslandFlavor::Wildlife) iconIndex = 2;
        else if (island.flavor == WildIslandFlavor::Tribe) iconIndex = 3;
        else if (island.flavor == WildIslandFlavor::Haunted) iconIndex = 4;
    }
    const float harborHeight=std::min(.181f,width*.47f/draw.HudXFromY(1.5f));
    const float harborWidth=draw.HudXFromY(harborHeight*1.5f);
    const bool harbor=iconIndex==0&&PirateUi::HandbookPainting(draw,2,left+.010f,top+.007f,harborWidth,harborHeight,0);
    const float textTop=top+(harbor?harborHeight-.121f:0.f);
    const float titleLeft=harbor?left+harborWidth+.025f:left+.036f+draw.HudXFromY(.092f);
    const float right=left+width-.014f;
    if(!harbor)draw.DrawChartMapIcon(iconIndex,left+.025f+draw.HudXFromY(.045f),top+.066f,.094f);
    const char* title=game.IslandDisplayName(island);
    caption(titleLeft,top+(harbor?.047f:.027f),right-titleLeft,title,.037f,true);
    char line[256]{};
    std::snprintf(line,sizeof(line),ChartPhrase(game,"%s  TIER %d",0).c_str(),
        ChartPhrase(game,game.IslandEcosystemName(island.ecosystem),0).c_str(),island.tier);
    caption(titleLeft,top+(harbor?.104f:.081f),right-titleLeft,line,.021f);

    const float x=left+.019f;
    const float usable=right-x;
    caption(x,textTop+.151f,usable*.53f,"ISLAND INTEL",.027f,true);
    caption(x+usable*.57f,textTop+.154f,usable*.43f,island.visited?"VISITED":"UNREACHED ISLAND",.018f);
    caption(x,textTop+.197f,usable,draw.IslandChartDescription(island),.021f);
    char danger[64]{};
    std::snprintf(danger,sizeof(danger),"DANGER  %s",game.IslandDangerLabel(island));
    caption(x,textTop+.238f,usable*.48f,danger,.021f);
    std::snprintf(line,sizeof(line),ChartPhrase(game,"CHART  %d : %d",0).c_str(),island.gridX,island.gridZ);
    caption(x+usable*.51f,textTop+.238f,usable*.49f,line,.021f);

    caption(x,textTop+.310f,usable,"EXPECTED REWARDS",.026f,true);
    std::snprintf(line,sizeof(line),ChartPhrase(game,"LOOT %d",0).c_str(),island.resourceCount);
    caption(x,textTop+.374f,usable*.47f,line,.023f);
    std::snprintf(line,sizeof(line),ChartPhrase(game,"SHOPS %d",0).c_str(),island.shopCount);
    caption(x+usable*.51f,textTop+.374f,usable*.49f,line,.023f);
    game.IslandRewardPreviewLine(island,line,sizeof(line),true);
    caption(x,textTop+(harbor?.415f:.426f),usable,line,.022f);

    caption(x,top+height-.039f,usable,"CLICK ANOTHER ISLAND ICON TO INSPECT",.017f);

}

template<class GameFunctions,class DrawSink>
inline void ProduceOriginalDrawChartCompassRoseCpu(const GameFunctions&, DrawSink& draw, float centerX, float centerY, float size)
{
    const auto& ink=draw.Palette(OriginalChartPaletteCpu::Dark);
    const float shaft=draw.HudXFromY(size*.030f);
    draw.DrawHudQuad(ink,centerX-shaft*.5f,centerY-size*.164f,shaft,size*.52f);
    const float wing=draw.HudXFromY(size*.062f);
    draw.DrawHudQuadRotated(ink,centerX-wing,centerY-size*.096f,shaft,size*.164f,-.70f);
    draw.DrawHudQuadRotated(ink,centerX+wing,centerY-size*.096f,shaft,size*.164f,.70f);
    PirateUi::FolioCaption(draw,centerX-draw.HudXFromY(size*.096f),centerY-size*.644f,"N",
        size*.26f,true,ink,0);
}

template<class GameFunctions,class DrawSink>
inline void ProduceOriginalDrawWorldMapOverlayInLayoutCpu(const GameFunctions& game,DrawSink& draw,const typename GameFunctions::WorldMapHudLayoutType& layout,bool drawPanelFrame,bool showVoyageGuidance=true)
{
    using namespace DirectX;
    using RenderMesh=typename DrawSink::Mesh;
    using Island=typename GameFunctions::IslandType;
    using PirateGrid=typename GameFunctions::PirateGridType;
    using WeatherBlend=typename GameFunctions::WeatherBlendType;
    using WeatherBlob=typename GameFunctions::WeatherBlobTypeData;
    using WorldMapHudViewport=typename GameFunctions::WorldMapHudViewportType;
    using FirstContractPhase=typename GameFunctions::FirstContractPhaseType;
    using WeatherBlobType=typename GameFunctions::WeatherBlobKindType;
    const auto& state=game.State();

    game.SyncShipGridFromWorldPosition();


    int contractTargetGridX = 0;
    int contractTargetGridZ = 0;
    const char* contractTargetLabel = nullptr;
    if (showVoyageGuidance) switch (state.firstContract.phase)
    {
    case FirstContractPhase::Accepted:
    case FirstContractPhase::AtBanditIsland:
        contractTargetGridX = GameFunctions::kFirstContractIslandGridX;
        contractTargetGridZ = GameFunctions::kFirstContractIslandGridZ;
        contractTargetLabel = "BANDIT CAMP";
        break;
    case FirstContractPhase::TrophyRecovered:
    case FirstContractPhase::ReturnToGuide:
        contractTargetGridX = GameFunctions::kGoldenSliceHomePortGridX;
        contractTargetGridZ = GameFunctions::kGoldenSliceHomePortGridZ;
        contractTargetLabel = "TURN IN";
        break;
    case FirstContractPhase::Offered:
    case FirstContractPhase::Completed:
    default:
        break;
    }

    const float paperLeft = layout.panelLeft;
    const float paperTop = layout.panelTop;
    const float paperWidth = layout.panelWidth;
    const float paperHeight = layout.panelHeight;
    const float edgeY = drawPanelFrame ? 0.010f : 0.006f;
    const WorldMapHudViewport mapViewport = game.WorldMapViewportForLayout(layout);
    const float gridLeft = mapViewport.left;
    const float gridTop = mapViewport.top;
    const float gridWidth = mapViewport.width;
    const float gridHeight = mapViewport.height;
    const float cellY = game.WorldMapHudCellY(layout);
    const float infoTop = layout.panelTop + layout.panelHeight - (drawPanelFrame ? 0.082f : 0.074f);

    float paperBottom=paperTop+paperHeight;
    if(drawPanelFrame && state.mapWeatherOpen){
        const auto overview=game.WorldMapWeatherOverviewButton(layout);
        paperBottom=std::max(paperBottom,overview.top+overview.height+.012f);
    }
    PirateUi::FolioSheet(draw,paperLeft,paperTop-edgeY,paperWidth,paperBottom-paperTop+edgeY,
        draw.Palette(OriginalChartPaletteCpu::Reload),0);

    // Only the plotted waters accept dragging, probing and wheel zoom.
    const bool overWater=PirateUi::LedgerControlOver(draw,gridLeft,gridTop,gridWidth,gridHeight);
    const float rimY=overWater?.0038f:.0025f;
    const float rimX=draw.HudXFromY(rimY);
    const auto& rim=draw.Palette(overWater?OriginalChartPaletteCpu::ChartSeaDeep:OriginalChartPaletteCpu::ChartInk);
    draw.DrawHudQuad(rim,gridLeft-rimX,gridTop-rimY,gridWidth+2.f*rimX,rimY);
    draw.DrawHudQuad(rim,gridLeft-rimX,gridTop+gridHeight,gridWidth+2.f*rimX,rimY);
    draw.DrawHudQuad(rim,gridLeft-rimX,gridTop,rimX,gridHeight);
    draw.DrawHudQuad(rim,gridLeft+gridWidth,gridTop,rimX,gridHeight);
    if(!drawPanelFrame || state.mapWeatherOpen){
        const float gutter=gridLeft+gridWidth+.014f;
        const float end=paperLeft+paperWidth-.022f;
        if(end>gutter)
            draw.DrawHudQuad(draw.Palette(OriginalChartPaletteCpu::ChartInk),gutter,paperTop+.014f,
                end-gutter,paperHeight-.029f,.072f);
        draw.DrawHudQuad(draw.Palette(OriginalChartPaletteCpu::ChartInk),gutter,paperTop+.023f,
            draw.HudXFromY(.0020f),paperHeight-.052f,.44f);
    }

    for (int mode = 0; mode < 2; ++mode)
    {
        const WorldMapHudViewport button = game.WorldMapModeButton(layout, mode);
        draw.DrawSmallMenuButton(button.left, button.top, button.width, button.height,
            mode == 0 ? "SEA CHART" : "WEATHER MAP", state.mapWeatherOpen == (mode == 1));
    }
    if (state.mapWeatherOpen)
    {
        draw.DrawWeatherChart(layout);
        return;
    }
    const float fineLineY = drawPanelFrame ? 0.0018f : 0.00135f;
    const auto clipRectToMap = [&](float& left, float& top, float& width, float& height)
    {
        const float right = std::min(left + width, gridLeft + gridWidth);
        const float bottom = std::min(top + height, gridTop + gridHeight);
        left = std::max(left, gridLeft);
        top = std::max(top, gridTop);
        width = right - left;
        height = bottom - top;
        return width > 0.00001f && height > 0.00001f;
    };
    const auto drawClippedMapQuad = [&](const RenderMesh& mesh, float left, float top, float width, float height, float alpha = 1.0f)
    {
        if (clipRectToMap(left, top, width, height))
            draw.DrawHudQuad(mesh, left, top, width, height, alpha);
    };
    const auto pointInsideMap = [&](float x, float y, float marginY = 0.0f)
    {
        const float marginX = draw.HudXFromY(marginY);
        return x >= gridLeft + marginX && x <= gridLeft + gridWidth - marginX &&
            y >= gridTop + marginY && y <= gridTop + gridHeight - marginY;
    };

    // Untouched paper contains only the survey grid. The voyage gradually
    // inks in explored water; the brighter sounding around the ship is live.
    const int minVisibleGridX = -GameFunctions::kWorldGridRadius;
    const int maxVisibleGridX = GameFunctions::kWorldGridRadius;
    const int minVisibleGridZ = -GameFunctions::kWorldGridRadius;
    const int maxVisibleGridZ = GameFunctions::kWorldGridRadius;
    draw.DrawHudQuad(draw.Palette(OriginalChartPaletteCpu::ChartSea),gridLeft,gridTop,gridWidth,gridHeight,.25f);

    const auto drawMapDisc = [&](bool sight,const RenderMesh& mesh,float centerX,float centerY,float radiusY,float alpha)
    {
        const float radiusX=draw.HudXFromY(radiusY);
        const float x0=centerX-radiusX,y0=centerY-radiusY;
        float x=x0,y=y0,w=2*radiusX,h=2*radiusY;
        if(!clipRectToMap(x,y,w,h))return;
        if(DrawSurveyWash(draw,sight,x,y,w,h,(x-x0)/(2*radiusX),(y-y0)/(2*radiusY),
            (x+w-x0)/(2*radiusX),(y+h-y0)/(2*radiusY),0))return;
        constexpr int kDiscStripCount = 40;
        const float stripHeight = radiusY * 2.0f / static_cast<float>(kDiscStripCount);
        for (int strip = 0; strip < kDiscStripCount; ++strip)
        {
            const float localTop = -1.0f + 2.0f * static_cast<float>(strip) / static_cast<float>(kDiscStripCount);
            const float localBottom = -1.0f + 2.0f * static_cast<float>(strip + 1) / static_cast<float>(kDiscStripCount);
            const float localMid = (localTop + localBottom) * 0.5f;
            const float halfWidthY = radiusY * std::sqrt(std::max(0.0f, 1.0f - localMid * localMid));
            drawClippedMapQuad(
                mesh,
                centerX - draw.HudXFromY(halfWidthY),
                centerY + radiusY * localTop,
                draw.HudXFromY(halfWidthY * 2.0f),
                stripHeight + 0.0002f,
                alpha);
        }
    };

    for (int gridZ = minVisibleGridZ; gridZ <= maxVisibleGridZ; ++gridZ)
    {
        for (int gridX = minVisibleGridX; gridX <= maxVisibleGridX; ++gridX)
        {
            if (!game.IsGridPreviouslyExplored(gridX, gridZ))
            {
                continue;
            }
            const XMFLOAT2 cellCenter = game.WorldMapWorldToHud(layout, game.GridToWorldPosition(gridX, gridZ));
            if (!pointInsideMap(cellCenter.x, cellCenter.y, -cellY * 0.72f))
            {
                continue;
            }
            drawMapDisc(false,draw.Palette(OriginalChartPaletteCpu::ChartSea),cellCenter.x,cellCenter.y,cellY*.72f,.22f);
        }
    }

    const float sightRadiusY = cellY * static_cast<float>(std::max(1, state.mapRevealRadius));
    const XMFLOAT2 shipPoint = game.WorldMapWorldToHud(layout, state.shipPosition);
    drawMapDisc(true,draw.Palette(OriginalChartPaletteCpu::ChartSea),shipPoint.x,shipPoint.y,sightRadiusY,.70f);

    // These lines and their ticks share the actual navigation transform, so
    // the ruler stays registered to islands while the chart is dragged or zoomed.
    const auto& graticule=draw.Palette(OriginalChartPaletteCpu::BrassDim);
    const float lineY=drawPanelFrame?.0011f:.0009f;
    const float lineX=draw.HudXFromY(lineY);
    for(int grid=-GameFunctions::kWorldGridRadius;grid<=GameFunctions::kWorldGridRadius;++grid)
    {
        const auto at=game.WorldMapWorldToHud(layout,game.GridToWorldPosition(grid,grid));
        char coordinate[16]{};
        std::snprintf(coordinate,sizeof(coordinate),"%+d",grid);
        if(at.x>=gridLeft&&at.x<gridLeft+gridWidth-lineX)
        {
            if(!drawPanelFrame && at.x+draw.HudXFromY(.028f)<gridLeft+gridWidth && (cellY>.065f||grid%2==0))
                PirateUi::FolioCaption(draw,at.x,gridTop+gridHeight+.006f,coordinate,.0155f,false,draw.Palette(OriginalChartPaletteCpu::Dark),0);
            draw.DrawHudQuad(graticule,at.x,gridTop,lineX,gridHeight,.42f);
            draw.DrawHudQuad(draw.Palette(OriginalChartPaletteCpu::Dark),at.x,gridTop,lineX*1.8f,.007f);
        }
        if(at.y>=gridTop&&at.y<gridTop+gridHeight-lineY)
        {
            if(!drawPanelFrame && at.y+.018f<gridTop+gridHeight && (cellY>.065f||grid%2==0))
                PirateUi::FolioCaption(draw,gridLeft-draw.HudXFromY(.033f),at.y,coordinate,.0155f,false,draw.Palette(OriginalChartPaletteCpu::Dark),0);
            draw.DrawHudQuad(graticule,gridLeft,at.y,gridWidth,lineY,.42f);
            draw.DrawHudQuad(draw.Palette(OriginalChartPaletteCpu::Dark),gridLeft,at.y,draw.HudXFromY(.007f),lineY*1.8f);
        }
    }

    auto drawSelectionRing = [&](const XMFLOAT3& selectedWorld)
    {
        const XMFLOAT2 center = game.WorldMapWorldToHud(layout, selectedWorld);
        if (!pointInsideMap(center.x, center.y, layout.tile * 0.58f))
        {
            return;
        }
        constexpr int kRingSegments = 16;
        const float radiusY = layout.tile * 0.52f;
        const float segmentY = layout.tile * 0.12f;
        const float thicknessY = std::max(fineLineY * 2.1f, layout.tile * 0.025f);
        for (int segment = 0; segment < kRingSegments; ++segment)
        {
            const float angle = (2.0f * GameFunctions::kPi * static_cast<float>(segment)) / static_cast<float>(kRingSegments);
            draw.DrawHudQuadRotated(
                draw.Palette(OriginalChartPaletteCpu::Gold),
                center.x + draw.HudXFromY(std::cos(angle) * radiusY),
                center.y + std::sin(angle) * radiusY,
                draw.HudXFromY(segmentY),
                thicknessY,
                angle + GameFunctions::kPi * 0.5f);
        }
    };

    auto drawContractTarget = [&](float cx, float cy)
    {
        const float pulse = 0.5f + 0.5f * std::sin(state.timeSeconds * 4.5f);
        const float outerSize = layout.tile * (0.25f + pulse * 0.05f);
        const float innerSize = outerSize * 0.52f;
        const float markerX = cx + draw.HudXFromY(layout.tile * 0.28f);
        const float markerY = cy - layout.tile * 0.28f;
        const RenderMesh& centerMesh = state.firstContract.phase == FirstContractPhase::Accepted ||
                state.firstContract.phase == FirstContractPhase::AtBanditIsland
            ? draw.Palette(OriginalChartPaletteCpu::Enemy)
            : draw.Palette(OriginalChartPaletteCpu::Crew);
        draw.DrawHudQuadRotated(
            draw.Palette(OriginalChartPaletteCpu::Gold),
            markerX,
            markerY,
            draw.HudXFromY(outerSize),
            outerSize,
            GameFunctions::kPi * 0.25f);
        draw.DrawHudQuadRotated(
            centerMesh,
            markerX,
            markerY,
            draw.HudXFromY(innerSize),
            innerSize,
            GameFunctions::kPi * 0.25f);

        const float labelWidth = draw.HudXFromY(layout.tile * 0.76f);
        const float labelLeft = cx - labelWidth * 0.5f;
        const float labelTop = cy + layout.tile * 0.30f;
        draw.DrawHudQuad(draw.Palette(OriginalChartPaletteCpu::Dark), labelLeft, labelTop, labelWidth, layout.tile * 0.17f, 0.78f);
        draw.DrawHudText(
            labelLeft + draw.HudXFromY(layout.tile * 0.045f),
            labelTop + layout.tile * 0.025f,
            contractTargetLabel,
            drawPanelFrame ? 0.00078f : 0.00056f,
            draw.Palette(OriginalChartPaletteCpu::Gold));
    };

    auto drawWeatherMark = [&](const WeatherBlend& cellWeather, float cx, float cy)
    {
        if (cellWeather.dominantWeight <= 0.10f)
        {
            return;
        }

        auto weatherColor = OriginalChartPaletteCpu::Reload;
        switch (cellWeather.dominantType)
        {
        case WeatherBlobType::StormCloud:
            weatherColor = OriginalChartPaletteCpu::Enemy;
            break;
        case WeatherBlobType::FogBank:
            weatherColor = OriginalChartPaletteCpu::FogDim;
            break;
        case WeatherBlobType::StrongWindZone:
            weatherColor = OriginalChartPaletteCpu::Stamina;
            break;
        case WeatherBlobType::RainCloud:
        default:
            weatherColor = OriginalChartPaletteCpu::Crew;
            break;
        }

        const float size = layout.tile * (0.13f + std::min(cellWeather.dominantWeight, 0.65f) * 0.18f);
        draw.DrawHudQuad(draw.Palette(weatherColor), cx + draw.HudXFromY(layout.tile * 0.20f), cy - layout.tile * 0.34f, draw.HudXFromY(size), size, 0.72f);
        if (cellWeather.dominantWeight > 0.34f)
        {
            draw.DrawHudQuad(draw.Palette(weatherColor), cx - draw.HudXFromY(layout.tile * 0.28f), cy + layout.tile * 0.34f, draw.HudXFromY(layout.tile * 0.56f), layout.tile * 0.042f, 0.62f);
        }
    };

    // Cell-owned marks use their cell centers, while physical actors and
    // islands use exact world coordinates. This keeps the chart continuous
    // as the ship sails and allows multiple marks to coexist inside one cell.
    for (int gridZ = minVisibleGridZ; gridZ <= maxVisibleGridZ; ++gridZ)
    {
        for (int gridX = minVisibleGridX; gridX <= maxVisibleGridX; ++gridX)
        {
            if (!game.IsGridInsideWorld(gridX, gridZ))
            {
                continue;
            }

            const XMFLOAT3 cellWorld = game.GridToWorldPosition(gridX, gridZ);
            const XMFLOAT2 cellCenter = game.WorldMapWorldToHud(layout, cellWorld);
            const bool currentlyVisible = game.IsWorldMapPositionCurrentlyVisible(cellWorld);
            const bool previouslyExplored = game.IsWorldMapPositionPreviouslyExplored(cellWorld);
            if ((currentlyVisible || previouslyExplored) &&
                pointInsideMap(cellCenter.x, cellCenter.y, layout.tile * 0.32f))
            {
                const int islandIndex = game.IslandIndexAtGrid(gridX, gridZ);
                const bool shipCell = gridX == state.mapShipX && gridZ == state.mapShipZ;
                if (islandIndex < 0 && !game.IsActivePirateGrid(gridX, gridZ) && !shipCell)
                {
                    draw.DrawChartOpenSeaIcon(
                        cellCenter.x - layout.tile * 0.27f,
                        cellCenter.y - layout.tile * 0.27f,
                        layout.tile * 0.54f);
                }
                if (currentlyVisible)
                {
                    const WeatherBlend cellWeather = game.SampleWeatherBlobsAt(cellWorld);
                    drawWeatherMark(cellWeather, cellCenter.x, cellCenter.y);
                }
            }
        }
    }

    for (const Island& island : state.islands)
    {
        if (!game.IsWorldMapPositionCurrentlyVisible(island.position) &&
            !game.IsWorldMapPositionPreviouslyExplored(island.position) &&
            !island.charted)
        {
            continue;
        }
        const XMFLOAT2 point = game.WorldMapWorldToHud(layout, island.position);
        if (!pointInsideMap(point.x, point.y, layout.tile * 0.52f))
        {
            continue;
        }
        draw.DrawHudSquarePhysicalRotated(draw.Palette(OriginalChartPaletteCpu::Dark),point.x,point.y,layout.tile*.59f,GameFunctions::kPi*.25f);
        draw.DrawChartIslandIcon(
            island,
            point.x - layout.tile * 0.5f,
            point.y - layout.tile * 0.5f,
            layout.tile);
        const bool selected=state.mapHasSelection&&state.mapSelectedX==island.gridX&&state.mapSelectedZ==island.gridZ;
        const bool homePort=island.gridX==GameFunctions::kGoldenSliceHomePortGridX&&island.gridZ==GameFunctions::kGoldenSliceHomePortGridZ;
        const bool targetHasCaption=contractTargetLabel&&island.gridX==contractTargetGridX&&island.gridZ==contractTargetGridZ;
        if((selected||homePort)&&!targetHasCaption)
        {
            const char* name=game.IslandDisplayName(island);
            const float maxWidth=std::min(gridWidth*.37f,draw.HudXFromY(.182f));
            const float size=draw.FitHudTextPixelSize(name,maxWidth-.008f,.021f,.00163f,.00075f);
            const float labelWidth=std::min(maxWidth,ChartNameWidth(draw,name,size,maxWidth-.008f,0)+.009f);
            const float labelY=point.y+layout.tile*.52f;
            if(labelWidth>.012f&&labelY+.025f<=gridTop+gridHeight){
                const float labelX=std::clamp(point.x-labelWidth*.5f,gridLeft,gridLeft+gridWidth-labelWidth);
                draw.DrawHudQuad(draw.Palette(OriginalChartPaletteCpu::Dark),labelX,labelY,labelWidth,.025f,.96f);
                draw.DrawHudText(labelX+.0045f,labelY+.002f,name,size,draw.Palette(OriginalChartPaletteCpu::Reload));
            }

        }
    }

    for (const PirateGrid& pirate : state.pirateGrids)
    {
        const XMFLOAT3 pirateWorld = game.PirateGridWorldPosition(pirate);
        if (pirate.defeated || !game.IsWorldMapPositionCurrentlyVisible(pirateWorld))
        {
            continue;
        }
        const XMFLOAT2 point = game.WorldMapWorldToHud(layout, pirateWorld);
        if (!pointInsideMap(point.x, point.y, layout.tile * 0.38f))
        {
            continue;
        }
        draw.DrawChartMapIcon(8, point.x, point.y, layout.tile * 0.58f);
    }

    if (state.mapHasSelection &&
        game.IsGridInsideWorld(state.mapSelectedX, state.mapSelectedZ))
    {
        XMFLOAT3 selectedWorld = game.GridToWorldPosition(state.mapSelectedX, state.mapSelectedZ);
        const int selectedIslandIndex = game.IslandIndexAtGrid(state.mapSelectedX, state.mapSelectedZ);
        bool selectionVisible = false;
        if (selectedIslandIndex >= 0)
        {
            selectedWorld = state.islands[static_cast<size_t>(selectedIslandIndex)].position;
            selectionVisible = game.IsWorldMapPositionCurrentlyVisible(selectedWorld) ||
                game.IsWorldMapPositionPreviouslyExplored(selectedWorld) ||
                state.islands[static_cast<size_t>(selectedIslandIndex)].charted;
        }
        else
        {
            const int selectedPirateIndex = game.PirateGridIndexAtGrid(state.mapSelectedX, state.mapSelectedZ);
            if (selectedPirateIndex >= 0)
            {
                selectedWorld = game.PirateGridWorldPosition(state.pirateGrids[static_cast<size_t>(selectedPirateIndex)]);
                selectionVisible = game.IsWorldMapPositionCurrentlyVisible(selectedWorld);
            }
            else
            {
                selectionVisible = game.IsWorldMapPositionCurrentlyVisible(selectedWorld) ||
                    game.IsWorldMapPositionPreviouslyExplored(selectedWorld);
            }
        }
        if (selectionVisible)
        {
            drawSelectionRing(selectedWorld);
        }
    }

    if (contractTargetLabel)
    {
        XMFLOAT3 targetWorld = game.GridToWorldPosition(contractTargetGridX, contractTargetGridZ);
        const int targetIslandIndex = game.IslandIndexAtGrid(contractTargetGridX, contractTargetGridZ);
        if (targetIslandIndex >= 0)
        {
            targetWorld = state.islands[static_cast<size_t>(targetIslandIndex)].position;
        }
        const XMFLOAT2 point = game.WorldMapWorldToHud(layout, targetWorld);
        if ((game.IsWorldMapPositionCurrentlyVisible(targetWorld) ||
             game.IsWorldMapPositionPreviouslyExplored(targetWorld)) &&
            pointInsideMap(point.x, point.y, layout.tile * 0.65f))
        {
            drawContractTarget(point.x, point.y);
        }
    }

    if (pointInsideMap(shipPoint.x, shipPoint.y, layout.tile * 0.40f))
    {
        draw.DrawChartMapIcon(7, shipPoint.x, shipPoint.y, layout.tile * 0.68f, -state.shipYaw);
    }

    if(drawPanelFrame)
    {
        const float gridRight=gridLeft+gridWidth,paperRight=paperLeft+paperWidth;
        const bool sideMargin=paperRight-gridRight>draw.HudXFromY(.090f);
        const float x=sideMargin?(gridRight+paperRight)*.5f:paperLeft+paperWidth*.52f;
        const float y=sideMargin?paperTop+paperHeight*.69f:paperTop+.031f;
        draw.DrawChartCompassRose(x,y,sideMargin?.073f:.046f);
    }

    if (!drawPanelFrame)
    {
        if(gridLeft-paperLeft>draw.HudXFromY(.095f))
            draw.DrawChartCompassRose((paperLeft+gridLeft)*.5f,gridTop+gridHeight*.78f,.073f);
        const float detailLeft = gridLeft + gridWidth + 0.028f;
        const float detailTop = paperTop + 0.018f;
        const float detailWidth = paperLeft + paperWidth - detailLeft - 0.014f;
        const float detailHeight = paperHeight - 0.036f;
        const int selectedIslandIndex = state.mapHasSelection
            ? game.IslandIndexAtGrid(state.mapSelectedX, state.mapSelectedZ)
            : -1;
        const bool selectedIslandVisible = selectedIslandIndex >= 0 &&
            (game.IsWorldMapPositionCurrentlyVisible(state.islands[static_cast<size_t>(selectedIslandIndex)].position) ||
             game.IsWorldMapPositionPreviouslyExplored(state.islands[static_cast<size_t>(selectedIslandIndex)].position) ||
             state.islands[static_cast<size_t>(selectedIslandIndex)].charted);
        if (selectedIslandVisible)
        {
            draw.DrawChartIslandDetailCard(
                state.islands[static_cast<size_t>(selectedIslandIndex)],
                detailLeft,
                detailTop,
                detailWidth,
                detailHeight);
        }
        else
        {
            const auto legendText=[&](float x,float y,const char* label,float height,bool heading=false){
                const float size=draw.FitHudTextPixelSize(label,detailLeft+detailWidth-x-.012f,height,height/10.4f,.00080f);
                PirateUi::FolioCaption(draw,x,y,label,size*10.4f,heading,draw.Palette(OriginalChartPaletteCpu::Dark),0);
            };
            legendText(detailLeft+.018f,detailTop+.024f,"CHART LEGEND",.027f,true);
            legendText(detailLeft+.018f,detailTop+.066f,state.mapHasSelection?"NO ISLAND AT THIS MARK":"CLICK AN ISLAND ICON",.019f);
            legendText(detailLeft+.018f,detailTop+.093f,state.mapHasSelection?"SELECT A COLORED LOCATION ICON FOR FULL INTEL":"TO OPEN ITS INTEL CARD",.017f);

            struct LegendRow { size_t icon; const char* label; };
            constexpr LegendRow rows[]{
                {0, "TOWN HARBOR"}, {1, "PIRATE CAMP"}, {2, "WILDLIFE"},
                {3, "TRIBE"}, {4, "HAUNTED"}, {5, "CAPTAIN STRONGHOLD"}};
            for (size_t i = 0; i < std::size(rows); ++i)
            {
                const float rowY = detailTop + 0.145f + static_cast<float>(i) * 0.052f;
                draw.DrawChartMapIcon(rows[i].icon, detailLeft + 0.038f, rowY, 0.034f);
                legendText(detailLeft+.070f,rowY-.010f,rows[i].label,.021f);
            }

            draw.DrawChartMapIcon(7, detailLeft + 0.040f, detailTop + detailHeight - 0.060f, 0.038f);
            legendText(detailLeft+.070f,detailTop+detailHeight-.068f,"YOUR SHIP",.021f);
        }
        return;
    }

    const auto phrase=[&](const char* key){return ChartPhrase(game,key,0);};
    const auto chartSymbol=[&](const char* token){
        const std::string key=std::string("CHART / ")+token;
        const std::string result=phrase(key.c_str());
        return result==key?std::string(token):result;
    };
    const float shipLeft=layout.panelLeft+.020f;
    const float markLeft=layout.panelLeft+layout.panelWidth*.30f;
    const float markWidth=layout.panelLeft+layout.panelWidth-markLeft-.018f;
    const auto fitLine=[&](float x,float y,float width,const char* value,float size,bool heading=false){
        const float fitted=draw.FitHudTextPixelSize(value,width,.023f,size,.00080f);
        PirateUi::FolioCaption(draw,x,y,value,fitted*10.4f,heading,draw.Palette(OriginalChartPaletteCpu::Dark),0);
    };
    char line[384]{};
    char detailLine[384]{};
    char choiceLine[384]{};
    char shipLine[128]{};
    std::snprintf(shipLine,sizeof(shipLine),phrase("SHIP %d %d  HDG %03d %s").c_str(),
        state.mapShipX,state.mapShipZ,game.ShipChartHeadingDegrees(),chartSymbol(game.ShipChartHeadingName()).c_str());
    const float shipWidth=markLeft-shipLeft-.012f;
    fitLine(shipLeft,infoTop,shipWidth,shipLine,.00177f,true);
    fitLine(shipLeft,infoTop+.024f,shipWidth,phrase("R RESETS THE CHART TO YOUR SHIP").c_str(),.00149f);
    if (state.mapHasSelection)
    {
        const int islandIndex = game.IslandIndexAtGrid(state.mapSelectedX, state.mapSelectedZ);
        if (islandIndex >= 0 && game.IsGridKnown(state.mapSelectedX, state.mapSelectedZ))
        {
            const Island& island = state.islands[static_cast<size_t>(islandIndex)];
            const char* label = game.IslandDisplayName(island);
            std::snprintf(
                line,
                sizeof(line),
                phrase("%s  %s  TIER %d  %d %d").c_str(),
                phrase(label).c_str(),
                phrase(game.IslandEcosystemName(island.ecosystem)).c_str(),
                island.tier,
                island.gridX,
                island.gridZ);
            game.IslandRewardPreviewLine(island, detailLine, sizeof(detailLine));
        }
        else
        {
            const int pirateIndex = game.PirateGridIndexAtGrid(state.mapSelectedX, state.mapSelectedZ);
            if (pirateIndex >= 0 && game.IsGridKnown(state.mapSelectedX, state.mapSelectedZ))
            {
                const PirateGrid& pirate = state.pirateGrids[static_cast<size_t>(pirateIndex)];
                std::snprintf(line, sizeof(line),phrase("PIRATES TIER %d  %d %d").c_str(),pirate.tier,pirate.gridX,pirate.gridZ);
                std::snprintf(detailLine, sizeof(detailLine), "DANGER HIGH  REWARD GOLD GEAR SHIP");
            }
            else
            {
                const int dangerTier = game.TierFromGrid(state.mapSelectedX, state.mapSelectedZ);
                std::snprintf(line,sizeof(line),phrase("OPEN SEA  %d %d  DANGER T%d").c_str(),state.mapSelectedX,state.mapSelectedZ,dangerTier);
                std::snprintf(detailLine, sizeof(detailLine), "PIRATE AND MERCHANT SHIPS ARE DYNAMIC ENCOUNTERS");
            }
        }
        XMFLOAT3 selectedPosition = game.GridToWorldPosition(state.mapSelectedX, state.mapSelectedZ);
        if (islandIndex >= 0)
        {
            selectedPosition = state.islands[static_cast<size_t>(islandIndex)].position;
        }
        else
        {
            const int selectedPirateIndex = game.PirateGridIndexAtGrid(state.mapSelectedX, state.mapSelectedZ);
            if (selectedPirateIndex >= 0)
            {
                selectedPosition = game.PirateGridWorldPosition(
                    state.pirateGrids[static_cast<size_t>(selectedPirateIndex)]);
            }
        }
        const WeatherBlend selectedWeather = game.SampleWeatherBlobsAt(selectedPosition);
        if (selectedWeather.dominantWeight > 0.08f)
        {
            const int weatherPercent = static_cast<int>(selectedWeather.dominantWeight * 100.0f + 0.5f);
            const int distanceMeters = static_cast<int>(selectedWeather.dominantDistance + 0.5f);
            const int dominantIndex = std::clamp(
                selectedWeather.dominantIndex,
                0,
                std::max(state.weatherBlobCount - 1, 0));
            const WeatherBlob& dominantBlob =
                state.weatherBlobs[static_cast<size_t>(dominantIndex)];
            const int lifePercent = static_cast<int>(
                game.Clamp01(dominantBlob.lifecycleAge /
                    std::max(dominantBlob.lifecycleDuration, 0.001f)) * 100.0f +
                0.5f);
            std::snprintf(
                choiceLine,
                sizeof(choiceLine),
                phrase("%s %s %d%% L%d%% D%dM V%.1f %.1f").c_str(),
                phrase(game.WeatherBlobTypeName(selectedWeather.dominantType)).c_str(),
                phrase(game.WeatherBlobLifecyclePhaseName(dominantBlob.lifecyclePhase)).c_str(),
                weatherPercent,
                lifePercent,
                distanceMeters,
                dominantBlob.velocity.x,
                dominantBlob.velocity.y);
        }
        if (contractTargetLabel &&
            state.mapSelectedX == contractTargetGridX &&
            state.mapSelectedZ == contractTargetGridZ)
        {
            std::snprintf(choiceLine,sizeof(choiceLine),phrase("CONTRACT OBJECTIVE: %s").c_str(),phrase(contractTargetLabel).c_str());
        }
        fitLine(markLeft,infoTop,markWidth,line,.00191f,true);
        fitLine(markLeft,infoTop+.024f,markWidth,phrase(detailLine).c_str(),.00152f);
        fitLine(markLeft,infoTop+.046f,markWidth,choiceLine[0]?choiceLine:phrase("INSPECTING CHART MARK").c_str(),
            .00150f);
    }
    else
    {
        fitLine(markLeft,infoTop,markWidth,phrase("CLICK A KNOWN MARK TO INSPECT").c_str(),.00177f);
    }

    // The page margin above the plotted map remains free at every zoom.
    const float legendTop=paperTop+.009f,legendLeft=paperLeft+paperWidth-.205f;
    draw.DrawChartMapIcon(7,legendLeft+.012f,legendTop+.012f,.029f);
    PirateUi::FolioCaption(draw,legendLeft+.027f,legendTop,chartSymbol("YOU").c_str(),
        .019f,false,draw.Palette(OriginalChartPaletteCpu::Dark),0);
    draw.DrawChartMapIcon(8,legendLeft+.104f,legendTop+.012f,.029f);
    PirateUi::FolioCaption(draw,legendLeft+.120f,legendTop,chartSymbol("ENEMY").c_str(),
        .019f,false,draw.Palette(OriginalChartPaletteCpu::Dark),0);

}

template<class GameFunctions,class DrawSink>
inline void ProduceOriginalDrawWeatherChartCpu(const GameFunctions& game,DrawSink& draw,const typename GameFunctions::WorldMapHudLayoutType& layout)
{
    using namespace DirectX;
    using RenderMesh=typename DrawSink::Mesh;
    using Island=typename GameFunctions::IslandType;
    using WeatherBlend=typename GameFunctions::WeatherBlendType;
    using WeatherFieldSample=typename GameFunctions::WeatherFieldSampleType;
    using CloudState=typename GameFunctions::CloudStateType;
    using RainState=typename GameFunctions::RainStateType;
    using FogState=typename GameFunctions::FogStateType;
    using WorldMapHudViewport=typename GameFunctions::WorldMapHudViewportType;
    const auto& state=game.State();

    const WorldMapHudViewport map = game.WorldMapViewportForLayout(layout);
    draw.UploadWeatherChart(layout);
    draw.DrawWeatherRaster( map.left + map.width * 0.5f,
        map.top + map.height * 0.5f, map.width, map.height, 0.0f, false);
    const auto inside = [&](const XMFLOAT2& point, float margin)
    {
        return point.x >= map.left + draw.HudXFromY(margin) && point.x <= map.left + map.width - draw.HudXFromY(margin) &&
            point.y >= map.top + margin && point.y <= map.top + map.height - margin;
    };

    // World-anchored reference lines and regional wind arrows move with the
    // map; they are not decorative screen-space weather symbols.
    for (int grid = -GameFunctions::kWorldGridRadius; grid <= GameFunctions::kWorldGridRadius; ++grid)
    {
        const XMFLOAT2 p = game.WorldMapWorldToHud(layout, game.GridToWorldPosition(grid, grid));
        if (p.x > map.left && p.x < map.left + map.width)
            draw.DrawHudQuad(draw.Palette(OriginalChartPaletteCpu::ChartFoam), p.x, map.top, draw.HudXFromY(0.0007f), map.height, 0.14f);
        if (p.y > map.top && p.y < map.top + map.height)
            draw.DrawHudQuad(draw.Palette(OriginalChartPaletteCpu::ChartFoam), map.left, p.y, map.width, 0.0007f, 0.14f);
    }
    for (int z = -GameFunctions::kWorldGridRadius; z <= GameFunctions::kWorldGridRadius; ++z)
    {
        for (int x = -GameFunctions::kWorldGridRadius; x <= GameFunctions::kWorldGridRadius; ++x)
        {
            const XMFLOAT3 world = game.GridToWorldPosition(x, z);
            const XMFLOAT2 point = game.WorldMapWorldToHud(layout, world);
            if (!inside(point, 0.027f)) continue;
            const WeatherBlend weather = game.SampleWeatherBlobsAt(world);
            if (weather.wind < 0.04f) continue;
            const float length = std::min(0.014f + weather.wind * 0.021f, game.WorldMapHudCellY(layout) * 0.60f);
            const float dx = weather.windDirection.x * length;
            const float dy = -weather.windDirection.y * length;
            const float startX = point.x - draw.HudXFromY(dx * 0.5f);
            const float startY = point.y - dy * 0.5f;
            const float endX = point.x + draw.HudXFromY(dx * 0.5f);
            const float endY = point.y + dy * 0.5f;
            draw.WeatherLine(startX, startY, dx, dy, draw.Palette(OriginalChartPaletteCpu::ChartFoam));
            draw.WeatherLine(endX, endY, -dx * 0.28f + dy * 0.20f, -dy * 0.28f - dx * 0.20f, draw.Palette(OriginalChartPaletteCpu::ChartFoam));
            draw.WeatherLine(endX, endY, -dx * 0.28f - dy * 0.20f, -dy * 0.28f + dx * 0.20f, draw.Palette(OriginalChartPaletteCpu::ChartFoam));
        }
    }

    // Weather is visible over the whole sea, but does not discover islands
    // or expose enemies concealed by exploration fog.
    const float iconTile = std::min(layout.tile, game.WorldMapHudCellY(layout) * 0.80f);
    for (const Island& island : state.islands)
    {
        if (!island.charted && !game.IsWorldMapPositionCurrentlyVisible(island.position) &&
            !game.IsWorldMapPositionPreviouslyExplored(island.position)) continue;
        const XMFLOAT2 point = game.WorldMapWorldToHud(layout, island.position);
        if (!inside(point, iconTile * 0.52f)) continue;
        draw.DrawChartIslandIcon(island, point.x - iconTile * 0.5f, point.y - iconTile * 0.5f, iconTile);
    }
    const XMFLOAT3 probe = state.mapWeatherHasProbe ? state.mapWeatherProbePosition : state.shipPosition;
    const XMFLOAT2 probeHud = game.WorldMapWorldToHud(layout, probe);
    if (state.mapWeatherHasProbe && inside(probeHud, 0.017f))
    {
        const float arm = 0.014f;
        draw.WeatherLine(probeHud.x - draw.HudXFromY(arm), probeHud.y, arm * 2.0f, 0.0f, draw.Palette(OriginalChartPaletteCpu::Gold));
        draw.WeatherLine(probeHud.x, probeHud.y - arm, 0.0f, arm * 2.0f, draw.Palette(OriginalChartPaletteCpu::Gold));
    }
    const XMFLOAT2 ship = game.WorldMapWorldToHud(layout, state.shipPosition);
    if (inside(ship, iconTile * 0.40f))
        draw.DrawChartMapIcon(7, ship.x, ship.y, iconTile * 0.68f, -state.shipYaw);

    draw.DrawHudText(map.left + draw.HudXFromY(0.012f), map.top + 0.010f, "N", 0.0015f, draw.Palette(OriginalChartPaletteCpu::ChartFoam));
    const float mapFooter = map.top + map.height + 0.012f;
    PirateUi::FolioCaption(draw,map.left,mapFooter,"CLICK SEA TO INSPECT WEATHER",.013f,false,draw.Palette(OriginalChartPaletteCpu::Dark),0);
    const WorldMapHudViewport overview = game.WorldMapWeatherOverviewButton(layout);
    draw.DrawSmallMenuButton(overview.left, overview.top, overview.width, overview.height, "WHOLE SEA");

    const float left = map.left + map.width + 0.028f;
    const float top = layout.panelTop + 0.018f;
    const float width = layout.panelLeft + layout.panelWidth - left - 0.014f;
    using P=OriginalChartPaletteCpu;
    const bool narrow=width<.220f;
    const float inset=narrow?.005f:.018f;
    const float reportLeft=left+inset,reportWidth=width-inset*2.f;
    const auto caption=[&](float x,float y,float available,const char* label,float size,bool heading=false){
        const float fitted=draw.FitHudTextPixelSize(label,available,.026f,size,.00078f);
        PirateUi::FolioCaption(draw,x,y,label,fitted*10.4f,heading,draw.Palette(P::Dark),0);
    };
    const auto text=[&](float offsetY,const char* label,float size,bool heading=false){
        caption(reportLeft,top+offsetY,reportWidth,label,size,heading);
    };
    const auto heading=narrow ? ChartPhrase(game,"WEATHER",0) : ChartPhrase(game,"WEATHER OBSERVATION",0);
    text(.012f,heading=="WEATHER"?"Weather":heading.c_str(),.00244f,true);
    text(.047f,"CURRENT CONDITIONS",.00160f);
    constexpr const char* layers[]{"COMPOSITE","CLOUD COVER","RAINFALL"};
    constexpr const char* shortEnglish[]{"All","Cloud","Rain"};
    for (int layer = 0; layer < 3; ++layer)
    {
        const WorldMapHudViewport button=game.WorldMapWeatherLayerButton(layout,layer);
        const char* label=layers[layer];
        if(narrow && ChartPhrase(game,label,0)==label)label=shortEnglish[layer];
        draw.DrawSmallMenuButton(button.left,button.top,button.width,button.height,label,state.mapWeatherLayer==layer);
    }

    text(0.116f, state.mapWeatherHasProbe ? "SELECTED SEA AREA" : "AT YOUR SHIP", 0.00161f);
    char line[96]{};
    std::snprintf(line, sizeof(line), "X %+.0f M   Z %+.0f M", probe.x, probe.z);
    text(0.142f, line, 0.00147f);
    const WeatherFieldSample field = game.SampleWeatherFieldCpu({probe.x, probe.z});
    const CloudState cloud = game.ResolveCloudState(field);
    const RainState rain = game.ResolveRainState(field, cloud);
    const FogState fog = game.ResolveFogState(field);
    const char* condition = rain.lightningEligibility > 0.45f ? "THUNDERSTORM POSSIBLE" :
        rain.precipitation > 0.55f ? "HEAVY RAIN" : rain.precipitation > 0.12f ? "RAIN" :
        rain.precipitation > 0.025f ? "LIGHT RAIN" : fog.nearSurfaceDensity > 0.35f ? "FOG" :
        field.coverage > 0.65f ? "OVERCAST" : field.coverage > 0.25f ? "PARTLY CLOUDY" : "FAIR WEATHER";
    text(0.168f, condition, 0.00178f, true);
    const char* labels[]{"CLOUD COVER", "RAIN INTENSITY", "FOG DENSITY", "THUNDER ACTIVITY"};
    const float values[]{field.coverage, rain.precipitation, fog.nearSurfaceDensity, rain.lightningEligibility};
    for (int i = 0; i < 4; ++i)
    {
        const float y = top + 0.207f + static_cast<float>(i) * 0.047f;
        caption(reportLeft,y,reportWidth-.034f,labels[i],.00165f);
        std::snprintf(line,sizeof(line),"%d%%",static_cast<int>(game.Clamp01(values[i])*100.f+.5f));
        caption(reportLeft+reportWidth-.031f,y,.031f,line,.00165f,true);
        draw.DrawHudBar(i == 3 ? draw.Palette(OriginalChartPaletteCpu::Gold) : draw.Palette(OriginalChartPaletteCpu::Crew),
            reportLeft,y+.022f,reportWidth,.005f,values[i]);
    }

    // The cabin chart is taller than the ledger chart and leaves a usable margin to port.
    const float legendLeft=narrow?layout.panelLeft+.014f:reportLeft;
    const float legendWidth=narrow?map.left-legendLeft-.014f:reportWidth;
    const float legendTop=narrow?map.top+.157f:top+.403f;
    const auto legendText=[&](float y,const char* label){
        caption(legendLeft,legendTop+y,legendWidth,label,.00144f);
    };
    legendText(0.f,"RELATIVE INTENSITY  0 - 100%");
    const bool clouds=state.mapWeatherLayer==1;
    draw.DrawHudQuad(clouds?draw.CloudLegend():draw.RainLegend(),legendLeft,legendTop+.027f,legendWidth,.013f);
    const char* low=clouds?"CLEAR":"LIGHT RAIN";
    const char* high=clouds?"OVERCAST":"HEAVY RAIN";
    const float highWidth=ChartNameWidth(draw,high,.00160f,legendWidth*.40f,0);
    caption(legendLeft,legendTop+.047f,legendWidth*.52f,low,.00157f);
    caption(legendLeft+legendWidth-highWidth,legendTop+.047f,highWidth+.002f,high,.00157f);
    if(narrow && state.mapWeatherLayer!=2){
        const auto key=ChartPhrase(game,"WHITE CLOUDS  /  ARROWS: REGIONAL WIND",0);
        const auto split=key.find('/');
        const std::string cloudKey=key.substr(0,split);
        legendText(.095f,cloudKey.c_str());
        legendText(.125f,"ARROWS: REGIONAL WIND");
    }else{
        legendText(.080f,state.mapWeatherLayer==2?"ARROWS: REGIONAL WIND":"WHITE CLOUDS  /  ARROWS: REGIONAL WIND");
    }
    if(!state.inventoryOpen)legendText(.185f,"DRAG MAP  WHEEL ZOOM  R RESET");

}

template<class GameFunctions>
inline std::vector<std::uint8_t> ProduceOriginalWeatherChartRasterCpu(const GameFunctions& game,
    const typename GameFunctions::WorldMapHudLayoutType& layout,int originalLayer)
{
    using namespace DirectX;
    using WorldMapHudViewport=typename GameFunctions::WorldMapHudViewportType;
    using WeatherFieldSample=typename GameFunctions::WeatherFieldSampleType;
    using CloudState=typename GameFunctions::CloudStateType;
    using RainState=typename GameFunctions::RainStateType;
    constexpr int kRasterSize=kOriginalWeatherChartRasterSizeCpu;
    const WorldMapHudViewport map = game.WorldMapViewportForLayout(layout);
    const XMFLOAT3 worldTopLeft = game.WorldMapHudToWorld(layout, {map.left, map.top});
    const XMFLOAT3 worldBottomRight = game.WorldMapHudToWorld(layout, {map.left + map.width, map.top + map.height});
    const float stepX = (worldBottomRight.x - worldTopLeft.x) / kRasterSize;
    const float stepZ = (worldBottomRight.z - worldTopLeft.z) / kRasterSize;
    std::vector<std::uint8_t> pixels(std::size_t(kRasterSize)*kRasterSize*4);
    for (int y = 0; y < kRasterSize; ++y)
    {
        auto* row = pixels.data() + static_cast<size_t>(y) * kRasterSize * 4;
        for (int x = 0; x < kRasterSize; ++x)
        {
            const XMFLOAT3 world{worldTopLeft.x + (static_cast<float>(x) + 0.5f) * stepX,
                0.0f, worldTopLeft.z + (static_cast<float>(y) + 0.5f) * stepZ};
            XMFLOAT3 color{0.025f, 0.055f, 0.085f};
            // The field sampler wraps for the simulation. Do not repeat the
            // playable world when the user pans beyond the chart boundary.
            if (std::abs(world.x) <= GameFunctions::kWorldLimit && std::abs(world.z) <= GameFunctions::kWorldLimit)
            {
                const WeatherFieldSample field = game.SampleWeatherFieldCpu({world.x, world.z});
                const CloudState cloud = game.ResolveCloudState(field);
                const RainState rain = game.ResolveRainState(field, cloud);
                color = {0.035f, 0.16f, 0.23f};
                if (originalLayer != 2)
                {
                    const float cover = game.SmoothStep01(field.coverage);
                    color = OriginalWeatherChartMixCpu(color, {0.82f, 0.88f, 0.91f}, cover * 0.82f);
                }
                if (originalLayer != 1)
                {
                    // Relative precipitation, never invented mm/h or a
                    // future forecast. Use the same resolver as rain VFX.
                    const float rainAlpha = game.SmoothStep01(rain.precipitation / 0.055f);
                    color = OriginalWeatherChartMixCpu(color, OriginalWeatherChartRainColorCpu(rain.precipitation), rainAlpha * 0.94f);
                    // Narrow intensity contours make cell boundaries legible.
                    constexpr float levels[]{0.12f, 0.30f, 0.55f, 0.80f};
                    for (float level : levels)
                    {
                        const float contour = 1.0f - game.SmoothStep01(std::abs(rain.precipitation - level) / 0.009f);
                        color = OriginalWeatherChartMixCpu(color, {0.06f, 0.16f, 0.22f}, contour * 0.24f);
                    }
                }
            }
            row[x * 4 + 0] = static_cast<uint8_t>(game.Clamp01(color.x) * 255.0f + 0.5f);
            row[x * 4 + 1] = static_cast<uint8_t>(game.Clamp01(color.y) * 255.0f + 0.5f);
            row[x * 4 + 2] = static_cast<uint8_t>(game.Clamp01(color.z) * 255.0f + 0.5f);
            row[x * 4 + 3] = 255;
        }
    }

    return pixels;
}

template<class CpuMesh,class AddOriginalQuad>
inline std::array<CpuMesh,2> ProduceOriginalWeatherChartLegendMeshesCpu(AddOriginalQuad add)
{
    using namespace DirectX;
    CpuMesh rainMesh,cloudMesh;
    const auto smooth=[](float value){value=std::clamp(value,0.0f,1.0f);return value*value*(3.0f-2.0f*value);};
        for (int i = 0; i < 64; ++i)
        {
            const float a = static_cast<float>(i) / 64.0f;
            const float b = static_cast<float>(i + 1) / 64.0f;
            add(rainMesh, {a - 0.5f, -0.5f, 0.0f}, {b - 0.5f, -0.5f, 0.0f},
                {b - 0.5f, 0.5f, 0.0f}, {a - 0.5f, 0.5f, 0.0f}, OriginalWeatherChartRainColorCpu((a + b) * 0.5f));
            const XMFLOAT3 color = OriginalWeatherChartMixCpu({0.035f, 0.16f, 0.23f}, {0.82f, 0.88f, 0.91f},
                smooth((a + b) * 0.5f) * 0.82f);
            add(cloudMesh, {a - 0.5f, -0.5f, 0.0f}, {b - 0.5f, -0.5f, 0.0f},
                {b - 0.5f, 0.5f, 0.0f}, {a - 0.5f, 0.5f, 0.0f}, color);
        }

    return {std::move(rainMesh),std::move(cloudMesh)};
}

template<class DrawSink>
inline void ProduceOriginalWeatherChartLineCpu(DrawSink& draw,float x,float y,float dx,float dy,const typename DrawSink::Mesh& mesh)
{
    using namespace DirectX;

    const float length = std::sqrt(dx * dx + dy * dy);
    if (length <= 0.00001f) return;
    DirectX::XMFLOAT4X4 originalWorld;
    XMStoreFloat4x4(&originalWorld,
        XMMatrixScaling(length * 2.0f, 0.0015f * 2.0f, 1.0f) *
        XMMatrixRotationZ(-std::atan2(dy, dx)) *
        XMMatrixScaling(draw.HudXFromY(1.0f), 1.0f, 1.0f) *
        XMMatrixTranslation(-1.0f + (x + draw.HudXFromY(dx * 0.5f)) * 2.0f,
            1.0f - (y + dy * 0.5f) * 2.0f, 0.0f));
    draw.DrawOriginalWorldOverride(mesh,originalWorld);

}
}
