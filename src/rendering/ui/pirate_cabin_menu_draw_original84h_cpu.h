#pragma once
#include "pirate_cabin_room_original84h_cpu.h"
#include "pirate_render_inventory_item_original_cpu.h"
// Complete literal original Room/Service/Chart order, not a reduced replacement UI.
namespace PirateCabinMenuOriginal84hCpu
{
template<class DrawSink>
inline void CabinMenuButton(DrawSink& draw,float x,float y,float w,const wchar_t* label,bool enabled,bool selected=false)
{
    using P=PirateRender::OriginalInventoryPaletteCpu;
    const bool hover=enabled&&CabinRoom::Contains({x,y,w,.045f},g_cabinMenu.pointerX,g_cabinMenu.pointerY);
    PirateUi::FolioButtonFace(draw,x,y,w,.045f,selected,hover,false,P::Panel);
    const auto ink=selected||hover?P::Gold:(enabled?P::Reload:P::BrassDim);
    const float measure=draw.UnicodeHudLineWidthCached(label,.0019f,ink);
    const float size=.0019f*std::min(1.f,(w-.024f)/std::max(measure,.0001f));
    draw.DrawUnicodeHudLineCached(x+.012f,y+.009f,label,size,ink);
}
template<class DrawSink>
inline void CabinRoomText(DrawSink& draw,float x,float y,float width,const wchar_t* text,float size,PirateRender::OriginalInventoryPaletteCpu color)
{
    const float measured=draw.UnicodeHudLineWidthCached(text,size,color);
    draw.DrawUnicodeHudLineCached(x,y,text,size*std::min(1.0f,width/std::max(measured,.0001f)),color);
}
template<class DrawSink>
void CabinBackButton(DrawSink& draw,float x,float y,float w)
{
    using P=PirateRender::OriginalInventoryPaletteCpu;
    const bool hover=CabinRoom::Contains({x,y,w,.045f},g_cabinMenu.pointerX,g_cabinMenu.pointerY);
    PirateUi::FolioButtonFace(draw,x,y,w,.045f,false,hover,false,P::Panel);
    draw.ControlHints(x+.012f,y+.0225f,w-.024f,.024f,{{"ESC","BACK TO CABIN"}});
}
template<class DrawSink>
inline void DrawCabinServices(DrawSink& draw)
{
    draw.DrawHudQuad(PirateRender::OriginalInventoryPaletteCpu::Dark,0,0,1,1,.72f);
    draw.DrawHudQuad(PirateRender::OriginalInventoryPaletteCpu::Dark,0,0,1,1,.38f);
    using P=PirateRender::OriginalInventoryPaletteCpu;
    CabinRoomText(draw,.13f,.110f,.49f,
        CabinMenuText(L"CAPTAIN'S CABIN  /  PREPARATIONS",L"船长室  /  船员与整备"),.00335f,P::Reload);
    draw.DrawHudQuad(P::BrassDim,.13f,.185f,.716f,.0012f,.34f);
    wchar_t line[220]{};
    std::swprintf(line,std::size(line),CabinMenuText(L"Fish %d   Food %d   Supplies %d",L"鱼 %d    食物 %d    材料 %d"),
        g_game.ship.fish,g_game.ship.food,g_game.shipMaterials);
    CabinRoomText(draw,.61f,.126f,.237f,line,.00163f,P::Reload);
    draw.DrawUnicodeHudLineCached(.13f,.220f,CabinMenuText(L"SELECT A PERSON",L"选择整备对象"),.00168f,P::BrassDim);
    const bool busy=HasActiveCabinMenuTransaction();
    const int personCount=1+std::min(10,ActiveCrewCount());
    PirateUi::FolioRound(draw,P::Dark,.122f,.255f,.252f,.013f+personCount*.043f,.020f,.28f);
    for(int row=0;row<personCount;++row)
    {
        const int i=row-1;const auto name=i<0?std::wstring(CabinMenuText(L"CAPTAIN",L"船长")):
            ThemedHudWideText(g_game.crewMembers[i].name[0]?g_game.crewMembers[i].name:"MATE");
        const float y=.265f+row*.043f;
        const bool selected=g_cabinMenu.crew==i;
        const bool hover=!busy&&CabinRoom::Contains({.13f,y,.235f,.036f},g_cabinMenu.pointerX,g_cabinMenu.pointerY);
        if(selected||hover)PirateUi::FolioRound(draw,P::KeyActive,.13f,y,.235f,.036f,.009f,selected?.95f:.55f);
        CabinRoomText(draw,.142f,y+.006f,.210f,name.c_str(),.00170f,selected?P::Reload:P::BrassDim);
    }
    const wchar_t* tabs[]={CabinMenuText(L"CREW",L"船员配置"),CabinMenuText(L"MAKE FOOD",L"制作"),CabinMenuText(L"REST & MEAL",L"休息整备")};
    for(int i=0;i<3;++i){
        const float x=.40f+i*.16f;
        const bool selected=g_cabinMenu.tab==i;
        CabinRoomText(draw,x+.006f,.271f,.133f,tabs[i],.00184f,selected?P::Reload:P::BrassDim);
        if(selected){
            const float textWidth=draw.UnicodeHudLineWidthCached(tabs[i],.00184f,P::Reload);
            PirateUi::FolioRound(draw,P::Gold,x+.006f,.303f,std::min(.133f,textWidth),.0026f,.0013f);
        }
    }
    const int person=g_cabinMenu.crew;
    const CrewMember* member=person>=0&&person<ActiveCrewCount()?&g_game.crewMembers[person]:nullptr;
    const auto name=member?ThemedHudWideText(member->name[0]?member->name:"MATE"):std::wstring(CabinMenuText(L"CAPTAIN",L"船长"));
    CabinRoomText(draw,.40f,.329f,.447f,name.c_str(),.00235f,P::Reload);
    std::swprintf(line,std::size(line),CabinMenuText(L"HP %d/%d  Fed %d%%  Morale %d%%  %ls %d%%",L"生命 %d/%d  饱食 %d%%  士气 %d%%  %ls %d%%"),
        member?member->health:g_game.playerHealth,member?member->maxHealth:g_game.playerMaxHealth,
        static_cast<int>(100*(member?member->hunger:g_game.playerHunger)),static_cast<int>(std::lround(100*(member?member->morale:EffectivePlayerMorale()))),
        member?CabinMenuText(L"Fatigue",L"疲劳"):CabinMenuText(L"Stamina",L"体力"),
        static_cast<int>(100*(member?member->fatigue:g_game.stamina)));
    CabinRoomText(draw,.40f,.376f,.446f,line,.00165f,P::Reload);
    const auto* unavailable=CabinMenuCrewUnavailable(person);
    if(unavailable)draw.DrawUnicodeHudLineCached(.40f,.409f,unavailable,.00145f,P::Enemy);
    if(g_cabinMenu.tab==0)
    {
        if(!member)draw.DrawUnicodeHudLineCached(.40f,.47f,CabinMenuText(L"Select a crew member to change duty.",L"选择左侧船员，调整岗位。"),.00162f,P::Reload);
        else
        {
            const auto work=ThemedHudWideText(WorkPriorityName(member->workPriority));
            std::swprintf(line,std::size(line),CabinMenuText(L"Duty: %ls  / change",L"优先岗位：%ls  / 切换"),work.c_str());
            CabinMenuButton(draw,.40f,.45f,.445f,line,!busy&&!unavailable);
            const auto& equipment=g_game.crewEquipment[person];
            const int items[]={equipment.melee,equipment.ranged};
            const wchar_t* slots[]={CabinMenuText(L"Melee",L"近战"),CabinMenuText(L"Ranged",L"远程"),CabinMenuText(L"Charm/book",L"饰品／书籍")};
            for(int i=0;i<2;++i)
            {
                const auto item=IsValidItemIndex(items[i])?ThemedHudWideText(Item(items[i]).name):std::wstring(CabinMenuText(L"None",L"无"));
                std::swprintf(line,std::size(line),L"%ls  ·  %ls",slots[i],item.c_str());
                draw.DrawUnicodeHudLineCached(.40f,.514f+i*.060f,line,.00150f,P::Reload);
            }
            draw.DrawUnicodeHudLineCached(.40f,.703f,CabinMenuText(L"Profession weapons are fixed.",L"船员使用固定的职业武器。"),.00143f,P::BrassDim);
        }
    }
    else if(g_cabinMenu.tab==1)
    {
        draw.DrawUnicodeHudLineCached(.40f,.455f,CabinMenuText(L"PREPARE A RATION",L"制作船上食物"),.00155f,PirateRender::OriginalInventoryPaletteCpu::Gold);
        draw.DrawUnicodeHudLineCached(.40f,.50f,CabinMenuText(L"1 fish → 1 food   /   1.6 seconds",L"1 条鱼 → 1 份食物   /   1.6 秒"),.0012f,PirateRender::OriginalInventoryPaletteCpu::Reload);
        const auto* reason=CabinMenuJobUnavailable(CabinMenuJob::PrepareFood,person);
        CabinMenuButton(draw,.40f,.56f,.445f,CabinMenuText(L"PREPARE ONE",L"制作一份"),!busy&&!reason);
        draw.DrawUnicodeHudLineCached(.40f,.629f,reason?reason:CabinMenuText(L"Uses the existing ship galley recipe and food account.",L"沿用现有厨房配方，完成后进入船上食物库存。"),.0010f,reason?PirateRender::OriginalInventoryPaletteCpu::Enemy:PirateRender::OriginalInventoryPaletteCpu::Reload);
    }
    else
    {
        const auto* mealReason=CabinMenuJobUnavailable(CabinMenuJob::Meal,person);
        const auto* restReason=CabinMenuJobUnavailable(CabinMenuJob::Rest,person);
        CabinMenuButton(draw,.40f,.455f,.21f,CabinMenuText(L"MEAL  -1 FOOD",L"用餐  −1 食物"),!busy&&!mealReason);
        CabinMenuButton(draw,.635f,.455f,.21f,CabinMenuText(L"REST",L"休息"),!busy&&!restReason);
        draw.DrawUnicodeHudLineCached(.40f,.529f,CabinMenuText(L"Meal: +48% fed; uses existing food effects. 0.7 s.",L"用餐：饱食 +48%，沿用现有食物效果；0.7 秒。"),.00150f,P::Reload);
        draw.DrawUnicodeHudLineCached(.40f,.574f,member?CabinMenuText(L"Rest: -36% fatigue, +4% morale. 1.4 s.",L"船员休息：疲劳 −36%，士气 +4%；1.4 秒。"):
            CabinMenuText(L"Rest: +35% stamina, +8% morale. 1.4 s.",L"船长休息：体力 +35%，士气 +8%；1.4 秒。"),.00150f,P::Reload);
        draw.DrawUnicodeHudLineCached(.40f,.62f,CabinMenuText(L"Rest does not revive crew or replace casualty recovery.",L"休息不会复活船员，也不替代重伤归镇恢复。"),.00150f,P::Reload);
        if(mealReason)draw.DrawUnicodeHudLineCached(.40f,.66f,mealReason,.00149f,P::Enemy);
        else if(restReason)draw.DrawUnicodeHudLineCached(.40f,.66f,restReason,.00150f,P::Reload);
    }
    if(busy)
    {
        draw.DrawHudProgressBar(PirateRender::OriginalInventoryPaletteCpu::GridDisabled,PirateRender::OriginalInventoryPaletteCpu::Crew,.40f,.751f,.445f,.012f,
            Clamp01(g_cabinMenu.elapsed/CabinMenuJobDuration(g_cabinMenu.job)));
        CabinMenuButton(draw,.40f,.778f,.21f,CabinMenuText(L"CANCEL WORK",L"取消当前操作"),true);
    }
    CabinBackButton(draw,.635f,.778f,.21f);
    const wchar_t* notice=g_cabinMenu.notice.empty()
        ?CabinMenuText(L"Anchored management. World paused while this menu is open.",L"停泊整备中，航行已暂停。"):g_cabinMenu.notice.c_str();
    CabinRoomText(draw,.13f,.850f,.715f,notice,.00156f,P::BrassDim);
}
template<class DrawSink>
inline void DrawCabinMenu(DrawSink& draw)
{
    draw.DrawRoomOriginal84h();
    if(g_cabinMenu.view==CabinMenuView::Service){DrawCabinServices(draw);return;}
    if(IsCabinChartOpen())
    {
        draw.DrawWorldMapOverlayInLayout(kWorldMapFullHudLayout,true);
        const auto back=CabinRoom::BackBounds();
        CabinBackButton(draw,back.x,back.y,back.w);
        return;
    }
    const auto frame=CabinRoom::Layout();
    
    CabinRoomText(draw,frame.x+.03f*frame.w,frame.y+.012f*frame.h,.54f*frame.w,
        CabinMenuText(L"CAPTAIN'S CABIN",L"船长室"),.0029f*frame.h,PirateRender::OriginalInventoryPaletteCpu::Gold);
    CabinRoomText(draw,frame.x+.03f*frame.w,frame.y+.063f*frame.h,.64f*frame.w,
        CabinMenuText(L"Chart the voyage. Assign the crew. Prepare for sea.",L"海图、船员岗位、制作与休整 · 点击房间内的区域"),.00150f*frame.h,PirateRender::OriginalInventoryPaletteCpu::Reload);
    const auto exit=CabinRoom::ExitBounds();
    draw.ControlHints(exit.x+.009f*frame.w,exit.y+exit.h*.5f,exit.w-.018f*frame.w,
        .025f,{{"ESC","LEAVE CABIN"}});
    const int hovered=CabinRoom::Hit(g_cabinMenu.pointerX,g_cabinMenu.pointerY);
    for(const auto& place:CabinRoom::places)
    {
        const auto label=CabinRoom::LabelBounds(place);
        const bool pointerHere=CabinRoom::Contains(label,g_cabinMenu.pointerX,g_cabinMenu.pointerY)||
            CabinRoom::Contains(CabinRoom::Bounds(place.center,place.half),g_cabinMenu.pointerX,g_cabinMenu.pointerY);
        const bool selected=hovered==place.tab&&pointerHere;
        if(place.alternate&&!selected)continue;
        using P=PirateRender::OriginalInventoryPaletteCpu;
        const char* keys[]={"1","2","3","4"};
        const char* key=place.alternate?"":keys[place.tab];
        const float inset=.006f*frame.w,height=.026f*frame.h;
        const float textWidth=draw.HudTextWidth(place.caption,height*.82f/9.45f)+
            (place.alternate?0.f:draw.HudXFromY(height*1.26f));
        const float width=std::min(label.w,textWidth+2*inset);
        const float x=label.x+(label.w-width)*.5f;
        PirateUi::FolioRound(draw,P::Dark,x,label.y+.002f*frame.h,width,label.h-.004f*frame.h,
            .009f*frame.h,selected?.95f:.76f);
        draw.ControlHints(x+inset,label.y+label.h*.5f,width-2*inset,height,{{key,place.caption}},true);
    }
    
    wchar_t supplies[128]{};
    std::swprintf(supplies,std::size(supplies),CabinMenuText(L"Food %d   Fish %d   Supplies %d",L"食物 %d    鱼 %d    材料 %d"),
        g_game.ship.food,g_game.ship.fish,g_game.shipMaterials);
    CabinRoomText(draw,frame.x+.03f*frame.w,frame.y+.894f*frame.h,.55f*frame.w,supplies,.00168f*frame.h,PirateRender::OriginalInventoryPaletteCpu::Reload);
    if(HasActiveCabinMenuTransaction())
    {
        draw.DrawHudProgressBar(PirateRender::OriginalInventoryPaletteCpu::GridDisabled,PirateRender::OriginalInventoryPaletteCpu::Crew,frame.x+.03f*frame.w,frame.y+.925f*frame.h,.5f*frame.w,.01f*frame.h,
            Clamp01(g_cabinMenu.elapsed/CabinMenuJobDuration(g_cabinMenu.job)));
        CabinRoomText(draw,frame.x+.59f*frame.w,frame.y+.911f*frame.h,.36f*frame.w,
            CabinMenuText(L"Preparing... Reopen the station to cancel.",L"整备中…回到功能面板可取消。"),.0010f*frame.h,PirateRender::OriginalInventoryPaletteCpu::Gold);
    }
    CabinRoomText(draw,frame.x+.03f*frame.w,frame.y+.955f*frame.h,.92f*frame.w,g_cabinMenu.notice.c_str(),.00138f*frame.h,PirateRender::OriginalInventoryPaletteCpu::Reload);
}
}
