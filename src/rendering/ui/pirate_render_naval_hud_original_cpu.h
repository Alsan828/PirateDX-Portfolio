#pragma once

#include "pirate_render_passive_hud_original_cpu.h"
#include "pirate_render_naval_choice_original_cpu.h"

namespace PirateRender
{
enum class OriginalNavalHudPaletteCpu : std::uint8_t
{Dark,BrassDim,Gold,Reload,Enemy,Crew,Hull,Panel,GridDisabled,Fade};

inline DirectX::XMFLOAT4 OriginalNavalHudColorCpu(OriginalNavalHudPaletteCpu palette,bool unicode)
{
    using P=OriginalNavalHudPaletteCpu;
    switch(palette) {
    case P::Dark:return OriginalPassiveHudColorCpu(PassiveHudPaletteCpu::Dark,unicode);
    case P::BrassDim:return OriginalPassiveHudColorCpu(PassiveHudPaletteCpu::BrassDim,unicode);
    case P::Gold:return OriginalPassiveHudColorCpu(PassiveHudPaletteCpu::Gold,unicode);
    case P::Reload:return OriginalPassiveHudColorCpu(PassiveHudPaletteCpu::Reload,unicode);
    case P::Enemy:return OriginalPassiveHudColorCpu(PassiveHudPaletteCpu::Enemy,unicode);
    case P::Crew:return unicode?DirectX::XMFLOAT4{.26f,.76f,.94f,1}:DirectX::XMFLOAT4{.24f,.60f,.78f,1};
    case P::Hull:return unicode?DirectX::XMFLOAT4{.20f,.82f,.48f,1}:DirectX::XMFLOAT4{.12f,.72f,.38f,1};
    case P::Panel:return {.035f,.055f,.064f,1};
    case P::GridDisabled:return {.024f,.033f,.036f,1};
    case P::Fade:return {0,0,0,1};
    }
    throw std::runtime_error("Original naval HUD palette is invalid.");
}
enum class OriginalNavalHudModeCpu : std::uint8_t {None,ShipBattleOverlay,CommandWheel};

// This is the complete graphics recipe of one original call, not a battle or
// command-state mirror. Current visibility stamps distinguish hidden passive
// HUD from an explicitly opened command wheel, which remains usable.
struct OriginalNavalHudFrameCpu
{
    bool visible=false,passiveHidden=false,wheelOpen=false,navalRuntime=false;
    OriginalNavalHudModeCpu mode=OriginalNavalHudModeCpu::None;
    std::uint32_t worldSeed=0,width=0,height=0;
    float simulationTime=0,daylightTime=0,textScale=1;
    int language=0,battlePhase=0,wheelHovered=-1,wheelTarget=-1;
    std::uint64_t commandRevision=0;
    OriginalNavalChoiceSourceCpu choiceSource;
    std::vector<OriginalPassiveHudDrawCpu> draws;
};

inline std::uint64_t OriginalNavalHudSignatureCpu(const OriginalNavalHudFrameCpu& frame)
{
    const auto choiceSignature=OriginalNavalChoiceSignatureCpu(frame.choiceSource);
    if(frame.choiceSource.worldSeed!=frame.worldSeed||frame.choiceSource.simulationTime!=frame.simulationTime||
        frame.choiceSource.daylightTime!=frame.daylightTime||frame.choiceSource.battlePhase!=frame.battlePhase)
        throw std::runtime_error("Original naval choice source is not this exact HUD/encounter frame.");
    if(!frame.worldSeed||!frame.width||!frame.height||!std::isfinite(frame.simulationTime)||
        !std::isfinite(frame.daylightTime)||!std::isfinite(frame.textScale)||frame.textScale<=0||
        frame.language<0||frame.language>2||frame.wheelHovered<-1||frame.wheelHovered>=5||
        frame.wheelTarget<-1||frame.draws.size()>512||
        static_cast<unsigned>(frame.mode)>static_cast<unsigned>(OriginalNavalHudModeCpu::CommandWheel)||
        frame.visible!=(frame.mode!=OriginalNavalHudModeCpu::None)||
        (!frame.visible&&!frame.draws.empty())||
        (frame.mode==OriginalNavalHudModeCpu::CommandWheel&&!frame.wheelOpen)||
        (frame.mode==OriginalNavalHudModeCpu::ShipBattleOverlay&&(frame.wheelOpen||frame.passiveHidden)))
        throw std::runtime_error("Original naval HUD source or hierarchy is invalid.");
    std::uint64_t hash=14695981039346656037ull;
    const auto bytes=[&](const void* data,std::size_t size) {
        const auto* begin=static_cast<const unsigned char*>(data);
        for(std::size_t i=0;i<size;++i){hash^=begin[i];hash*=1099511628211ull;}
    };
    const auto value=[&](const auto& item){bytes(&item,sizeof(item));};
    value(frame.visible);value(frame.passiveHidden);value(frame.wheelOpen);value(frame.navalRuntime);value(frame.mode);
    value(frame.worldSeed);value(frame.width);value(frame.height);value(frame.simulationTime);value(frame.daylightTime);
    value(frame.textScale);value(frame.language);value(frame.battlePhase);value(frame.wheelHovered);
    value(frame.wheelTarget);value(frame.commandRevision);value(choiceSignature);value(frame.draws.size());
    std::size_t texts=0;
    for(const auto& draw:frame.draws) {
        if(!std::isfinite(draw.left)||!std::isfinite(draw.top)||!std::isfinite(draw.width)||draw.width<=0||
            !std::isfinite(draw.height)||draw.height<=0||!std::isfinite(draw.fade)||draw.fade<0||draw.fade>1||
            !std::isfinite(draw.color.x)||!std::isfinite(draw.color.y)||!std::isfinite(draw.color.z)||!std::isfinite(draw.color.w)||
            !draw.english.empty())
            throw std::runtime_error("Original naval HUD draw is invalid or substituted bitmap text.");
        value(draw.kind);value(draw.left);value(draw.top);value(draw.width);value(draw.height);value(draw.fade);value(draw.color);
        value(draw.localized.size());bytes(draw.localized.data(),draw.localized.size()*sizeof(wchar_t));
        if(draw.kind==OriginalPassiveHudDrawCpu::Kind::UnicodeText) {
            if(++texts>128||draw.localized.empty()||!draw.ink||draw.ink->vertices.empty()||draw.ink->indices.empty()||
                !std::isfinite(draw.ink->aspect)||draw.ink->aspect<=0)
                throw std::runtime_error("Original naval HUD lost its bounded actual PirateBody ink.");
            for(const auto index:draw.ink->indices)if(index>=draw.ink->vertices.size())
                throw std::runtime_error("Original naval HUD ink index is invalid.");
            value(draw.ink->aspect);value(draw.ink->vertices.size());value(draw.ink->indices.size());
            bytes(draw.ink->vertices.data(),draw.ink->vertices.size()*sizeof(MeshVertex));
            bytes(draw.ink->indices.data(),draw.ink->indices.size()*sizeof(std::uint16_t));
        } else if(draw.kind!=OriginalPassiveHudDrawCpu::Kind::Quad||draw.ink||!draw.localized.empty())
            throw std::runtime_error("Original naval HUD has an unrelated graphics kind.");
    }
    return hash?hash:1;
}
}
