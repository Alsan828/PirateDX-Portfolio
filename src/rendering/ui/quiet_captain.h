#pragma once
namespace QuietCaptain {
using namespace Quiet;
using Book=OriginalCharacterBookGame82x;
using Draw=OriginalCharacterBookDrawDx11Cpu82x;
inline void Scene(int page,int choice,float strength){
    const float w=.765f;
    const float full=w*W()/(H()*1.5f);
    const float du=.249f*std::min(1.f,full);
    const float dv=.249f*std::min(1.f,1.f/full);
    const float x=(choice+.5f)*.25f,y=page*.25f+.0005f+(.249f-dv)*.31f;
    PirateRoundedPanel::Draw(g_saltwakeStories.Get(),1-w,0,w,1,0,{x-du*.5f,y,x+du*.5f,y+dv},
        {.95f,.93f,.91f,strength});
}
inline void Chapter(int step){
    constexpr const char* titles[]{"APPEARANCE","ORIGIN","AMBITION","BELIEF","KEEPSAKE"};
    const float x=.052f,y=.072f;
    Type(x,y,ThemedHudWideText(titles[step]),.019f,Gold,.18f,0,.14f,true);
    for(int i=0;i<5;++i){
        const float u=.266f+i*.018f;
        if(i==step)Star(u,y,.021f,Pearl);
        else Rule(u-.0045f,y,.009f,i<step?Gold:Dim(Mist,.44f));
    }
}
inline void Action(PirateUi::Rect rect,const char* key,bool forward,bool enabled){
    const bool hover=enabled&&HudPointerOver(rect.x,rect.y,rect.w,rect.h);
    static Motion motions[2];
    const float hot=motions[int(forward)].To(float(hover));
    const float x=rect.x+(forward?rect.w-.018f:.018f),y=rect.y+rect.h*.5f;
    const auto col=enabled?Mix(forward?Pearl:Mist,Gold,hot):Dim(Mist,.52f);
    const auto label=Title(ThemedHudWideText(key));
    const float len=Type(x,y,label,.023f,col,rect.w-.026f,forward?1.f:0.f,EN()?.06f:.16f,true);
    if(forward&&enabled)Star(x-len-X(.033f+hot*.009f),y,.023f+.003f*hot,Gold);
    Rule(x-(forward?len:0),y+.027f,len*hot,Dim(Gold,hot));
}
inline void Story(Book& game,Draw& draw,int step){
    const auto& v=game.State();
    const auto names=step==1?Book::OriginName:step==2?Book::AspirationName:step==3?Book::SeaValueName:Book::KeepsakeName;
    const auto summaries=step==1?Book::OriginSummary:step==2?Book::AspirationSummary:step==3?Book::SeaValueSummary:Book::KeepsakeSummary;
    const int id=std::clamp(step==1?v.selectedOrigin:step==2?v.selectedAspiration:step==3?v.selectedSeaValue:v.selectedKeepsake,0,3);
    const bool selected=game.ChoiceCommitted();
    int hover=-1;
    for(int i=0;i<4;++i){
        const auto r=PirateUi::CrewStoryCard(i);
        if(HudPointerOver(r.x,r.y,r.w,r.h))hover=i;
    }
    const int current=selected||hover<0?id:hover;
    const float now=Now();
    static float changed=-1;
    static int prev=-1,oldPage=-1,old=-1;
    if(oldPage!=step || prev!=current){
        old=oldPage!=step?current:prev;
        oldPage=step;prev=current;changed=now;
    }
    const float blend=Ease((now-changed)/.32f);
    if(g_saltwakeStories){
        if(old!=current&&blend<1)Scene(step-1,old,1);
        Scene(step-1,current,old==current?1:blend);
        PirateRoundedPanel::Draw(Mask(Brush::Atelier),0,0,1,1,0,{0,0,1,1},Depth);
    }else draw.CreationBackdrop(false);
    Chapter(step);
    const auto header=step==1?L10(L"My father was…",L"我的父亲是……",L"父の生業は……"):
        step==2?L10(L"I went to sea for…",L"我出海是为了……",L"海に出た理由は……"):
        step==3?L10(L"To me, the sea is…",L"对我而言，大海是……",L"私にとって海とは……"):
        L10(L"I took one thing with me…",L"离家时，我带上了……",L"旅立ちの日に手にしたのは……");
    Type(.052f,.164f,header,.040f,Pearl,.35f,0,.032f,true);
    if(!selected)Type(.053f,.233f,L10(L"Choose one to continue",L"选择一项继续",L"ひとつ選んでください"),
        .0185f,Mist,.31f,0,.036f);
    static Motion marks[4];
    for(int i=0;i<4;++i){
        const auto r=PirateUi::CrewStoryCard(i);
        const float y=r.y+r.h*.5f;
        const bool live=selected&&i==id;
        const float light=marks[i].To(live?1.f:i==hover?.72f:0.f);
        const auto tint=Mix(Dim(Pearl,.81f),Gold,light);
        Type(.055f,y,L"0"+std::to_wstring(i+1),.019f,Dim(Gold,.68f+.32f*light),.034f,0,.08f);
        if(light>0.f)Star(.104f,y,.020f,Dim(Gold,light));
        Type(.12f+.005f*light,y,Title(ThemedHudWideText(names(i))),.028f,tint,.222f,0,EN()?.018f:.12f,true);
        if(i<3)Rule(.055f,y+.066f,.28f,Dim(Mist,.135f));
    }
    const float left=.422f;
    const float lift=(1-blend)*.011f;
    Type(left,.678f+lift,Title(ThemedHudWideText(names(current))),.036f,Pearl,.51f,0,.095f,true);
    draw.CreationParagraph(left,.734f+lift,.515f,game.CharacterCreationStoryLine(v.flow,current),3);
    const auto summary=Title(ThemedHudWideText(summaries(current)),true);
    Type(left,.852f,summary,.0195f,Gold,.52f,0,.023f,true);
}
inline void Render(){
    Book game;Draw draw;
    const auto f=g_game.flow;
    const int step=f==GameFlow::CaptainName?0:f==GameFlow::OriginSelect?1:f==GameFlow::AspirationSelect?2:f==GameFlow::SeaValueSelect?3:4;
    Wash(0,0,1,1,Depth);
    if(step==0){
        if(!draw.CreationBackdrop(true))QuietMenu::Painting();
        Chapter(step);
        PirateRender::DrawCreationAppearance(game,draw);
    }else Story(game,draw,step);
    Action(PirateUi::CreationBack,"BACK",false,true);
    Action(PirateUi::CreationNext,step==4?"SET SAIL":"NEXT",true,step?game.ChoiceCommitted():game.State().captainName[0]!=0);
    draw.FinishCharacterBookPageDraw();
}
} // namespace QuietCaptain
