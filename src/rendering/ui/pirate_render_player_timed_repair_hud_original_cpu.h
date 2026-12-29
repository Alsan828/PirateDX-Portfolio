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
enum class OriginalTimedRepairPaletteCpu : std::uint8_t
{
    Dark, GridDisabled, Enemy, Hull, Crew, Gold, Morale, RarityUncommon
};

// Exact original MakeHudQuadMesh colors and LocalizedHudColor distinctions.
// RarityUncommon deliberately uses the original default Unicode tint.
inline DirectX::XMFLOAT4 OriginalTimedRepairColorCpu(OriginalTimedRepairPaletteCpu palette,bool unicode)
{
    switch(palette)
    {
    case OriginalTimedRepairPaletteCpu::Dark:return unicode?DirectX::XMFLOAT4{.17f,.095f,.035f,1}:DirectX::XMFLOAT4{.012f,.020f,.026f,1};
    case OriginalTimedRepairPaletteCpu::GridDisabled:return unicode?DirectX::XMFLOAT4{.88f,.86f,.76f,1}:DirectX::XMFLOAT4{.024f,.033f,.036f,1};
    case OriginalTimedRepairPaletteCpu::Enemy:return unicode?DirectX::XMFLOAT4{.94f,.24f,.18f,1}:DirectX::XMFLOAT4{.90f,.20f,.12f,1};
    case OriginalTimedRepairPaletteCpu::Hull:return unicode?DirectX::XMFLOAT4{.20f,.82f,.48f,1}:DirectX::XMFLOAT4{.12f,.72f,.38f,1};
    case OriginalTimedRepairPaletteCpu::Crew:return unicode?DirectX::XMFLOAT4{.26f,.76f,.94f,1}:DirectX::XMFLOAT4{.24f,.60f,.78f,1};
    case OriginalTimedRepairPaletteCpu::Gold:return {.96f,.68f,.20f,1};
    case OriginalTimedRepairPaletteCpu::Morale:return unicode?DirectX::XMFLOAT4{.72f,.48f,.94f,1}:DirectX::XMFLOAT4{.68f,.52f,.92f,1};
    case OriginalTimedRepairPaletteCpu::RarityUncommon:return unicode?DirectX::XMFLOAT4{.88f,.86f,.76f,1}:DirectX::XMFLOAT4{.22f,.72f,.38f,1};
    }
    throw std::runtime_error("Original timed/repair HUD palette is invalid.");
}

// The language index follows the player's English, Chinese or Japanese UI setting.
// Existing exact translation keys are passed separately from their numeric values.
template<class GameFunctions,class DrawSink>
inline void ProduceOriginalPlayerTimedItemEffectsCpu(GameFunctions& game,DrawSink& draw,int language=0)
{
    const auto& state=game.CurrentState();
    using P=OriginalTimedRepairPaletteCpu;
    const int lang=std::clamp(language,0,2);
    struct Effect
    {
        std::array<const char*,3> name;
        float remaining;
        float duration;
    };
    const std::array<Effect,5> effects{{
        {{{"RAGE","RAGE","RAGE"}},state.playerRagePotionTimer,18.f},
        {{{"Toughness","坚韧","堅牢"}},state.playerToughnessPotionTimer,18.f},
        {{{"Endurance","耐力强化","持久力強化"}},state.playerStaminaPotionTimer,20.f},
        {{{"Fire enchant","火焰附魔","炎の付与"}},state.playerFireEnchantTimer,25.f},
        {{{"Lightning enchant","雷电附魔","雷の付与"}},state.playerLightningEnchantTimer,25.f}
    }};
    const int active=static_cast<int>(std::count_if(effects.begin(),effects.end(),
        [](const Effect& effect){return effect.remaining>0.f;}));
    const float morale=game.PlayerMoraleIntensity();
    const bool showMorale=std::abs(morale)>=.05f;
    if(!showMorale && !active)return;

    constexpr float x=.744f,top=.532f,w=.230f,pad=.009f,rowHeight=.043f,moraleHeight=.065f;
    const float h=2.f*pad+float(active)*rowHeight+(showMorale?moraleHeight:0.f);
    draw.DrawHudFrame(P::Dark,P::GridDisabled,x,top,w,h,.0009f);
    float y=top+pad;
    if(showMorale)
    {
        constexpr const char* modifiers[]{"Move %+d%%   Stamina recovery %+d%%",
            "移动速度 %+d%%　耐力恢复 %+d%%","移動速度 %+d%%　スタミナ回復 %+d%%"};
        char value[120]{};
        std::snprintf(value,sizeof(value),modifiers[lang],int(std::round(morale*12.f)),int(std::round(morale*30.f)));
        const auto color=morale<0.f?P::Enemy:P::Crew;
        draw.DrawHudText(x+pad,y,"MORALE",.00185f,P::GridDisabled);
        draw.DrawHudText(x+pad,y+.022f,value,.00164f,P::GridDisabled);
        draw.DrawHudProgressBar(P::GridDisabled,color,x+pad,y+.047f,w-2.f*pad,.003f,std::abs(morale));
        y+=moraleHeight;
    }
    constexpr const char* countdown[]{"%d s left","剩余 %d 秒","残り %d 秒"};
    for(const Effect& effect:effects)
    {
        if(effect.remaining<=0.f)continue;
        char value[48]{};
        std::snprintf(value,sizeof(value),countdown[lang],int(std::ceil(effect.remaining)));
        draw.DrawHudText(x+pad,y,effect.name[lang],.00190f,P::GridDisabled);
        draw.DrawHudText(x+w-.061f,y+.0008f,value,.00174f,P::GridDisabled);
        draw.DrawHudProgressBar(P::GridDisabled,P::Crew,x+pad,y+.026f,w-2.f*pad,.003f,
            std::clamp(effect.remaining/effect.duration,0.f,1.f));
        y+=rowHeight;
    }
}

