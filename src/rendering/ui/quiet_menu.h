#pragma once
#include "app/pirate_development_menu_policy.h"
namespace QuietMenu {
using namespace Quiet;
enum class Page{Home,Gallery,Settings,Music};
enum class Action{New,Gallery,Settings,Quit,Prologue,Demo,Duel,Naval,Transform,Encounter,Town,
    English,Chinese,Japanese,Music,Previous,Pause,Next,Volume,Back,None};
struct Row { Action action; const wchar_t* en; const wchar_t* zh; const wchar_t* ja; wchar_t key=0; };
inline const Row home[]={
    {Action::New,L"New Voyage",L"新的航程",L"新たな航海"},
    {Action::Gallery,L"Demos & Challenges",L"演示与挑战",L"デモと挑戦"},
    {Action::Settings,L"Settings",L"设置",L"設定"},
    {Action::Quit,L"Quit Game",L"退出游戏",L"ゲーム終了"}};
inline const Row back={Action::Back,L"Back",L"返回",L"戻る"};
inline const Row gallery[]={
    {Action::Prologue,L"Play Prologue",L"序章",L"序章を遊ぶ",L'P'},
    {Action::Demo,L"Watch Prologue",L"自动演示",L"デモを観る",L'O'},
    {Action::Duel,L"Tidebreak",L"破潮海战",L"海戦「破潮」",L'B'},
    {Action::Naval,L"Custom Battle",L"自定义海战",L"海戦設定",L'E'},
    {Action::Transform,L"Colossus",L"巨像变身",L"巨像に変身",L'L'},
    {Action::Encounter,L"Colossus Encounter",L"巨像遭遇战",L"巨像との遭遇"},
    {Action::Town,L"Town",L"港镇",L"港町",L'G'},back};
inline const Row settings[]={
    {Action::English,L"English",L"English",L"English"},
    {Action::Chinese,L"简体中文",L"简体中文",L"简体中文"},
    {Action::Japanese,L"日本語",L"日本語",L"日本語"},
    {Action::Music,L"Music",L"音乐",L"音楽"},back};
inline const Row music[]={
    {Action::Previous,L"Previous Track",L"上一曲",L"前の曲"},
    {Action::Pause,L"Pause",L"暂停播放",L"一時停止"},
    {Action::Next,L"Next Track",L"下一曲",L"次の曲"},
    {Action::Volume,L"Volume",L"音量",L"音量"},back};
inline Page page=Page::Home;
inline int index=0;
inline float changed=-1,focus=-1;
inline Motion cursor,levels[8];
inline int Count(){
    switch(page){case Page::Home:return 4;case Page::Gallery:return kShowTownTestMenuEntry?8:7;default:return 5;}
}
inline const Row& Entry(int i){
    if(page!=Page::Home&&i==Count()-1)return back;
    return page==Page::Home?home[i]:page==Page::Gallery?gallery[i]:page==Page::Music?music[i]:settings[i];
}
inline void Open(Page next,int choice=0){
    page=next;changed=focus=Now();index=std::clamp(choice,0,Count()-1);
    cursor=Motion{};for(auto& level:levels)level=Motion{};
}
inline void Return(){
    if(page==Page::Music)Open(Page::Settings,3);
    else Open(Page::Home,page==Page::Gallery?1:2);
}
inline float Axis(){return .79f-std::clamp((H()/W()-.61f)*.19f,0.f,.070f);}
inline float First(){return page==Page::Gallery?.376f:page==Page::Music?.401f:.427f;}
inline float Step(){return page==Page::Gallery?.059f:.065f;}
inline float Y(int i){return First()+Step()*i;}
inline float Left(){return Axis()-X(EN()?.083f:.047f);}
inline float VolLeft(){return Left()+X(EN()?.116f:.095f);}
inline float VolWidth(){return std::min(X(.124f),.955f-VolLeft());}
inline int Hit(float x,float y){
    int i=int(floorf((y-First())/Step()+.5f));
    return i>=0&&i<Count()&&x>=Left()-X(.084f)&&x<=std::min(.99f,Left()+X(.29f))?i:-1;
}
inline void Select(int i){
    if(i<0||i>=Count()||index==i)return;
    index=i;focus=Now();
}
inline bool Language(Action act){
    return (act==Action::English&&EN())||(act==Action::Chinese&&ZH())||(act==Action::Japanese&&JA());
}
inline void Painting(){
    if(!DrawTitlePaintings())DrawAnimatedMenuBackground(0.f);
    // Keep the painted highlights at left untouched.
    Edge(.35f,0,.65f,1,Dim(Depth,.47f));
}
inline void Draw(){
    Painting();
    const float now=Now(),axis=Axis(),left=Left();
    const float appear=Ease((now-changed)/.24f);
    if(page==Page::Home){
        Type(axis,.252f,L10(L"PIRATE",L"海盗",L"海賊"),EN()?.066f:.079f,Dim(Pearl,appear),.322f,.5f,EN()?.14f:.82f,true);
        Type(axis,.324f,EN()?L"D X":L"PIRATE  DX",.0225f,Dim(Gold,appear*.88f),.266f,.5f,EN()?.42f:.72f,true);
    }else{
        const auto title=page==Page::Music?L10(L"Music",L"音乐",L"音楽"):page==Page::Gallery?
            L10(L"Demos & Challenges",L"演示与挑战",L"デモと挑戦"):L10(L"Settings",L"设置",L"設定");
        Type(axis,.236f,title,.043f,Dim(Pearl,appear),std::min(.34f,1.92f-2*axis),.5f,EN()?.045f:.26f,true);
        if(page==Page::Music){
            const char* name=MusicTrackDisplayName(g_audio.currentMusicTrack);
            if(name)Type(axis,.307f,ThemedHudWideText(name),.019f,Dim(Gold,appear),.29f,.5f,.02f,true);
        }else Rule(axis-X(.038f),.304f,X(.076f),Dim(Gold,.64f*appear));
    }
    const float sy=cursor.To(Y(index),.158f);
    const float flash=1-Ease((now-focus)/.35f);
    Star(left-X(.067f),sy,.026f+.007f*flash,Dim(Pearl,appear));
    Rule(left-X(.039f),sy,X(.020f+.007f*flash),Dim(Gold,appear));
    for(int i=0;i<Count();++i){
        const auto& row=Entry(i);
        auto text=L10(row.en,row.zh,row.ja);
        if(row.action==Action::Pause&&g_audio.menuMusicPaused)text=L10(L"Resume",L"继续播放",L"再生");
        const float v=levels[i].To(i==index?1.f:0.f,.18f);
        const float opacity=Ease((now-changed-.016f*i)/.225f);
        const float y=Y(i),x=left+X(.006f*v+.011f*(1-opacity));
        const bool main=page==Page::Home;
        const auto col=Mix(row.action==Action::Back?Gold:Dim(Pearl,.82f),Pearl,v);
        const float space=std::min(X(.274f),.938f-x);
        const float run=Type(x,y,text,main?.0275f:.024f,Dim(col,opacity),space,0,
            EN()||row.action==Action::English?.045f:main?.29f:.19f,true);
        if(Language(row.action)) Star(x+run+X(.03f),y,.017f,Dim(Gold,opacity));
        if(row.key)Type(std::min(.948f,left+X(.301f)),y,std::wstring(1,row.key),.0175f,Dim(Gold,opacity*(.62f+.38f*v)),.032f);
        if(row.action==Action::Volume){
            const float volume=Clamp(g_game.musicVolume);
            Rule(VolLeft(),y,VolWidth(),Dim(Mist,.4f*opacity));
            Rule(VolLeft(),y,VolWidth()*volume,Dim(Gold,opacity),.002f);
            Star(VolLeft()+VolWidth()*volume,y,.020f,Dim(Pearl,opacity));
        }
    }
}
inline void Loading(float progress){
    Painting();
    progress=Clamp(progress);
    const float axis=Axis(),width=std::min(.236f,X(.310f)),left=axis-width*.5f;
    Type(axis,.559f,PirateLoadingScreen::Status(int(g_gameLanguage),progress),.022f,Pearl,width,.5f,EN()?.05f:.17f,true);
    Rule(left,.608f,width,Dim(Mist,.41f));
    Rule(left,.608f,width*progress,Gold,.0015f);
    Star(left+width*progress,.608f,.023f,Pearl);
}
}
