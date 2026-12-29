#pragma once
// Keep the existing menu's authoritative hit rectangles, pressed state and
// slider mapping. Most controls can be represented by type and one light.
namespace QuietControls {
using namespace Quiet;
inline std::wstring Label(const char* key){return Title(ThemedHudWideText(key));}
inline void Option(float x,float y,float w,float h,const std::wstring& text,bool active,int kind=0){
    const bool hover=HudPointerOver(x,y,w,h);
    const bool pressed=hover&&OriginalMenuDrawDx11Cpu{}.LeftButtonDown();
    const float center=y+h*.5f+(pressed?.0017f:0);
    const bool centered=kind==1;
    const float height=kind==2?.025f:kind==3?.020f:.0225f;
    const float left=centered?x+w*.5f:x+(kind==2?X(.039f):0);
    const Ink tint=active?Gold:hover?Pearl:Dim(Pearl,.80f);
    const float span=Type(left,center,text,height,tint,w-(kind==2?X(.045f):.005f),centered?.5f:0,
        EN()?.03f:kind==2?.13f:.063f,true);
    if(kind==2){
        if(active||hover)Star(x+X(.010f),center,.025f,hover?Pearl:Gold);
    }else if(hover||active)Rule(left-(centered?span*.5f:0),y+h-.002f,span,Dim(hover?Pearl:Gold,active?.96f:.49f),pressed?.002f:.001f);
}
inline void Slider(float x,float y,float w,const std::wstring& title,float ratio,float value=-1.f){
    const float mx=x+X(.008f)+(w-X(.016f))*Clamp(ratio);
    const float cy=y+.039f;
    const bool over=HudPointerOver(x-X(.046f),y,w+X(.092f),.061f);
    const auto amount=std::to_wstring(int((value<0?ratio:value)*100+.5f))+L" %";
    Type(x,y+.012f,title,.021f,over?Gold:Pearl,w*.7f,0,.055f,true);
    Type(x+w,y+.012f,amount,.019f,over?Pearl:Mist,w*.29f,1,0,true);
    Rule(x,cy,w,Dim(Mist,.33f));
    Rule(x,cy,mx-x,Gold,.0016f);
    Star(mx,cy,over?.026f:.021f,Pearl);
    Type(x-X(.029f),cy,L"−",.024f,over?Pearl:Gold);
    Type(x+w+X(.029f),cy,L"+",.024f,over?Pearl:Gold);
}
struct LanguageRow{
    float x,y,step;
    LanguageRow(){
        OriginalMenuGameFunctionsCpu game;
        x=game.PauseMenuContentLeft()+X(.05f);
        y=game.PauseMenuTop()+.537f;
        step=(game.PauseMenuContentWidth()-X(.10f))/3.f;
    }
    int Hit(float px,float py)const{
        if(py<y||py>y+.048f||px<x||px>=x+step*3.f||step<=0)return -1;
        return std::min(2,int((px-x)/step));
    }
    void Draw()const{
        const wchar_t* names[]={L"English",L"简体中文",L"日本語"};
        for(int i=0;i<3;++i)Option(x+i*step,y,step,.048f,names[i],int(g_gameLanguage)==i,1);
    }
};
inline void Pause(){
    if(!g_game.pauseMenuOpen)return;
    OriginalMenuGameFunctionsCpu game;
    const auto& state=g_game;
    const float x=game.PauseMenuContentLeft(),y=game.PauseMenuTop(),w=game.PauseMenuContentWidth();
    const int tab=state.pauseMenuTab;
    Wash(0,0,1,1,Dim(Depth,.60f));
    Halo(.5f,.449f,1.21f,1.63f,Dim(Indigo,.88f));
    Type(x,y+.044f,L10(L"Paused",L"已暂停",L"一時停止"),.045f,Pearl,w,0,.15f,true);
    static Motion selection;
    const float underline=selection.To(float(tab),.21f);
    const wchar_t* pages[]={L10(L"Game",L"游戏",L"ゲーム"),L10(L"Settings",L"设置",L"設定"),L10(L"Graphics",L"图形",L"グラフィック")};
    for(int i=0;i<3;i++){
        const float col=x+i*.140f;
        const bool hot=HudPointerOver(col,y+.122f,.132f,.046f);
        Type(col,y+.145f,pages[i],.023f,tab==i?Gold:hot?Pearl:Mist,.13f,0,.08f,true);
    }
    Rule(x,y+.175f,w,Dim(Mist,.25f));
    Rule(x+underline*.14f,y+.175f,X(.048f),Gold,.002f);
    if(tab==0){
        Option(x,y+.208f,w,.058f,game.NavalTestFinished()?Label("TEST COMPLETE"):L10(L"Resume",L"继续",L"再開"),!game.NavalTestFinished(),2);
        if(game.NavalTestActive()){
            Option(x,y+.286f,w,.052f,Label("RESTART SAME TEST"),false,2);
            Option(x,y+.354f,w,.052f,Label("RETURN TO SETUP"),false,2);
        }
        Option(x,y+PirateUi::PausePackRow(game.NavalTestActive()),w,.052f,Label("PACK AND CREW"),false,2);
        Option(x,y+PirateUi::PauseExitRow(game.NavalTestActive()),w,.052f,game.DirectGameplaySession()?Label("QUIT GAME"):Label("MAIN MENU"),false,2);
        return;
    }
    if(tab==1){
        const float lx=x+X(.05f),sw=w-X(.10f);
        Slider(lx,y+.202f,sw,L10(L"Master volume",L"主音量",L"マスター音量"),state.masterVolume);
        Slider(lx,y+.279f,sw,L10(L"Music",L"音乐",L"音楽"),state.musicVolume);
        Slider(lx,y+.356f,sw,L10(L"Sea ambience",L"海洋环境音",L"海の環境音"),state.ambientVolume);
        Slider(lx,y+.433f,sw,L10(L"Mouse sensitivity",L"鼠标灵敏度",L"マウス感度"),(state.mouseSensitivity-.45f)/1.55f,state.mouseSensitivity);
        LanguageRow{}.Draw();
        Option(x,y+.638f,.188f,.044f,Label(state.debugFpsVisible?"FPS ON":"FPS OFF"),state.debugFpsVisible);
        Option(x+.21f,y+.638f,.188f,.044f,Label(state.firstPerson?"FIRST PERSON":"THIRD PERSON"),state.firstPerson);
        return;
    }
    auto group=[&](float top,const char* title){
        Type(x,y+top+.007f,Label(title),.017f,Dim(Gold,.85f),w,0,.075f,true);
    };
    group(.194f,game.TownShadowTestOverrideActive()?"TOWN QUALITY - TEST OVERRIDE":"TOWN QUALITY");
    group(.298f,game.CloudTestOverrideActive()?"CLOUD DETAIL - TEST OVERRIDE":"CLOUD DETAIL");
    group(.402f,game.ReflectionTestOverride()?"REFLECTION DETAIL - TEST OVERRIDE":"REFLECTION DETAIL");
    group(.506f,"WATER DETAIL");
    const char* quality[]={"HIGH","BALANCED","PERFORMANCE"};
    const char* cloud[]={"FOLLOW","FULL","SOFT","SOFTER"};
    const char* reflection[]={"ORIGINAL","1440X810","960X540"};
    const int values[]={-1,0,2,3};
    for(int i=0;i<3;i++){
        Option(x+i*.14f,y+.22f,.132f,.046f,Label(quality[i]),game.TownShadowRequestedQuality()==i);
        Option(x+i*.14f,y+.428f,.132f,.046f,Label(reflection[i]),!game.ReflectionTestOverride()&&state.townReflectionPrecision==i);
    }
    for(int i=0;i<4;i++){
        Option(x+i*.106f,y+.324f,.098f,.046f,Label(cloud[i]),!game.CloudTestOverrideActive()&&state.townCloudPrecision==values[i]);
        Option(x+i*.106f,y+.532f,.098f,.046f,i==3?L10(L"Low",L"低",L"低品質"):Label(i==2?"MED":game.WaterQualityName(i-1)),state.townWaterQuality==i-1);
    }
    const bool failed=!strcmp(game.SettingsStorageStatus(),"write_failed")||!strcmp(game.SettingsStorageStatus(),"invalid_path_or_value");
    Type(x,y+.618f,game.CaptureConflict()?Label("CAPTURE IN PROGRESS - SETTINGS LOCKED"):
        L10(L"Lower detail improves performance on land.",L"降低细节可提升城镇内的流畅度。",L"描画品質を下げると、街中での動作が軽くなります。"),.018f,Mist,w,0,0,true);
    Type(x,y+.665f,Label(failed?"COULD NOT SAVE SETTINGS":game.TownGameplayTestActive()?"TEMPORARY TEST SETTINGS":"SETTINGS SAVE AUTOMATICALLY"),
        .018f,failed?Rust:Gold,w,0,.012f,true);
}
inline void Setup(){
    OriginalNavalSetupGame85duCpu game;
    QuietMenu::Painting();
    Wash(0,0,1,1,Dim(Depth,.58f));
    Halo(.5f,.49f,1.35f,1.48f,Dim(Depth,.71f));
    Type(.18f,.105f,L10(L"Custom Battle",L"自定义海战",L"海戦設定"),.044f,Pearl,.41f,0,.125f,true);
    const auto count=[&](float x,const char* key,int value){
        Type(x,.149f,Label(key)+L"    "+std::to_wstring(value),.0175f,Mist,.18f,0,.012f,true);
    };
    if(game.BoardingGuide()){
        count(.18f,"CREW",game.CrewCount());
        count(.37f,"ENEMY SHIPS",game.EnemyCount());
        count(.56f,"GUARDS",game.EnemyGuards());
    }else count(.18f,"INITIAL BREACHES",game.InitialBreaches());
    for(int i=0;i<game.PresetCount();i++)
        Option(game.PresetX(i),.18f,game.PresetWidth(),.044f,Label(game.PresetLabel(i)),false,1);
    const wchar_t* sections[]={L10(L"Captain & Crew",L"船长与船员",L"船長と船員"),L10(L"Ships & Equipment",L"船只与装备",L"船と装備"),
        L10(L"Sea Conditions",L"海况与调试",L"海況と調整"),L10(L"Boarding",L"接舷与舰队",L"乗り込みと船団")};
    for(int i=0;i<game.PageCount();++i)
        Option(.18f+.165f*i,.245f,.155f,.044f,sections[i],game.Page()==i,1);
    for(int i=0;i<game.PageRows();i++){
        const int index=game.Page()*8+i;
        const float y=.315f+i*.062f;
        const bool chosen=i==game.Selection();
        const bool hover=HudPointerOver(.175f,y-.007f,.65f,.052f);
        if(chosen||hover)Star(.168f,y+.018f,.021f,chosen?Gold:Mist);
        Type(.19f,y+.018f,Label(game.FieldLabel(index)),.0215f,chosen?Gold:Pearl,.284f,0,.03f,true);
        Type(.49f,y+.018f,Label(game.FieldValue(index)),.0215f,chosen?Pearl:Mist,.209f,0,.02f,true);
        Rule(.19f,y+.047f,.62f,Dim(Mist,.16f));
        Option(.73f,y-.003f,.036f,.038f,L"−",false,1);
        Option(.78f,y-.003f,.036f,.038f,L"+",false,1);
    }
    Type(.5f,.837f,L10(L"W   Warships     B   Boarding     Arrows   Adjust     Tab   Page     Enter   Start",
        L"W   战船     B   接舷     方向键   调整     Tab   换页     Enter   开始",
        L"W   軍艦     B   乗り込み     矢印   調整     Tab   ページ切替     Enter   開始"),.0175f,Mist,.64f,.5f,.015f,true);
    Option(.18f,.86f,.25f,.052f,Label("MAIN MENU"),false,1);
    Option(.55f,.86f,.27f,.052f,L10(L"Set sail",L"开始海战",L"海戦開始"),true,1);
}
} // namespace QuietControls
