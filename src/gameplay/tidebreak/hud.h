#pragma once
// The water is the warning surface. Type is submitted in the normal DX11 HUD
// pass; the existing workbench list is used only for anti-aliased strokes.
namespace Tidebreak {
inline XMMATRIX vp;
inline D3D11_VIEWPORT area;
const char* Glyphs(){return "";}
namespace Wake {
using namespace Quiet;
using Point=ImVec2;
using Color=ImU32;
inline const Wave* Urgent(float& seconds){
    const Wave* pick=nullptr;seconds=1.e6f;
    for(int i=0;i<Vessels();++i){
        const auto& w=duel.waves[playerSlots+i];
        if(!w.live)continue;
        for(int j=0;j<w.size;++j){
            const auto& s=w.shots[j];
            const float left=s.duration-s.age;
            if(!s.done&&left>0&&left<seconds){pick=&w;seconds=left;}
        }
    }
    return pick;
}
inline float Remaining(){float v=0;return Urgent(v)?v:0.f;}
inline bool OnScreen(Vec pos,Point& p){
    XMFLOAT4 h;XMStoreFloat4(&h,XMVector4Transform(XMVectorSet(pos.x,pos.y,pos.z,1),vp));
    if(h.w<.3f)return false;
    p={area.TopLeftX+(1+h.x/h.w)*area.Width*.5f,area.TopLeftY+(1-h.y/h.w)*area.Height*.5f};
    return true;
}
inline Color Rgba(Ink c,float a=1.f){
    return IM_COL32(int(c.x*255),int(c.y*255),int(c.z*255),int(255*Clamp(c.w*a)));
}
inline bool Covered(Vec v){
    const auto p=ShipVisualWorldToLocal(v,Mine(),g_game.shipYaw);
    const auto& h=Coast::Shape(0);
    return std::abs(p.z-h.centre)<h.length && std::abs(p.x)<Coast::Width(h,p.z);
}
inline void Mark(ImDrawList& pen,Vec p,float radius,float t){
    const float scale=std::clamp(H()/1000.f,.8f,2.1f);
    Point last{};
    bool connect=false;
    const Ink iron{.725f,.248f,.154f,1};
    const auto tint=Mix(iron,Rust,.18f+Ease((t-.62f)*3)*.66f);
    constexpr int steps=54;
    for(int i=0;i<=steps;++i){
        const float a=i*XM_2PI/steps;
        auto v=Plus(p,ShipForward(a),radius);
        v.y=ShipPhysicsWaveHeightAt(v.x,v.z,g_game.timeSeconds)+.083f;
        Point at;
        if(!OnScreen(v,at)||(duel.view!=1&&Covered(v))){
            connect=false;continue;
        }
        if(connect){
            const float tooth=std::sin(3*a+.8f*p.z)+.21f*std::cos(a*9)+.075f*std::sin(a*19);
            const float opacity=(.36f+.48f*Ease(.56f+tooth))*(.83f+.17f*t);
            if(tooth>-.91f){
                pen.AddLine(last,at,Rgba(Depth,.4f*opacity),scale*2.4f);
                pen.AddLine(last,at,Rgba(tint,opacity),scale*(1.13f+.3f*t));
            }
            if(tooth>.94f&&i%2==1)pen.AddCircleFilled(at,scale*.96f,Rgba(Pearl,.52f));
        }
        last=at;connect=true;
    }
}
inline bool Warning(){return Remaining()>.001f;}
#include "watch_marks.h"
#include "sight_guide.h"
inline void Strokes(ImDrawList& pen){
    if(Inspecting())return;
    Bearings(pen);
    const auto& d=duel;
    const float sc=H()/960.f;
    if(Warning()){
        const float t=1-Clamp(Remaining()/warning);
        for(int i=0;i<Vessels();++i){
            const auto& w=d.waves[playerSlots+i];
            if(!w.live)continue;
            for(int j=0;j<w.size;++j){
                const auto& shot=w.shots[j];
                if(!shot.done&&shot.age<shot.duration)
                    Mark(pen,shot.mark,(InStory()?1.49f:2.15f)+.32f*(1-t),1-Clamp((shot.duration-shot.age)/warning));
            }
        }
    }
    Sight::DrawGuide(pen);
    if(d.hit>0){
        Point p;
        if(OnScreen(NavalTransformPoint(d.hitPosition,NavalEnemyWorldMatrix(g_game.enemyShips[d.hitVessel])),p)){
            const float t=1-Clamp(d.hit/.78f);
            for(int n=0;n<4;++n){
                float a=XM_PIDIV2*(n+.5f),x=cosf(a)*sc,y=sinf(a)*sc;
                float u=9+14*Ease(t),v=u+10*(1-t);
                pen.AddLine({p.x+x*u,p.y+y*u},{p.x+x*v,p.y+y*v},Rgba(d.disrupted?Gold:Pearl,1-Ease(t)),(d.disrupted?2.6f:1.7f)*sc);
            }
        }
    }
}
inline std::wstring Clock(int seconds){
    wchar_t str[32]{};std::swprintf(str,32,L"%02d : %02d",seconds/60,seconds%60);return str;
}
inline std::wstring Sec(float duration){
    wchar_t str[24]{};std::swprintf(str,24,L"%.1f s",duration>0?std::max(duration,.1f):0.f);return str;
}
inline const wchar_t* ViewName(int i){
    return i==0?L10(L"Chase",L"追踪",L"追従"):i==1?L10(L"Overhead",L"俯瞰",L"俯瞰"):
        i==2?L10(L"Waterline",L"贴海",L"海面"):i==3?L10(L"Deck",L"甲板",L"甲板"):
        i==4?L10(L"Alongside",L"伴航",L"並走"):L10(L"Open sea",L"观浪",L"波間");
}
inline void Logbook(bool pause){
    const auto& d=duel;
    const float x=.067f,limit=.288f;
    Wash(0,0,1,1,Dim(Depth,pause?.32f:.10f));
    Edge(0,0,.67f,1,Dim(Depth,.96f),true);
    Type(x,.112f,pause?L10(L"Paused",L"战斗暂停",L"一時停止"):L10(L"Tidebreak",L"破潮",L"破潮"),
        .045f,Pearl,limit,0,EN()?.05f:.21f);
    Type(x,.176f,InStory()?L10(L"Break the blockade",L"突破双船拦截",L"二隻の包囲を突破"):sundown?L10(L"Sundown",L"逐日挑战",L"夕暮れの決闘"):
        storm?L10(L"Squall",L"风暴海峡",L"嵐の海峡"):L10(L"Open Water",L"远海对决",L"沖合の決闘"),.021f,Gold,.19f,0,.08f);
    Type(x+limit,.176f,Clock(int(d.time)),.022f,Mist,.09f,1);
    Rule(x,.206f,limit,Dim(Gold,.5f));
    const wchar_t* labels[]={
        L10(L"Sail steps / steer",L"帆档与转舵",L"帆の開閉・操舵"),
        L10(L"Single  /  broadside",L"点射  /  齐射",L"単発  /  一斉射撃"),
        L10(L"Trim / brace",L"调帆  /  防护",L"帆調整  /  防御"),
        L10(L"Adjust aim  /  reset",L"微调与回正",L"照準調整・リセット"),
        L10(L"Look around  /  zoom",L"环顾与缩放",L"見回す・ズーム"),
        ViewName(d.view),
        L10(L"Ship status",L"按住查看船况",L"長押しで船の状態"),
        L10(L"Hide interface",L"隐藏界面",L"表示切替"),
        L10(L"Retry  /  change weather",L"重试与切换天气",L"再挑戦・天候変更"),
        sundown?L10(L"Standard duel",L"普通对决",L"通常の決闘"):L10(L"Sundown challenge",L"逐日挑战",L"夕暮れの決闘"),
        pause?L10(L"Resume",L"继续战斗",L"再開"):L10(L"Pause",L"暂停",L"一時停止"),
        pause?L10(L"Quit Game",L"退出游戏",L"ゲーム終了"):L10(L"Close guide",L"收起帮助",L"ガイドを閉じる")};
    const wchar_t* keys[]={L"W S  /  A D",L10(L"LMB  /  Space",L"左键  /  空格",L"左クリック  /  Space"),L"Shift  /  X",
        L10(L"Mouse or arrows  /  Q",L"鼠标或方向键  /  Q",L"マウス・矢印  /  Q"),
        L10(L"RMB  /  Wheel",L"右键  /  滚轮",L"右クリック  /  ホイール"),
        InStory()?L"C  /  1 – 4":L"C  /  1 – 6",L"Tab",L"H",L"R  /  T",L"V",pause?L"P  /  Enter":L"P  /  Esc",pause?L"Esc":L"F1"};
    if(InStory()){
        labels[6]=L10(L"Switch target",L"切换目标",L"目標切替");
        labels[7]=L10(L"Hold for ship status",L"按住查看船况",L"長押しで船の状態");
        keys[7]=L"U";
        labels[8]=L10(L"Hide interface",L"隐藏界面",L"表示切替");
        keys[8]=L"H";
        labels[9]=L10(L"Pause",L"暂停",L"一時停止");
        keys[9]=L"Esc";
        labels[10]=L10(L"Back to battle",L"返回战斗",L"戦闘に戻る");
        keys[10]=L"F1";
    }
    for(int n=0;n<(InStory()?11:12);n++){
        const float y=.254f+n*.045f+(n>=6?.022f:0)+(n>=10?.088f:0);
        Type(x,y,labels[n],.020f,n==10?Pearl:Dim(Pearl,.9f),limit*.55f,0,0,true);
        Type(x+limit,y,keys[n],.019f,Gold,limit*.43f,1,0,true);
    }
    Type(x,.710f,d.view==1?
        L10(L"Gold · next shot    White · in flight",L"金环为下一发落点   白环跟随已发射的炮弹",L"金の円は次の着弾点、白い円は発射済みの弾"):
        L10(L"Arc · single shot    Ticks · spread",L"弧线为点射轨迹   两端短线为齐射范围",L"点線は単発の弾道、両端の線は一斉射撃の範囲"),
        .017f,Mist,limit,0,0,true);
    Rule(x,.735f,limit,Dim(Gold,.4f));
    Type(x,.765f,L10(L"Language",L"语言",L"言語"),.019f,Mist,limit*.49f,0,.028f,true);
    Type(x+limit,.765f,L10(L"English      L",L"简体中文      L",L"日本語      L"),.019f,Gold,limit*.48f,1,.035f,true);
}
inline const wchar_t* WindLabel(){
    const float wind=Wind();
    return wind>.43f?L10(L"Following",L"顺风",L"追い風"):
           wind<-.43f?L10(L"Headwind",L"逆风",L"向かい風"):L10(L"Crosswind",L"横风",L"横風");
}
inline void Ledger(){
    const auto& d=duel;
    const float left=.065f,right=.339f;
    Edge(0,0,.745f,1,Dim(Depth,.96f),true);
    Type(left,.24f,L10(L"Ship’s Log",L"航海日志",L"航海日誌"),.037f,Pearl,.19f,0,.13f);
    Type(right,.24f,Clock(int(d.time)),.02f,Mist,.07f,1);
    for(int i=0;i<=Vessels();++i){
        const float y=InStory()?.322f+i*.066f:.346f+i*.089f;
        const auto& ship=g_game.enemyShips[i?i-1:0];
        const int hp=i?ship.hull:g_game.ship.hull,cap=i?ship.maxHull:MaxHull();
        const auto name=InStory() ?
            (i==0?L10(L"Your ship",L"我方舰船",L"自船"):i==1?L10(L"Patrol I",L"巡逻艇一",L"哨戒船 一"):L10(L"Patrol II",L"巡逻艇二",L"哨戒船 二")) :
            (i?L10(L"Solstice",L"赤日号",L"赤日号"):L10(L"Tidebreak",L"破潮号",L"破潮号"));
        const bool locked=InStory() && i==Opponent();
        if(locked)Star(left-.012f,y,.009f,Gold);
        Type(left,y,name,.024f,locked?Gold:Pearl,.14f,0,.07f);
        Type(right,y,std::to_wstring(hp)+L"  /  "+std::to_wstring(cap),.021f,Mist,.115f,1);
        Rule(left,y+.032f,right-left,Dim(Mist,.38f));
        Rule(left,y+.032f,(right-left)*Clamp(float(hp)/std::max(1,cap)),i?Rust:Gold,.002f);
    }
    const wchar_t* rows[]={L10(L"Port",L"左舷",L"左舷"),L10(L"Starboard",L"右舷",L"右舷"),
        L10(L"Trim",L"调帆",L"帆調整"),L10(L"Range",L"距离",L"距離"),L10(L"Sail",L"帆量",L"帆の開き"),L10(L"Brace",L"防护",L"防御"),
        L10(L"Speed",L"航速",L"船速"),L10(L"Wind",L"风向",L"風向き")};
    for(int i=0;i<8;++i){
        const float y=.526f+.043f*i;
        Type(left,y,rows[i],.02f,Pearl,.135f,0);
        if(i<2){
            // Station readiness stays in the hold-to-inspect view.
            const auto& bank=d.mounts[0][i];
            const float width=std::min(.031f,.104f/std::max(1,bank.used));
            for(int j=0;j<bank.used;++j){
                const auto& port=bank.port[j];
                const float x=left+.089f+width*j;
                Rule(x,y+.005f,width*.77f,Dim(Mist,.29f),.0032f);
                const float load=1-Clamp(port.wait/Coast::Shape(0).interval);
                if(load>.01f)Rule(x,y+.005f,width*.77f*load,port.wait<=0?Gold:Mist,.0032f);
            }
        }
        const float n=i<2?d.ready[i]:i==5?d.guard.wait:d.gust;
        wchar_t speed[24]{};
        if(i==6)std::swprintf(speed,24,L"%.1f m/s",std::abs(g_game.shipSpeed));
        const std::wstring value=i==7?std::wstring(WindLabel()):i==6?std::wstring(speed):i==3?std::to_wstring(int(Range()))+L" m":i==4?std::to_wstring(int(d.speed*100+.5f))+L" %":
            n>0?Sec(n):std::wstring(L10(L"Ready",L"就绪",L"準備完了"));
        Type(right,y,value,.02f,Gold,.11f,1);
    }
}
inline void Ending(){
    const auto& d=duel;
    const float a=Ease((d.resultTime-1.65f)/.74f);
    if(a<.001f)return;
    Wash(0,0,1,1,Dim(Depth,.17f*a));
    Halo(.5f,.137f,.9f,.51f,Dim(Depth,.63f*a));
    Halo(.5f,.88f,1.4f,.44f,Dim(Depth,.70f*a));
    Type(.5f,.116f+.016f*(1-a),d.result>0?L10(L"Victory",L"胜利",L"勝利"):L10(L"Defeat",L"败北",L"敗北"),
        .053f,Dim(Pearl,a),.52f,.5f,EN()?.13f:.48f,true);
    Type(.5f,.186f,L"TIDEBREAK",.016f,Dim(Gold,a),.44f,.5f,.47f,true);
    const std::wstring summary=Clock(int(d.time-d.resultTime+.001f))+L"       "+L10(L"Hits   ",L"命中   ",L"命中   ")+
        std::to_wstring(d.landed)+L" / "+std::to_wstring(d.fired)+L"       "+L10(L"Perfect evades   ",L"完美闪避   ",L"完全回避   ")+std::to_wstring(d.dodged);
    Type(.5f,.835f,summary,.0235f,Dim(Pearl,a),.84f,.5f,0,true);
    Type(.5f,.912f,L10(L"Enter   Retry       V   Challenge       T   Weather       H   Hide       Esc   Quit",
        L"Enter   再战       V   切换挑战       T   天气       H   隐藏界面       Esc   退出游戏",
        L"Enter   再挑戦       V   挑戦切替       T   天候       H   表示切替       Esc   ゲーム終了"),
        .019f,Dim(Gold,Ease((d.resultTime-2.12f)/.5f)),.84f,.5f,0,true);
}
inline void Observation(){
    const auto& d=duel;
    if(d.hide && !d.paused)return;
    if(d.paused)Wash(0,0,1,1,Dim(Depth,.43f));
    const float base=d.paused?.367f:.831f;
    Halo(.5f,base+.071f,.90f,.25f,Dim(Depth,.87f));
    Type(.5f,base,d.paused?L10(L"Paused",L"已暂停",L"一時停止"):ViewName(d.view),
        .027f,Gold,.73f,.5f,.08f,true);
    Type(.5f,base+.051f,d.view==1?L10(
        L"1–6  Camera     PgUp / PgDn  Height     Right drag  Look     Wheel  Zoom     Q  Centre",
        L"1–6  切换镜头      PgUp / PgDn  升降      右键拖动  环顾      滚轮  缩放      Q  回正",
        L"1–6  視点     PgUp / PgDn  高度     右ドラッグ  見回す     ホイール  ズーム     Q  戻す"):L10(
        L"1–6  Camera     W S  Speed     A D  Helm     Right drag  Look     Wheel  Zoom     Q  Centre",
        L"1–6  切换镜头      W S  调速      A D  转舵      右键拖动  环顾      滚轮  缩放      Q  回正",
        L"1–6  視点     W S  速度     A D  舵     右ドラッグ  見回す     ホイール  ズーム     Q  戻す"),
        .020f,Pearl,.89f,.5f,0,true);
    const wchar_t* controls=d.paused?
        L10(L"P  Resume       L  Language       Esc  Quit",L"P  继续      L  语言      Esc  退出",L"P  再開      L  言語      Esc  終了"):
        L10(L"T  Weather     R  Restart     H  Hide     Esc  Pause",
            L"T  切换天气      R  重新出航      H  隐藏      Esc  暂停",
            L"T  天候      R  再出航      H  非表示      Esc  一時停止");
    Type(.5f,base+.093f,controls,.019f,Mist,.84f,.5f,0,true);
}
inline void Ribbon(){
    const auto& d=duel;
    if(d.observing){Observation();return;}
    if(d.paused){Logbook(!d.help);return;}
    if(d.hide)return;
    if(d.result){Ending();return;}
    if(d.help){Logbook(false);return;}
    if(Inspecting()){Ledger();return;}
    Halo(.5f,.855f,X(.34f),.172f,Dim(Depth,.52f));
    if(d.shock>0){
        const float force=d.shock/.56f;
        Edge(0,0,.17f,1,Dim(Rust,.29f*force),true);
        Edge(.83f,0,.17f,1,Dim(Rust,.29f*force));
    }
    const bool alarm=Warning();
    std::wstring line;
    float opacity=1;
    Ink tone=Pearl;
    if(d.guard.response>0){
        line=std::wstring(d.guard.clean?L10(L"Timed brace",L"精准防护",L"ジャスト防御"):
            L10(L"Braced",L"已防住",L"防御成功"))+L"   ·   "+L10(L"Saved ",L"减伤 ",L"軽減 ")+std::to_wstring(d.guard.saved);
        tone=d.guard.clean?Gold:Foam;
    }else if(d.guard.cover>0){
        line=L10(L"Bracing",L"全员防护",L"防御中");tone=Foam;
    }else if(d.crossingShip>0 && (!alarm||d.collisionIn<Remaining())){
        const bool brace=d.guard.wait<=0 && d.collisionIn<1.13f;
        line=brace?L10(L"Collision risk    X   Brace",L"即将相撞    X   防护",L"衝突注意    X   防御"):
            L10(L"Collision risk    A / D   Steer",L"小心相撞    A / D   转舵",L"衝突注意    A / D   操舵");
        tone=Gold;
    }else if(alarm){
        float left=0;const auto* urgent=Urgent(left);
        if(!urgent)return;
        const bool right=Dot2D(Sub3D(g_game.enemyShips[urgent->vessel].worldPosition,Mine()),ShipRight(g_game.shipYaw))>0;
        const auto side=right?L10(L"Starboard",L"右舷来袭",L"右舷から攻撃"):L10(L"Port",L"左舷来袭",L"左舷から攻撃");
        const auto cue=d.guard.wait<=0&&left<=1.29f?L10(L"X  Brace",L"X  防护",L"X  防御"):
            d.gust<=0 && d.speed>.015f && !urgent->lane?L10(L"Shift  Trim",L"Shift  调帆",L"Shift  帆調整"):
                L10(L"A / D  Evade",L"A / D  转舵",L"A / D  回避");
        line=std::wstring(side)+L"     "+cue;
        tone=left<.7f?Gold:Pearl;
    }else if(d.sighted>=0){
        line=L10(L"Release RMB to switch target",L"松开右键切换目标",L"右クリックを離して目標切替");tone=Gold;
    }else if(d.collisionCue>0){
        line=std::wstring(L10(L"Collision   ·   Hull ",L"碰撞   ·   船体 ",L"衝突   ·   船体 "))+std::to_wstring(g_game.ship.hull);
    }else if(d.order.show>.02f){
        line=d.speed<=.01f?L10(L"Sails furled",L"收帆",L"帆を畳む"):
            d.speed>.99f?L10(L"Full sail",L"满帆",L"全帆"):
            std::abs(d.speed-.5f)<.025f?L10(L"Half sail",L"半帆",L"半帆"):
            std::wstring(L10(L"Sail  ",L"帆量  ",L"帆の開き  "))+std::to_wstring(int(d.speed*100+.5f))+L" %";
        opacity=Ease(d.order.show/.3f);
    }else if(d.disrupted&&d.hit>0){
        line=L10(L"Enemy slowed",L"敌船失速",L"敵船が減速");tone=Gold;
    }else if(d.perfect>0){
        tone=Foam;opacity=Ease(d.perfect/.36f);
        line=L10(L"Perfect evade   ·   Reload −1.65 s",L"完美闪避   ·   装填 −1.65 秒",L"完全回避   ·   装填 −1.65 秒");
    }else if(d.shock>0||d.wake[0]>.04f){
        line=std::wstring(L10(L"Hull   ",L"船体   ",L"船体   "))+std::to_wstring(g_game.ship.hull)+L" / "+std::to_wstring(MaxHull());
        opacity=Ease(d.wake[0]/.4f);
    }else if(d.cameraPulse>0){
        opacity=Ease(d.cameraPulse/.4f);line=ViewName(d.view);
        if(Bearing() && d.ready[Bank()]<=0 && !d.orbit)
            line+=d.view==1?L10(L"    ·    Impact",L"    ·    预计落点",L"    ·    予想着弾点"):
                L10(L"    ·    Trajectory",L"    ·    点射轨迹",L"    ·    単発の軌道");
    }else if(d.hit>0){
        line=std::wstring(L10(L"Hit   ",L"命中   ",L"命中   "))+L"−"+std::to_wstring(int(d.damage));
        opacity=Ease(d.hit/.31f);tone=Gold;
    }else if(d.miss>0){
        line=L10(L"Miss",L"落水",L"外れ");opacity=Ease(d.miss/.31f);
    }else if(!Bearing()){
        const float angle=WrapAngle(Yaw(Mine(),Theirs())-g_game.shipYaw-Side()*XM_PIDIV2);
        if(Range()>=112.f)
            line=L10(L"W   Close the gap",L"W   靠近敌舰",L"W   敵船に近づく");
        else if(d.speed<=.01f&&std::abs(g_game.shipSpeed)<.4f)
            line=L10(L"W   Set sail",L"W   升帆",L"W   帆を開く");
        else line=angle>0?L10(L"D   Turn right",L"D   向右转舵",L"D   右へ"):L10(L"A   Turn left",L"A   向左转舵",L"A   左へ");
    }else if(d.ready[Bank()]>0){
        const auto& other=g_game.enemyShips[1-d.target];
        const bool swap=Exchange() && crossing.count==2 && other.active && other.hull>0 &&
            other.sinkingTimer<=0 && Bank()!=(std::sin(Yaw(Mine(),other.worldPosition)-g_game.shipYaw)>0) &&
            d.ready[1-Bank()]<=0 && Length2D(Mine(),other.worldPosition)<112.f &&
            std::abs(std::sin(Yaw(Mine(),other.worldPosition)-g_game.shipYaw))>.69f;
        if(swap)line=L10(L"Tab   Switch to loaded side",L"Tab   换目标 · 对舷就绪",L"Tab   装填済みの舷に切替");
        else if(d.ready[Bank()]>.44f||d.keys[VK_SPACE]||d.expiry>0)
            line=std::wstring(Bank()?L10(L"Starboard   ",L"右舷   ",L"右舷   "):L10(L"Port   ",L"左舷   ",L"左舷   "))+Sec(d.ready[Bank()]);
        tone=Gold;
    }else if(d.aimPulse>0&&fabsf(d.offset)+fabsf(d.depth)>2.f){
        line=L10(L"Q   Reset aim",L"Q   回正瞄准点",L"Q   照準を戻す");opacity=Ease(d.aimPulse/.28f);
    }else if(d.boost>0){
        line=std::wstring(L10(L"Trim",L"调帆",L"帆調整"))+L"   ·   "+WindLabel();
        opacity=Ease(d.boost/.4f);
    }else if(Coast::Alive(Opponent())){
        const auto& bank=d.mounts[0][Bank()];
        int available=0;
        for(int j=0;j<bank.used;++j)available+=bank.port[j].wait<=0;
        if(available>1)
            line=L10(L"Space   Broadside      LMB   Single",L"空格   齐射      左键   点射",L"Space   一斉射撃      左クリック   単発");
        else if(available==1)
            line=L10(L"LMB   Single",L"左键   点射",L"左クリック   単発");
        opacity=d.volleys?.78f:Ease(d.time/.24f);
    }
    if(!line.empty()){
        Halo(.5f,.922f,alarm?.41f:.68f,.165f,Dim(Depth,opacity*.78f));
        Type(.5f,.927f,line,.023f,Dim(tone,opacity),.68f,.5f,.026f,true);
    }
}
} // namespace Wake
void Project(const XMMATRIX& v,const XMMATRIX& p,const D3D11_VIEWPORT& rect){
    vp=v*p;area=rect;
    Wake::Ribbon();
}
void Draw(){
    if(duel.observing)return;
    if(area.Width<1||area.Height<1||duel.hide||duel.paused||duel.result||duel.help)return;
    auto* pen=ImGui::GetBackgroundDrawList();
    pen->PushClipRect({area.TopLeftX,area.TopLeftY},{area.TopLeftX+area.Width,area.TopLeftY+area.Height},true);
    Wake::Strokes(*pen);
    pen->PopClipRect();
}
} // namespace Tidebreak
