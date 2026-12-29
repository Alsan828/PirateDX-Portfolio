#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace PirateRender
{
// Workspace-only extraction proposal. No Frame lifecycle, support, ready, or input gate.
// Palette names identify the existing authored meshes; a sink must preserve their colors.
enum class OriginalWalkPromptPaletteCpu84j : std::uint8_t
{ Dark, Panel, PanelRaised, Gold, BrassDim, Enemy, Reload, GridDisabled, KeyActive };

// Nearby circles and one pointer-focused key label. Input shares this focus.
// Projection is a presentation query only; it never changes availability.
template<class GameFunctions,class DrawSink>
inline void ProduceOriginalWalkInteractionPromptCpu84j(GameFunctions& game,DrawSink& draw)
{
    const auto& state=game.CurrentState();
    const auto targets=game.GatherWalkInteractionTargets();
    if(targets.empty())return;
    const auto selectedKey=game.SelectedWalkInteractionKey();
    // First layer is independent of focus. No label fitting, text allocation or
    // collision traversal is required for an unhovered proximity circle.
    for(const auto& target:targets){
        float x=0,y=0;
        if(game.ProjectInteractionTarget(target,x,y))
            draw.DrawInteractionRing(x,y,.014f,target.key==selectedKey?.95f:.60f);
    }
    const auto selected=std::find_if(targets.begin(),targets.end(),[&](const auto& target){return target.key==selectedKey;});
    if(selected==targets.end())return;
    const auto& target=*selected;
    float anchorX=.50f,anchorY=.64f;
    const bool anchored=game.ProjectInteractionTarget(target,anchorX,anchorY);
    if(!anchored)return;
    using P=OriginalWalkPromptPaletteCpu84j;
    const char* label=game.InteractionObjectLabel(target);
    constexpr float keySize=.029f;
    const float keyWidth=draw.HudXFromY(keySize),gap=draw.HudXFromY(.012f);
    const float size=draw.FitHudTextPixelSize(label,.270f,.025f,.00180f,.0010f);
    const float textWidth=std::min(.270f,draw.HudTextWidth(label,size));
    const float contentWidth=std::max(textWidth,target.hold?draw.HudXFromY(.055f):0.f);
    const float width=keyWidth+gap+contentWidth+draw.HudXFromY(.012f);
    const float left=std::clamp(anchorX-keyWidth*.5f,.025f,std::max(.025f,.975f-width));
    const float top=std::clamp(anchorY-.077f,.130f,.780f);
    const float textLeft=left+keyWidth+gap;
    draw.DrawInteractionKey(left,top,keyWidth,keySize);
    // Keep the action legible on sunlit water.
    draw.PromptPlate(textLeft-draw.HudXFromY(.006f),top-.001f,
        textWidth+draw.HudXFromY(.012f),.031f);
    draw.DrawHudText(textLeft,top+.003f,label,size,P::Reload);
    if(anchored){
        constexpr float ring=.014f;
        // The aligned ring was already emitted in the proximity layer.
        const float tipY=std::max(.012f,anchorY-ring*.5f-.007f);
        const float stemY=top+keySize+.007f;
        if(tipY>stemY+.006f)draw.DrawInteractionLine(left+keyWidth*.5f,stemY,anchorX,tipY-.006f,.60f);
        draw.DrawInteractionLine(anchorX-draw.HudXFromY(.004f),tipY-.004f,anchorX,tipY,.90f);
        draw.DrawInteractionLine(anchorX+draw.HudXFromY(.004f),tipY-.004f,anchorX,tipY,.90f);
    }
    if(target.hold){
        const float progress=game.Clamp01(state.sailHoldProgress);
        const float y=top+.033f;
        draw.DrawHudQuad(P::Reload,textLeft,y,std::max(draw.HudXFromY(.055f),textWidth),.002f,.22f);
        if(progress>0)draw.DrawHudQuad(P::Gold,textLeft,y,std::max(draw.HudXFromY(.055f),textWidth)*progress,.003f,.95f);
    }

}

// Complete original inline DrawHud pending Recruit message branch.
// Keep its caller at the original DrawHud tail order. Do not infer extra gates
// from the name: the original predicate is timer, inventory, and pending index only.
// The wchar_t sink overload must retain the old conversion-to-char semantics.
template<class GameFunctions,class DrawSink>
inline void ProduceOriginalPendingRecruitQuoteCpu84j(GameFunctions& game,DrawSink& draw)
{
    const auto& state = game.CurrentState();
// BEGIN MECHANICAL ORIGINAL QUOTE BODY84J
    if (state.messageTimer > 0.0f && !state.inventoryOpen &&
        (state.pendingRecruitIndex >= 0))
    {
        const float messageX = 0.285f;
        const float messageWidth = 0.430f;
        draw.DrawAdventureFrame(messageX, 0.806f, messageWidth, 0.046f, OriginalWalkPromptPaletteCpu84j::Dark, OriginalWalkPromptPaletteCpu84j::BrassDim, false);
        draw.DrawHudText(messageX+0.015f, 0.821f, state.message, 0.0020f, OriginalWalkPromptPaletteCpu84j::Gold);
    }
// END MECHANICAL ORIGINAL QUOTE BODY84J
}
}
