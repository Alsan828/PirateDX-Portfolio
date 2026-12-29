#pragma once
#include "pirate_render_menu_hud_original_cpu.h"
#include <string>
#include <array>
#include <cmath>
#include <cstdio>

// The actual Game-TU owns these read-only state observations (85dv input batch).
bool NativeOriginalNavalSetupActive85dvCpu();
std::uint64_t NativeOriginalNavalSetupInputSignature85dvCpu();

namespace PirateRender
{
// Storage reuse only: not an OriginalMenuKind::Pause or WorldMap HUD admission.
struct OriginalNavalSetupFrame85duCpu : OriginalMenuHudFrameCpu
{
    std::uintptr_t windowOwner=0;
    int page=0,selection=0,initialBreaches=0;
    bool boardingGuide=false;
    std::array<int,31> configValues{};
    std::array<std::string,31> fieldLabels{},fieldValues{};
    std::array<std::string,5> presetLabels{};
};

// Outfitters' register. The page, rows and actions use the native setup layout.
template<class Game,class Draw>
inline void ProduceOriginalNavalSetup85duCpu(const Game& game,Draw& draw)
{
    using P=OriginalShopPaletteCpu;
    draw.DrawHudQuad(P::Fade, 0.0f, 0.0f, 1.0f, 1.0f);
    draw.DrawAdventureFrame(0.14f, 0.05f, 0.72f, 0.90f, P::Panel, P::BrassDim, true);
    draw.DrawHudText(.180f,.075f,"NAVAL TEST",.00385f,P::Reload);
    const auto count = [&](float left, float valueLeft, const char* label, int value) {
        char number[16]{};
        std::snprintf(number,sizeof(number),"%d",value);
        draw.DrawHudText(left,.135f,label,.00165f,P::BrassDim);
        draw.DrawHudText(valueLeft,.135f,number,.00175f,P::Reload);
    };
    if (game.BoardingGuide()) {
        count(.181f,.222f,"CREW",game.CrewCount());
        count(.275f,.350f,"ENEMY SHIPS",game.EnemyCount());
        count(.414f,.469f,"GUARDS",game.EnemyGuards());
    } else {
        count(.181f,.290f,"INITIAL BREACHES",game.InitialBreaches());
    }
    for (int i = 0; i < game.PresetCount(); ++i)
        draw.DrawMenuButton(game.PresetX(i), 0.180f, game.PresetWidth(), 0.044f, game.PresetLabel(i), false);
    constexpr const char* pages[]{"CAPTAIN AND CREW", "SHIPS AND GUNS", "SEA AND DEBUG", "BOARDING / SHIPS"};
    for (int i = 0; i < game.PageCount(); ++i)
    {
        const float x = 0.18f + static_cast<float>(i) * 0.165f;
        draw.DrawMenuButton(x, 0.245f, 0.155f, 0.044f, pages[i], i == game.Page());
    }
    for (int row = 0; row < game.PageRows(); ++row)
    {
        const int index = game.Page() * 8 + row;
        const char* label = game.FieldLabel(index);
        const float y = 0.315f + static_cast<float>(row) * 0.062f;
        const bool selected=row==game.Selection();
        if(selected)
        {
            draw.DrawHudQuad(P::Raised,.175f,y-.007f,.650f,.052f);
            draw.DrawHudQuad(P::Gold,.175f,y-.007f,draw.HudXFromY(.004f),.052f);
        }
        draw.DrawHudQuad(P::BrassDim,.175f,y+.045f,.650f,.001f,.25f);
        draw.DrawHudText(0.19f, y + 0.005f, label,
            draw.FitHudTextPixelSize(label, 0.285f, 0.026f, 0.00260f, 0.00155f), P::Reload);
        const char* value = game.FieldValue(index);
        draw.DrawHudText(0.49f, y + 0.005f, value,
            draw.FitHudTextPixelSize(value, 0.215f, 0.026f, 0.00230f, 0.00125f), selected?P::Gold:P::Crew);
        draw.DrawMenuButton(0.73f, y - 0.003f, 0.036f, 0.038f, "-", false);
        draw.DrawMenuButton(0.78f, y - 0.003f, 0.036f, 0.038f, "+", false);
    }
    draw.ControlHints(.18f,.824f,.64f,.026f,
        {{"W","WARSHIPS"},{"B","BOARDING"},{"ARROWS","ADJUST"},{"TAB","SWITCH PAGE"},{"ENTER","START TEST"}});
    draw.DrawMenuButton(0.18f, 0.86f, 0.25f, 0.052f, "MAIN MENU", false);
    draw.DrawMenuButton(0.55f, 0.86f, 0.27f, 0.052f, "START NAVAL TEST", true);
}

inline std::uint64_t OriginalNavalSetupSignature85duCpu(const OriginalNavalSetupFrame85duCpu& frame)
{
    if(!frame.visible||!frame.windowOwner||!frame.width||!frame.height||!frame.inputStateSignature||
        frame.page<0||frame.page>=4||frame.selection<0||frame.selection>=std::min(8,31-frame.page*8)||
        !frame.resources||!frame.inventoryResources||!frame.atlas||
        !frame.resources->contentSignature||!frame.inventoryResources->contentSignature||
        OriginalMenuAtlasSignatureCpu(*frame.atlas)!=frame.atlas->contentSignature||
        frame.language<0||frame.language>2||frame.typography<0||frame.typography>3||frame.artworkMask>7||
        !std::isfinite(frame.textScale)||frame.textScale<=0||!std::isfinite(frame.typographyScale)||frame.typographyScale<=0||
        !std::isfinite(frame.pointerX)||!std::isfinite(frame.pointerY)||frame.draws.empty()||
        frame.draws.size()>kOriginalShopMaximumDrawsCpu||frame.saveRowsCaptured||frame.departureExists||
        !frame.atlasDrawOrdinals.empty())
        throw std::runtime_error("NavalSetup needs its own complete original source, not a world/menu alias.");
    std::uint64_t hash=14695981039346656037ull;
    const auto bytes=[&](const void* data,std::size_t size){
        for(std::size_t i=0;i<size;++i){hash^=static_cast<const unsigned char*>(data)[i];hash*=1099511628211ull;}
    };
    const auto value=[&](const auto& item){bytes(&item,sizeof(item));};
    const auto text=[&](const std::string& item){value(item.size());bytes(item.data(),item.size());};
    value(frame.windowOwner);value(frame.width);value(frame.height);value(frame.worldSeed);value(frame.inputStateSignature);
    value(frame.page);value(frame.selection);value(frame.initialBreaches);value(frame.boardingGuide);
    value(frame.pointerAvailable);value(frame.pointerDown);value(frame.pointerX);value(frame.pointerY);
    value(frame.textScale);value(frame.typographyScale);value(frame.language);value(frame.typography);value(frame.artworkMask);
    value(frame.hierarchy.debugHudLargeUi);
    value(frame.resources->contentSignature);value(frame.inventoryResources->contentSignature);value(frame.atlas->contentSignature);
    for(std::size_t i=0;i<frame.configValues.size();++i) {
        if(frame.fieldLabels[i].empty()||frame.fieldValues[i].empty()||
            frame.fieldLabels[i].size()>256||frame.fieldValues[i].size()>256)
            throw std::runtime_error("NavalSetup lost its copied original field text.");
        value(frame.configValues[i]);text(frame.fieldLabels[i]);text(frame.fieldValues[i]);
    }
    for(const auto& preset:frame.presetLabels){
        if(preset.empty()||preset.size()>256)throw std::runtime_error("NavalSetup lost its original preset name.");
        text(preset);
    }
    value(frame.draws.size());
    for(const auto& draw:frame.draws) {
        if(!std::isfinite(draw.left)||!std::isfinite(draw.top)||!std::isfinite(draw.width)||draw.width<0||
            !std::isfinite(draw.height)||draw.height<0||!std::isfinite(draw.fade)||draw.fade<0||draw.fade>1||
            !std::isfinite(draw.color.x)||!std::isfinite(draw.color.y)||!std::isfinite(draw.color.z)||!std::isfinite(draw.color.w)||
            !std::isfinite(draw.centerX)||!std::isfinite(draw.centerY)||!std::isfinite(draw.imageAngle)||
            !std::isfinite(draw.u0)||!std::isfinite(draw.v0)||!std::isfinite(draw.u1)||!std::isfinite(draw.v1)||
            draw.itemMesh!=UINT32_MAX||draw.inventoryMesh||draw.quarterTurn||draw.originalQuadWorld||
            static_cast<unsigned>(draw.kind)>static_cast<unsigned>(OriginalPassiveHudDrawCpu::Kind::UnicodeText))
            throw std::runtime_error("NavalSetup borrowed unrelated world/item geometry.");
        value(draw.kind);value(draw.left);value(draw.top);value(draw.width);value(draw.height);value(draw.fade);value(draw.color);
        value(draw.artwork);value(draw.family);value(draw.centerX);value(draw.centerY);
        value(draw.u0);value(draw.v0);value(draw.u1);value(draw.v1);value(draw.physicalImage);value(draw.imageAngle);
        text(draw.english);value(draw.localized.size());bytes(draw.localized.data(),draw.localized.size()*sizeof(wchar_t));
        if(draw.kind==OriginalPassiveHudDrawCpu::Kind::UnicodeText) {
            if(!draw.ink||!std::isfinite(draw.ink->aspect)||draw.ink->aspect<=0||draw.ink->vertices.empty()||draw.ink->indices.empty())
                throw std::runtime_error("NavalSetup has no retained actual original font ink.");
            value(draw.ink->aspect);value(draw.ink->vertices.size());value(draw.ink->indices.size());
            bytes(draw.ink->vertices.data(),draw.ink->vertices.size()*sizeof(MeshVertex));
            bytes(draw.ink->indices.data(),draw.ink->indices.size()*sizeof(std::uint16_t));
        } else if(draw.ink||!draw.localized.empty())throw std::runtime_error("NavalSetup borrowed unrelated font ink.");
    }
    return hash?hash:1;
}
}
