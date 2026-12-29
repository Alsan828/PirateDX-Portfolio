#pragma once
#include "pirate_render_shop_hud_original_cpu.h"
#include "pirate_render_quest_board_hud_original_cpu.h"
#include <array>
#include <algorithm>
namespace PirateRender
{

struct OriginalMenuAtlasImageCpu {
    std::uint32_t width=0,height=0;std::vector<unsigned char> bgra;
    std::uint64_t contentSignature=0;
};
inline std::uint64_t OriginalMenuAtlasSignatureCpu(const OriginalMenuAtlasImageCpu& image) {
    if(!image.width||!image.height||image.width>4096||image.height>4096||
        image.bgra.size()!=std::size_t(image.width)*image.height*4)
        throw std::runtime_error("Original menu atlas reader is missing.");
    std::uint64_t hash=14695981039346656037ull;
    const auto bytes=[&](const void* data,std::size_t size){for(std::size_t i=0;i<size;++i){hash^=static_cast<const unsigned char*>(data)[i];hash*=1099511628211ull;}};
    bytes(&image.width,sizeof(image.width));bytes(&image.height,sizeof(image.height));bytes(image.bgra.data(),image.bgra.size());
    return hash?hash:1;
}
enum class OriginalMenuKindCpu : std::uint8_t { Pause,Save,QuestBoard };
inline OriginalHudEarlyOwnerCpu OriginalMenuEarlyOwnerCpu(OriginalMenuKindCpu menu)
{
    switch(menu) {
    case OriginalMenuKindCpu::Pause:return OriginalHudEarlyOwnerCpu::Pause;
    case OriginalMenuKindCpu::Save:return OriginalHudEarlyOwnerCpu::Save;
    case OriginalMenuKindCpu::QuestBoard:return OriginalHudEarlyOwnerCpu::QuestBoard;
    }
    throw std::runtime_error("Unsupported original menu hierarchy owner.");
}
struct OriginalMenuSaveRowCpu {
    bool exists=false,readable=false;
    std::array<char,96> captain{};std::array<char,128> detail{};
};
struct OriginalMenuHudFrameCpu : OriginalShopHudFrameCpu {
    OriginalMenuKindCpu menu=OriginalMenuKindCpu::Pause;
    std::uint64_t observedStateSignature=0;
    std::shared_ptr<const OriginalMenuAtlasImageCpu> atlas;
    std::vector<std::size_t> atlasDrawOrdinals; // Actual atlas source identity, not a fabricated frame texture family.
    bool saveRowsCaptured=false,departureExists=false;
    std::array<OriginalMenuSaveRowCpu,3> saveRows{};
    bool pointerAvailable=false,pointerDown=false;
    float pointerX=0,pointerY=0;
};
inline bool OriginalMenuAtlasDrawCpu(const OriginalMenuHudFrameCpu& frame,std::size_t ordinal) {
    return std::binary_search(frame.atlasDrawOrdinals.begin(),frame.atlasDrawOrdinals.end(),ordinal);
}

template<class DrawSink>
inline void ProduceOriginalMenuButtonCpu(DrawSink& draw,float left,float top,float width,float height,const char* label,bool active=false,int iconIndex=-1)
{
    const bool hovered = draw.HudPointerOver(left, top, width, height);
    const bool pressed = hovered && draw.LeftButtonDown();
    PirateUi::FolioButtonFace(draw,left,top,width,height,active,hovered,pressed,OriginalShopPaletteCpu::Panel);
    const bool hasIcon = iconIndex >= 0 && draw.HasMenuAtlas();
    const float iconSize = hasIcon ? std::min(height * 0.48f, 0.032f) : 0.0f;
    const float iconSpace = hasIcon ? draw.HudXFromY(iconSize + 0.014f) : 0.0f;
    const float textSize = draw.FitHudTextPixelSize(label, width - draw.HudXFromY(0.030f) - iconSpace, height - 0.018f, 0.00292f, 0.00135f);
    const float textWidth = draw.HudTextWidth(label, textSize);
    const float groupWidth = iconSpace + textWidth;
    const float groupLeft = left + (width>.12f?draw.HudXFromY(.020f):std::max(draw.HudXFromY(.012f),(width-groupWidth)*.5f));
    if (hasIcon)
    {
        draw.DrawMenuAtlasIcon(iconIndex, groupLeft + draw.HudXFromY(iconSize * 0.5f), top + height * 0.5f, iconSize);
    }
    PirateUi::FolioButtonLabel(draw,groupLeft+iconSpace,top+height*.5f,label,textSize,
        active||hovered?OriginalShopPaletteCpu::Gold:OriginalShopPaletteCpu::Reload,0);
}
template<class DrawSink>
inline void ProduceOriginalSmallMenuButtonCpu(DrawSink& draw,float left,float top,float width,float height,const char* label,bool active=false,int iconIndex=-1)
{
    const bool hovered = !draw.DebugHudLargeUi() && draw.HudPointerOver(left, top, width, height);
    const bool pressed = hovered && draw.LeftButtonDown();
    PirateUi::FolioButtonFace(draw,left,top,width,height,active,hovered,pressed,OriginalShopPaletteCpu::Panel);
    const bool hasIcon = iconIndex >= 0 && draw.HasMenuAtlas();
    const float iconSize = hasIcon ? std::min(height * 0.48f, 0.021f) : 0.0f;
    const float iconSpace = hasIcon ? draw.HudXFromY(iconSize + 0.009f) : 0.0f;
    const float horizontalPadding = draw.DebugHudLargeUi() ? 0.012f : 0.018f;
    const float verticalPadding = std::min(height*.20f,draw.DebugHudLargeUi() ? 0.008f : 0.012f);
    const float desiredSize = 0.00200f;
    const float minimumSize = draw.DebugHudLargeUi() ? 0.00108f : 0.00090f;
    float textSize = draw.FitHudTextPixelSize(label, width - draw.HudXFromY(horizontalPadding) - iconSpace, height - verticalPadding, desiredSize, minimumSize);
    if (draw.DebugHudLargeUi())
    {
        // DrawHudText applies the debug readability scale, so compensate here to
        // keep the fitted label inside its button while retaining the larger target.
        textSize /= 1.16f;
    }
    const float textWidth = draw.HudTextWidth(label, textSize);
    const float groupWidth = iconSpace + textWidth;
    const float groupLeft = left + (width>.15f?draw.HudXFromY(.018f):std::max(draw.HudXFromY(.006f),(width-groupWidth)*.5f));
    if (hasIcon)
    {
        draw.DrawMenuAtlasIcon(iconIndex, groupLeft + draw.HudXFromY(iconSize * 0.5f), top + height * 0.5f, iconSize);
    }
    PirateUi::FolioButtonLabel(draw,groupLeft+iconSpace,top+height*.5f,label,textSize,
        active||hovered?OriginalShopPaletteCpu::Gold:OriginalShopPaletteCpu::Reload,0);
}
template<class DrawSink>
inline void ProduceOriginalMenuAtlasIconCpu(DrawSink& draw,int atlasIndex,float centerX,float centerY,float sizeY)
{
    if (atlasIndex < 0 || atlasIndex >= 8 || !draw.HasMenuAtlas()) return;
    constexpr float columns = 4.0f;
    constexpr float rows = 2.0f;
    constexpr float insetU = 0.012f;
    constexpr float insetV = 0.020f;
    const int column = atlasIndex % 4;
    const int row = atlasIndex / 4;
    draw.MenuAtlasUv(
        centerX, centerY,
        draw.HudXFromY(sizeY), sizeY, 0.0f, true,
        static_cast<float>(column) / columns + insetU,
        static_cast<float>(row) / rows + insetV,
        static_cast<float>(column + 1) / columns - insetU,
        static_cast<float>(row + 1) / rows - insetV);
}
template<class DrawSink>
inline void ProduceOriginalPauseSliderCpu(DrawSink& draw,float left,float top,float width,const char* label,float value,float displayValue=-1.0f)
{
    char line[96]{};
    const float clamped = std::clamp(value,0.0f,1.0f);
    const float shown = displayValue >= 0.0f ? displayValue : clamped;
    std::snprintf(line, sizeof(line), "%d%%", static_cast<int>(shown * 100.0f + 0.5f));
    constexpr float labelSize=.00230f;
    draw.DrawHudText(left,top,label,labelSize,OriginalShopPaletteCpu::Reload);
    draw.DrawHudText(left+width-draw.HudTextWidth(line,labelSize),top,line,labelSize,OriginalShopPaletteCpu::Reload);
    constexpr float diameter=.016f;
    const float handle=draw.HudXFromY(diameter);
    const float centerX=left+handle*.5f+(width-handle)*clamped;
    PirateUi::FolioRound(draw,OriginalShopPaletteCpu::BrassDim,left,top+.037f,width,.004f,.002f);
    if(clamped>0)PirateUi::FolioRound(draw,OriginalShopPaletteCpu::Gold,left,top+.037f,centerX-left,.004f,.002f);
    PirateUi::FolioRound(draw,OriginalShopPaletteCpu::Reload,centerX-handle*.5f,top+.039f-diameter*.5f,handle,diameter,diameter*.5f);
    draw.DrawSmallMenuButton(left - draw.HudXFromY(0.046f), top + 0.024f, draw.HudXFromY(0.034f), 0.030f, "-", false);
    draw.DrawSmallMenuButton(left + width + draw.HudXFromY(0.012f), top + 0.024f, draw.HudXFromY(0.034f), 0.030f, "+", false);
}
template<class GameFunctions,class DrawSink>
inline void ProduceOriginalPauseOverlayCpu(const GameFunctions& game,DrawSink& draw)
{
    const auto& state=game.CurrentState();
    if (!state.pauseMenuOpen)
    {
        return;
    }

    const bool gamePage=state.pauseMenuTab==0;
    const float height=gamePage ? PirateUi::PauseExitRow(game.NavalTestActive())+.080f : game.PauseMenuHeight();
    draw.DrawHudQuad(OriginalShopPaletteCpu::Fade, 0.0f, 0.0f, 1.0f, 1.0f, .57f);
    using P=OriginalShopPaletteCpu;
    PirateUi::FolioRound(draw,P::Dark,game.PauseMenuLeft(),game.PauseMenuTop(),game.PauseMenuWidth(),height,.049f,.97f);
    const float bannerX=game.PauseMenuContentLeft(),bannerY=game.PauseMenuTop()+.024f;
    draw.DrawHudText(bannerX,bannerY+.001f,"PAUSED",.0046f,P::Reload);
    const auto pauseChoice=[&](float x,float y,float w,float h,const char* label,bool active,bool tab=false){
        const bool over=draw.HudPointerOver(x,y,w,h);
        if(!tab&&(active||over))PirateUi::FolioRound(draw,P::Raised,x,y,w,h,.012f,over&&draw.LeftButtonDown()?1.f:.82f);
        const float pad=tab?0.f:draw.HudXFromY(.020f);
        const float size=draw.FitHudTextPixelSize(label,w-pad-.006f,h-.010f,.0032f,.00145f);
        draw.DrawHudText(x+pad,y+(h-size*9.45f)*.5f,label,size,active||over?P::Gold:P::Reload);
        if(tab&&active){
            const float lineWidth=std::min(w,draw.HudTextWidth(label,size));
            PirateUi::FolioRound(draw,P::Gold,x,y+h-.0028f,lineWidth,.0028f,.0014f);
        }
    };
    constexpr const char* pages[] = {"GAME", "SETTINGS", "GRAPHICS"};
    for (int page = 0; page < 3; ++page)
        pauseChoice(game.PauseMenuContentLeft()+page*.140f,game.PauseMenuTop()+.122f,
            .132f,.046f,pages[page],state.pauseMenuTab==page,true);

    if (state.pauseMenuTab == 0)
    {
        pauseChoice(game.PauseMenuContentLeft(),game.PauseMenuTop()+.208f,game.PauseMenuContentWidth(),.058f,
            game.NavalTestFinished()?"TEST COMPLETE":"CONTINUE",!game.NavalTestFinished());
        if (game.NavalTestActive()) {
            pauseChoice(game.PauseMenuContentLeft(),game.PauseMenuTop()+.286f,game.PauseMenuContentWidth(),.052f,"RESTART SAME TEST",false);
            pauseChoice(game.PauseMenuContentLeft(),game.PauseMenuTop()+.354f,game.PauseMenuContentWidth(),.052f,"RETURN TO SETUP",false);
        }
        pauseChoice(game.PauseMenuContentLeft(),game.PauseMenuTop()+PirateUi::PausePackRow(game.NavalTestActive()),game.PauseMenuContentWidth(),.052f,"PACK AND CREW",false);
        pauseChoice(game.PauseMenuContentLeft(),game.PauseMenuTop()+PirateUi::PauseExitRow(game.NavalTestActive()),game.PauseMenuContentWidth(),.052f,
            game.DirectGameplaySession()?"QUIT GAME":"MAIN MENU",false);
        return;
    }

    if (state.pauseMenuTab == 2)
    {
        draw.DrawHudText(game.PauseMenuContentLeft(), game.PauseMenuTop() + 0.194f,
            game.TownShadowTestOverrideActive() ? "TOWN QUALITY - TEST OVERRIDE" : "TOWN QUALITY", 0.00192f, OriginalShopPaletteCpu::Gold);
        constexpr const char* qualityLabels[] = {"HIGH", "BALANCED", "PERFORMANCE"};
        for (int choice = 0; choice < 3; ++choice)
            pauseChoice(game.PauseMenuContentLeft() + choice * 0.140f, game.PauseMenuTop() + 0.220f,
                0.132f, 0.046f, qualityLabels[choice], game.TownShadowRequestedQuality() == choice);
        draw.DrawHudText(game.PauseMenuContentLeft(), game.PauseMenuTop() + 0.298f,
            game.CloudTestOverrideActive() ? "CLOUD DETAIL - TEST OVERRIDE" : "CLOUD DETAIL", 0.00192f, OriginalShopPaletteCpu::Gold);
        constexpr int cloudChoices[] = {-1, 0, 2, 3};
        constexpr const char* cloudLabels[] = {"FOLLOW", "FULL", "SOFT", "SOFTER"};
        for (int choice = 0; choice < 4; ++choice)
            pauseChoice(game.PauseMenuContentLeft() + choice * 0.106f, game.PauseMenuTop() + 0.324f,
                0.098f, 0.046f, cloudLabels[choice], !game.CloudTestOverrideActive() && state.townCloudPrecision == cloudChoices[choice]);
        draw.DrawHudText(game.PauseMenuContentLeft(), game.PauseMenuTop() + 0.402f,
            game.ReflectionTestOverride() ? "REFLECTION DETAIL - TEST OVERRIDE" : "REFLECTION DETAIL", 0.00192f, OriginalShopPaletteCpu::Gold);
        constexpr const char* reflectionLabels[] = {"ORIGINAL", "1440X810", "960X540"};
        for (int choice = 0; choice < 3; ++choice)
            pauseChoice(game.PauseMenuContentLeft() + choice * 0.140f, game.PauseMenuTop() + 0.428f,
                0.132f, 0.046f, reflectionLabels[choice], !game.ReflectionTestOverride() && state.townReflectionPrecision == choice);
        draw.DrawHudText(game.PauseMenuContentLeft(), game.PauseMenuTop() + 0.506f, "WATER DETAIL", 0.00192f, OriginalShopPaletteCpu::Gold);
        for (int choice = -1; choice <= 2; ++choice)
            pauseChoice(game.PauseMenuContentLeft() + (choice + 1) * 0.106f, game.PauseMenuTop() + 0.532f,
                0.098f, 0.046f, choice == 1 ? "MED" : game.WaterQualityName(choice), state.townWaterQuality == choice);
        draw.DrawHudText(game.PauseMenuContentLeft(), game.PauseMenuTop() + 0.604f,
            game.CaptureConflict() ? "CAPTURE IN PROGRESS - SETTINGS LOCKED" :
                "DETAIL OPTIONS: TOWN PERFORMANCE ON LAND", 0.00115f, OriginalShopPaletteCpu::Reload);
        draw.DrawHudText(game.PauseMenuContentLeft(), game.PauseMenuTop() + 0.635f,
            "LOWER DETAIL TRADES FIDELITY FOR SPEED", 0.00115f, OriginalShopPaletteCpu::Reload);
        draw.DrawHudText(game.PauseMenuContentLeft(), game.PauseMenuTop() + 0.670f,
            std::strcmp(game.SettingsStorageStatus(), "write_failed") == 0 ||
                std::strcmp(game.SettingsStorageStatus(), "invalid_path_or_value") == 0
                ? "COULD NOT SAVE SETTINGS" : (game.TownGameplayTestActive() ? "TEMPORARY TEST SETTINGS" : "SETTINGS SAVE AUTOMATICALLY"),
            0.00160f, OriginalShopPaletteCpu::Reload);
        return;
    }

    draw.DrawPauseSlider(game.PauseMenuContentLeft() + draw.HudXFromY(0.050f), game.PauseMenuTop() + 0.202f, game.PauseMenuContentWidth() - draw.HudXFromY(0.100f), "MASTER", state.masterVolume);
    draw.DrawPauseSlider(game.PauseMenuContentLeft() + draw.HudXFromY(0.050f), game.PauseMenuTop() + 0.279f, game.PauseMenuContentWidth() - draw.HudXFromY(0.100f), "MUSIC", state.musicVolume);
    draw.DrawPauseSlider(game.PauseMenuContentLeft() + draw.HudXFromY(0.050f), game.PauseMenuTop() + 0.356f, game.PauseMenuContentWidth() - draw.HudXFromY(0.100f), "SEA", state.ambientVolume);
    draw.DrawPauseSlider(game.PauseMenuContentLeft() + draw.HudXFromY(0.050f), game.PauseMenuTop() + 0.433f, game.PauseMenuContentWidth() - draw.HudXFromY(0.100f), "MOUSE", (state.mouseSensitivity - 0.45f) / 1.55f, state.mouseSensitivity);

    pauseChoice(game.PauseMenuContentLeft(), game.PauseMenuTop() + 0.638f, 0.188f, 0.044f, state.debugFpsVisible ? "FPS ON" : "FPS OFF", state.debugFpsVisible);
    pauseChoice(game.PauseMenuContentLeft() + 0.210f, game.PauseMenuTop() + 0.638f, 0.188f, 0.044f, state.firstPerson ? "FIRST PERSON" : "THIRD PERSON", state.firstPerson);
}

inline std::uint64_t OriginalMenuHudSignatureCpu(const OriginalMenuHudFrameCpu& frame)
{
    // Complete original pause/settings/graphics and SaveSlot pages, actual atlas, once summaries and real ink.
    if(!frame.worldSeed||!frame.width||!frame.height||!std::isfinite(frame.simulationTime)||
        !std::isfinite(frame.daylightTime)||!std::isfinite(frame.textScale)||frame.textScale<=0||
        !std::isfinite(frame.typographyScale)||frame.typographyScale<=0||frame.language<0||frame.language>2||
        frame.typography<0||frame.typography>3||frame.artworkMask>7||frame.draws.size()>kOriginalShopMaximumDrawsCpu||
        (frame.visible?!frame.inputStateSignature:frame.inputStateSignature!=0)||(!frame.visible&&!frame.draws.empty()))
        throw std::runtime_error("Original menu HUD source is invalid.");
    std::uint64_t hash=14695981039346656037ull;
    const auto bytes=[&](const void* data,std::size_t size){
        const auto* first=static_cast<const unsigned char*>(data);
        for(std::size_t i=0;i<size;++i){hash^=first[i];hash*=1099511628211ull;}
    };
    const auto value=[&](const auto& item){bytes(&item,sizeof(item));};
    if(!frame.resources||!frame.resources->contentSignature)throw std::runtime_error("Held HUD has no complete original resource source.");
    if(!frame.inventoryResources||!frame.inventoryResources->contentSignature)
        throw std::runtime_error("Shop has no retained original inventory-art reader.");
    if(frame.visible!=(frame.hierarchy.earlyOwner==OriginalMenuEarlyOwnerCpu(frame.menu))||
        frame.width!=frame.hierarchy.width||frame.height!=frame.hierarchy.height||
        frame.worldSeed!=frame.hierarchy.worldSeed||frame.simulationTime!=frame.hierarchy.simulationTime||
        frame.daylightTime!=frame.hierarchy.daylightTime)
        throw std::runtime_error("Shop lost its original DrawHud early-return hierarchy.");
    if(static_cast<unsigned>(frame.menu)>2||!frame.atlas||
        OriginalMenuAtlasSignatureCpu(*frame.atlas)!=frame.atlas->contentSignature||
        !std::isfinite(frame.pointerX)||!std::isfinite(frame.pointerY)||
        !std::is_sorted(frame.atlasDrawOrdinals.begin(),frame.atlasDrawOrdinals.end())||
        std::adjacent_find(frame.atlasDrawOrdinals.begin(),frame.atlasDrawOrdinals.end())!=frame.atlasDrawOrdinals.end()||
        (!frame.atlasDrawOrdinals.empty()&&frame.atlasDrawOrdinals.back()>=frame.draws.size())||
        frame.saveRowsCaptured!=(frame.visible&&frame.menu==OriginalMenuKindCpu::Save))
        throw std::runtime_error("Original menu lost its actual atlas/once save source.");
    if(!frame.observedStateSignature)throw std::runtime_error("Menu lost its actual hidden/opening state source.");
    value(frame.menu);value(frame.observedStateSignature);value(frame.atlas->contentSignature);value(frame.atlasDrawOrdinals.size());
    for(auto ordinal:frame.atlasDrawOrdinals)value(ordinal);
    value(frame.pointerAvailable);value(frame.pointerDown);value(frame.pointerX);value(frame.pointerY);
    value(frame.saveRowsCaptured);value(frame.departureExists);
    for(const auto& row:frame.saveRows){value(row.exists);value(row.readable);bytes(row.captain.data(),row.captain.size());bytes(row.detail.data(),row.detail.size());}
    value(frame.resources->contentSignature);value(frame.inventoryResources->contentSignature);
    value(OriginalHudHierarchySignatureCpu(frame.hierarchy));value(frame.physicalShiftHeld);value(frame.inputStateSignature);
    value(frame.visible);value(frame.worldSeed);value(frame.width);value(frame.height);
    value(frame.simulationTime);value(frame.daylightTime);value(frame.textScale);value(frame.typographyScale);
    value(frame.language);value(frame.typography);value(frame.artworkMask);value(frame.draws.size());
    for(std::size_t ordinal=0;ordinal<frame.draws.size();++ordinal)
    {
        const auto& draw=frame.draws[ordinal];
        const bool atlasDraw=OriginalMenuAtlasDrawCpu(frame,ordinal);
        const bool quad=draw.kind==OriginalPassiveHudDrawCpu::Kind::Quad;
        if(!std::isfinite(draw.left)||!std::isfinite(draw.top)||!std::isfinite(draw.width)||draw.width<0||
            !std::isfinite(draw.height)||draw.height<0||(!quad&&(draw.width<=0||draw.height<=0))||
            !std::isfinite(draw.fade)||draw.fade<0||draw.fade>1||!std::isfinite(draw.color.x)||
            !std::isfinite(draw.color.y)||!std::isfinite(draw.color.z)||!std::isfinite(draw.color.w))
            throw std::runtime_error("Original menu HUD draw is invalid.");
        if(atlasDraw&&(!quad||draw.artwork||draw.itemMesh!=UINT32_MAX||draw.originalQuadWorld||draw.width<=0||draw.height<=0||
            !std::isfinite(draw.centerX)||!std::isfinite(draw.centerY)||!std::isfinite(draw.u0)||!std::isfinite(draw.v0)||
            !std::isfinite(draw.u1)||!std::isfinite(draw.v1)||draw.u0<0||draw.v0<0||draw.u1>1||draw.v1>1||draw.u0>=draw.u1||draw.v0>=draw.v1))
            throw std::runtime_error("Menu atlas draw lost its actual bitmap/UV packet.");
        if(draw.itemMesh!=UINT32_MAX||draw.inventoryMesh||draw.quarterTurn)throw std::runtime_error("Menu borrowed item artwork.");
        if(draw.artwork&&(!quad||static_cast<unsigned>(draw.family)>2||draw.width<=0||draw.height<=0||
            !std::isfinite(draw.centerX)||!std::isfinite(draw.centerY)||
            !std::isfinite(draw.u0)||!std::isfinite(draw.v0)||!std::isfinite(draw.u1)||!std::isfinite(draw.v1)||
            draw.u0<0||draw.v0<0||draw.u1>1||draw.v1>1||draw.u0>=draw.u1||draw.v0>=draw.v1||
            !(frame.artworkMask&(1u<<static_cast<unsigned>(draw.family)))))
            throw std::runtime_error("Original menu frame artwork has no actual admitted family.");
        if(draw.itemMesh!=UINT32_MAX&&(!quad||draw.artwork||draw.itemMesh>=80||
            !(draw.inventoryMesh?frame.inventoryResources->icons[draw.itemMesh]:frame.resources->icons[draw.itemMesh])||draw.width<=0||draw.height<=0))
            throw std::runtime_error("Held item mesh draw lost its real original source.");
        if(!std::isfinite(draw.imageAngle)||(draw.physicalImage&&!draw.artwork)||
            (draw.inventoryMesh&&draw.itemMesh==UINT32_MAX)||(draw.quarterTurn&&!draw.inventoryMesh)||
            (draw.originalQuadWorld&&(!quad||draw.artwork||draw.itemMesh!=UINT32_MAX)))
            throw std::runtime_error("Shop draw rotation/source identity is invalid.");
        for(const auto& row:draw.quadWorld.m)for(float f:row)
            if(!std::isfinite(f))throw std::runtime_error("Shop ObjectWorld is invalid.");
        value(draw.inventoryMesh);value(draw.quarterTurn);value(draw.imageAngle);value(draw.physicalImage);
        value(draw.originalQuadWorld);value(draw.quadWorld);
        value(draw.itemMesh);value(draw.artwork);value(draw.family);value(draw.centerX);value(draw.centerY);
        value(draw.u0);value(draw.v0);value(draw.u1);value(draw.v1);
        value(draw.kind);value(draw.left);value(draw.top);value(draw.width);value(draw.height);value(draw.fade);value(draw.color);
        value(draw.english.size());bytes(draw.english.data(),draw.english.size());
        value(draw.localized.size());bytes(draw.localized.data(),draw.localized.size()*sizeof(wchar_t));
        if(draw.kind==OriginalPassiveHudDrawCpu::Kind::UnicodeText)
        {
            if(!draw.ink||draw.ink->vertices.empty()||draw.ink->indices.empty()||
                !std::isfinite(draw.ink->aspect)||draw.ink->aspect<=0)
                throw std::runtime_error("Original menu HUD lost its actual GDI ink.");
            for(const auto index:draw.ink->indices)if(index>=draw.ink->vertices.size())
                throw std::runtime_error("Original menu HUD ink index is invalid.");
            value(draw.ink->aspect);value(draw.ink->vertices.size());value(draw.ink->indices.size());
            bytes(draw.ink->vertices.data(),draw.ink->vertices.size()*sizeof(MeshVertex));
            bytes(draw.ink->indices.data(),draw.ink->indices.size()*sizeof(std::uint16_t));
        }
        else if(draw.ink||!draw.localized.empty()||(!quad&&draw.kind!=OriginalPassiveHudDrawCpu::Kind::BitmapText))
            throw std::runtime_error("Original menu HUD graphics kind is invalid.");
    }
    return hash?hash:1;
}
}
