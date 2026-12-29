#pragma once
#include "pirate_ui_style.h"
#include "app/pirate_development_menu_policy.h"
#include "pirate_render_menu_hud_original_cpu.h"
#include "pirate_render_ui_image.h"
namespace PirateRender
{
enum class SaltwakeMount : unsigned { SeaChart, PaintedSign, Slate, Parchment, Selected, Portrait };
enum class SaltwakeInk : unsigned { Ink, Cream, Gold, Mist };
enum class OriginalMainMenuImageCpu : std::uint8_t { Ocean,Ship,Logo,Frame };
struct OriginalMainMenuImageDrawCpu
{
    std::size_t ordinal=0;
    OriginalMainMenuImageCpu image=OriginalMainMenuImageCpu::Ocean;
    bool alpha=false;
    std::array<UiImageVertex,6> vertices{};
};
struct OriginalMainMenuFrameCpu : OriginalMenuHudFrameCpu
{
    bool titleLoad85cm=false; // Actual ordinary title LOAD modal, never Playing/failure admission.
    float uiOffset=0,uiProgress=0,shipProgress=0,animationTime=0;
    bool backgroundReady=false,frameAvailable=false,logoAvailable=false,manualReviewOpen=false;
    std::vector<OriginalMainMenuImageDrawCpu> images;
};
// The actual ordinary menu animation; no simulation tick or backend owner.
template<class Game,class Draw>
inline void ProduceOriginalMainMenuAnimation82u(const Game& game,Draw& draw,float shipIntroProgress)
{
    const float time = game.AnimationTime();
    constexpr float textureAspect = 1672.0f / 941.0f;
    const float screenAspect = static_cast<float>(game.Width()) /
        static_cast<float>(game.Height());
    float coverWidth = 1.0f;
    float coverHeight = 1.0f;
    if (screenAspect < textureAspect)
    {
        coverWidth = textureAspect / std::max(screenAspect, 0.01f);
    }
    else
    {
        coverHeight = screenAspect / textureAspect;
    }
    const float intro = std::clamp(shipIntroProgress, 0.0f, 1.0f);
    const float introRemaining = 1.0f - intro;
    const float oceanDrift = std::sin(time * 0.055f) * 0.004f;
    // A small counter-motion gives the approach depth instead of reading as a
    // flat sprite sliding over a stationary backdrop.
    draw.MenuImage(OriginalMainMenuImageCpu::Ocean,
        0.5f + oceanDrift + introRemaining * 0.012f,
        0.5f - introRemaining * 0.004f,
        coverWidth * 1.025f, coverHeight * 1.025f, 0.0f, false);

    const float shipAdvance = std::sin(time * 0.115f) * 0.006f;
    const float shipBob = std::sin(time * 0.72f) * 0.0055f;
    const float shipRoll = std::sin(time * 0.49f) * 0.0045f;
    // In the artwork the stern is at lower-left and the bow points upper-right.
    // Enter from the exact opposite direction so the ship advances bow-first
    // along its own projected longitudinal axis rather than translating sideways.
    const float entryX = introRemaining * 0.54f;
    const float entryY = introRemaining * 0.145f;
    const float courseLift = std::sin(intro * 3.14159265f) * 0.012f;
    // The course runs from the near lower-left foreground toward the farther
    // upper-right berth, so perspective must contract during the approach.
    const float shipScale = 1.42f - intro * 0.405f;
    const float entryRoll = -std::sin(intro * 3.14159265f) * 0.004f;
    draw.MenuImage(OriginalMainMenuImageCpu::Ship,
        0.5f + shipAdvance - entryX,
        0.5f + shipBob + entryY - courseLift,
        coverWidth * shipScale, coverHeight * shipScale, shipRoll + entryRoll, true);


}
// Original menu nine-slice family, including all four fixed edge ornaments.
template<class Draw>
inline void ProduceOriginalMainMenuFrame82u(Draw& draw,float left,float top,float width,float height,float overscanY=0.0f)
{
    if(width<=0.0f||height<=0.0f)return;
    // The frame art was AI-authored rather than exported from a strict
    // nine-slice template. Each family therefore has hand-picked safe cuts
    // through quiet rail sections, away from knots, compasses and corner caps.
    const float cutU0 = 0.190f;
    const float cutU1 = 0.810f;
    const float cutV0 = 0.190f;
    const float cutV1 = 0.810f;
    const float nominalBorderY = 0.078f;

    left -= draw.HudXFromY(overscanY);
    top -= overscanY;
    width += draw.HudXFromY(overscanY * 2.0f);
    height += overscanY * 2.0f;

    const float topHeight = std::min(nominalBorderY, height * 0.46f);
    const float bottomHeight = std::min(nominalBorderY, height * 0.46f);
    float leftWidth = draw.HudXFromY(topHeight * cutU0 / std::max(cutV0, 0.001f));
    float rightWidth = draw.HudXFromY(topHeight * (1.0f - cutU1) / std::max(cutV0, 0.001f));
    const float horizontalScale = std::min(1.0f, width * 0.92f / std::max(leftWidth + rightWidth, 0.0001f));
    leftWidth *= horizontalScale;
    rightWidth *= horizontalScale;

    const std::array<float, 4> xs{left, left + leftWidth, left + width - rightWidth, left + width};
    const std::array<float, 4> ys{top, top + topHeight, top + height - bottomHeight, top + height};
    const std::array<float, 4> us{0.0f, cutU0, cutU1, 1.0f};
    const std::array<float, 4> vs{0.0f, cutV0, cutV1, 1.0f};
    for (int row = 0; row < 3; ++row)
    {
        for (int column = 0; column < 3; ++column)
        {
            // The frame center is transparent and the fill has already been
            // drawn by the caller. Avoid sampling the AI image's empty center.
            if (row == 1 && column == 1) continue;
            const float cellWidth = xs[static_cast<size_t>(column + 1)] - xs[static_cast<size_t>(column)];
            const float cellHeight = ys[static_cast<size_t>(row + 1)] - ys[static_cast<size_t>(row)];
            if (cellWidth <= 0.0f || cellHeight <= 0.0f) continue;
            float sourceU0 = us[static_cast<size_t>(column)];
            float sourceV0 = vs[static_cast<size_t>(row)];
            float sourceU1 = us[static_cast<size_t>(column + 1)];
            float sourceV1 = vs[static_cast<size_t>(row + 1)];
            if (column == 1)
            {
                // Stretch a quiet rail sample, not the central compass/buckle.
                sourceU0 = 0.260f;
                sourceU1 = 0.360f;
            }
            if (row == 1)
            {
                sourceV0 = 0.260f;
                sourceV1 = 0.360f;
            }
            draw.MenuImageUv(
                OriginalMainMenuImageCpu::Frame,
                xs[static_cast<size_t>(column)] + cellWidth * 0.5f,
                ys[static_cast<size_t>(row)] + cellHeight * 0.5f,
                cellWidth,
                cellHeight,
                0.0f,
                true,
                sourceU0,
                sourceV0,
                sourceU1,
                sourceV1);
        }
    }

    {
        // Preserve the AI-authored mid-edge ornaments at a fixed size. A
        // conventional nine-slice would stretch these together with the rails.
        const float ornamentU0 = 0.430f;
        const float ornamentU1 = 0.570f;
        const float ornamentV0 = ornamentU0;
        const float ornamentV1 = ornamentU1;
        const float ornamentWidth = std::min(
            width * 0.28f,
            draw.HudXFromY(topHeight * (ornamentU1 - ornamentU0) / std::max(cutV0, 0.001f)));
        const float ornamentHeight = std::min(
            height * 0.28f,
            topHeight * (ornamentV1 - ornamentV0) / std::max(cutU0, 0.001f));
        draw.MenuImageUv(OriginalMainMenuImageCpu::Frame, left + width * 0.5f, top + topHeight * 0.5f,
            ornamentWidth, topHeight, 0.0f, true, ornamentU0, 0.0f, ornamentU1, cutV0);
        draw.MenuImageUv(OriginalMainMenuImageCpu::Frame, left + width * 0.5f, top + height - bottomHeight * 0.5f,
            ornamentWidth, bottomHeight, 0.0f, true, ornamentU0, cutV1, ornamentU1, 1.0f);
        draw.MenuImageUv(OriginalMainMenuImageCpu::Frame, left + leftWidth * 0.5f, top + height * 0.5f,
            leftWidth, ornamentHeight, 0.0f, true, 0.0f, ornamentV0, cutU0, ornamentV1);
        draw.MenuImageUv(OriginalMainMenuImageCpu::Frame, left + width - rightWidth * 0.5f, top + height * 0.5f,
            rightWidth, ornamentHeight, 0.0f, true, cutU1, ornamentV0, 1.0f, ornamentV1);
    }

}
// Complete original MainMenu DrawHud branch, never the diagnostic preview labels.
template<class Game,class Draw>
inline void ProduceOriginalMainMenu82u(Game& game,Draw& draw)
{
    using A=PirateUi::MainAction;
    using M=SaltwakeMount;
    using I=SaltwakeInk;
    using P=OriginalShopPaletteCpu;
    game.EnsureIntroStarted();
    const float offset=game.UiOffset();
    const float left=.590f+offset;
    draw.FrontCover();
    constexpr float inset=.018f;
    const float mark=draw.FrontLantern(left+inset,.192f,.084f);
    draw.FrontText(left+inset+mark,.150f,.338f-mark,"PIRATE DX",.087f,I::Cream,true);

    const auto voyage=PirateUi::MainMenuRect(A::NewVoyage,offset);
    const bool focus=draw.HudPointerOver(voyage.x,voyage.y,voyage.w,voyage.h);
    const float lip=draw.HudXFromY(.0018f);
    PirateUi::FolioRound(draw,P::Gold,
        voyage.x,voyage.y+.005f,voyage.w,voyage.h-.010f,.026f,focus?.98f:.56f);
    draw.FrontMount(M::PaintedSign,voyage.x+lip,voyage.y+.0068f,voyage.w-2.f*lip,voyage.h-.0136f);
    draw.FrontText(voyage.x+.024f,voyage.y+.022f,voyage.w-.074f,"NEW VOYAGE",.043f,I::Cream,true);
    draw.FrontText(voyage.x+voyage.w-.041f,voyage.y+.015f,.024f,"›",.048f,focus?I::Gold:I::Cream);

    draw.FrontText(left+inset,.447f,.325f,"SCENE DEMONSTRATIONS",.0195f,I::Mist);
    const auto row=[&](A action,const char* label){
        const auto r=PirateUi::MainMenuRect(action,offset);
        const bool hover=draw.HudPointerOver(r.x,r.y,r.w,r.h);
        if(hover)PirateUi::FolioButtonFace(draw,r.x,r.y+.002f,r.w,r.h-.004f,false,true,false,P::Panel);
        const bool hasShortcut=action==A::Transform;
        draw.FrontText(r.x+inset,r.y+.007f,r.w-2*inset-(hasShortcut?.054f:0.f),label,.031f,hover?I::Gold:I::Cream);
        if(hasShortcut)draw.DrawControlKeyIcon("L",r.x+r.w-.036f,r.y+r.h*.5f,.026f);
    };
    row(A::Transform,"COLOSSUS FORMS");
    row(A::Encounter,"COLOSSUS ENCOUNTER");
    row(A::Naval,"NAVAL COMBAT");
    if(kShowTownTestMenuEntry)row(A::Town,"HARBOR WALK");
    draw.ControlHints(left+inset,kShowTownTestMenuEntry?.735f:.695f,.324f,.022f,{{"ESC","PAUSE / SETTINGS"}});
    draw.FrontText(left+inset,.762f,.324f,"LANGUAGE",.0195f,I::Mist);
    const auto language=[&](A action,const char* label,int value){
        const auto r=PirateUi::MainMenuRect(action,offset);
        const bool active=game.Language()==value,hover=draw.HudPointerOver(r.x,r.y,r.w,r.h);
        const float labelWidth=r.w-inset-.002f;
        if(hover)PirateUi::FolioRound(draw,P::Raised,r.x,r.y,r.w,r.h,.010f,.77f);
        if(active)PirateUi::FolioRound(draw,P::Gold,r.x+inset,r.y+r.h+.002f,.036f,.003f,.0015f);
        draw.FrontText(r.x+inset,r.y+.003f,labelWidth,label,.023f,active||hover?I::Gold:I::Cream);
    };
    language(A::English,"English",0);
    language(A::Chinese,"简体中文",1);
    language(A::Japanese,"日本語",2);
    const auto quit=PirateUi::MainMenuRect(A::Quit,offset);
    const bool onQuit=draw.HudPointerOver(quit.x,quit.y,quit.w,quit.h);
    draw.FrontText(quit.x+inset,quit.y+.006f,quit.w-2*inset,"QUIT",.022f,onQuit?I::Gold:I::Cream);
}
inline std::uint64_t OriginalMainMenuSignature82u(const OriginalMainMenuFrameCpu& frame)
{
    if(!frame.visible||!frame.width||!frame.height||!frame.inputStateSignature||
        !frame.atlas||!frame.resources||!frame.inventoryResources||
        !frame.resources->contentSignature||!frame.inventoryResources->contentSignature||
        // The upload seal verifies all immutable atlas pixels once. Per-frame
        // identity uses that digest; dynamic draw fields are still rehashed.
        !frame.atlas->contentSignature||!frame.atlas->width||!frame.atlas->height||
        frame.atlas->width>4096||frame.atlas->height>4096||
        frame.atlas->bgra.size()!=std::size_t(frame.atlas->width)*frame.atlas->height*4||
        frame.language<0||frame.language>2||frame.typography<0||frame.typography>3||
        !std::isfinite(frame.textScale)||frame.textScale<=0||!std::isfinite(frame.typographyScale)||frame.typographyScale<=0||
        !std::isfinite(frame.uiOffset)||!std::isfinite(frame.uiProgress)||!std::isfinite(frame.shipProgress)||
        !std::isfinite(frame.animationTime)||!std::isfinite(frame.pointerX)||!std::isfinite(frame.pointerY)||
        frame.draws.empty()||frame.draws.size()>kOriginalShopMaximumDrawsCpu)
        throw std::runtime_error("Original MainMenu source is incomplete.");
    std::uint64_t hash=14695981039346656037ull;
    const auto bytes=[&](const void* data,std::size_t size){for(std::size_t i=0;i<size;++i){hash^=static_cast<const unsigned char*>(data)[i];hash*=1099511628211ull;}};
    const auto value=[&](const auto& item){bytes(&item,sizeof(item));};
    value(frame.inputStateSignature);value(frame.worldSeed);value(frame.width);value(frame.height);
    value(frame.textScale);value(frame.typographyScale);value(frame.language);value(frame.typography);value(frame.artworkMask);
    value(frame.uiOffset);value(frame.uiProgress);value(frame.shipProgress);value(frame.animationTime);
    value(frame.backgroundReady);value(frame.frameAvailable);value(frame.logoAvailable);value(frame.manualReviewOpen);
    value(frame.pointerAvailable);value(frame.pointerDown);value(frame.pointerX);value(frame.pointerY);
    value(frame.resources->contentSignature);value(frame.inventoryResources->contentSignature);value(frame.atlas->contentSignature);
    if(frame.saveRowsCaptured!=frame.titleLoad85cm)throw std::runtime_error("Ordinary title LOAD lost its actual once-read save rows.");
    value(frame.titleLoad85cm);value(frame.saveRowsCaptured);value(frame.departureExists);
    for(const auto& row:frame.saveRows){value(row.exists);value(row.readable);bytes(row.captain.data(),row.captain.size());bytes(row.detail.data(),row.detail.size());}
    value(frame.atlasDrawOrdinals.size());std::size_t previous=0;bool first=true;
    for(auto ordinal:frame.atlasDrawOrdinals){
        if(ordinal>=frame.draws.size()||(!first&&ordinal<=previous))throw std::runtime_error("MainMenu atlas order is invalid.");
        value(ordinal);previous=ordinal;first=false;
    }
    value(frame.images.size());first=true;
    for(const auto& image:frame.images){
        if(image.ordinal>=frame.draws.size()||(!first&&image.ordinal<=previous)||static_cast<unsigned>(image.image)>3||
            OriginalMenuAtlasDrawCpu(frame,image.ordinal))
            throw std::runtime_error("MainMenu original image order is invalid.");
        value(image.ordinal);value(image.image);value(image.alpha);previous=image.ordinal;first=false;
        for(const auto& v:image.vertices){
            if(!std::isfinite(v.position.x)||!std::isfinite(v.position.y)||!std::isfinite(v.uv.x)||!std::isfinite(v.uv.y)||
                v.uv.x<0||v.uv.x>1||v.uv.y<0||v.uv.y>1)
                throw std::runtime_error("MainMenu original image vertices are invalid.");
            value(v.position);value(v.uv);
        }
    }
    value(frame.draws.size());
    for(const auto& draw:frame.draws){
        if(!std::isfinite(draw.left)||!std::isfinite(draw.top)||!std::isfinite(draw.width)||draw.width<0||
            !std::isfinite(draw.height)||draw.height<0||!std::isfinite(draw.fade)||draw.fade<0||draw.fade>1||
            !std::isfinite(draw.color.x)||!std::isfinite(draw.color.y)||!std::isfinite(draw.color.z)||!std::isfinite(draw.color.w)||
            !std::isfinite(draw.centerX)||!std::isfinite(draw.centerY)||
            !std::isfinite(draw.u0)||!std::isfinite(draw.v0)||!std::isfinite(draw.u1)||!std::isfinite(draw.v1)||
            static_cast<unsigned>(draw.kind)>static_cast<unsigned>(OriginalPassiveHudDrawCpu::Kind::UnicodeText)||
            draw.itemMesh!=UINT32_MAX||draw.inventoryMesh||draw.quarterTurn||draw.originalQuadWorld)
            throw std::runtime_error("MainMenu draw borrowed item/world geometry.");
        value(draw.kind);value(draw.left);value(draw.top);value(draw.width);value(draw.height);value(draw.fade);value(draw.color);
        value(draw.artwork);value(draw.family);value(draw.centerX);value(draw.centerY);
        value(draw.u0);value(draw.v0);value(draw.u1);value(draw.v1);
        value(draw.english.size());bytes(draw.english.data(),draw.english.size());
        value(draw.localized.size());bytes(draw.localized.data(),draw.localized.size()*sizeof(wchar_t));
        if(draw.kind==OriginalPassiveHudDrawCpu::Kind::UnicodeText){
            if(!draw.ink||draw.ink->vertices.empty()||draw.ink->indices.empty())throw std::runtime_error("MainMenu has no actual original font ink.");
            value(draw.ink->aspect);value(draw.ink->vertices.size());value(draw.ink->indices.size());
            value(ImmutableUiTextSignatureCpu(draw.ink));
        }else if(draw.ink||!draw.localized.empty())throw std::runtime_error("MainMenu borrowed unrelated ink.");
    }
    return hash?hash:1;
}
}
