#pragma once

#include <array>
#include <cmath>
#include "gameplay/creatures/colossus/pirate_colossus_form_wheel_state.h"

// Include after the sea/sky form implementations and the shared HUD helpers.
namespace PirateColossusFormWheel::Hud
{
inline const wchar_t* Text(const wchar_t* english,const wchar_t* chinese,const wchar_t* japanese)
{
    switch(g_gameLanguage)
    {
    case GameLanguage::SimplifiedChinese:return chinese;
    case GameLanguage::Japanese:return japanese;
    default:return english;
    }
}

inline const wchar_t* Name(Form form)
{
    switch(form)
    {
    case Form::Leviathan:return Text(L"LEVIATHAN",L"海渊巨像",L"海淵の巨像");
    case Form::SkyRavager:return Text(L"SKY RAVAGER",L"云潜者",L"雲を潜る者");
    default:return Text(L"CAPTAIN",L"船长",L"船長");
    }
}

inline Form CurrentForm()
{
    if(PirateSkyRavager::OwnsPlayer())return Form::SkyRavager;
    if(PirateColossusTest::OwnsPlayer())return Form::Leviathan;
    return Form::Captain;
}

inline void Centered(float x,float y,const wchar_t* text,float size,const RenderMesh& color,
    float maxHeightUnits)
{
    const bool display=size>=.0022f;
    const auto ink=(&color==&g_hudGoldMesh)?SaltwakeHud::textGold:
        (&color==&g_hudCrewMesh?SaltwakeHud::textSea:SaltwakeHud::textBone);
    Quiet::Type(x,y+size*4.6f,Quiet::Title(text),size*10.4f,ink,HudXFromY(maxHeightUnits),.5f,display?.084f:.04f,true);
}

}

void DrawColossusFormWheel()
{
    using namespace PirateColossusFormWheel;
    if(!open||g_game.flow!=GameFlow::Playing||g_game.pauseMenuOpen||
        g_renderer.width==0||g_renderer.height==0)return;
    const Form current=Hud::CurrentForm();
    const int chapter=PiratePrologue::Active()?PiratePrologue::Stage():-1;
    const bool atSea=chapter==7, takingFlight=chapter==8;
    Quiet::Wash(0,0,1,1,Quiet::Dim(Quiet::Depth,.68f));
    Quiet::Halo(.5f,.5f,Quiet::X(1.26f),1.26f,Quiet::Dim(Quiet::Depth,.78f));
    Quiet::Rose(OuterRadius,.74f);
    static Quiet::Motion focus[FormCount];
    for(int index=0;index<FormCount;++index){
        const float angle=SectorCenter(index);
        const float a=focus[index].To(hovered==index?1.f:0.f,.14f);
        Quiet::Star(.5f+Quiet::X(sinf(angle)*OuterRadius),.5f-cosf(angle)*OuterRadius,.022f+.025f*a,Quiet::Gold);
        if(a>0)Quiet::Halo(.5f+Quiet::X(sinf(angle)*LabelRadius),.5f-cosf(angle)*LabelRadius,Quiet::X(.295f),.22f,Quiet::Dim(Quiet::Gold,.17f*a));
    }
    const auto title=atSea && current!=Form::Leviathan
        ?Hud::Text(L"Choose Leviathan",L"选择海渊巨像",L"海淵の巨像を選択")
        :takingFlight && current!=Form::SkyRavager
        ?Hud::Text(L"Choose Sky Ravager",L"选择云潜者",L"雲を潜る者を選択")
        :Hud::Text(L"COLOSSUS FORMS",L"选择巨像形态",L"巨像の形態を選択");
    Hud::Centered(.5f,.162f,title,
        .00325f,g_hudGoldMesh,.66f);
    for(int index=0;index<FormCount;++index)
    {
        const Form form=Form(index);
        const float angle=SectorCenter(index);
        const float x=.5f+HudXFromY(std::sin(angle)*LabelRadius);
        const float y=.5f-std::cos(angle)*LabelRadius;
        const bool locked=atSea && form==Form::SkyRavager;
        const bool target=(atSea && form==Form::Leviathan) || (takingFlight && form==Form::SkyRavager);
        const auto& color=(!locked && (hovered==index || (target && current!=form)))?
            g_hudGoldMesh:(form==current?g_hudCrewMesh:g_hudReloadMesh);
        const auto emblem=form==Form::Captain?SaltwakeHud::Mark::Captain:
            form==Form::Leviathan?SaltwakeHud::Mark::Leviathan:SaltwakeHud::Mark::Sky;
        SaltwakeHud::Emblem(emblem,x,y-(form==Form::Captain?.051f:.074f),form==Form::Captain?.059f:.082f);
        Hud::Centered(x,y-.029f,Hud::Name(form),.00229f,color,.226f);
        const wchar_t* subtitle=nullptr;
        if(form==Form::Captain)
            subtitle=Hud::Text(L"RETURN TO SHIP",L"返回船只",L"船に戻る");
        else if(form==Form::Leviathan)
            subtitle=PirateColossusTest::Model::lengthIndex==1
                ?Hud::Text(L"SEA · 150 M",L"海洋 · 150 米",L"海洋 · 150 m")
                :Hud::Text(L"SEA · 110 M",L"海洋 · 110 米",L"海洋 · 110 m");
        else subtitle=Hud::Text(L"SKY · 50 M",L"天空 · 50 米",L"天空 · 50 m");
        Hud::Centered(x,y+.002f,subtitle,.00164f,g_hudReloadMesh,.22f);
        if(locked)
            Hud::Centered(x,y+.029f,Hud::Text(L"LOCKED",L"尚未觉醒",L"未覚醒"),
                .00142f,g_hudReloadMesh,.18f);
        else if(form==current)
            Hud::Centered(x,y+.029f,Hud::Text(L"CURRENT",L"当前形态",L"現在の形態"),
                .00142f,g_hudCrewMesh,.18f);
        else if(index==hovered || target)
            Hud::Centered(x,y+.029f,Hud::Text(L"SELECT",L"点击切换",L"クリックで切替"),
                .00142f,g_hudGoldMesh,.18f);
    }
    Quiet::Type(.5f,.476f,L"G",.031f,Quiet::Gold);
    Hud::Centered(.5f,.509f,Hud::Text(L"FORMS",L"形态",L"形態"),.00145f,g_hudReloadMesh,.12f);
    DrawControlHints(.21f,.797f,.58f,.028f,{{"LMB","CONFIRM FORM"},{"G/ESC","CLOSE"}},true);
}
