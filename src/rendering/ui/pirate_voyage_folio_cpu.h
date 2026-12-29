#pragma once

namespace PirateUi
{
template<class Draw,class Color>
auto FolioRoundPaint(Draw& draw,const Color& color,float x,float y,float w,float h,float radius,float alpha,int)
    -> decltype(draw.DrawHudRoundedRect(color,x,y,w,h,radius,alpha),void())
{ draw.DrawHudRoundedRect(color,x,y,w,h,radius,alpha); }

template<class Draw,class Color>
void FolioRoundPaint(Draw& draw,const Color& color,float x,float y,float w,float h,float,float alpha,long)
{ draw.DrawHudQuad(color,x,y,w,h,alpha); }

template<class Draw,class Color>
void FolioRound(Draw& draw,const Color& color,float x,float y,float w,float h,float radius,float alpha=1.f)
{ FolioRoundPaint(draw,color,x,y,w,h,radius,alpha,0); }

template<class Draw,class Color>
auto FolioButtonLabel(Draw& draw,float x,float cy,const char* text,float size,Color color,int)
    -> decltype(draw.DrawCenteredButtonLabel(x,cy,text,size,color),void())
{ draw.DrawCenteredButtonLabel(x,cy,text,size,color); }
template<class Draw,class Color>
void FolioButtonLabel(Draw& draw,float x,float cy,const char* text,float size,Color color,long)
{ draw.DrawHudText(x,cy-size*5.75f,text,size,color); }

template<class Draw>
auto HandbookPainting(Draw& draw,unsigned index,float x,float y,float w,float h,int)
    -> decltype(draw.HandbookPainting(index,x,y,w,h))
{ return draw.HandbookPainting(index,x,y,w,h); }
template<class Draw>
bool HandbookPainting(Draw&,unsigned,float,float,float,float,long){return false;}

template<class Draw, class Palette>
auto FolioButtonPaint(Draw& draw,float x,float y,float w,float h,bool active,bool hovered,bool pressed,Palette,int)
    -> decltype(draw.SaltwakeButton(x,y,w,h,active,hovered,pressed),void())
{ draw.SaltwakeButton(x,y,w,h,active,hovered,pressed); }

template<class Draw, class Palette>
void FolioButtonPaint(Draw& draw,float x,float y,float w,float h,bool active,bool hovered,bool pressed,Palette,long)
{
    const auto surface=pressed?Palette::Dark:((active||hovered)?Palette::Raised:Palette::Panel);
    const auto ink=active||hovered?Palette::Gold:Palette::BrassDim;
    draw.DrawHudQuad(surface,x,y,w,h);
    draw.DrawHudQuad(ink,x,y+h-.0016f,w,.0016f,.88f);
    if(active||hovered)
        draw.DrawHudQuad(ink,x,y,draw.HudXFromY(active?.0045f:.0022f),h);
}

template<class Draw, class Palette>
void FolioButtonFace(Draw& draw,float x,float y,float w,float h,bool active,bool hovered,bool pressed,Palette p)
{ FolioButtonPaint(draw,x,y,w,h,active,hovered,pressed,p,0); }

template<class Draw>
auto LedgerHit(Draw& draw,float x,float y,float w,float h,int)
    -> decltype(draw.LedgerControlOver(x,y,w,h))
{ return draw.LedgerControlOver(x,y,w,h); }
template<class Draw>
auto LedgerHit(Draw& draw,float x,float y,float w,float h,long)
    -> decltype(draw.HudPointerOver(x,y,w,h))
{ return draw.HudPointerOver(x,y,w,h); }
template<class Draw>
bool LedgerHit(Draw&,float,float,float,float,...) { return false; }
template<class Draw>
bool LedgerControlOver(Draw& draw,float x,float y,float w,float h)
{ return LedgerHit(draw,x,y,w,h,0); }

template<class Draw>
auto LedgerBlockUnderImpl(Draw& draw,float x,float y,float w,float h,int)
    -> decltype(draw.BlockLedgerControls(x,y,w,h),void())
{ draw.BlockLedgerControls(x,y,w,h); }
template<class Draw>
void LedgerBlockUnderImpl(Draw&,float,float,float,float,long) {}
template<class Draw>
void LedgerBlockUnder(Draw& draw,float x,float y,float w,float h)
{ LedgerBlockUnderImpl(draw,x,y,w,h,0); }

// Character and ship actions use a baseline and a small press displacement.
template<class Draw,class P>
void LedgerButtonFace(Draw& draw,float x,float y,float w,float h,bool selected,bool hover,bool pressed,P)
{
    const float shift=pressed?.0016f:0.f;
    // Small map tabs also sit on a light chart, so keep the type on dark ink.
    if(h<=.0301f)FolioRound(draw,P::Panel,x,y,w,h,.001f);
    if(selected||hover)FolioRound(draw,P::Gold,x,y+shift,w,h-shift,.001f,pressed?.22f:hover?.14f:.08f);
    const float span=w*(hover?.96f:selected?.71f:1.f);
    FolioRound(draw,hover||selected?P::Gold:P::BrassDim,x,y+h-.0018f,span,.0018f,.0008f,
        selected||hover?.89f:.46f);
}

template<class Draw>
auto FolioIllustration(Draw& draw,int image,float x,float y,float w,float h,int)
    -> decltype(draw.FolioIllustration(image,x,y,w,h),void())
{ draw.FolioIllustration(image,x,y,w,h); }
template<class Draw>
void FolioIllustration(Draw&,int,float,float,float,float,long) {}

// The live compositor uses the printed sheet. Command recorders retain a flat
// paper and the same layout, text, selection geometry and input coordinates.
template<class Draw, class Color>
auto FolioSheet(Draw& draw, float x, float y, float w, float h, const Color&, int)
    -> decltype(draw.FolioPaper(x,y,w,h), void())
{
    draw.FolioPaper(x,y,w,h);
}
template<class Draw, class Color>
void FolioSheet(Draw& draw, float x, float y, float w, float h, const Color& paper, long)
{
    draw.DrawHudQuad(paper,x,y,w,h);
}

template<class Draw, class Color>
auto FolioCaption(Draw& draw, float x, float y, const char* text, float height, bool title, const Color&, int)
    -> decltype(draw.FolioText(x,y,text,height,title), void())
{
    draw.FolioText(x,y,text,height,title);
}
template<class Draw, class Color>
void FolioCaption(Draw& draw, float x, float y, const char* text, float height, bool, const Color& ink, long)
{
    draw.DrawHudText(x,y,text,height/9.45f,ink);
}

template<class Draw>
auto FolioShip(Draw& draw, float x, float y, float w, float h, int)
    -> decltype(draw.FolioShip(x,y,w,h), void())
{
    draw.FolioShip(x,y,w,h);
}
template<class Draw>
void FolioShip(Draw&, float, float, float, float, long) {}

template<class Draw>
auto FolioInk(Draw& draw,int) -> decltype(draw.FolioInk()) { return draw.FolioInk(); }
struct FlatFolioInk {};
template<class Draw>
FlatFolioInk FolioInk(Draw&,long) { return {}; }
}
