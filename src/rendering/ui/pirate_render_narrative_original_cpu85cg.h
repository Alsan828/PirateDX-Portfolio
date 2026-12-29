#pragma once

#include "pirate_voyage_folio_cpu.h"
#include <cstdio>
#include <string>

namespace PirateRender
{
enum class OriginalNarrativePalette85cgCpu { Fade, Panel, Gold, Reload, KeyActive, Dark, PanelRaised };
enum class OriginalNarrativeControl85cgCpu { Move, Confirm, Close };

template<class Draw>
auto DrawNarrativePortrait(Draw& draw,bool paint,int) -> decltype(draw.SpeakerPortrait(paint))
{ return draw.SpeakerPortrait(paint); }
template<class Draw>
bool DrawNarrativePortrait(Draw&,bool,long){return false;}

template<class Draw>
auto NarrativeColumns(const Draw& draw,float width,float size,int) -> decltype(draw.DialogueColumns(width,size))
{ return draw.DialogueColumns(width,size); }
template<class Draw>
int NarrativeColumns(const Draw&,float,float,long){return 54;}

// One original layout for both backends. The game adapter supplies only the
// existing speaker/name/text/options; this producer never selects a response.
template<class GameFunctions, class DrawSink>
inline void ProduceOriginalNarrativeOverlay85cgCpu(const GameFunctions& game, DrawSink& draw)
{
    using P = OriginalNarrativePalette85cgCpu;
    using C = OriginalNarrativeControl85cgCpu;
    if (!game.Open())
    {
        return;
    }

    const bool pictured=DrawNarrativePortrait(draw,false,0);
    const float top=pictured?.546f:.570f;
    const float textLeft=pictured?.351f:.222f;
    const float panelLeft=pictured?.035f:.190f;
    constexpr float panelRight=.827f;
    draw.DrawHudQuad(P::Fade,0,0,1,1,pictured?.13f:.22f);
    PirateUi::FolioRound(draw,P::Dark,panelLeft,top,panelRight-panelLeft,.943f-top,.038f,.96f);
    // Spoken words and player responses have distinct resting surfaces.
    draw.DrawHudQuad(P::Panel,panelLeft+.009f,.748f,panelRight-panelLeft-.018f,.160f,.94f);
    DrawNarrativePortrait(draw,true,0);
    {
        if (game.SelfNamed())
            draw.DrawUnicodeHudLineCached(textLeft, top+.017f, std::wstring(game.CaptainName()), .00325f, P::Gold);
        else
            draw.DrawHudText(textLeft, top+.017f, game.Speaker(), .00325f, P::Gold);
        constexpr float textSize=.00248f;
        const int columns=NarrativeColumns(draw,panelRight-.024f-textLeft,textSize,0);
        draw.DrawHudWrappedText(textLeft,top+.074f,game.Text(),columns,pictured?4:3,.0315f,textSize,P::Reload);
    }

    for (int i = 0; i < game.OptionCount(); ++i)
    {
        const auto& optionText = game.OptionText(i);
        const bool selected = i == game.Selection();
        const float optionTop = 0.758f + static_cast<float>(i) * 0.054f;
        if(selected){
            PirateUi::FolioRound(draw,P::PanelRaised,.218f,optionTop,.564f,.044f,.011f,.86f);
        }
        char number[8]{};
        std::snprintf(number, sizeof(number), "%d", i + 1);
        const float pixelSize = draw.FitHudTextPixelSize(optionText, 0.492f, 0.028f, 0.00245f, 0.00150f);
        draw.DrawHudText(0.232f, optionTop + 0.009f, number, 0.0020f, selected ? P::Gold : P::Reload);
        // Keep the localization key intact. Prefixing the number before this
        // call used to prevent LocalizedText from finding the option string.
        draw.DrawHudText(0.268f, optionTop + 0.009f, optionText, pixelSize, P::Reload);
    }
    draw.DrawBareControlPair(C::Move, "WASD", 0.616f, 0.918f, 0.026f);
    draw.DrawBareControlPair(C::Confirm, "E", 0.702f, 0.918f, 0.026f);
    draw.DrawBareControlPair(C::Close, "ESC", 0.778f, 0.918f, 0.026f);
}
}
