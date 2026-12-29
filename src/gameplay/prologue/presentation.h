#pragma once

// Normalized client-space type, sharing the launch screen and free voyage palette.
namespace PiratePrologue
{
int LandingCue();
float HoardAge();
bool LandingTarget(XMFLOAT3&);
bool PilotEnabled();
int BattleCue();
bool BattleTarget(XMFLOAT3&);

namespace Logbook
{
inline const wchar_t* Tr(const wchar_t* en,const wchar_t* zh,const wchar_t* ja)
{
    switch(g_gameLanguage) {
    case GameLanguage::SimplifiedChinese: return zh;
    case GameLanguage::Japanese: return ja;
    default: return en;
    }
}
inline float Ease(float u)
{
    const float x=std::clamp(u,0.f,1.f);
    return x*x*(3.f-2.f*x);
}
inline float Envelope(float t,float a,float b,float fade=.75f)
{ return Ease((t-a)/fade)*Ease((b-t)/fade); }

inline const wchar_t* KeyName(const char* key){
    if(!strcmp(key,"SPACE"))return Tr(L"Space",L"空格",L"Space");
    if(!strcmp(key,"SHIFT"))return L"Shift";
    if(!strcmp(key,"LMB"))return Tr(L"LMB",L"左键",L"左クリック");
    if(!strcmp(key,"RMB"))return Tr(L"RMB",L"右键",L"右クリック");
    if(!strcmp(key,"W A D"))return L"W A D";
    if(!strcmp(key,"WASD"))return L"W A S D";
    if(!strcmp(key,"1"))return L"1";
    if(!strcmp(key,"G"))return L"G";
    return L"F";
}
inline bool speaking=false;
inline float recent=0;
struct Cue
{
    const wchar_t* objective;
    const char* key;
    const wchar_t* action;
    const char* other=nullptr;
    const wchar_t* secondary=nullptr;
};
inline Cue Prompt(int cue)
{
    if(cue>=5 && cue<=8 && g_game.mode==PlayerMode::Swimming)
        return {Tr(L"Get back to shore",L"回到岸上",L"岸に戻る"),
                "F",Tr(L"Return to the beach",L"返回海滩",L"浜辺に戻る")};
    if(cue==7){
        XMFLOAT3 dial{};
        if(LandingTarget(dial) && Length2D(g_game.captainPosition,dial)>=4.7f)
            return {Tr(L"Reach the ruins",L"前往遗迹",L"遺跡に向かう"),
                    "WASD",Tr(L"Move",L"移动",L"移動")};
    }
    if(DrawBladeHint())return {Tr(L"Fresh tracks",L"发现新鲜脚印",L"新しい足跡"),
        "1",Tr(L"Draw cutlass",L"拔刀",L"抜刀")};
    switch(cue) {
    case 1: case 2:
        return {cue==1?Tr(L"Sail north to Gullhook Isle",L"向北驶往鸥钩岛",L"北の鴎鉤島へ向かう"):
                       Tr(L"Enter the south cove",L"驶入南侧海湾",L"南の入り江に入る"),
                "W A D",Tr(L"Steer",L"航行",L"操船"),"F",PilotEnabled()
                ?Tr(L"Disengage pilot",L"关闭领航",L"自動操船を解除")
                :Tr(L"Engage pilot",L"开启领航",L"自動操船を開始")};
    case 3: return {Tr(L"Anchor in the shallows",L"在浅滩停船",L"浅瀬に船を寄せる"),
                    "F",Tr(L"Moor",L"靠泊",L"停泊")};
    case 4: return {Tr(L"Set foot on Gullhook",L"登上鸥钩岛",L"鴎鉤島に上陸する"),
                    "F",Tr(L"Go ashore",L"登岸",L"上陸")};
    case 5: return {Tr(L"Follow the trail north",L"沿小路向北前往营地",L"小道を北の野営地へ進む"),
                    "WASD",Tr(L"Move",L"移动",L"移動")};
    case 6: return {Tr(L"Defeat Redbeard’s crew",L"击败红胡子的手下",L"赤ひげの手下を倒す"),
                    "LMB",Tr(L"Attack",L"攻击",L"攻撃")};
    case 7: return {Tr(L"Reach the ruins",L"前往遗迹",L"遺跡に向かう"),
                    "F",Tr(L"Take the compass",L"拿走罗盘",L"羅針盤を手に取る")};
    case 8: return {Tr(L"Take the west trail to the beach",L"沿西侧小径返回海滩",L"西の小道から浜辺へ戻る"),
                    "WASD",Tr(L"Move",L"移动",L"移動")};
    case 9: return {Tr(L"Return to your ship",L"回到船上",L"船に戻る"),
                    "F",Tr(L"Take the helm",L"返回船舵",L"舵を取る")};
    case 10: return {Tr(L"Walk along the pier",L"沿栈桥走到船边",L"桟橋を渡って船へ"),
                    "WASD",Tr(L"Move",L"移动",L"移動")};
    case 67: return {Tr(L"Two fast ships ahead",L"前方发现两艘快船",L"前方に快速船が二隻"),nullptr,nullptr};
    case 60: return {Tr(L"Leave the cove",L"驶离海湾",L"入り江を出る"),
                     "W A D",Tr(L"Steer",L"航行",L"操船")};
    case 61: return {Tr(L"Defeat the two patrol boats",L"击败两艘巡逻艇",L"哨戒船を二隻とも倒す"),
                     "SPACE",Tr(L"Broadside",L"齐射",L"一斉射撃"),"LMB",Tr(L"Single",L"点射",L"単発")};
    case 70: return {Tr(L"Transform Bell",L"让贝尔化身巨像",L"ベルを巨像に変える"),
                     "G",Tr(L"Transform",L"变身",L"変身する")};
    case 71: {
        namespace B=PirateColossusTest::Beam;
        const auto* objective=Tr(L"Sink the flagship",L"击沉旗舰",L"旗艦を沈める");
        if(B::phase==B::Phase::Firing || B::fireQueued)return {objective,nullptr,nullptr};
        if(B::phase==B::Phase::Charging)
            return {objective,"LMB",Tr(L"Release",L"释放",L"放つ")};
        return {objective,"RMB",Tr(L"Hold to charge",L"按住蓄力",L"長押しで溜める")};
    }
    case 72: return {Tr(L"Break free",L"冲出重围",L"包囲を突破する"),
                     "SPACE",Tr(L"Breach the surface",L"跃出水面",L"海面から跳び上がる")};
    case 80: return {Tr(L"Take flight",L"飞向天空",L"空へ飛び立つ"),
                     "G",Tr(L"Choose Sky Ravager",L"选择云潜者",L"雲を潜る者を選ぶ")};
    case 81: return {Tr(L"Rise through the clouds",L"穿越云层",L"雲を突き抜ける"),
                     "SPACE",Tr(L"Ascend",L"上升",L"上昇"),"SHIFT",Tr(L"Boost",L"加速",L"加速")};
    default: return {Tr(L"Above the storm",L"风暴之上",L"嵐の上へ"),nullptr,nullptr};
    }
}

inline void Objective(int cue)
{
    const Cue info=Prompt(cue);
    if(!info.key)return;
    static int lastCue=-1;
    static const wchar_t* lastAction=nullptr;
    static float changed=0;
    if(lastCue!=cue || lastAction!=info.action || Total()<changed){
        lastCue=cue;lastAction=info.action;changed=Total();
    }
    const float age=Total()-changed;
    recent=Quiet::inspect?1.f:Ease((Total()+.1f)/.35f)*(1-Ease((age-5.3f)/1.25f));
    // Route guidance retires after each new beat. Preserve an actionable
    // interaction when a player really must press a key to progress.
    const bool interact=!strcmp(info.key,"F")||!strcmp(info.key,"G")||!strcmp(info.key,"1");
    const float a=std::max(interact?.95f:cue==71?.72f:0.f,recent);
    if(a<.005f)return;
    const float enter=Ease(age/.32f);
    const float row=speaking||cue==71||cue==81?.956f:.916f;
    std::wstring help=std::wstring(KeyName(info.key))+L"   "+info.action;
    if(info.other)help+=std::wstring(L"        ")+KeyName(info.other)+L"   "+info.secondary;
    Quiet::Halo(.5f,row-.009f,.62f,.17f,Quiet::Dim(Quiet::Depth,a*.64f));
    if(!speaking && recent>.01f){
        Quiet::Type(.5f,row-(cue==71||cue==81?.082f:.045f)+.009f*(1-enter),info.objective,.024f,Quiet::Dim(Quiet::Pearl,recent*enter),.72f,.5f,.04f,true);
    }
    Quiet::Type(.5f,row,help,.020f,Quiet::Dim(Quiet::Gold,a),.76f,.5f,.025f,true);
}

// Keep distance and bearing in world units. Render projection includes the
// same curved horizon as world objects, even when internal resolution drops.
inline void Bearing(const XMMATRIX* view,const XMMATRIX* projection,int cue)
{
    if(!view || !projection || !PirateInteractionPrompt::cameraValid || cue==82)return;
    XMFLOAT3 world{};
    namespace B=PirateColossusTest::Beam;
    const bool tracing=cue==71 && B::Aiming();
    if(tracing){
        if(!B::pathValid)return;
        world=B::path.point;
    }else if(!(Stage()<=5?LandingTarget(world):BattleTarget(world)))return;
    const XMFLOAT3 origin=PirateControlledCreature::OwnsPlayer()?g_game.camera.position:
        (IsWalkMode()?g_game.captainPosition:g_game.shipPosition);
    const float meters=Length2D(world,origin);
    if(!std::isfinite(meters) || meters<(cue==6?5.f:2.f))return;
    const auto p=PirateRender::CurvedWorldRenderPointCpu(PirateRender::curvedFrustumInputs,world);
    const XMVECTOR clip=XMVector4Transform(XMVectorSet(p.x,p.y,p.z,1),(*view)*(*projection));
    const float w=XMVectorGetW(clip),cx=XMVectorGetX(clip),cy=XMVectorGetY(clip);
    if(!std::isfinite(w)||!std::isfinite(cx)||!std::isfinite(cy))return;
    const auto& vp=PirateInteractionPrompt::viewport;
    const float iw=1.f/std::max(1u,g_renderer.width),ih=1.f/std::max(1u,g_renderer.height);
    const float u=w>.001f?.5f+.5f*cx/w:(cx<0.f?-1.f:2.f);
    const float v=w>.001f?.5f-.5f*cy/w:.5f;
    if(cue==71){
        const bool visible=w>.001f && u>.018f && u<.982f && v>.028f && v<.972f;
        const float sx=(vp.TopLeftX+vp.Width*std::clamp(u,.035f,.965f))*iw;
        const float sy=(vp.TopLeftY+vp.Height*std::clamp(v,.061f,.914f))*ih;
        if(!visible){
            Quiet::Type(sx,sy,(u<0?L"‹":u>1?L"›":v<.5f?L"⌃":L"⌄"),.031f,Quiet::Gold,.033f,.5f,0,true);
            return;
        }
        const bool hit=tracing && B::path.kind==PirateColossusTest::BeamCollision::Kind::EnemyShip;
        const bool firing=B::phase==B::Phase::Firing;
        const float amount=firing?B::shotCharge:B::charge;
        const float size=(tracing?.056f-.022f*amount:.029f)*vp.Height*ih;
        const float alpha=firing?.34f:tracing?.97f:.65f;
        const auto tint=hit?Quiet::Gold:Quiet::Pearl;
        Quiet::Halo(sx,sy,Quiet::X(.089f),.089f,Quiet::Dim(Quiet::Depth,.48f*alpha));
        auto sight=[&](float y0,Quiet::Ink color){
            PirateRoundedPanel::Draw(Quiet::Mask(Quiet::Brush::Sight),sx-Quiet::X(.5f*size),y0-.5f*size,
                Quiet::X(size),size,0,{0,0,1,1},color);
        };
        sight(sy+ih,Quiet::Dim(Quiet::Depth,.87f*alpha));
        sight(sy,Quiet::Dim(tint,alpha));
        return;
    }
    const float x=(vp.TopLeftX+vp.Width*std::clamp(u,.061f,.939f))*iw;
    const float y=(vp.TopLeftY+vp.Height*std::clamp(v-.042f,.214f,.77f))*ih;
    const bool left=u<.061f,right=u>.939f;
    const bool enemy=cue==6 || (cue>=61 && cue<80);
    const float size=.024f+.002f*std::sin(Elapsed()*2.8f);
    const float opacity=left||right||enemy?.94f:.68f+.25f*recent;
    Quiet::Halo(x,y,Quiet::X(.115f),.115f,Quiet::Dim(Quiet::Depth,.58f*opacity));
    Quiet::Star(x,y,size,Quiet::Dim(enemy?Quiet::Rust:Quiet::Pearl,opacity));
    if(left||right)Quiet::Type(x+Quiet::X(left?-.023f:.023f),y,left?L"‹":L"›",.033f,Quiet::Pearl,.032f,.5f,0,true);
    if(recent>.01f || left || right){
        const std::wstring label=std::to_wstring(int(std::min(99999.f,meters+.5f)))+L" m";
        Quiet::Type(x,y-.03f,label,.017f,Quiet::Dim(Quiet::Pearl,left||right?.9f:recent),.092f,.5f,0,true);
    }
}

inline void Meter(bool ship)
{
    const int current=ship?g_game.ship.hull:g_game.playerHealth;
    const int full=std::max(1,ship?MaxHull():g_game.playerMaxHealth);
    const float ratio=Clamp01(float(current)/full);
    if(ratio>.995f)return;
    const float x=.052f,y=.905f,w=Quiet::X(.15f);
    Quiet::Rule(x,y,w,Quiet::Dim(Quiet::Depth,.81f),.004f);
    Quiet::Rule(x,y,w*ratio,ratio<.3f?Quiet::Rust:Quiet::Pearl,.002f);
}

inline void Chapter(int stage)
{
    const wchar_t* titles[]={
        L"",Tr(L"Northbound",L"向北航行",L"北へ"),
        Tr(L"Gullhook Isle",L"鸥钩岛",L"鴎鉤島"),
        Tr(L"The south cove",L"南湾",L"南の入り江"),
        Tr(L"The pirate king’s hoard",L"海盗王的宝藏",L"海賊王の財宝"),
        Tr(L"A storm approaches",L"风暴将至",L"嵐の気配"),
        Tr(L"The blockade",L"海上封锁",L"海上封鎖"),
        Tr(L"Bell Transformed",L"贝尔的化身",L"ベルの変身"),
        Tr(L"Through the clouds",L"穿云而上",L"雲を越えて")
    };
    if(stage<1 || stage>8)return;
    // The live helm needs a clear horizon. Only the scenic beats get a
    // second location card during manual play.
    if(!Auto() && stage!=2 && stage!=5 && stage!=7 && stage!=8)return;
    // An island name must follow the sighting, and a treasure card must
    // wait for the camp to clear. Rescue can happen at any manual time.
    float t=Elapsed();
    if(stage==2)t-=20.8f;
    if(stage==4)t=HoardAge()-6.f;
    if(stage==5)t-=2.5f;
    if(stage==6)t-=13.f;
    if(stage==7)t=story.rescued?Crest():-1.f;
    const float a=stage==7?Envelope(t,.17f,Witness::start-.034f,.369f):Envelope(t,.1f,4.8f);
    if(a<=0.f)return;
    const float x=.067f+.012f*(1-Ease(t/1.02f));
    const float y=Auto()?.734f:.141f;
    Quiet::Halo(x+.085f,y,.54f,.34f,Quiet::Dim(Quiet::Depth,.57f*a));
    Quiet::Rule(x,y-.046f,Quiet::X(.075f)*Ease(t/1.05f),Quiet::Dim(Quiet::Gold,a));
    Quiet::Type(x,y,titles[stage],Auto()?.0375f:.030f,Quiet::Dim(Quiet::Pearl,a),.43f,0,
                Quiet::EN()?.04f:.16f,true);
}
inline void Bookend(bool closing)
{
    const float t=Elapsed(),a=closing?Ease((t-4.14f)/1.86f):Envelope(t,.35f,8.8f,1.1f);
    if(a>.002f){
        const float cy=(closing?.338f:.673f)+.012f*(1.f-a);
        Quiet::Wash(0,0,1,1,Quiet::Dim(Quiet::Depth,a*(closing?.29f:.14f)));
        Quiet::Halo(.5f,cy,1.09f,.59f,Quiet::Dim(Quiet::Depth,a*.56f));
        const auto iris=closing?Tr(L"PROLOGUE COMPLETE",L"序章完",L"序章　完"):Tr(L"PROLOGUE",L"序章",L"序章");
        Quiet::Type(.5f,cy-.087f,iris,.02f,Quiet::Dim(Quiet::Gold,a),.48f,.5f,.29f,true);
        Quiet::Type(.5f,cy,closing?L"PIRATEDX":Tr(L"Before the Storm",L"风暴来临之前",L"嵐の前に"),
            closing?.073f:.059f,Quiet::Dim(Quiet::Pearl,a),.79f,.5f,(Quiet::EN()&&!closing)?.065f:.225f,true);
        Quiet::Type(.5f,cy+.088f,closing?
            Tr(L"The voyage has just begun.",L"航海，才刚刚开始。",L"航海は、まだ始まったばかりだ。"):
            Tr(L"Open sea    ·    08:30",L"外海    ·    08:30",L"沖合    ·    08:30"),
            .021f,Quiet::Dim(Quiet::Pearl,a),.78f,.5f,.07f,true);
    }
    if(!closing){
        const float brief=Envelope(t,12.f,19.5f,.9f);
        if(brief>.001f){
            Quiet::Halo(.5f,.804f,.95f,.35f,Quiet::Dim(Quiet::Depth,.72f*brief));
            Quiet::Type(.5f,.779f,Tr(L"The map points to Gullhook Isle.",L"藏宝图指向鸥钩岛。",L"宝の地図が指すのは、鴎鉤島。"),
                .022f,Quiet::Dim(Quiet::Gold,brief),.83f,.5f,.045f,true);
            Quiet::Type(.5f,.833f,Tr(L"Find the pirate king’s treasure before the storm.",L"抢在风暴前，找到海盗王的宝藏。",L"嵐の前に海賊王の財宝を探せ。"),
                .03f,Quiet::Dim(Quiet::Pearl,brief),.85f,.5f,.055f,true);
        }
        if(!Auto() && t>.8f)Quiet::Type(.94f,.93f,Tr(L"F   Set sail",L"F   立即起航",L"F   出航"),.021f,
            Quiet::Dim(Quiet::Pearl,Ease((t-.8f)/.5f)),.28f,1,.06f,true);
    }else if(!Auto() && t>5.8f){
        Quiet::Type(.5f,.843f,Tr(L"P   Replay           F   Main menu",L"P   重新游玩           F   主菜单",L"P   もう一度           F   タイトルへ"),
            .022f,Quiet::Dim(Quiet::Pearl,Ease((t-5.8f)/.52f)),.76f,.5f,.045f,true);
    }
}
} // namespace Logbook

inline void DrawSequence(const XMMATRIX* view,const XMMATRIX* projection)
{
    const int stage=Stage();
    if(stage==0 || stage==9){
        Logbook::Bookend(stage==9);
        DrawSkipHint();
        if(Auto()){
            const float fade=stage==0?1.f-Logbook::Ease(Elapsed()/.82f):Logbook::Ease((Elapsed()-11.f)/.98f);
            if(fade>.001f)DrawHudQuad(g_hudFadeMesh,0,0,1,1,fade);
        }
        return;
    }
    if(Tidebreak::Exchange()){DrawSkipHint();return;}
    if(g_navalWheel.open){DrawNavalCommandWheel();return;}
    // A short warm overexposure covers the cut. Preserve a single crest
    // of light, including on a skipped frame or a late manual cue.
    if(stage==7){
        const float glint=Becoming::exposure();
        if(glint>.001f){
            Quiet::Wash(0,0,1,1,{1.f,.822f,.492f,glint});
            Quiet::Halo(.5f,.52f,1.58f,2.26f,{1.f,.976f,.851f,.81f*glint});
            if(glint>.82f)return;
        }
    }
    if(IsNavalHudHidden() && stage<7)return;
    const int cue=stage<=5?LandingCue():BattleCue();
    DrawSkipHint();
    if(cue==67 || (cue>=62 && cue<=66) || cue==70 || (stage==5 && PickupAge()<2.4f)){
        if(cue==70 && !Auto() && !story.activate){
            const float alpha=.80f+.15f*std::sin(3.4f*Elapsed());
            const auto txt=Logbook::Tr(L"Transform Bell into the Leviathan",L"贝尔化身海洋巨像",L"ベルが海の巨像に変身");
            Quiet::Halo(.5f,.76f,.55f,.19f,Quiet::Dim(Quiet::Depth,.63f));
            Quiet::Star(.5f,.719f,.029f,Quiet::Dim(Quiet::Gold,alpha));
            Quiet::Type(.5f,.766f,std::wstring(L"G    ")+txt,.026f,Quiet::Dim(Quiet::Pearl,alpha),.69f,.5f,.08f,true);
        }
        return;
    }
    if((stage==7 && (story.hullGoneAt>=0.f || (Crest()<14.5f && !Auto()) || Crest()<1.92f)) ||
       (stage==8 && (cue==80 || Elapsed()<5.28f || story.sunAt>=0)))return;
    if(!Auto()){
        if(stage>=3 && stage<=5 && IsWalkMode()){
            DrawPlayerDangerOverlay();
            DrawCrosshair();
            if(stage==4){Logbook::Meter(false);DrawOffscreenAttackWarning();}
            DrawAcquisitionNotices();
        }
        if(stage>=6){
            if(PirateControlledCreature::OwnsPlayer())DrawColossusHealthHud();
            else if(stage==6 && IsShipBattleActive())Logbook::Meter(true);
        }
        Logbook::Objective(cue);
        Logbook::Bearing(view,projection,cue);
    }
    Logbook::Chapter(stage);
}
} // namespace PiratePrologue
