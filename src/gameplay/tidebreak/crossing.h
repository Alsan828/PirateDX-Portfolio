#pragma once
// Story adapter. The positions stay in the voyage world and the actual
// vessel identities survive camera cuts. The standalone match retains
// its own rules, end screen and control bindings.
namespace Tidebreak {
namespace PassageAI {
inline bool Live(int i){
    return i>=0 && i<crossing.count && crossing.foundered[i]<0 && g_game.enemyShips[i].hull>0;
}
inline void Target(int i){
    auto& d=duel;
    if(d.target==i || !Live(i))return;
    d.target=i; d.offset=d.depth=0;d.hit=d.miss=0;
    d.focusCue=1.7f;
    d.sighted=-1;
    if(!d.orbit)d.look=0;
    Log("focus");
}
inline void SetTargets(){
    auto& d=duel;
    if(!Live(d.target))Target(1-d.target);
    // Give each shot a fresh opportunity, alternating banks in the reel.
    // A player's explicit lock is never stolen just because a gun is ready.
    if(!PiratePrologue::Auto() || d.time<crossing.next)return;
    const int wanted=crossing.sequence%2;
    for(int i:{wanted,1-wanted}){
        if(!Live(i))continue;
        bool available=false;
        { Focus f(i);available=Bearing() && d.ready[Bank()]<=0; }
        if(available){Target(i);break;}
    }
}
// The two light vessels take separate closing lanes then follow long
// crossing legs. Only the ship's velocity is eased; no scripted teleports.
inline void Pursue(float dt,int i){
    Focus scope(i);
    auto& e=Rival();auto& d=duel;
    if(crossing.foundered[i]>=0){
        UpdateSinkingShipBattleEnemy(e,dt);
        return;
    }
    const float sign=crossing.bearing[i];
    const bool coming=crossing.phase==Passage::Approach;
    const float phase=.20f*d.time+i*1.72f;
    const float beam=sign*(coming?31.f+i*9.f:31.f+5.2f*std::sin(phase*.91f)+i*4.2f);
    const float fore=coming?(3.f+6.f*i):(7.f*std::cos(phase)+4.2f*std::sin(phase*.55f));
    // One patrol presses ahead while its mate shadows the wake. Keep the
    // exchange independent of player focus and the timed cinematic approach.
    const bool helm=!coming && !PiratePrologue::Auto();
    float wing=beam,station=fore;
    if(helm){
        const float enter=SmoothStep01(Clamp01(d.time/4.5f));
        const float pass=std::sin(d.time*.296f+.24f);
        const bool alone=!Live(1-i);
        const float beamGoal=i?36.f+7.f*std::cos(d.time*.28f):26.f-5.f*pass;
        const float foreGoal=i?-11.f*pass+3.f*std::sin(d.time*.2f):14.f*pass;
        const float turn=std::clamp(g_game.shipAngularVelocity*7.f,-3.f,3.f);
        wing+=enter*(sign*(beamGoal-turn*sign)-beam);
        station+=enter*(foreGoal-fore);
        // Do not teleport to a different lane when a partner goes down.
        if(alone){
            const float close=SmoothStep01(Clamp01((d.time-crossing.foundered[1-i])*.38f));
            wing*=1-.21f*close;
            station+=close*7.f*std::sin(d.time*.6f+.1f);
        }
    }
    auto goal=ShipLocalToWorld({wing,0,station},Mine(),g_game.shipYaw);
    auto delta=Sub3D(goal,e.worldPosition);delta.y=0.f;
    // During the surge, do not rubber band a patrol onto the player.
    const float sail=std::min(5.f,std::max(1.3f,g_game.shipSpeed));
    Vec v=Plus(Scale3D(ShipForward(g_game.shipYaw),sail),delta,coming?.38f:.29f);
    auto other=Sub3D(e.worldPosition,g_game.enemyShips[1-i].worldPosition);
    float apart=Length3D(other);
    if(Live(1-i)&&apart<14.f)v=Plus(v,Normalize3D(other,ShipRight(g_game.shipYaw)),(14.f-apart)*.51f);
    const float range=Range();
    const auto away=ShipForward(Yaw(Mine(),Theirs()));
    if(range<15.f)v=Plus(v,away,(15.f-range)*.4f);
    if(range>86.f)v=Plus(v,away,-(range-86.f)*.13f);
    const float mag=Length3D(v);
    const float cap=coming?9.5f:10.85f;
    if(mag>cap)v=Scale3D(v,cap/mag);
    if(helm){
        const float loss=Clamp01(d.flinch[i].delay*1.7f);
        v=WeatherDrive(Scale3D(v,1.f-.49f*loss),e.yaw,crossing.heave[i]);
        // Retain momentum across hard helm changes. Avoid lateral snaps to a moving goal.
        auto add=Sub3D(v,e.worldVelocity);
        const float step=std::min(Blend(1.78f,dt),dt*4.25f/std::max(.001f,Length3D(add)));
        e.worldVelocity=Plus(e.worldVelocity,add,step);
    }else e.worldVelocity=Plus(e.worldVelocity,Sub3D(v,e.worldVelocity),Blend(2.45f,dt));
    e.worldPosition=Plus(e.worldPosition,e.worldVelocity,dt);
    e.worldPosition.y=0.f;
    float chase=std::atan2(e.worldVelocity.x,e.worldVelocity.z);
    if(Length3D(e.worldVelocity)<.87f)chase=g_game.shipYaw;
    e.angularVelocity=std::clamp(WrapAngle(chase-e.yaw)*1.95f,-.87f,.87f);
    e.yaw=WrapAngle(e.yaw+e.angularVelocity*dt);
    e.position=ShipVisualWorldToLocal(Theirs(),Mine(),g_game.shipYaw);
    e.approach=1;e.reload=999.f;
}
inline void Act(float dt){
    auto& d=duel;
    SetTargets();
    const bool reel=PiratePrologue::Auto();
    if(reel){
        d.held=d.time>=crossing.next;
        for(int i=0;i<crossing.count;++i){
            const auto& w=d.waves[playerSlots+i];
            if(w.live && i==0 && w.shots[0].age>-.68f && w.shots[0].age<.07f)TrimSails();
        }
    }
    if((d.held||d.expiry>0||d.keys[VK_SPACE]) && Live(d.target) && TryFire()){
        d.expiry=0;
        if(reel){
            ++crossing.sequence;
            // A miss costs a short recovery, not another full beat. Only
            // confirmed contacts advance the reel's firing schedule.
            const float beat=1.10f+3.75f*float(d.landed+1);
            crossing.next=std::max(d.time+1.25f,beat);
            d.held=false;
        }
    }
    d.expiry=std::max(0.f,d.expiry-dt);
    // A short spacing for readable cues, not a fleet-wide reload or flight lock.
    crossing.separation=std::max(0.f,crossing.separation-dt);
    for(int i=0;i<crossing.count;++i){
        auto& w=d.waves[playerSlots+i];
        if(!Live(i)||w.live||d.flinch[i].delay>0||d.time<crossing.readyAt[i]||crossing.separation>0)continue;
        Focus f(i);
        if(Range()>110 || std::abs(std::sin(Yaw(Theirs(),Mine())-Rival().yaw))<.5f)continue;
        if(Begin(w,false)){
            crossing.readyAt[i]=d.time+7.75f+float(i)*.44f;
            crossing.separation=1.76f;
        }
    }
}
inline void Wakes(){
    auto& d=duel;
    for(int i=0;i<2;++i){
        Focus f(i);
        if(crossing.foundered[i]>=0 || Rival().hull>0)continue;
        crossing.foundered[i]=d.time;
        SinkShipBattleEnemy(Rival(),Rival().position);
        Log(i?"starboard_down":"port_down");
        // A signal that hasn't left the sinking ship is cancelled.
        // Arcs already visible finish in world space.
        Wave& w=d.waves[playerSlots+i];
        if(w.live && w.vessel==i && !w.shots[0].launched)w=Wave{};
    }
    if(!Live(0) && !Live(1)){
        crossing.phase=Passage::Clear;
        ClearInputs();
        PiratePrologue::Notify(PiratePrologue::Call::Victory);
        PiratePrologue::story.victoryAt=PiratePrologue::Elapsed();
        Log("patrol_clear");
    }
}
}
void EndPassage(){
    if(crossing.phase==Passage::None)return;
    Chime::Silence();
    if(crossing.priorFog>=0)g_game.debugFogProfile=crossing.priorFog;
    storm=crossing.oldStorm;sundown=crossing.oldDusk;
    crossing=Crossing{};duel=Round{};
}
void OpenPassage(bool flagship){
    EndPassage();
    Chime::Prepare();
    Quiet::inspect=false;
    crossing.oldStorm=storm;crossing.oldDusk=sundown;
    storm=true;sundown=false;
    crossing.phase=flagship?Passage::Flag:Passage::Approach;
    crossing.count=flagship?1:2;
    duel=Round{};
    duel.speed=.34f;
    if(!flagship){
        for(int i=0;i<2;++i){
            auto& e=g_game.enemyShips[i];
            const float sign=i==0?-1.f:1.f;
            crossing.bearing[i]=sign;
            e.worldPosition=ShipLocalToWorld({sign*(26.f+6.f*i),0,51.f+12.f*i},Mine(),g_game.shipYaw);
            e.worldPosition.y=0;
            e.position=ShipVisualWorldToLocal(e.worldPosition,Mine(),g_game.shipYaw);
            e.worldVelocity=Scale3D(ShipForward(g_game.shipYaw),-2.2f);
            e.yaw=WrapAngle(g_game.shipYaw+XM_PI);
            e.hull=e.maxHull=patrolHealth;
            e.reload=999.f;e.grappleLocked=false;
        }
    }
    Coast::Stations();
    SyncPrimaryEnemyShipFields();
    Log(flagship?"flag_entry":"patrol_entry");
}
void EnterExchange(){
    crossing.phase=Passage::Exchange;
    auto& d=duel;
    d.time=0;d.nextLog=0;d.prime=true;
    crossing.readyAt={4.8f,7.05f};
    d.cameraYaw=Yaw(Mine(),Theirs())-.48f;
    ResetGameKeys();ClearInputs();
    if(PlayerCannonActive())ExitPlayerCannon(false);
    if(g_game.mode!=PlayerMode::ShipSteering)
        PiratePrologue::Cove::Helm(Mine(),g_game.shipYaw,std::max(.1f,g_game.shipSpeed));
    g_game.shipAnchorDeployed=false;
    g_game.shipAnchorDrop=0;
    if(!PiratePrologue::Auto() && !PiratePrologue::Review())CaptureMouse(g_renderer.hwnd,true);
    if(!PiratePrologue::Auto()){
        d.view=0;d.focusCue=2.8f;
        // Keep storm waves, visibility at sea level matches the storm duel.
        crossing.priorFog=g_game.debugFogProfile;
        g_game.debugFogProfile=2;
    }
    Log("patrol_play");
}
void Curtain(){
    if(!InStory() || crossing.phase!=Passage::Flag || duel.incoming)return;
    Begin(duel.waves[playerSlots],false);
}
bool PassageClear(){return InStory() && crossing.phase==Passage::Clear;}
void ApplyStoryPose(const ShipBattleEnemyShip& ship,Vec& vec,bool rotation){
    if(!InStory()){
        if(!PiratePrologue::Active() || PiratePrologue::Stage()!=7 || &ship!=&g_game.enemyShips[0])return;
        const auto& state=PiratePrologue::Blockade::run;
        if(!state.surfaceReady)return;
        const auto& pose=state.flagshipMotion;
        const float fade=1.f-NavalSinkingEase(ship.sinkingTimer/kNavalSinkingDuration);
        if(rotation){
            vec.x=pose.pitch*fade+.38f*NavalSinkingEase((ship.sinkingTimer-1.f)/8.f);
            vec.z=pose.roll*fade+ShipBattleSideSign(ship.side)*.62f*NavalSinkingEase(ship.sinkingTimer/6.f);
        }else vec.y=ship.worldPosition.y+pose.bob*fade-NavalSinkingDepth(ship);
        return;
    }
    for(int i=0;i<crossing.count;++i){
        if(&ship!=&g_game.enemyShips[i] || ship.sinkingTimer>0 || !duel.waveReady)continue;
        const auto& pose=crossing.heave[i];
        const auto& h=duel.wear[i+1];
        if(rotation){vec.x=pose.pitch;vec.z=pose.roll+h.list+h.pulse;}
        else vec.y=ship.worldPosition.y+pose.bob;
        break;
    }
}
bool StoryInput(HWND hwnd,UINT m,WPARAM k,LPARAM param){
    // The bridge, the cinematic and the duel never share a key with
    // the legacy command wheel, deck traversal or the match restart keys.
    const bool key=m==WM_KEYDOWN || m==WM_KEYUP;
    const bool pointer=m==WM_LBUTTONDOWN || m==WM_LBUTTONDBLCLK || m==WM_LBUTTONUP ||
        m==WM_RBUTTONDOWN || m==WM_RBUTTONUP || m==WM_MOUSEWHEEL;
    if(m==WM_KILLFOCUS || (m==WM_ACTIVATEAPP&&!k)){ClearInputs();return false;}
    if(PiratePrologue::Blocked()){ClearInputs();return false;}
    if(key && (k==VK_ESCAPE || k==VK_CONTROL || (k>=VK_NUMPAD0 && k<=VK_NUMPAD8))){
        ClearInputs();duel.help=false;return false;
    }
    if(!Exchange() || PiratePrologue::Auto()){
        if(PiratePrologue::Auto() && key && k=='L')return false;
        if(!PiratePrologue::Auto() && crossing.phase==Passage::Approach && key &&
           (k=='W' || k=='A' || k=='S' || k=='D'))return false;
        return key || pointer || m==WM_CHAR;
    }
    if(key){
        if(k==VK_F1 || (duel.help && k=='L')){
            ClearInputs();
            return Input(hwnd,m,k,param);
        }
        if(duel.help)return true;
        if(k==VK_TAB){
            if(m==WM_KEYDOWN && !(param&(1LL<<30)))PassageAI::Target(1-duel.target);
            return true;
        }
        if(k!='U' && k!=VK_SHIFT && k!=VK_SPACE && k!='A' && k!='S' && k!='D' &&
           k!='W' && k!='X' && k!='C' && k!='H' && k!='Q' && !(k>=VK_LEFT&&k<=VK_DOWN) && !(k>='1'&&k<='4'))return true;
    }
    if(duel.help)return pointer || m==WM_CHAR;
    return Input(hwnd,m,k,param);
}
void SeaStep(float dt){
    if(dt<=0 || !InStory())return;
    auto& d=duel;
    d.time+=dt;
    g_game.shipBattleTimer+=dt;
    const bool initialized=d.waveReady;
    for(int i=0;i<crossing.count;++i){
        d.waveReady=initialized;
        Focus f(i);SailMotion(dt);
        if(crossing.phase!=Passage::Flag)PassageAI::Pursue(dt,i);
    }
    AdvanceClocks(dt);
    if(Exchange()){
        Coast::Contacts(dt);Trim(dt);PassageAI::Act(dt);
    }
    FlightStep(dt);
    if(Exchange()){
        PassageAI::Wakes();
        if(Exchange() && !PassageAI::Live(d.target))PassageAI::Target(1-d.target);
    }
    UpdateDamage(dt);
    SyncPrimaryEnemyShipFields();
    g_game.shipBattleFeedback.nearestDistance=Range();
    if(Exchange() && !PiratePrologue::Auto())FollowDeck(dt);
    if(d.time>=d.nextLog){d.nextLog=d.time+1;Log("story");}
}
}
