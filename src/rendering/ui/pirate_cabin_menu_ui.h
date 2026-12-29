#pragma once
#include "pirate_cabin_room_scene.h"
inline bool CabinMenuHit(float x,float y,float left,float top,float width,float height)
{return x>=left&&x<=left+width&&y>=top&&y<=top+height;}
#include "pirate_cabin_menu_draw_original84h_cpu.h"
struct CabinOriginalDX11Sink84hCpu : OriginalInventoryDX11SinkCpu
{
    using OriginalInventoryDX11SinkCpu::DrawUnicodeHudLineCached;
    float DrawUnicodeHudLineCached(float x,float y,const std::wstring& text,float size,PirateRender::OriginalInventoryPaletteCpu color)
    {return OriginalInventoryDX11SinkCpu::DrawUnicodeHudLineCached(x,y,text.c_str(),size,color);}
    void DrawRoomOriginal84h() const { CabinRoom::Draw(); }
    float UnicodeHudLineWidthCached(const std::wstring& text,float size,
        PirateRender::OriginalInventoryPaletteCpu color) const
    { return ::UnicodeHudLineWidthCached(text,size,Palette(color)); }
};
inline void CabinMenuButton(float x,float y,float w,const wchar_t* label,bool enabled,bool selected=false)
{ CabinOriginalDX11Sink84hCpu draw;PirateCabinMenuOriginal84hCpu::CabinMenuButton(draw,x,y,w,label,enabled,selected); }
inline void DrawCabinServices()
{ CabinOriginalDX11Sink84hCpu draw;PirateCabinMenuOriginal84hCpu::DrawCabinServices(draw); }
inline void CabinRoomText(float x,float y,float width,const wchar_t* text,float size,const RenderMesh& color)
{
    const float measured=UnicodeHudLineWidthCached(text,size,color);
    DrawUnicodeHudLineCached(x,y,text,size*std::min(1.0f,width/std::max(measured,.0001f)),color);
}
inline void DrawCabinMenu()
{
    using namespace Quiet;
    CabinOriginalDX11Sink84hCpu draw;
    if(g_cabinMenu.view==CabinMenuView::Service||IsCabinChartOpen()){
        PirateCabinMenuOriginal84hCpu::DrawCabinMenu(draw);
        return;
    }
    CabinRoom::Draw();
    const auto frame=CabinRoom::Layout();
    const float x=frame.x+.063f*frame.w;
    const float h=std::max(.72f,frame.h);
    const float head=frame.y+.092f*frame.h;
    const float foot=frame.y+.895f*frame.h;
    Type(x,head,L10(L"Captain’s Cabin",L"船长室",L"船長室"),.042f*h,Pearl,frame.w*.39f,0,.112f,true);
    Rule(x,head+.046f*h,frame.w*.082f,Dim(Gold,.75f));
    const auto exit=CabinRoom::ExitBounds();
    const bool nearExit=CabinRoom::Contains(exit,g_cabinMenu.pointerX,g_cabinMenu.pointerY);
    Type(exit.x+exit.w*.47f,exit.y+exit.h*.5f,L10(L"Esc    Return to deck",L"Esc    返回甲板",L"Esc    甲板に戻る"),.019f*h,nearExit?Gold:Mist,exit.w*.95f,.5f,.05f,true);
    const auto hovered=CabinRoom::Hit(g_cabinMenu.pointerX,g_cabinMenu.pointerY);
    static Motion focus[4];
    for(int i=0;i<4;++i)focus[i].To(hovered==i?1.f:0.f,.19f);
    const wchar_t* actions[]={
        L10(L"Crew",L"船员与岗位",L"船員配置"),L10(L"Workbench",L"制作台",L"作業台"),
        L10(L"Rest",L"休息",L"休憩"),L10(L"Chart table",L"海图桌",L"海図台")};
    for(const auto& place:CabinRoom::places){
        const auto rect=CabinRoom::LabelBounds(place);
        const bool here=hovered==place.tab && (CabinRoom::Contains(rect,g_cabinMenu.pointerX,g_cabinMenu.pointerY)||
            CabinRoom::Contains(CabinRoom::Bounds(place.center,place.half),g_cabinMenu.pointerX,g_cabinMenu.pointerY));
        if(place.alternate&&!here)continue;
        const float fx=here?focus[place.tab].value:0;
        const float cx=rect.x+rect.w*.5f,cy=rect.y+rect.h*.5f-.009f*fx;
        const auto label=place.alternate?Title(ThemedHudWideText(place.caption)):std::to_wstring(place.tab+1)+L"   "+actions[place.tab];
        Halo(cx,cy,rect.w*1.86f,.143f*h,Dim(Depth,.90f));
        Star(cx,cy+.027f*h,.016f*h+fx*.013f,here?Pearl:Gold);
        Type(cx,cy,label,.022f*h,here?Gold:Pearl,rect.w,.5f,.028f,true);
    }
    wchar_t stores[128]{};
    std::swprintf(stores,128,L10(L"Food  %d       Fish  %d       Supplies  %d",L"食物  %d      鱼  %d      材料  %d",L"食料  %d      魚  %d      資材  %d"),
        g_game.ship.food,g_game.ship.fish,g_game.shipMaterials);
    Type(x,foot,stores,.019f*h,Gold,.48f*frame.w,0,.03f,true);
    if(HasActiveCabinMenuTransaction()){
        const float progress=Clamp(g_cabinMenu.elapsed/std::max(.001f,CabinMenuJobDuration(g_cabinMenu.job)));
        Rule(x,foot+.026f*h,.33f*frame.w,Dim(Mist,.4f));
        Rule(x,foot+.026f*h,.33f*frame.w*progress,Gold,.002f);
        Type(frame.x+.93f*frame.w,foot,L10(L"Preparing… Reopen the station to cancel.",L"整备中…回到工作台可取消。",L"準備中… 作業画面で中止できます。"),.018f*h,Mist,.38f*frame.w,1,0,true);
    }
    Type(x,foot+.052f*h,Title(g_cabinMenu.notice,true),.0175f*h,Mist,.88f*frame.w,0,.018f,true);
}
inline void HandleCabinMenuClick(float x,float y)
{
    if(!g_cabinMenu.open)return;
    if(g_cabinMenu.view==CabinMenuView::Room)
    {
        if(CabinRoom::Contains(CabinRoom::ExitBounds(),x,y)){CloseCabinMenu();return;}
        const int tab=CabinRoom::Hit(x,y);if(tab>=0)SelectCabinMenuFunction(tab);return;
    }
    if(IsCabinChartOpen())
    {if(CabinRoom::Contains(CabinRoom::BackBounds(),x,y))ReturnToCabinRoom();return;}
    if(CabinMenuHit(x,y,.635f,.778f,.21f,.045f)){ReturnToCabinRoom();return;}
    if(CabinMenuHit(x,y,.40f,.778f,.21f,.045f)&&HasActiveCabinMenuTransaction())
    {g_cabinMenu.job=CabinMenuJob::None;g_cabinMenu.elapsed=0;++g_cabinMenu.serial;
        g_cabinMenu.notice=CabinMenuText(L"Cancelled. Nothing spent.",L"已取消，未扣除材料。");return;}
    for(int i=0;i<3;++i)if(CabinMenuHit(x,y,.40f+i*.16f,.265f,.145f,.045f)){g_cabinMenu.tab=i;return;}
    if(HasActiveCabinMenuTransaction())return;
    for(int row=0;row<=std::min(10,ActiveCrewCount());++row)
        if(CabinMenuHit(x,y,.13f,.265f+row*.043f,.235f,.036f)){g_cabinMenu.crew=row-1;return;}
    if(g_cabinMenu.tab==0)
    {
        if(CabinMenuHit(x,y,.40f,.45f,.445f,.045f))CabinMenuConfigureCrew(0);
    }
    else if(g_cabinMenu.tab==1&&CabinMenuHit(x,y,.40f,.56f,.445f,.045f))StartCabinMenuJob(CabinMenuJob::PrepareFood);
    else if(g_cabinMenu.tab==2)
    {
        if(CabinMenuHit(x,y,.40f,.455f,.21f,.045f))StartCabinMenuJob(CabinMenuJob::Meal);
        if(CabinMenuHit(x,y,.635f,.455f,.21f,.045f))StartCabinMenuJob(CabinMenuJob::Rest);
    }
}