// Called immediately after timed effects in the original walk HUD branch.
template<class GameFunctions,class DrawSink>
inline void ProduceOriginalPlayerRepairHudCpu(GameFunctions& game,DrawSink& draw,float top=0.920f)
{
    const auto& state=game.CurrentState();
    if (state.playerRepairing)
    {
        draw.DrawHudFrame(OriginalTimedRepairPaletteCpu::Dark, OriginalTimedRepairPaletteCpu::Hull, 0.018f, top-.007f, .127f, .040f, .0012f);
        draw.DrawHudText(0.024f, top, "REPAIRING", 0.00134f, OriginalTimedRepairPaletteCpu::Hull);
        draw.DrawHudProgressBar(OriginalTimedRepairPaletteCpu::GridDisabled, OriginalTimedRepairPaletteCpu::Hull, 0.024f, top+0.020f, 0.112f, 0.004f, state.playerRepairTimer / std::max(state.playerRepairDuration, 0.001f));
    }
}

// All graphics are original palette quads or actual shared CPU GDI/bitmap ink.
// No authored icon, alternate token, texture or replicated item state is needed.
struct OriginalPlayerTimedRepairHudFrameCpu
{
    bool visible=false;
    std::uint32_t worldSeed=0,width=0,height=0;
    float simulationTime=0,daylightTime=0,textScale=1,typographyScale=1;
    int language=0,typography=0;
    std::vector<OriginalPassiveHudDrawCpu> draws;
};
inline std::uint64_t OriginalPlayerTimedRepairHudSignatureCpu(const OriginalPlayerTimedRepairHudFrameCpu& frame)
{
    // One status panel with up to six timed/morale rows and the independent repair indicator.
    if(!frame.worldSeed||!frame.width||!frame.height||!std::isfinite(frame.simulationTime)||
        !std::isfinite(frame.daylightTime)||!std::isfinite(frame.textScale)||frame.textScale<=0||
        !std::isfinite(frame.typographyScale)||frame.typographyScale<=0||frame.language<0||frame.language>2||
        frame.typography<0||frame.typography>3||frame.draws.size()>35||(!frame.visible&&!frame.draws.empty()))
        throw std::runtime_error("Original timed/repair HUD source is invalid.");
    std::uint64_t hash=14695981039346656037ull;
    const auto bytes=[&](const void* data,std::size_t size) {
        const auto* first=static_cast<const unsigned char*>(data);
        for(std::size_t i=0;i<size;++i){hash^=first[i];hash*=1099511628211ull;}
    };
    const auto value=[&](const auto& item){bytes(&item,sizeof(item));};
    value(frame.visible);value(frame.worldSeed);value(frame.width);value(frame.height);
    value(frame.simulationTime);value(frame.daylightTime);value(frame.textScale);value(frame.typographyScale);
    value(frame.language);value(frame.typography);value(frame.draws.size());
    for(const auto& draw:frame.draws)
    {
        if(!std::isfinite(draw.left)||!std::isfinite(draw.top)||!std::isfinite(draw.width)||draw.width<=0||
            !std::isfinite(draw.height)||draw.height<=0||!std::isfinite(draw.fade)||draw.fade!=1||
            !std::isfinite(draw.color.x)||!std::isfinite(draw.color.y)||!std::isfinite(draw.color.z)||
            !std::isfinite(draw.color.w))
            throw std::runtime_error("Original timed/repair HUD draw is invalid.");
        value(draw.kind);value(draw.left);value(draw.top);value(draw.width);value(draw.height);value(draw.fade);value(draw.color);
        value(draw.english.size());bytes(draw.english.data(),draw.english.size());
        value(draw.localized.size());bytes(draw.localized.data(),draw.localized.size()*sizeof(wchar_t));
        if(draw.kind==OriginalPassiveHudDrawCpu::Kind::UnicodeText)
        {
            if(!draw.ink||draw.ink->vertices.empty()||draw.ink->indices.empty()||
                !std::isfinite(draw.ink->aspect)||draw.ink->aspect<=0)
                throw std::runtime_error("Original timed/repair HUD lost its actual GDI ink.");
            for(const auto index:draw.ink->indices)if(index>=draw.ink->vertices.size())
                throw std::runtime_error("Original timed/repair HUD ink index is invalid.");
            value(draw.ink->aspect);value(draw.ink->vertices.size());value(draw.ink->indices.size());
            bytes(draw.ink->vertices.data(),draw.ink->vertices.size()*sizeof(MeshVertex));
            bytes(draw.ink->indices.data(),draw.ink->indices.size()*sizeof(std::uint16_t));
        }
        else if(draw.ink||!draw.localized.empty()||
            (draw.kind!=OriginalPassiveHudDrawCpu::Kind::Quad&&draw.kind!=OriginalPassiveHudDrawCpu::Kind::BitmapText))
            throw std::runtime_error("Original timed/repair HUD graphics kind is invalid.");
    }
    return hash;
}
}
