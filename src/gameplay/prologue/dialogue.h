#pragma once
// Timings are local to their event. A jump, a retry or an early embarkation
// must never replay a previous scene's remaining lines.
namespace PiratePrologue {
namespace Dialogue {
struct Line {
    std::string event, speaker;
    float begin=0, end=0;
    std::wstring zh,en,ja;
};
inline std::vector<Line> lines;
inline int shown=-1,lastPresented=-1;
inline float opacity=0,lineAge=0;
inline std::wstring Decode(const std::string& str){
    const int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,str.c_str(),-1,nullptr,0);
    if(n<=1 || n>220)return {};
    std::wstring text(size_t(n),L'\0');
    MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,str.c_str(),-1,text.data(),n);
    text.pop_back();
    return text;
}
inline bool Parse(const std::string& row,Line& l){
    std::istringstream input(row);
    std::string a,b,zh,en,ja;
    if(!std::getline(input,l.event,'|') || !std::getline(input,a,'|') ||
       !std::getline(input,b,'|') || !std::getline(input,l.speaker,'|') ||
       !std::getline(input,zh,'|') || !std::getline(input,en,'|') || !std::getline(input,ja))return false;
    if(l.speaker!="Bell" && l.speaker!="Joe" && l.speaker!="Lora" && l.speaker!="Guard" && l.speaker!="Chief")return false;
    char* stop=nullptr;
    l.begin=std::strtof(a.c_str(),&stop);
    if(a.empty() || *stop || !(l.begin>=0))return false;
    l.end=std::strtof(b.c_str(),&stop);
    if(*stop || !(l.end>l.begin) || l.end>600)return false;
    l.zh=Decode(zh);l.en=Decode(en);l.ja=Decode(ja);
    return !l.zh.empty() && !l.en.empty() && !l.ja.empty();
}
struct Clock { const char* event; float age; };
constexpr const char* signals[]={"flank","loaded","direct","struck","finish","victory"};
inline void AdvanceCalls(){
    auto& c=story.calls;
    const float t=Total();
    const int cue=BattleCue();
    if(cue==67 && Elapsed()-Blockade::run.beat>=7.f && g_game.enemyShipCount>=2 &&
        Length2D(g_game.enemyShips[1].worldPosition,g_game.shipPosition)<70.f)Notify(Call::Flank);
    if(cue==61 && Tidebreak::Exchange()){
        for(int i=0;i<2;++i){
            const auto& e=g_game.enemyShips[i];
            if(e.active && e.hull>0 && e.hull*3<=e.maxHull)Notify(Call::Finish);
        }
    }
    if(cue>=62 && cue<=65){c.now=-1;return;}
    if(t<c.freeAt && c.waiting[5]<0.f)return;
    c.now=-1;
    // Do not queue stale tactical chatter across the victory cut. At most
    // one utterance per event. Even two callbacks in one frame share a lock.
    for(int i:{5,3,4,2,1,0}){
        if(c.waiting[i]<0)continue;
        float age=t-c.waiting[i];c.waiting[i]=-1;
        if(i!=5 && (age>3.45f || Tidebreak::PassageClear()))continue;
        for(const auto& l:lines)if(l.event==signals[i]){
            c.now=i;c.started=t;c.freeAt=t+l.end+.48f;
            if(Review())WriteRuntimeDiagnostic("prologue_call",signals[i]);
            return;
        }
    }
}
// Reactions are one-shots on this encounter. Two events may happen
// on a single hit. Play them in order and retire obsolete lines at the sink.
inline constexpr const char* reactions[]={"counter","first_hit","hull","hurt","heavy","abandon","settled"};
inline void SeaLines(){
    if(!story.rescued || story.returnBegan)return;
    namespace Beam=PirateColossusTest::Beam;
    const auto& foe=g_game.enemyShips[0];
    auto& r=story.response;
    const float t=Elapsed();
    auto cue=[&](int id){
        if((r.seen&(1<<id))==0){
            r.seen|=1<<id;
            r.waiting[id]=t;
        }
    };
    if(story.hullGoneAt<0){
        const bool charging=Beam::phase==Beam::Phase::Charging;
        const bool damaged=foe.active && foe.hull<foe.maxHull;
        const bool critical=damaged && foe.hull*2<=foe.maxHull;
        if(charging || Beam::phase==Beam::Phase::Firing)cue(0);
        if(damaged)cue(1);
        if(critical)cue(2);
        if(Passage::crew.lastHit>=0)cue(3);
        if(charging && Beam::charge>.15f && damaged)cue(4);
        if(critical && (foe.hull*5<=foe.maxHull ||
           (charging && Beam::elapsed>=1.8f && Beam::pathValid &&
            Beam::path.kind==PirateColossusTest::BeamCollision::Kind::EnemyShip)))cue(5);
    }else{
        cue(6);
        for(int i=0;i<6;++i)r.waiting[i]=-1;
    }
    if(Introducing() || t<r.next)return;
    r.active=-1;
    for(int id:{6,3,0,5,1,4,2}){
        if(r.waiting[id]<0)continue;
        const float age=t-r.waiting[id];r.waiting[id]=-1;
        if(id!=6 && age>4.2f)continue;
        for(const auto& l:lines)if(l.event==reactions[id]){
            r.active=id;r.began=t;r.next=t+l.end+.12f;
            if(Review())WriteRuntimeDiagnostic("prologue_call",reactions[id]);
            return;
        }
    }
}
inline Clock Current(){
    const auto& r=Cove::route;
    const float t=Elapsed();
    switch(Stage()){
    case 1:
        return {"sail",(!Auto() && r.banterAt>=0)?42.f+Total()-r.banterAt:t};
    case 2:{
        // On a fast crossing keep the last joke, then shorten only the gap
        // before the skipper gives his orders.
        if(!Auto() && r.banterAt>=0 && Total()-r.banterAt<16.f)return {"sail",42.f+Total()-r.banterAt};
        if(!Auto() && r.ordersAt>=0)return {"isle",27.f+Total()-r.ordersAt};
        return {"isle",t};
    }
    case 3:{
        const float carry=!Auto() && r.ordersAt>=0?13.7f-(Total()-t-r.ordersAt):0.f;
        if(t<carry)return {"isle",27.f+Total()-r.ordersAt};
        return {"orders",t-std::max(0.f,carry)};
    }
    case 4:return {"ruins",t};
    case 5:return {"relic",t};
    case 6:{
        const auto& c=story.calls;
        const int beat=BattleCue();
        if(beat==67 && t-Blockade::run.beat<6.9f)return {"contact",t-Blockade::run.beat};
        if(c.now>=0)return {signals[c.now],Total()-c.started};
        if(beat==62 || beat==63){
            const float a=t-story.victoryAt;
            if(a<4.f)return {"shares",a};
            return {"flag",a-4.f};
        }
        if(beat==64)return {"flag",t-story.victoryAt-4.f};
        break;
    }
    case 7:{
        if(Immersion())break;
        if(story.returnBegan)return {"adrift",t-story.surfAt};
        if(Introducing())return {"surface",Crest()};
        const auto& reply=story.response;
        if(reply.active>=0)return {reactions[reply.active],t-reply.began};
        break;
    }
    case 8:
        if(t<2.16f)return {"change",t};
        if(story.sunAt>=0)return {"sun",t-story.sunAt};
        if(story.takeoffAt>=0)return {"takeoff",t-story.takeoffAt};
        break;
    case 9:return {"home",t};
    }
    return {"",-1};
}
}
inline DeckPerformance DeckClock(){
    if(Stage()>=1 && Stage()<=3){
        const auto cue=Dialogue::Current();
        if(std::strcmp(cue.event,"sail")==0)return {1,cue.age};
        if(std::strcmp(cue.event,"isle")==0)return {2,cue.age};
        if(std::strcmp(cue.event,"orders")==0 && cue.age<17.f)return {3,cue.age};
    }
    return {Stage(),Elapsed()};
}
inline bool DrawBladeHint(){
    const float at=Cove::route.tracksAt;
    return !Auto() && g_game.heldItemSlot!=0 &&
        ((Stage()==3 && at>=0 && Total()-at>=8.3f) || (Stage()==4 && !Cove::route.shrineOpen));
}
inline void LoadLines(){
    using namespace Dialogue;
    lines.clear();shown=lastPresented=-1;
    wchar_t path[MAX_PATH]{};
    const auto len=GetModuleFileNameW(nullptr,path,MAX_PATH);
    if(!len || len>=MAX_PATH)return;
    std::wstring file(path,len);
    file.resize(file.find_last_of(L"\\/")+1);
    file+=L"Gullhook.txt";
    std::ifstream in(file.c_str(),std::ios::binary);
    std::string row;
    while(std::getline(in,row) && lines.size()<256){
        if(row.compare(0,3,"\xef\xbb\xbf")==0)row.erase(0,3);
        if(!row.empty() && row.back()=='\r')row.pop_back();
        if(row.empty() || row.front()=='#')continue;
        Line line;
        if(Parse(row,line))lines.push_back(std::move(line));
        else WriteRuntimeDiagnostic("prologue_lines","invalid row");
    }
    if(lines.empty())WriteRuntimeDiagnostic("prologue_lines","missing dialogue");
}
inline void TickLines(){
    using namespace Dialogue;
    if(Stage()==6)AdvanceCalls();
    if(Stage()==7)SeaLines();
    const auto now=Current();
    const int previous=shown;
    shown=-1;
    opacity=lineAge=0;
    for(int i=0;i<int(lines.size());++i){
        const auto& l=lines[i];
        if(l.event!=now.event || now.age<l.begin || now.age>=l.end)continue;
        shown=i;
        lineAge=now.age-l.begin;
        opacity=Logbook::Envelope(now.age,l.begin,l.end,.14f);
        if(Review() && previous!=shown){
            char name[150]{};
            std::snprintf(name,sizeof(name),"%s %d %s total=%.2f",now.event,i,l.speaker.c_str(),Total());
            WriteRuntimeDiagnostic("prologue_lines",name);
        }
        break;
    }
}
inline void DrawConversation(){
    using namespace Dialogue;
    using namespace Logbook;
    if(shown<0 || shown>=int(lines.size()) || opacity<=.005f)return;
    const auto& l=lines[shown];
    if(Tidebreak::Exchange() && !Auto() && (Tidebreak::duel.help || Tidebreak::duel.hide || Quiet::inspect))return;
    if(Review()){
        if(lastPresented!=shown && opacity>.9f){
            lastPresented=shown;
            char frame[88]{};
            std::snprintf(frame,sizeof(frame),"line=%d t=%.2f",shown,Elapsed());
            WriteRuntimeDiagnostic("prologue_subtitle",frame);
        }
    }
    const std::wstring name=l.speaker=="Bell"?Tr(L"Bell",L"贝尔",L"ベル"):
        l.speaker=="Joe"?Tr(L"Joe",L"乔",L"ジョー"):
        l.speaker=="Guard"?Tr(L"Sailor",L"敌兵",L"敵兵"):
        l.speaker=="Chief"?Tr(L"Commander",L"敌方指挥官",L"敵指揮官"):Tr(L"Lora",L"洛拉",L"ローラ");
    const std::wstring text=Tr(l.en.c_str(),l.zh.c_str(),l.ja.c_str());
    Logbook::speaking=true;
    // Measure a new line once. Resize, changing language mid-sentence and
    // user-edited lines invalidate the layout even when the cue index stays.
    static std::wstring copy;
    static unsigned width=0,height=0;
    static GameLanguage lang{};
    static std::vector<std::wstring> rows;
    static float sz=0;
    if(copy!=text||width!=g_renderer.width||height!=g_renderer.height||lang!=g_gameLanguage){
        copy=text;width=g_renderer.width;height=g_renderer.height;lang=g_gameLanguage;
        sz=Quiet::EN()?.0285f:.027f;
        rows=Quiet::Lines(text,sz,.794f);
        if(rows.size()>2){sz=.0235f;rows=Quiet::Lines(text,sz,.81f);}
    }
    const float last=(!Auto() && Tidebreak::Exchange())?.789f:Auto()?.882f:.853f;
    const float first=last-(int(rows.size())-1)*sz*1.48f;
    Quiet::Halo(.5f,(first+last)*.5f-.020f,1.3f,.308f+last-first,Quiet::Dim(Quiet::Depth,.72f*opacity));
    Quiet::Type(.5f,first-.044f,name,.0195f,Quiet::Dim(Quiet::Gold,opacity),.36f,.5f,.155f,true);
    for(size_t i=0;i<rows.size();++i){
        Quiet::Type(.5f,first+float(i)*sz*1.48f,rows[i],sz,Quiet::Dim(Quiet::Pearl,opacity),.82f,.5f,0,true);
    }
}
}
#include "expression.h"
