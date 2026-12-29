#pragma once
namespace QuietVoyage {
using namespace Quiet;
inline float lastClock=-1,changed=-10,kitAt=-10;
inline int priorSlot=-1,lastMode=-1;
inline std::string destination;
inline bool NeedKit(){
    if(priorSlot!=g_game.heldItemSlot){priorSlot=g_game.heldItemSlot;kitAt=Now();}
    return inspect||Now()-kitAt<1.8f;
}
inline void Guide(){
    const bool sea=g_game.mode==PlayerMode::ShipSteering;
    const auto target=ResolveCurrentQuestDestination();
    const bool live=target.valid&&target.label;
    const int mode=int(g_game.mode);
    const float now=Now();
    if(lastClock<0||g_game.timeSeconds<lastClock||lastMode!=mode||destination!=(live?target.label:"")){
        destination=live?target.label:"";lastMode=mode;changed=now;
    }
    lastClock=g_game.timeSeconds;
    const float age=now-changed;
    const float intro=Ease(age/.43f)*(1-Ease((age-5.1f)/1.05f));
    if(IsShipBattleActive())return;
    const auto origin=CaptainWorldPosition();
    const float yaw=sea?g_game.shipYaw:g_game.camera.yaw;
    const float bearing=live?WrapAngle(atan2f(target.position.x-origin.x,target.position.z-origin.z)-yaw):0;
    const float distance=live?Length2D(origin,target.position):0;
    const int heading=(int(lroundf(yaw*180.f/XM_PI))%360+360)%360;
    if(inspect){
        Edge(.33f,0,.67f,1,Dim(Depth,.92f));
        OriginalPassiveHudGameFunctionsCpu game;
        char buffer[100]{};game.FormatGameClock(buffer,sizeof(buffer));
        Type(.621f,.091f,ThemedHudWideText(buffer),.022f,Gold,.36f,0,.04f,true);
        Rule(.621f,.131f,.271f,Dim(Gold,.51f));
        const auto title=live?ThemedHudWideText(target.label):std::wstring(L10(L"Open sea",L"外海",L"沖合"));
        Type(.621f,.186f,Title(title),.033f,Pearl,.36f,0,.085f,true);
        std::wstring course=L10(L"Heading    ",L"航向    ",L"針路    ");
        course+=std::to_wstring(heading)+L"°";
        if(live)course+=L"        "+std::to_wstring(int(distance+.5f))+L" m";
        Type(.621f,.246f,course,.021f,Mist,.35f,0,.02f,true);
        const int cur=sea?g_game.ship.hull:g_game.playerHealth;
        const int cap=std::max(1,sea?MaxHull():g_game.playerMaxHealth);
        Type(.621f,.325f,sea?L10(L"Hull",L"船体",L"船体"):L10(L"Health",L"生命",L"体力"),.021f,Pearl,.105f,0,.02f,true);
        Type(.892f,.325f,std::to_wstring(cur)+L"  /  "+std::to_wstring(cap),.021f,Mist,.13f,1,0,true);
        Rule(.621f,.357f,.271f,Dim(Mist,.4f));
        Rule(.621f,.357f,.271f*Clamp(float(cur)/cap),cur*3<cap?Rust:Gold,.002f);
        if(sea){
            wchar_t speed[80]{};
            std::swprintf(speed,80,L"%.1f m/s",g_game.shipSpeed);
            Type(.621f,.405f,L10(L"Speed",L"航速",L"船速"),.020f,Pearl,.105f,0,.02f,true);
            Type(.892f,.405f,speed,.020f,Mist,.13f,1,0,true);
            Type(.621f,.457f,L10(L"Tab   Go on deck",L"Tab   进入甲板",L"Tab   甲板に出る"),.02f,Pearl,.32f,0,.03f,true);
        }
        else {
            Type(.621f,.411f,L10(L"WASD   Move     Shift   Run",L"WASD   移动     Shift   奔跑",L"WASD   移動     Shift   走る"),.019f,Pearl,.35f,0,.02f,true);
            Type(.621f,.454f,L10(L"E   Interact     V   View",L"E   交互     V   切换视角",L"E   調べる     V   視点切替"),.019f,Pearl,.35f,0,.02f,true);
        }
        Type(.621f,.501f,L10(L"M   Chart       I   Inventory",L"M   海图       I   背包",L"M   海図       I   持ち物"),.02f,Pearl,.32f,0,.035f,true);
    }
    const float a=inspect?1.f:intro;
    if(a<=.002f)return;
    if(live && (sea||inspect)){
        const float y=sea?.866f:.813f;
        const float dx=X(.105f);
        const float shift=std::clamp(bearing/XM_PI,-1.f,1.f)*dx;
        Halo(.5f,y+.048f,.5f,.23f,Dim(Depth,.61f*a));
        Rule(.5f-dx,y,2*dx,Dim(Mist,a*.58f));
        Star(.5f+shift,y,.023f,Dim(Gold,a));
        Type(.5f,y+.035f,Title(ThemedHudWideText(target.label))+L"      "+std::to_wstring(int(distance+.5f))+L" m",
            .022f,Dim(Pearl,a),.56f,.5f,.046f,true);
    }
    if(!inspect && (sea||now-kitAt>1.80f)){
        Halo(.5f,.945f,.39f,.116f,Dim(Depth,.39f*a));
        Type(.5f,.943f,L10(L"Hold U   Navigation",L"按住 U   查看航程",L"U 長押し   航海情報"),
            .0185f,Dim(Pearl,a),.42f,.5f,.035f,true);
    }
}
inline void Effects(){
    const auto& g=g_game;
    const float morale=PlayerMoraleIntensity();
    const bool stats=inspect && fabsf(morale)>=.05f;
    struct Buff{float remain,total;const wchar_t* name;};
    const Buff buffs[]={
        {g.playerRagePotionTimer,18,L10(L"Rage",L"狂怒",L"激昂")},
        {g.playerToughnessPotionTimer,18,L10(L"Toughness",L"坚韧",L"堅牢")},
        {g.playerStaminaPotionTimer,20,L10(L"Endurance",L"耐力强化",L"持久力強化")},
        {g.playerFireEnchantTimer,25,L10(L"Fire enchantment",L"火焰附魔",L"炎の付与")},
        {g.playerLightningEnchantTimer,25,L10(L"Lightning enchantment",L"雷电附魔",L"雷の付与")}
    };
    int n=0;
    for(auto& b:buffs)n+=b.remain>0&&(inspect||b.remain>b.total-2||b.remain<=3);
    if(!n&&!stats)return;
    const float x=.684f,w=.258f,base=.565f,h=n*.044f+(stats?.080f:0.f);
    Halo(x+w/2,base+h/2,w*2.29f,h+.254f,Dim(Depth,.83f));
    float y=base;
    if(stats){
        wchar_t desc[128]{};
        std::swprintf(desc,128,L10(L"Movement %+d%%    Stamina recovery %+d%%",L"移速 %+d%%     耐力恢复 %+d%%",L"移動速度 %+d%%　スタミナ回復 %+d%%"),int(roundf(morale*12)),int(roundf(morale*30)));
        Type(x,y,L10(L"Morale",L"士气",L"士気"),.019f,morale<0?Rust:Gold,w,0,.06f,true);
        Type(x,y+.033f,desc,.018f,Pearl,w,0,0,true);
        y+=.080f;
    }
    for(auto& b:buffs)if(b.remain>0&&(inspect||b.remain>b.total-2||b.remain<=3)){
        Type(x,y,b.name,.018f,Pearl,w*.71f,0,.013f,true);
        Type(x+w,y,std::to_wstring(int(ceilf(b.remain)))+L10(L" s",L" 秒",L" 秒"),.018f,b.remain<=3?Gold:Mist,w*.26f,1,0,true);
        Rule(x,y+.017f,w,Dim(Mist,.34f));Rule(x,y+.017f,w*Clamp(b.remain/b.total),Gold);
        y+=.044f;
    }
}
inline void WalkPrompt(){
    OriginalWalkPromptGameFunctionsCpu84j game;
    const auto targets=game.GatherWalkInteractionTargets();
    const auto key=game.SelectedWalkInteractionKey();
    static uint64_t old=0;
    static float since=0;
    if(old!=key){old=key;since=Now();}
    const float t=Ease((Now()-since)/.21f);
    for(const auto& item:targets){
        float x=0,y=0;
        if(!game.ProjectInteractionTarget(item,x,y))continue;
        bool hot=item.key==key;
        Halo(x,y,X(.075f),.075f,Dim(Depth,hot?.71f:.35f));
        Star(x,y,hot?.021f+.008f*t:.013f,hot?Gold:Dim(Pearl,.68f));
        if(!hot)continue;
        const auto line=std::wstring(item.hold?L10(L"Hold E   ",L"按住 E   ",L"E 長押し   "):L"E   ")+
            Title(ThemedHudWideText(game.InteractionObjectLabel(item)));
        const float width=std::min(.36f,Span(line,.021f,.018f)),mid=std::clamp(x,.04f+width*.5f,.96f-width*.5f);
        const float base=std::clamp(y-.056f+.01f*(1-t),.105f,.83f);
        Halo(mid,base,width*1.8f+.074f,.139f,Dim(Depth,.82f*t));
        Type(mid,base,line,.021f,Dim(Pearl,.28f+.72f*t),.36f,.5f,.018f,true);
        if(item.hold){
            const float open=Clamp(g_game.sailHoldProgress);
            Rule(mid-width*.5f,base+.022f,width,Dim(Mist,.58f));
            Rule(mid-width*.5f,base+.022f,width*open,Gold,.002f);
        }
    }
}
} // namespace QuietVoyage
