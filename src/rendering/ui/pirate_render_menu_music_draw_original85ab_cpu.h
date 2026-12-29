#pragma once
#include "pirate_render_shop_hud_original_cpu.h"
#include "pirate_voyage_folio_cpu.h"

namespace PirateRender
{
template<class Game,class Draw>
inline void ProduceOriginalMenuMusicPlayer85vCpu(const Game& game,Draw& draw)
{
    if(!game.Visible())return;

    using P=OriginalShopPaletteCpu;
    const auto layout=game.Layout();
    const auto& audio=game.Audio();
    const float x=layout.left,y=layout.top,w=layout.width,h=layout.height;
    const auto units=[&](float size){return draw.HudXFromY(size);};
    const auto over=[&](PirateUi::Rect box){return draw.HudPointerOver(box.x,box.y,box.w,box.h);};
    const auto mark=[&](P ink,float cx,float cy,float width,float height,float turn=0.f){
        draw.DrawHudQuadRotated(ink,cx,cy,units(width),height,turn);
    };
    const auto button=[&](PirateUi::Rect box,bool primary,bool hover){
        draw.SaltwakeButton(box.x,box.y,box.w,box.h,primary,hover,hover&&draw.LeftButtonDown());
    };
    const auto toggle=layout.Toggle();
    const bool toggleOver=over(toggle);
    draw.PlayerSurface(x,y,w,h,layout.compact,toggleOver);

    const float toggleX=layout.compact?x+w-units(.026f):toggle.x+toggle.w*.5f;
    const float toggleY=toggle.y+toggle.h*.5f;
    const float flip=layout.compact?-1.f:1.f;
    if(!layout.compact)button(toggle,false,toggleOver);
    const auto toggleInk=toggleOver?P::Gold:P::Reload;
    mark(toggleInk,toggleX-units(.0041f),toggleY,.012f,.0022f,-.62f*flip);
    mark(toggleInk,toggleX+units(.0041f),toggleY,.012f,.0022f,.62f*flip);

    const float disc=layout.compact?.025f:.055f;
    const float discX=x+units(layout.compact?.030f:.048f),discY=y+(layout.compact?h*.5f:.051f);
    draw.DrawMenuMusicDisc(discX,discY,disc,-audio.menuMusicVisualClock*.70f);
    const float labelX=x+units(layout.compact?.052f:.093f);
    const float endX=layout.compact?toggleX-units(.020f):toggle.x-units(.014f);
    if(layout.compact)
    {
        draw.PlayerLabel(labelX,y+.014f,endX-labelX,game.TrackName(),.021f,P::Reload);
        return;
    }

    draw.PlayerLabel(labelX,y+.020f,endX-labelX,game.StatusName(),.016f,P::Gold);
    draw.PlayerLabel(labelX,y+.046f,endX-labelX,game.TrackName(),.027f,P::Reload);

    const float railX=x+units(.020f),railWidth=w-2.f*units(.020f);
    const float railY=y+.096f;
    const float progress=std::clamp(audio.menuMusicProgress,0.f,1.f);
    PirateUi::FolioRound(draw,P::BrassDim,railX,railY,railWidth,.0032f,.0016f,.52f);
    PirateUi::FolioRound(draw,P::Gold,railX,railY,railWidth*progress,.0032f,.0016f);

    for(int i=0;i<5;++i)
    {
        const auto box=layout.Control(i);
        const bool hover=over(box);
        button(box,i==1,hover);
        const float cx=box.x+box.w*.5f;
        const float cy=box.y+box.h*.5f+(hover&&draw.LeftButtonDown()?.001f:0.f);
        const auto ink=i==1||hover?P::Gold:P::Reload;
        if(i==1 && !audio.menuMusicPaused)
        {
            mark(ink,cx-units(.0043f),cy,.0033f,.016f);
            mark(ink,cx+units(.0043f),cy,.0033f,.016f);
        }
        else if(i<=2)
        {
            const float direction=i==0?-1.f:1.f;
            const float offset=i==1?.000f:direction*-.002f;
            mark(ink,cx+units(offset-direction*.0048f),cy,.0022f,.0136f);
            mark(ink,cx+units(offset+.0005f*direction),cy-.0035f,.0125f,.0022f,-.58f*direction);
            mark(ink,cx+units(offset+.0005f*direction),cy+.0035f,.0125f,.0022f,.58f*direction);
            if(i!=1)mark(ink,cx+units(direction*.0103f),cy,.0022f,.016f);
        }
        else
        {
            mark(ink,cx,cy,.014f,.0022f);
            if(i==4)mark(ink,cx,cy,.0022f,.014f);
        }
    }
    const auto lower=layout.Control(3),upper=layout.Control(4);
    char volume[8]{};
    std::snprintf(volume,sizeof(volume),"%d%%",int(std::lround(game.Volume()*100.f)));
    draw.PlayerLabel(lower.x+lower.w,y+.136f,upper.x-lower.x-lower.w,volume,.0165f,P::Reload,true);
}
}
