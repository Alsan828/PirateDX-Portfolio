#pragma once

#include "pirate_render_passive_hud_original_cpu.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace PirateRender
{
enum class OriginalAmmoPaletteCpu : std::uint8_t { PanelRaised, Dark, Gold, Crew, Reload, Enemy, GridDisabled };
enum class OriginalAmmoArtworkCpu : std::uint8_t { Panel, Slot };
inline DirectX::XMFLOAT4 OriginalAmmoColorCpu(OriginalAmmoPaletteCpu palette,bool unicode)
{
    switch(palette)
    {
    case OriginalAmmoPaletteCpu::PanelRaised:return unicode?DirectX::XMFLOAT4{.88f,.86f,.76f,1}:DirectX::XMFLOAT4{.060f,.086f,.096f,1};
    case OriginalAmmoPaletteCpu::Dark:return OriginalPassiveHudColorCpu(PassiveHudPaletteCpu::Dark,unicode);
    case OriginalAmmoPaletteCpu::Gold:return OriginalPassiveHudColorCpu(PassiveHudPaletteCpu::Gold,unicode);
    case OriginalAmmoPaletteCpu::Crew:return unicode?DirectX::XMFLOAT4{.26f,.76f,.94f,1}:DirectX::XMFLOAT4{.24f,.60f,.78f,1};
    case OriginalAmmoPaletteCpu::Reload:return OriginalPassiveHudColorCpu(PassiveHudPaletteCpu::Reload,unicode);
    case OriginalAmmoPaletteCpu::Enemy:return OriginalPassiveHudColorCpu(PassiveHudPaletteCpu::Enemy,unicode);
    case OriginalAmmoPaletteCpu::GridDisabled:return unicode?DirectX::XMFLOAT4{.88f,.86f,.76f,1}:DirectX::XMFLOAT4{.024f,.033f,.036f,1};
    }
    throw std::runtime_error("Original ammo palette is invalid.");
}

// The complete original ranged ammo producer, including its actual frame call.
template<class GameFunctions,class DrawSink>
inline void ProduceOriginalRangedAmmoHudCpu(GameFunctions& game,DrawSink& draw)
{
    using ItemDef=typename GameFunctions::ItemDefinition;
    using RangedWeaponFamily=typename GameFunctions::RangedFamilyType;
    const auto& state=game.CurrentState();
    if ((!game.IsWalkMode()) || (state.inventoryOpen) || (state.pauseMenuOpen) || (state.shopOpen) || (state.saveMenuOpen) || (!game.HasPlayerRanged()))
    {
        return;
    }

    const ItemDef& weapon = game.Item(state.playerEquipment.ranged);
    const bool bow = game.RangedFamily(weapon) == RangedWeaponFamily::Bow;
    const int totalAmmo = bow ? game.PlayerArrowCount() : game.PlayerAmmoCount();
    const bool reloading = state.playerReload > 0.0f;
    const bool loaded = !bow && !reloading && totalAmmo > 0;
    const int reserveAmmo = loaded ? std::max(0, totalAmmo - 1) : totalAmmo;
    const float left = .817f;
    const float top = .680f;
    const float width = .158f;
    const float height = .104f;
    const OriginalAmmoPaletteCpu& statusColor = totalAmmo <= 0
        ? OriginalAmmoPaletteCpu::Enemy
        : (reloading ? OriginalAmmoPaletteCpu::Gold : OriginalAmmoPaletteCpu::Crew);

    draw.DrawHudQuad(OriginalAmmoPaletteCpu::Dark, left, top, width, height, .79f);
    draw.DrawHudQuad(OriginalAmmoPaletteCpu::Gold, left, top, width, .0012f, .62f);
    draw.DrawHudQuad(statusColor, left, top, draw.HudXFromY(.028f), .0030f);

    const float nameSize = draw.FitHudTextPixelSize(weapon.name, width - 0.024f, 0.014f, 0.00130f, 0.00076f);
    draw.DrawHudText(left + 0.012f, top + 0.010f, weapon.name, nameSize, OriginalAmmoPaletteCpu::Gold);

    char line[32]{};
    std::snprintf(line, sizeof(line), bow ? "ARROWS %02d" : "CHAMBER %d", bow ? totalAmmo : (loaded ? 1 : 0));
    draw.DrawHudText(left + 0.012f, top + 0.034f, line, 0.00120f, (bow ? totalAmmo > 0 : loaded) ? OriginalAmmoPaletteCpu::Reload : OriginalAmmoPaletteCpu::Enemy);
    std::snprintf(line, sizeof(line), bow ? "DRAW %03d%%" : "RESERVE %02d", bow ? static_cast<int>(state.playerBowCharge * 100.0f + 0.5f) : reserveAmmo);
    draw.DrawHudText(left + 0.012f, top + 0.054f, line, 0.00120f, totalAmmo > 0 ? OriginalAmmoPaletteCpu::Reload : OriginalAmmoPaletteCpu::Enemy);

    const char* status = totalAmmo <= 0 ? "EMPTY" : (bow ? (state.playerBowCharging ? (state.playerBowExplosiveCharging ? "BLAST" : "DRAW") : "READY") : (reloading ? "RELOAD" : "READY"));
    draw.DrawHudText(left + width * .65f, top + 0.034f, status, 0.00105f, statusColor);
    draw.DrawHudProgressBar(
        OriginalAmmoPaletteCpu::GridDisabled,
        statusColor,
        left + 0.012f,
        top + 0.078f,
        width - 0.024f,
        0.0045f,
        bow ? state.playerBowCharge : (reloading ? game.PlayerRangedReloadProgress() : (totalAmmo > 0 ? 1.0f : 0.0f)));
}

// Exact original panel/slot DrawUiTextureFrame branches. This caller can select
// only the actual uiPanelFrame/uiSlotFrame identities, never menu/arena/unknown.
// Retain all eight rail cells, panel's four ornaments, and the slot's own UVs.
template<class DrawSink>
inline void ProduceOriginalAmmoTextureFrameCpu(DrawSink& draw,OriginalAmmoArtworkCpu family,
    float left,float top,float width,float height)
{
    if(!draw.HasArtwork(family)||width<=0.0f||height<=0.0f)return;
    const bool isSlotFrame=family==OriginalAmmoArtworkCpu::Slot;
    float cutU0=0.115f,cutU1=0.885f,cutV0=0.105f,cutV1=0.895f,nominalBorderY=0.052f;
    if(isSlotFrame)
    {
        cutU0=0.150f;cutU1=0.850f;cutV0=0.150f;cutV1=0.850f;nominalBorderY=0.022f;
    }
    const float topHeight=std::min(nominalBorderY,height*0.46f);
    const float bottomHeight=std::min(nominalBorderY,height*0.46f);
    float leftWidth=draw.HudXFromY(topHeight*cutU0/std::max(cutV0,0.001f));
    float rightWidth=draw.HudXFromY(topHeight*(1.0f-cutU1)/std::max(cutV0,0.001f));
    const float horizontalScale=std::min(1.0f,width*0.92f/std::max(leftWidth+rightWidth,0.0001f));
    leftWidth*=horizontalScale;rightWidth*=horizontalScale;
    const std::array<float,4> xs{left,left+leftWidth,left+width-rightWidth,left+width};
    const std::array<float,4> ys{top,top+topHeight,top+height-bottomHeight,top+height};
    const std::array<float,4> us{0.0f,cutU0,cutU1,1.0f},vs{0.0f,cutV0,cutV1,1.0f};
    for(int row=0;row<3;++row)
    {
        for(int column=0;column<3;++column)
        {
            if(row==1&&column==1)continue;
            const float cellWidth=xs[static_cast<size_t>(column+1)]-xs[static_cast<size_t>(column)];
            const float cellHeight=ys[static_cast<size_t>(row+1)]-ys[static_cast<size_t>(row)];
            if(cellWidth<=0.0f||cellHeight<=0.0f)continue;
            float sourceU0=us[static_cast<size_t>(column)],sourceV0=vs[static_cast<size_t>(row)];
            float sourceU1=us[static_cast<size_t>(column+1)],sourceV1=vs[static_cast<size_t>(row+1)];
            if(!isSlotFrame&&column==1){sourceU0=0.260f;sourceU1=0.360f;}
            if(!isSlotFrame&&row==1){sourceV0=0.260f;sourceV1=0.360f;}
            draw.Artwork(family,xs[static_cast<size_t>(column)]+cellWidth*0.5f,
                ys[static_cast<size_t>(row)]+cellHeight*0.5f,cellWidth,cellHeight,
                sourceU0,sourceV0,sourceU1,sourceV1);
        }
    }
    if(!isSlotFrame)
    {
        const float ornamentU0=0.455f,ornamentU1=0.545f;
        const float ornamentV0=ornamentU0,ornamentV1=ornamentU1;
        const float ornamentWidth=std::min(width*0.28f,
            draw.HudXFromY(topHeight*(ornamentU1-ornamentU0)/std::max(cutV0,0.001f)));
        const float ornamentHeight=std::min(height*0.28f,
            topHeight*(ornamentV1-ornamentV0)/std::max(cutU0,0.001f));
        draw.Artwork(family,left+width*0.5f,top+topHeight*0.5f,
            ornamentWidth,topHeight,ornamentU0,0.0f,ornamentU1,cutV0);
        draw.Artwork(family,left+width*0.5f,top+height-bottomHeight*0.5f,
            ornamentWidth,bottomHeight,ornamentU0,cutV1,ornamentU1,1.0f);
        draw.Artwork(family,left+leftWidth*0.5f,top+height*0.5f,
            leftWidth,ornamentHeight,0.0f,ornamentV0,cutU0,ornamentV1);
        draw.Artwork(family,left+width-rightWidth*0.5f,top+height*0.5f,
            rightWidth,ornamentHeight,cutU1,ornamentV0,1.0f,ornamentV1);
    }
}

// Original DrawHudFrame layout and original art admission at the actual aspect.
// This function is shared by both ammo sinks; other DX11 frame callers stay on
// their original unchanged function and native full menus remain incomplete.
template<class DrawSink>
inline void ProduceOriginalAmmoHudFrameCpu(DrawSink& draw,OriginalAmmoPaletteCpu fill,OriginalAmmoPaletteCpu edge,
    float left,float top,float width,float height,float borderY)
{
    const float borderX=draw.HudXFromY(borderY);
    draw.DrawHudQuad(edge,left,top,width,height);
    draw.DrawHudQuad(fill,left+borderX,top+borderY,
        std::max(0.0f,width-borderX*2.0f),std::max(0.0f,height-borderY*2.0f));
    const bool artFrameSized=height>=0.052f&&width>=draw.HudXFromY(0.090f);
    const bool panelSized=height>=0.105f&&width>=draw.HudXFromY(0.120f);
    const auto family=panelSized?OriginalAmmoArtworkCpu::Panel:OriginalAmmoArtworkCpu::Slot;
    if(artFrameSized&&draw.HasArtwork(family))
    {
        ProduceOriginalAmmoTextureFrameCpu(draw,family,left,top,width,height);
        const float accentInsetY=std::min(0.007f,height*0.14f);
        const float accentInsetX=draw.HudXFromY(accentInsetY);
        draw.DrawHudQuad(edge,left+accentInsetX,top+height-accentInsetY,
            std::max(0.0f,width-accentInsetX*2.0f),std::min(0.0022f,height*0.045f),0.72f);
    }
}
struct OriginalAmmoHudDrawCpu : OriginalPassiveHudDrawCpu
{
    bool artwork=false;
    OriginalAmmoArtworkCpu family=OriginalAmmoArtworkCpu::Panel;
    float centerX=0,centerY=0,u0=0,v0=0,u1=1,v1=1;
};
struct OriginalAmmoHudFrameCpu
{
    bool visible=false;
    std::uint32_t worldSeed=0,width=0,height=0;
    float simulationTime=0,daylightTime=0,textScale=1,typographyScale=1;
    int language=0,typography=0;
    unsigned artworkMask=0;
    std::vector<OriginalAmmoHudDrawCpu> draws;
};
inline std::uint64_t OriginalAmmoHudSignatureCpu(const OriginalAmmoHudFrameCpu& frame)
{
    // Full original ammo graphics: fill/edge, panel-or-slot art, accent, ink and bar.
    if(!frame.worldSeed||!frame.width||!frame.height||!std::isfinite(frame.simulationTime)||
        !std::isfinite(frame.daylightTime)||!std::isfinite(frame.textScale)||frame.textScale<=0||
        !std::isfinite(frame.typographyScale)||frame.typographyScale<=0||frame.language<0||frame.language>2||
        frame.typography<0||frame.typography>3||frame.artworkMask>3||frame.draws.size()>32||(!frame.visible&&!frame.draws.empty()))
        throw std::runtime_error("Original ranged ammo HUD source is invalid.");
    std::uint64_t hash=14695981039346656037ull;
    const auto bytes=[&](const void* data,std::size_t size){
        const auto* first=static_cast<const unsigned char*>(data);
        for(std::size_t i=0;i<size;++i){hash^=first[i];hash*=1099511628211ull;}
    };
    const auto value=[&](const auto& item){bytes(&item,sizeof(item));};
    value(frame.visible);value(frame.worldSeed);value(frame.width);value(frame.height);
    value(frame.simulationTime);value(frame.daylightTime);value(frame.textScale);value(frame.typographyScale);
    value(frame.language);value(frame.typography);value(frame.artworkMask);value(frame.draws.size());
    for(const auto& draw:frame.draws)
    {
        const bool quad=draw.kind==OriginalPassiveHudDrawCpu::Kind::Quad;
        if(!std::isfinite(draw.left)||!std::isfinite(draw.top)||!std::isfinite(draw.width)||draw.width<0||
            !std::isfinite(draw.height)||draw.height<0||(!quad&&(draw.width<=0||draw.height<=0))||
            !std::isfinite(draw.fade)||draw.fade<0||draw.fade>1||!std::isfinite(draw.color.x)||
            !std::isfinite(draw.color.y)||!std::isfinite(draw.color.z)||!std::isfinite(draw.color.w))
            throw std::runtime_error("Original ranged ammo HUD draw is invalid.");
        if(draw.artwork&&(!quad||static_cast<unsigned>(draw.family)>1||draw.width<=0||draw.height<=0||
            !std::isfinite(draw.centerX)||!std::isfinite(draw.centerY)||
            !std::isfinite(draw.u0)||!std::isfinite(draw.v0)||!std::isfinite(draw.u1)||!std::isfinite(draw.v1)||
            draw.u0<0||draw.v0<0||draw.u1>1||draw.v1>1||draw.u0>=draw.u1||draw.v0>=draw.v1||
            !(frame.artworkMask&(draw.family==OriginalAmmoArtworkCpu::Panel?1u:2u))))
            throw std::runtime_error("Original ammo frame artwork has no actual admitted family.");
        value(draw.artwork);value(draw.family);value(draw.centerX);value(draw.centerY);
        value(draw.u0);value(draw.v0);value(draw.u1);value(draw.v1);
        value(draw.kind);value(draw.left);value(draw.top);value(draw.width);value(draw.height);value(draw.fade);value(draw.color);
        value(draw.english.size());bytes(draw.english.data(),draw.english.size());
        value(draw.localized.size());bytes(draw.localized.data(),draw.localized.size()*sizeof(wchar_t));
        if(draw.kind==OriginalPassiveHudDrawCpu::Kind::UnicodeText)
        {
            if(!draw.ink||draw.ink->vertices.empty()||draw.ink->indices.empty()||
                !std::isfinite(draw.ink->aspect)||draw.ink->aspect<=0)
                throw std::runtime_error("Original ranged ammo HUD lost its actual GDI ink.");
            for(const auto index:draw.ink->indices)if(index>=draw.ink->vertices.size())
                throw std::runtime_error("Original ranged ammo HUD ink index is invalid.");
            value(draw.ink->aspect);value(draw.ink->vertices.size());value(draw.ink->indices.size());
            bytes(draw.ink->vertices.data(),draw.ink->vertices.size()*sizeof(MeshVertex));
            bytes(draw.ink->indices.data(),draw.ink->indices.size()*sizeof(std::uint16_t));
        }
        else if(draw.ink||!draw.localized.empty()||(!quad&&draw.kind!=OriginalPassiveHudDrawCpu::Kind::BitmapText))
            throw std::runtime_error("Original ranged ammo HUD graphics kind is invalid.");
    }
    return hash;
}
}
