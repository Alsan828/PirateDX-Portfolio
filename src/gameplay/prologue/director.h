#pragma once
#include "platform/windows/pirate_ui_validation_input.h"
// The sequence belongs to a single voyage. No state is serialized.
namespace PiratePrologue {
// Render a genuine opening view behind the loading card before time starts.
inline bool warmingView=false;
// The cast is rendered before the dialogue implementation is included.
struct Expression {
    float speech=0,smile=0,brow=0,blink=0;
    float articulation=0,round=0,wide=0,accent=0;
    float tongue=0,tuck=0,press=0;
    float inflectX=0,inflectY=0,inflectZ=0,glance=0,heave=0,listen=0;
    float arch=0,alert=0,softLid=0,liftCorner=0;
    float lineWeight=0;
};
inline Expression ExpressionAt(int id);
struct Director {
    int chapter=0, checkpoint=0;
    float contactAt=-1.f;
    float wreckAt=-1, castYaw=0;
    XMFLOAT4 compassLight{};
    XMFLOAT3 shotTarget{};
    bool directedView=false;
    float shotFov=0.f, nextLensSample=0.f;
    bool activate=false, lit=false, rescued=false;
    float flareAt=-1, rescuedAt=0;
    float musicGain=1, weatherGain=1, victoryAt=-1, hullGoneAt=-1, surfAt=-1;
    bool returnBegan=false;
    bool witnessReady=false,heardBreak=false,atRail=false;
    XMFLOAT3 lookoutPost{};
    float lookoutYaw=0.f;
    XMFLOAT3 witnessEye{},witnessRim{};
    float witnessNext=0.f;
    bool fromShore=false,leavingCinema=false;
    float shoreRain=0.f;
    float takeoffAt=-1, sunAt=-1;
    struct Reaction {
        float waiting[7]={-1,-1,-1,-1,-1,-1,-1};
        float began=-1, next=0;
        int seen=0, active=-1;
    } response;
    XMFLOAT3 support{}, exitAim{};
    float boardingYaw=0;
    struct Calls {
        float waiting[6]={-1,-1,-1,-1,-1,-1};
        int now=-1, seen=0;
        float started=-1, freeAt=0;
    } calls;
    bool reviewWalk[256]{};
    XMFLOAT3 drift{},pickup{};
    float pickupYaw=0, inspectTrail=0;
    bool broadside=false;
    bool controlDown=false, automatic=false, use=false, advance=false, started=false;
    float elapsed=0, total=0, nextLog=0;
};
inline Director story;
inline std::atomic<bool> enabled{false};
inline bool Active(){return enabled.load(std::memory_order_relaxed);}
inline bool Auto(){return Active() && story.automatic;}
inline int Stage(){return story.chapter;}
inline float Elapsed(){return story.elapsed;}
inline float Total(){return story.total;}
inline float WreckAge(){return Active() && story.wreckAt>=0 ? Total()-story.wreckAt : -1.f;}
inline bool ShipDisabled(){return Active() && (story.broadside || story.wreckAt>=0);}
inline bool Use(){return story.use;}
inline void Next(){story.advance=true;}
inline bool Review(){
    static const bool review=[]{
        wchar_t folder[2048]{}, profile[2048]{};
        const auto n=GetEnvironmentVariableW(L"PIRATEDX_UI_VALIDATION_DIRECTORY",folder,2048);
        const auto m=GetEnvironmentVariableW(L"PIRATEDX_SAVE_DIRECTORY",profile,2048);
        return n && n<2048 && n==m && std::wstring(folder)==profile &&
            std::wstring(folder).find(L"ui_validation")!=std::wstring::npos;
    }();
    return review;
}
// Only isolated replay uses window messages in the background. Never
// acquire desktop focus, a physical mouse capture or the native keyboard.
inline bool ReviewingForms(){return Active() && Review() && (Auto() || Stage()>=7);}
inline bool ReviewingInput(){return ReviewingForms() && !Auto() && PirateUiValidationInput::dispatching;}
void SetupIsland();
void AddRelic();
void AddTalisman();
void AddCompanions();
void AddAbyss();
void DrawSkipHint();
void LoadLines();
void TickLines();
enum class Call { Flank, Loaded, Direct, Struck, Finish, Victory };
inline void Notify(Call event){
    if(!Active() || Stage()!=6)return;
    auto& deck=story.calls;
    const int i=int(event);
    if((deck.seen&(1<<i))!=0)return;
    deck.seen|=1<<i;
    deck.waiting[i]=Total();
}
void RideStep(float);
float UpperAir();
void DrawRiders();
void LookHome();
void SetDeparture();
void AdjustBreach(size_t);
XMFLOAT3 DepartureOrigin();
inline float Crest(){return story.rescued?Elapsed()-story.rescuedAt:-1.f;}
inline bool Introducing(){return Active() && Stage()==7 && story.rescued && Crest()<14.5f;}
inline bool Lifting(){return Active() && Stage()==7 && story.rescued && Crest()<1.96f;}
inline bool Below(){return Active() && Stage()==7 && !story.rescued;}
void UpdateScore();
bool DrawBladeHint();

inline bool Immersion(){return Active() && Stage()==7 && !story.rescued;}
// The next shot is already above the waves. Only the spray carries over.
inline bool SeaSpray(){return Immersion() || (Active() && Stage()==7 && story.rescued && Crest()<5.08f);}
namespace Passage { inline XMFLOAT3 Base(); inline XMFLOAT3 CrownAt(float t); }
inline float FallSeconds(){return Immersion()?Elapsed():-1.f;}
inline float PickupAge(){return !Active() || Stage()<5 ? -1.f : Stage()==5?Elapsed()*(Auto()?.50f:1.f):10.f;}
// Clock shared by the weather field, sky and camera. Arrival is spatial;
// on departure let the offshore storm take over from the last island state.
namespace Anchorage {
inline float Curve(float t,float a,float b){
    const float u=std::clamp((t-a)/(b-a),0.f,1.f);return u*u*(3.f-2.f*u);
}
inline bool shore(){return Active() && Stage()>=3 && Stage()<=5;}
inline bool control(){return shore() && !Auto() && (Stage()!=5 || PickupAge()>=2.4f);}
inline float wetAge(){
    return Stage()<5?0.f:Stage()==5?Elapsed():story.shoreRain;
}
inline float weight(){
    if(!Active() || story.leavingCinema || Stage()>6 || Stage()<2)return 0;
    return Stage()==6?(story.fromShore?1.f-Curve(Elapsed(),0.f,14.f):0.f):1.f;
}
inline float mist(){return Curve(wetAge(),.7f,17.2f);}
inline float rain(){return Curve(wetAge(),4.7f,29.7f);}
inline float local(float x,float z){
    z-=420.f;
    return weight()*(1.f-Curve(x*x+z*z,190.f*190.f,504.f*504.f));
}
}
// The broadside defines a common frame for the three airborne actors,
// the wreckage and the three separate crowns of displaced water.
inline XMFLOAT3 Flotsam(float x,float y,float z){
    const float s=std::sin(story.castYaw),c=std::cos(story.castYaw);
    return {story.drift.x+x*c+z*s,y,story.drift.z+z*c-x*s};
}
inline XMFLOAT3 EntryMark(int id){
    return Flotsam(id==0?.634f:id==1?-1.418f:1.916f,0.f,id==0?.784f:id==1?.20f:-.256f);
}
inline XMFLOAT3 Castaway(){
    const float t=std::max(0.f,FallSeconds()),u=std::min(t,1.3f);
    const float d=std::max(0.f,t-1.3f);
    // Start just clear of the gunwale. Impact after 1.1 s, then water
    // drag arrests the horizontal velocity. Keep the deeper stroke continuous.
    const float h=story.drift.y+3.606f*u-4.905f*u*u-5.1f*(1.f-std::exp(-.81f*d));
    const float travel=-4.1f*std::pow(std::max(0.f,1.f-u/1.30f),1.37f);
    return Flotsam(.26f*std::sin(1.31f*t),h+.09f*std::sin(2.f*t),travel+.65f*std::sin(.51f*t));
}
// The compass lights on Bell's chest. Cut at the peak of that single
// flash to his full-size breach. Keep the authored chapter clock at 11 s.
namespace Becoming {
inline constexpr float rise=40.f/60.f, autoCue=11.f-rise;
inline float age(){return Immersion() && story.flareAt>=0.f?Elapsed()-story.flareAt:-1.f;}
inline float ease(float t,float a,float b){
    float u=std::clamp((t-a)/(b-a),0.f,1.f);return u*u*(3.f-2.f*u);
}
inline float heading(float t){
    return story.castYaw+std::remainder(story.boardingYaw+1.32f-story.castYaw,6.28318530718f)*ease(t,4.4f,8.4f);
}
inline float fire(){return ease(age(),.344f,.617f);}
inline float exposure(){
    if(Immersion())return ease(age(),.516f,rise+.004f);
    return story.rescued ? 1.f-ease(Crest(),-.015f,.184f) : 0.f;
}
}
namespace Witness {
inline constexpr float start=2.396f,end=5.082f,insert=3.886f,reply=6.103f;
inline float homeEnd(){return Auto()?reply:8.64f;}
inline float time(){return Crest()-start;}
inline bool part(){return Introducing() && !story.returnBegan;}
inline bool deck(){return part() && Crest()>=start && Crest()<end;}
inline bool cut(){return deck() && story.witnessReady;}
inline bool close(){return Crest()>=insert;}
inline float heave(){
    return Becoming::ease(Crest(),2.42f,3.826f)-Becoming::ease(Crest(),4.125f,5.95f);
}
}
namespace Veil { inline bool Wake(); inline ID3D11PixelShader* Transfer(ID3D11PixelShader* stock); }
void PrepareAbyss();
inline float FlightMist(float y);
void ShowSlipstream(const DirectX::XMMATRIX&,const DirectX::XMMATRIX&,const DirectX::XMFLOAT3&);
void ShowEntry(const DirectX::XMMATRIX&,const DirectX::XMMATRIX&,const DirectX::XMFLOAT3&);
void BindAbyss(const DirectX::XMMATRIX&,const DirectX::XMMATRIX&,const DirectX::XMFLOAT3&);
struct DeckPerformance {int chapter;float seconds;};
DeckPerformance DeckClock();
void BeginLanding(int stage);
void TickLanding(float dt);
void LeaveCove();
void BattleHelm(float&,float&);
void BeginBattle(int stage);
namespace Blockade { void Rise(float dt); }
void TickBattle(float dt);
void EndBattle();
void BeginCinema(int stage);
void TickCinema(float dt);
void FrameCinema();
void EndCinema();
void Launch(bool automatic,int checkpoint=0);
void Ready();
void Finish();
inline bool Blocked();
void Tick(float dt);
bool Key(WPARAM key,bool repeat);
}
