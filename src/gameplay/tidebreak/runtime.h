#pragma once
namespace Tidebreak {
inline ShipBattleEnemyShip& Rival(){return g_game.enemyShips[duel.target];}
inline Vec Mine(){return g_game.shipPosition;}
inline Vec Theirs(){return Rival().worldPosition;}
inline Vec Plus(Vec a,Vec b,float f=1.f){return {a.x+b.x*f,a.y+b.y*f,a.z+b.z*f};}
inline float Yaw(Vec a,Vec b){return std::atan2(b.x-a.x,b.z-a.z);}
inline float Range(){return Length2D(Mine(),Theirs());}
inline Vec Sailing(){return {g_game.shipVelocity.x,0,g_game.shipVelocity.y};}
inline float Wind(){return std::sin(g_game.shipYaw)*g_game.windDirection.x+std::cos(g_game.shipYaw)*g_game.windDirection.y;}
inline float Blend(float n,float dt){return 1-std::exp(-n*dt);}
inline float Side(){return std::sin(Yaw(Mine(),Theirs())-g_game.shipYaw)>0?1.f:-1.f;}
inline int Bank(){return Side()>0?1:0;}
inline float Cross(){return std::abs(std::sin(Yaw(Mine(),Theirs())-g_game.shipYaw));}
inline bool Bearing(){return Cross()>.69f && Range()<112.f;}
inline float Span(){return std::clamp(.65f+Range()*.010f,.8f,1.8f);}
#include "sight_input.h"
void Log(const char* kind){
    auto& d=duel;
    char msg[480];
    std::snprintf(msg,sizeof(msg),"%s sec=%.2f view=%d storm=%d hull=%d rival=%d dist=%.1f angle=%.1f speed=%.2f gust=%.2f fired=%d hit=%d dodged=%d waves=%d side=%d port=%.2f star=%.2f result=%d steer=%d dusk=%d lane=%d vessel=%d phase=%d sail=%.3f yaw=%.3f rate=%.3f cam=%.3f",
       kind,d.time,d.view,int(storm),g_game.ship.hull,Rival().hull,Range(),WrapAngle(Yaw(Mine(),Theirs())-g_game.shipYaw)*57.296f,g_game.shipSpeed,d.gust,d.fired,d.landed,d.dodged,d.incoming,Bank(),d.ready[0],d.ready[1],d.result,int(g_game.mode==PlayerMode::ShipSteering),int(sundown),int(d.waves[playerSlots].lane),d.target,int(crossing.phase),d.speed,g_game.shipYaw,g_game.shipAngularVelocity,d.cameraYaw);
    WriteRuntimeDiagnostic("tidebreak",msg);
}
#include "coast.h"
void Launch(bool squall){
    if(Active()) {Chime::Silence();enabled=false; LeaveNavalTest(true);}
    restart=false; enabled=true; storm=squall;
    SelectNavalTestPreset(5);
    auto& cfg=g_navalTestConfig;
    cfg.enemyTactic=int(EnemyShipTactic::Gunner);
    cfg.enemyGuards=0;cfg.crewCount=4;cfg.enemyWindMage=0;cfg.boardingAssist=0;
    cfg.side=1;cfg.distance=54;cfg.weather=storm?6:sundown?2:8;cfg.seed=2109;
    BeginDeferredLaunch(DeferredLaunchKind::NavalTest);
}
void Start(){
    Chime::Prepare();
    const int savedView=duel.observing?duel.view:-1;
    const bool carryLens=savedView==1 && duel.keepHeight;
    const float oldStops=duel.liftStops,oldTilt=duel.tilt,oldLook=duel.look,oldZoom=duel.zoom;
    duel=Round{};
    auto& e=Rival();
    e.worldPosition=ShipLocalToWorld({48,0,12},Mine(),g_game.shipYaw);
    e.worldPosition.y=0;e.yaw=g_game.shipYaw+.08f;
    e.worldVelocity=Scale3D(ShipForward(e.yaw),3.25f);
    e.position=ShipVisualWorldToLocal(Theirs(),Mine(),g_game.shipYaw);
    e.approach=1;e.reload=999;e.maxHull=e.hull=sundown?720:540;
    e.tactic=EnemyShipTactic::Gunner;e.grappleLocked=false;
    g_game.ship.hull=MaxHull();g_game.shipSpeed=3.4f;
    auto f=ShipForward(g_game.shipYaw);
    g_game.shipVelocity={f.x*3.4f,f.z*3.4f};
    g_game.firstPerson=false;g_game.shipTopDownCamera=false;
    g_game.fixedShipSailOpen=g_game.fixedShipSailTarget=1;
    g_game.shipAnchorDeployed=false;g_game.shipAnchorDrop=0;
    g_game.pauseMenuOpen=false;
    // The preset selects the sky clock as well as the weather field.
    // Keep storm waves and precipitation. Allow a clear line of sight between decks.
    g_game.debugFogProfile=storm?2:1;
    if(!storm)g_game.gameTimeSeconds=sundown?DebugWeatherPresetCycle(2)*kWeatherDayCycleSeconds:15.15f*3600.f;
    // Optional standalone waterline entry; consume the request once.
    static bool waterlineEntry=[]{
        wchar_t flag[4]{};
        return GetEnvironmentVariableW(L"PIRATEDX_SEALIGHT_STORM",flag,4)==1 && flag[0]==L'1';
    }();
    // The observation shortcuts share the actual voyage clock, rig,
    // controls and wave model. Only this standalone launch omits the rival.
    wchar_t observe[4]{};
    duel.observing=!InStory() && (waterlineEntry || savedView>=0) &&
        GetEnvironmentVariableW(L"PIRATEDX_SEALIGHT_OBSERVE",observe,4)==1 && observe[0]==L'1';
    if((waterlineEntry && storm) || duel.observing){
        wchar_t lens[4]{};
        const bool observer=GetEnvironmentVariableW(L"PIRATEDX_SEALIGHT_VIEW",lens,4)==1 &&
            (lens[0]==L'5'||lens[0]==L'6'||(lens[0]==L'2' && duel.observing));
        duel.view=observer?int(lens[0]-L'1'):2;duel.hide=true;
    }
    waterlineEntry=false;
    duel.cameraYaw=Yaw(Mine(),Theirs())-(duel.view==2?.59f:.48f);
    if(duel.observing){
        duel.liftHome=duel.view==1?1.545f:0.f;
        if(savedView>=0)duel.view=savedView;
        duel.liftStops=carryLens?oldStops:duel.liftHome;
        if(carryLens){duel.look=oldLook;duel.tilt=oldTilt;duel.zoom=oldZoom;}
        for(auto& hull:g_game.enemyShips)hull.active=false;
        duel.cameraYaw=g_game.shipYaw+.19f;
        WriteRuntimeDiagnostic("tidebreak","observation start");
    }
    SyncPrimaryEnemyShipFields();
    Coast::Stations();
    Log("start");
}
void ClearInputs(){
    duel.sighted=-1;duel.keys.fill(false);duel.held=duel.orbit=duel.volleyOrder=false;duel.expiry=0;duel.order.key=0;
    duel.liftRate=0;
}
void Pause(HWND hwnd,bool pause){
    ClearInputs();duel.paused=pause;
    if(pause)Chime::Silence();
    CaptureMouse(hwnd,!pause && !PirateUiValidationInput::Enabled());
    Log(pause?"pause":"resume");
}
namespace PassageAI { inline void Target(int i); }
// The framed ship is a preview. It never redirects a shot already in flight.
inline void AcceptLook(){
    auto& d=duel;
    if(!d.orbit || d.sighted<0 || !Exchange() || !Coast::Alive(d.sighted+1))return;
    const int next=d.sighted;
    d.cameraYaw=WrapAngle(d.cameraYaw+d.look);d.look=0;
    PassageAI::Target(next);
    Log("look_lock");
}
bool Input(HWND hwnd,UINT m,WPARAM k,LPARAM param){
    auto& d=duel;
    if(m==WM_KILLFOCUS || (m==WM_ACTIVATEAPP&&!k)){
        ClearInputs();
        if(!PirateUiValidationInput::Enabled()&&!d.paused&&!d.result)Pause(hwnd,true);
        return false;
    }
    if(m==WM_KEYUP){
        if(k<256 && d.keys[k]){
            if(k=='W'||k=='S')d.order.Release(int(k),d.speed);
            d.keys[k]=false;
        }
        return true;
    }
    if(m==WM_KEYDOWN){
        if(k>=256 || (param&(1LL<<30)))return true;
        if(Active() && d.help && (k==VK_ESCAPE||k==VK_F1||k=='P'||k==VK_RETURN)){
            d.help=false;
            if(k=='P'){ClearInputs();return true;}
            Pause(hwnd,false);return true;
        }
        if(k==VK_ESCAPE){if(d.result || d.paused)PostMessage(hwnd,WM_CLOSE,0,0);else Pause(hwnd,true);return true;}
        if(d.observing && k=='V')return true;
        if(k=='R'||k=='T'||k=='V'){
            d.keepHeight=k=='T' && d.observing && d.view==1;
            if(k=='T')storm=!storm;
            if(k=='V')sundown=!sundown;
            restart=true;return true;
        }
        if(k=='P'||k==VK_RETURN){if(d.result)restart=true;else Pause(hwnd,!d.paused);return true;}
        if(k=='L' && (d.paused||d.help||d.result)){CycleGameLanguage();return true;}
        if(d.observing && (k=='H'||k==VK_F1)){d.hide=!d.hide;return true;}
        if(k=='H'){d.hide=!d.hide;return true;}
        if(k==VK_F1){
            if(Active() && (d.result||d.paused))return true;
            d.help=!d.help;d.hide=false;
            if(Active())Pause(hwnd,true);
            return true;
        }
        if(d.paused)return true;
        if(k=='C'||(k>='1'&&k<=(InStory()?'4':'6'))){
            // The chase cycle keeps the same four gameplay views. The two
            // long lenses have dedicated keys and C always returns to chase.
            d.view=k=='C'?(d.observing?(d.view+1)%6:d.view>=4?0:(d.view+1)%4):int(k-'1');
            d.tilt=0;d.liftRate=0;
            d.look=d.frame.lift=0;d.sighted=-1;d.zoom=1;d.prime=true;d.wreck.autoShot=!d.result;d.cameraPulse=1.15f;Log("view");return true;
        }
        if(d.observing){
            if(k=='Q'){
                d.look=0;d.tilt=0;d.zoom=1;
                if(d.view==1){d.liftStops=d.liftHome;d.liftRate=0;}
            }
            d.keys[k]=true;return true;
        }
        if(d.result)return true;
        if(k=='X'){
            if(d.guard.Start()){
                d.expiry=0;
                Chime::Play(Chime::Note::Shelter);
                Log("brace");
            }
            return true;
        }
        if(k=='W'||k=='S')d.order.Start(int(k),d.speed);
        if(k==VK_SPACE && d.guard.cover<=0){AcceptLook();d.volleyOrder=true;d.expiry=.32f;}
        if(k==VK_SHIFT)TrimSails();
        if(k=='Q'){d.aimPulse=1.25f;d.offset=d.depth=d.look=d.frame.lift=0;d.sighted=-1;d.zoom=1;}
        d.keys[k]=true;return true;
    }
    if(m==WM_LBUTTONUP){d.held=false;return true;}
    if(m==WM_RBUTTONUP){if(!d.observing)AcceptLook();d.orbit=false;d.sighted=-1;return true;}
    if(m==WM_LBUTTONDOWN || m==WM_RBUTTONDOWN || m==WM_LBUTTONDBLCLK){
        if(!d.paused && !d.result){
            if(!g_game.mouseCaptured&&!PirateUiValidationInput::Enabled())CaptureMouse(hwnd,true);
            if(m==WM_RBUTTONDOWN)d.orbit=true;
            else if(!d.observing && d.guard.cover<=0){AcceptLook();d.volleyOrder=false;d.expiry=.32f;}
        }
        return true;
    }
    if(m==WM_MOUSEWHEEL && !d.paused){d.zoom=std::clamp(d.zoom-.08f*GET_WHEEL_DELTA_WPARAM(k)/120.f,.7f,1.5f);return true;}
    return m==WM_CHAR;
}
void Look(float dx,float dy){
    auto& d=duel;
    if(d.paused || d.result || (InStory() && (d.help || PiratePrologue::Blocked())))return;
    if(d.observing){
        if(d.orbit){
            d.look=WrapAngle(d.look+dx*.0022f);
            d.tilt=std::clamp(d.tilt-dy*.00075f,-.32f,.30f);
        }
        return;
    }
    if(d.orbit){
        if(d.view==1)return; // Heading-up chart: don't edit aim during a glance.
        d.look=WrapAngle(d.look+dx*.004f);
        d.frame.lift=std::clamp(d.frame.lift+dy*.0026f,-.24f,.38f);
    }
    else if(fabsf(dx)+fabsf(dy)>.01f){
        // The input app already applied the user's sensitivity once.
        const float zoom=d.view==3?1.f:std::clamp(d.frame.zoom,.70f,1.50f);
        const float rate=d.view==1?.032f:.022f;
        NudgeSight(dx*rate*zoom,-dy*(d.view==1?rate:.027f)*zoom);
    }
}
void Helm(float& throttle,float& rudder){
    auto& d=duel;
    rudder=d.result?0.f:float(int(d.keys['D'])-int(d.keys['A']));
    throttle=d.result?0.f:d.speed;
}
void Handling(float& speed,float rudder,float dt,float descent){
    auto& d=duel;
    // Retain the voyage's lateral drift, speed loss and yaw inertia.
    // Trimming a furled sail cannot move a stopped vessel.
    const float flow=Clamp01(.55f+.45f*Wind());
    const float assist=Clamp01(descent*3.2f);
    const float trim=d.boost>0?1.f:0.f;
    d.trim+=(trim-d.trim)*Blend(trim>0?2.45f:1.60f,dt);
    const float helm=std::abs(d.turn);
    const float sail=d.result?0.f:d.speed;
    const float drive=sail+(1-sail)*d.trim*Clamp01(sail*2.5f)*(.29f+.32f*flow+.22f*assist);
    const float target=drive*(6.6f+3.1f*flow+d.trim*(.7f*flow+1.9f*assist))*
        (1.f-.26f*helm*helm-.12f*Clamp01(-descent*3.f));
    const float prev=g_game.shipSpeed;
    const float accel=(1.45f+flow*.88f+assist*.64f)*(1.f+.52f*d.trim);
    // Limit both acceleration and deceleration, including release after trim.
    const float adjusted=target+(std::clamp(speed-prev,-.28f,.16f)*.55f);
    speed=prev+std::clamp((adjusted-prev)*Blend(1.05f,dt),-(2.15f+.92f*helm)*dt,accel*dt);
    if(sail==0 && std::abs(speed)<.06f)speed=0;
    d.turn+=(rudder-d.turn)*Blend(3.4f,dt);
    d.heel*=std::exp(-dt*2.f);
    const float way=Clamp01(std::abs(speed)/4.f);
    const float yaw=Playable()?RudderRate(speed,d.turn,drive):
        d.turn*(.042f+.46f*way)/(1.f+.05f*std::max(0.f,speed-5.f));
    g_game.shipAngularVelocity+=(yaw+d.heel-g_game.shipAngularVelocity)*Blend(3.6f,dt);
}
void Trim(float dt){
    auto& d=duel;
    d.speed=Clamp01(d.speed+float(int(d.keys['W'])-int(d.keys['S']))*dt*.85f);
    if(Playable() && !d.result){
        if(d.keys['W']||d.keys['S'])d.order.show=1.45f;
        g_game.fixedShipSailTarget=Clamp01(d.speed+(1-d.speed)*d.trim*.62f);
    }
    if(d.observing)return;
    if(d.orbit){
        if(d.view==1)return;
        d.look=WrapAngle(d.look+float(int(d.keys[VK_RIGHT])-int(d.keys[VK_LEFT]))*dt*1.67f);
        d.frame.lift=std::clamp(d.frame.lift+float(int(d.keys[VK_DOWN])-int(d.keys[VK_UP]))*dt*.69f,-.24f,.38f);
        return;
    }
    const float x=float(int(d.keys[VK_RIGHT])-int(d.keys[VK_LEFT]));
    const float y=float(int(d.keys[VK_UP])-int(d.keys[VK_DOWN]));
    if(x||y)NudgeSight(x*dt*9.f,y*dt*9.f);
}
inline Vec WeatherDrive(Vec velocity,float yaw,const ShipVisualPose& pose){
    const Vec f=ShipForward(yaw),r=ShipRight(yaw);
    const Vec wind={g_game.windDirection.x,0,g_game.windDirection.y};
    const float drive=Dot2D(f,wind);
    const float lee=Dot2D(r,wind);
    const float climbing=std::clamp(-pose.pitch*4.1f,-.68f,1.f);
    velocity=Scale3D(velocity,1.f+.104f*drive-.21f*climbing);
    return Plus(velocity,r,lee*(storm?.62f:.23f)-pose.roll*.86f);
}
void Sail(float dt){
    auto& d=duel;auto& e=Rival();
    Trim(dt);
    const float range=Range();
    const float phase=d.time*(sundown?.303f:.245f);
    // Sail alternating wide and close legs. Turn back towards a fleeing player.
    const float circle=sundown?44.f+17*std::sin(phase*1.46f):46.f+13*std::sin(phase);
    float desired=Yaw(Theirs(),Mine())+d.tack*(XM_PIDIV2+std::clamp((circle-range)*.044f,-1.48f,1.49f));
    if(range<21)desired=Yaw(Mine(),Theirs());
    if(d.time>13.f && d.time-d.lastCross>19.f && range>35 && std::abs(std::cos(phase))<.19f && !d.waves[playerSlots].live){
        d.tack=-d.tack;d.lastCross=d.time;
    }
    const float diff=WrapAngle(desired-e.yaw);
    e.angularVelocity=std::clamp(diff*1.6f,sundown?-.66f:-.51f,sundown?.66f:.51f);
    e.yaw=WrapAngle(e.yaw+e.angularVelocity*dt);
    float speed=4.1f+std::sin(phase*1.95f)*1.7f+std::clamp((range-58.f)*.21f,0.f,7.5f);
    if(sundown)speed+=1.3f+.93f*std::sin(phase*3.21f);
    if(std::abs(diff)>1.55f)speed*=.42f;
    speed*=1.f-.43f*Clamp01(d.flinch[0].delay*1.5f);
    auto v=WeatherDrive(Scale3D(ShipForward(e.yaw),speed),e.yaw,d.seakeeping);
    const Vec outward=ShipForward(Yaw(Mine(),Theirs()));
    // AI attempts to yield, without towing the opponent along with the player.
    if(range<24.f){
        const float caution=Clamp01((24.f-range)/13.f);
        v=Plus(v,outward,caution*std::max(0.f,-Dot2D(v,outward)));
    }
    e.worldVelocity=Plus(e.worldVelocity,Sub3D(v,e.worldVelocity),Blend(1.65f,dt));
    e.worldPosition=Plus(e.worldPosition,e.worldVelocity,dt);
    e.position=ShipVisualWorldToLocal(Theirs(),Mine(),g_game.shipYaw);e.approach=1;
    g_game.shipBattleFeedback.nearestDistance=range;
    g_game.shipBattleTimer+=dt;
}
// HUD and gameplay use the very same game animation. Previewing the next
// move must not consume a port or write into any in-flight wave.
inline Vec SparkPoint(const Spark& s,float u,bool friendly){
    auto point=Plus(s.from,Sub3D(s.mark,s.from),u);
    point.y+=u*(1-u)*(friendly?16:24);
    return point;
}
inline void PlaceSpark(Spark& s,int i,int countNow,Vec center,float span,bool own,bool lane,int target){
    const auto across=ShipForward(own?Rival().yaw:g_game.shipYaw);
    const auto along=ShipRight(own?Rival().yaw:g_game.shipYaw);
    const float j=float(i)-.5f*(countNow-1);
    const float scatter=std::sin(float(i)*2.5f+duel.time*1.95f);
    if(own && countNow>1){
        // Same simulation tick for every loaded port, with a single
        // shared aim point and a spread limited to the opposing hull.
        const float band=2.f*j/float(countNow-1);
        s.duration=span+.019f*std::abs(band);
        s.age=0;
        s.mark=Plus(Plus(center,across,band*Coast::Shape(target).length*(Active()?.94f:.29f)),
                    along,scatter*(Active()?1.47f:.26f));
    }else{
        s.duration=span+.05f*std::abs(j);
        s.age=-(own?0.f:warning-span)-float(i)*(Active()?.265f:.072f);
        s.mark=Plus(Plus(center,across,j*(lane?6.75f:3.25f)),along,scatter*(countNow==1?.18f:lane?.7f:1.25f));
    }
    // A forecast for the reticle, never the hit test. The visible curve
    // continues past this point if no solid or water was crossed.
    s.mark.y=ShipPhysicsWaveHeightAt(s.mark.x,s.mark.z,g_game.timeSeconds)+.30f*Coast::Shape(target).rail;
}
bool Begin(Wave& w,bool own,bool volley=false){
    auto& d=duel;
    const int source=own?0:Opponent();
    const int target=own?Opponent():0;
    const float side=own?Side():(std::sin(Yaw(Theirs(),Mine())-Rival().yaw)>0?1.f:-1.f);
    const int b=side>0;
    auto& mounts=d.mounts[source][b];
    if(w.live||Coast::Soonest(mounts)>0)return false;
    w=Wave{};w.startShip=Mine();w.friendly=own;w.vessel=d.target;w.side=side;
    // Snapshot the ready stations once. The five-beat cinematic response
    // has its own count, independent of the hull's actual mount count.
    w.size=0;
    const int requested=own?(volley?mounts.used:1):Coast::Shape(source).effects;
    while(w.size<requested&&Coast::Claim(source,b,w.shots[w.size])>=0)++w.size;
    if(!w.size)return false;
    w.live=true;
    const float span=own?Span():1.48f;
    w.lane=!own && sundown && (d.incoming&1) && g_game.shipSpeed>2.8f;
    auto center=own?Aim():Plus(Mine(),Sailing(),warning*.95f);
    if(w.lane)center=Plus(center,ShipForward(g_game.shipYaw),9.f);
    for(int i=0;i<w.size;++i)
        PlaceSpark(w.shots[i],i,w.size,center,span,own,w.lane,target);
    if(own){
        d.fired+=w.size;++d.volleys;d.ready[b]=Coast::Soonest(mounts);
        Log("salvo");
        if(PirateUiValidationInput::Enabled()){
            char line[112];std::snprintf(line,sizeof line,"order=%s count=%d bank=%d target=%d sec=%.3f",
                volley?"broadside":"single",w.size,b,w.vessel,d.time);
            WriteRuntimeDiagnostic("tide_order",line);
        }
    } else {
        ++d.incoming;d.nextThreat=d.time+(sundown?5.85f:storm?6.4f:7.5f);Log("warning");
        Chime::Play(w.lane?Chime::Note::Blockade:Chime::Note::Watch,
            Playable()?std::sin(Yaw(Mine(),Theirs())-g_game.shipYaw):0.f);
    }
    return true;
}
inline bool TryFire(){
    if(duel.guard.cover>0 || !Bearing()||duel.ready[Bank()]>0||!Coast::Alive(Opponent()))return false;
    const bool volley=duel.expiry>0?duel.volleyOrder:duel.keys[VK_SPACE];
    // A tap releases the ready subset. Holding Space waits for a complete
    // bank after that, so staggered reloads cannot degrade into auto singles.
    if(volley && duel.expiry<=0){
        const auto& bank=duel.mounts[0][Bank()];
        for(int n=0;n<bank.used;++n)if(bank.port[n].wait>0)return false;
    }
    for(int i=0;i<playerSlots;++i)if(!duel.waves[i].live)return Begin(duel.waves[i],true,volley);
    return false;
}

void Emit(Spark& s,Wave& w,int i){
    auto& d=duel;
    const int id=s.gun<0?1+2*i:s.gun; // Legacy index only for the colossus cut.
    const auto matrix=w.friendly?ShipVisualWorldMatrix(Mine(),g_game.shipYaw):NavalEnemyWorldMatrix(Rival());
    const auto socket=s.gun<0?NavalWarshipCannonMuzzle(id,w.side):s.socket;
    s.from=NavalTransformPoint(socket,matrix);
    s.at=s.from;s.launched=true;
    Projectile fx{};fx.fromPlayer=w.friendly;fx.sourceEnemyIndex=w.vessel;fx.cannonGun=id;fx.cannonSide=w.side;
    fx.cannonStationId=s.station;
    auto direction=Sub3D(s.mark,s.from);direction.y=10;
    EmitNavalVolleyFx(fx,s.from,direction,w.side*XM_PIDIV2,0,w.friendly?Sailing():Rival().worldVelocity);
    if(w.friendly){
        d.kick=.38f;d.lastSide=w.side;
        if(Playable())d.wear[0].rate-=w.side*.086f/std::sqrt(float(w.size));
    }
}
void UpdateDamage(float dt);
Vec Strike(const Spark& s,bool rival);
void Impact(Spark& s,Wave& w,const Coast::Hit& result){
    auto& d=duel;const bool own=w.friendly;
    const bool hit=own?result.ship>0:result.ship==0;
    // Contact is resolved by the swept path. Focus is only a rendering adapter.
    Focus actual(hit&&own?result.ship-1:w.vessel);
    Vec p=result.point;
    if(hit){
        p=Strike(s,own);
        w.hits++;
        int index=own?Opponent():0;
        float before=float(own?Rival().hull:g_game.ship.hull);
        d.lost[index]=std::max(d.lost[index],before);
        d.wake[index]=1.08f;
        if(own){
            const int dmg=19;
            Rival().hull=std::max(0,Rival().hull-dmg);
            if(Exchange())PiratePrologue::Notify(PiratePrologue::Call::Direct);
            ++d.landed;d.hitVessel=result.ship-1;d.hit=.78f;d.damage=before-Rival().hull;
            d.hitPosition=NavalTransformPoint(result.point,XMMatrixInverse(nullptr,NavalEnemyWorldMatrix(Rival())));
            d.disrupted=Playable() && Rival().hull>0 && d.flinch[d.hitVessel].Touch(d.time);
            if(d.disrupted){
                d.wear[index].rate+=std::copysign(.21f,d.wear[index].rate);
                Chime::Play(Chime::Note::Timber,Side());
                Log("luff");
            }
        } else {
            // A light patrol is less punishing than the standalone warship.
            // Preserve the scripted flag cut, even on the last plank.
            const int penalty=InStory()?std::max(1,MaxHull()/(w.size==1?7:32)):(sundown?(storm?35:31):storm?24:19);
            // A last incoming arc can outlive its source. Once the patrol is
            // defeated, keep it from triggering a retry during the transition.
            const bool cut=InStory() && (crossing.phase==Passage::Flag || PassageClear());
            const int taken=d.guard.Absorb(penalty);
            g_game.ship.hull=std::max(cut?1:0,g_game.ship.hull-taken);
            d.shock=taken<penalty?.23f:.56f;
            d.rollImpulse=std::copysign(d.shock,Dot2D(Sub3D(s.from,Mine()),ShipRight(g_game.shipYaw)));
            if(taken<penalty)Log(d.guard.cover>=Shelter::span-Shelter::quick?"brace_timed":"brace_held");
        }
    }
    Projectile fx{};fx.fromPlayer=own;fx.sourceEnemyIndex=w.vessel;
    fx.velocity=Scale3D(Normalize3D(Sub3D(s.mark,s.from),{0,-1,0}),31);fx.velocity.y=-17;
    if(!hit && result.ship>=0)w.blocked=true;
    SpawnNavalCannonImpact(fx,result.ship,p);
    s.done=true;
    if(w.friendly || Exchange() || Active()){
        char note[176];std::snprintf(note,sizeof note,"t=%.2f from=%d slot=%d focus=%d contact=%d at=(%.2f,%.2f,%.2f) flight=%.3f",
            d.time,own?0:w.vessel+1,s.gun,w.vessel,result.ship,p.x,p.y,p.z,s.age);
        WriteRuntimeDiagnostic("tide_path",note);
    }
    if(++w.total==w.size){
        if(!own && w.hits>=std::min(3,w.size) && Exchange())PiratePrologue::Notify(PiratePrologue::Call::Struck);
        w.live=false;
        // A crest stopping a shot at a stationary ship isn't an evasive move.
        const bool evaded=!Playable() || (w.maneuver && Length2D(w.startShip,Mine())>1.8f);
        if(!w.hits && !own && !w.blocked && evaded){
            d.perfect=1.5f;d.dodged++;
            Chime::Play(Chime::Note::Clear);
            for(auto& bank:d.mounts[0])
                for(int i=0;i<bank.used;++i)bank.port[i].wait=std::max(0.f,bank.port[i].wait-1.65f);
            for(auto& t:d.ready){
                if(Exchange() && t>0.f && t<=1.65f)PiratePrologue::Notify(PiratePrologue::Call::Loaded);
                t=std::max(0.f,t-1.65f);
            }
        }
        if(!w.hits && own)d.miss=.95f;
        Log(own?"outcome":"impact");
    }
}
inline float MoveSpark(Wave& w,int i,float dt){
    auto& s=w.shots[i];
    s.age+=dt;
    if(s.age<0)return -1;
    if(!s.launched)Emit(s,w,i);
    const float t=std::min(1.55f,s.age/s.duration);
    s.at=SparkPoint(s,t,w.friendly);
    return t;
}
void Fly(Wave& w,float dt,const Coast::Paths& paths){
    Focus committed(w.vessel);
    if(Playable()&&!w.friendly){
        const auto& d=duel;
        w.maneuver|=d.boost>0 || std::abs(d.turn)>.28f || d.order.key!=0 || d.order.show>1.32f;
    }
    const int from=w.friendly?0:w.vessel+1;
    for(int i=0;i<w.size;++i){
        auto& s=w.shots[i];
        if(s.done)continue;
        const bool fresh=!s.launched;
        if(fresh&&!Coast::Alive(from)){
            s.done=true;if(++w.total==w.size)w.live=false;continue;
        }
        Vec prev=s.at;
        float u=MoveSpark(w,i,dt);
        if(u<0)continue;
        if(fresh)prev=s.from;
        const auto hit=Coast::Trace(paths,prev,s.at,from,fresh);
        if(hit.ship!=-2){s.at=hit.point;Impact(s,w,hit);}
        else if(u>=1.55f){s.done=true;if(++w.total==w.size)w.live=false;}
    }
}
void FlightStep(float dt){
    const Coast::Paths paths;
    for(auto& wave:duel.waves)if(wave.live)Fly(wave,dt,paths);
}
// Same five trails and hull effects as the patrol. The colossus has an
// articulated contact mesh, so a ship-space footprint is no longer valid.
void ResponseWave(Wave& w,float dt,const Vec& centre,float yaw){
    Focus flagship(0);
    if(!w.live && !w.total){
        w.live=true;
        w.side=std::sin(Yaw(Theirs(),centre)-Rival().yaw)>0?1.f:-1.f;
        for(int i=0;i<count;++i){
            auto& s=w.shots[i];
            s.age=-.088f*i;
            s.duration=2.14f+.052f*i;
            s.mark=ShipLocalToWorld({(i-2)*3.18f,14.f+1.6f*i,8.f},centre,yaw);
        }
    }
    if(!w.live)return;
    for(int i=0;i<count;++i){
        auto& s=w.shots[i];if(s.done)continue;
        auto prev=s.at;
        if(MoveSpark(w,i,dt)<0)continue;
        if(s.age<=dt)prev=s.from;
        PiratePlayerColossusContact::Contact hit;
        if(PiratePlayerColossusContact::Trace(prev,s.at,hit)){
            Projectile fx{};
            fx.velocity=Sub3D(s.at,prev);fx.damage=24;
            fx.cannonAmmo=CannonAmmoKind::Round;
            SpawnPlayerColossusCannonImpact(fx,hit);
            s.done=true;++w.hits;
        }else if(s.age>=s.duration)s.done=true;
        if(s.done)++w.total;
    }
    if(w.total==count){
        w.live=false;
        if(PiratePrologue::Review()){
            char line[112]{};
            std::snprintf(line,sizeof(line),"hits=%d hp=%d",w.hits,PirateColossusHealth::Health());
            WriteRuntimeDiagnostic("gullhook_response",line);
        }
    }
}
void AdvanceClocks(float dt){
    if(Exchange())for(const auto& bank:duel.mounts[0])for(int i=0;i<bank.used;++i)
        if(bank.port[i].wait>0.f && bank.port[i].wait<=dt)PiratePrologue::Notify(PiratePrologue::Call::Loaded);
    auto& d=duel;
    for(auto* v:{&d.aimPulse,&d.cameraPulse,&d.gust,&d.boost,&d.kick,&d.shock,&d.hit,&d.miss,&d.perfect,&d.ready[0],&d.ready[1]})
        *v=std::max(0.f,*v-dt);
    for(int i=0;i<=Vessels();++i){
        float hp=float(i?g_game.enemyShips[i-1].hull:g_game.ship.hull);
        d.wake[i]=std::max(0.f,d.wake[i]-dt);
        if(d.wake[i]<.65f)d.lost[i]+=(hp-d.lost[i])*Blend(4.f+9.f*(1-d.wake[i]),dt);
        if(d.wake[i]<=0)d.lost[i]=hp;
    }
    Coast::Clocks(dt);
    d.guard.Step(dt);d.order.Step(dt);
    for(auto& motion:d.flinch)motion.Step(dt);
    d.focusCue=std::max(0.f,d.focusCue-dt);
    d.collisionCue=std::max(0.f,d.collisionCue-dt);
    d.rollImpulse*=std::exp(-dt*6.5f);
    if(!d.orbit){
        d.look*=std::exp(-dt*5.8f);
        d.frame.lift*=std::exp(-dt*5.f);
    }
}
#include "watch_camera.h"
void Update(float dt){
    if(dt<=0)return;
    auto& d=duel;
    d.time+=dt;
    if(d.observing){
        Trim(dt);
        const float yaw=g_game.shipYaw+(d.view==2?.46f:.19f);
        d.cameraYaw=WrapAngle(d.cameraYaw+WrapAngle(yaw-d.cameraYaw)*(d.prime?1.f:Blend(2.9f,dt)));
        d.prime=false;
        d.look=WrapAngle(d.look+float(int(d.keys[VK_RIGHT])-int(d.keys[VK_LEFT]))*dt*.76f);
        d.tilt=std::clamp(d.tilt+float(int(d.keys[VK_UP])-int(d.keys[VK_DOWN]))*dt*.22f,-.32f,.30f);
        if(d.view==1){
            // Integrate a damped velocity in log height. Equal key holds
            // produce equal scale changes across frame rates and altitudes.
            constexpr float damping=7.5f;
            const float target=float(int(d.keys[VK_PRIOR])-int(d.keys[VK_NEXT]))*.67f;
            const float change=(target-d.liftRate)*Blend(damping,dt);
            d.liftRate+=change;
            const float next=d.liftStops+target*dt-change/damping;
            d.liftStops=std::clamp(next,-.52f,2.80f);
            if(d.liftStops!=next)d.liftRate=0;
        }
        if(d.time>=d.nextLog){d.nextLog=d.time+1;Log("track");}
        return;
    }
    SailMotion(dt);
    AdvanceClocks(dt);
    if(!d.result){
        Sail(dt);
        Coast::Contacts(dt);
        if(d.expiry>0 || d.held || d.keys[VK_SPACE]){
            if(TryFire())d.expiry=0;
        }
        d.expiry=std::max(0.f,d.expiry-dt);
        if(d.time>=d.nextThreat && d.flinch[0].delay<=0 && !d.waves[playerSlots].live && Range()<110 &&
           std::abs(std::sin(Yaw(Theirs(),Mine())-Rival().yaw))>.50f)Begin(d.waves[playerSlots],false);
        FlightStep(dt);
        if(g_game.ship.hull<=0 || Rival().hull<=0){
            d.result=g_game.ship.hull<=0?-1:1;
            ClearInputs();d.waves={};d.hide=false;d.help=false;d.look=0;d.zoom=1;d.view=0;d.prime=true;Log(d.result>0?"victory":"defeat");
            StartWreck();
            Chime::Play(d.result>0?Chime::Note::Victory:Chime::Note::Defeat);
            if(d.result>0)SinkShipBattleEnemy(Rival(),Rival().position);
            else SpawnMaterialExplosion(Plus(Mine(),{0,1,0},1.3f),1.9f,3.1f,g_game.shipYaw,ExplosionStyle::BlackPowder,
                {0,1,0},0.f,static_cast<int>(ExplosionSurfaceKind::Wood));
        }
    } else {
        d.resultTime+=dt;
        if(d.resultTime>=1.65f && d.resultTime-dt<1.65f)Log("scoreboard");
        if(d.result>0)UpdateSinkingShipBattleEnemy(Rival(),dt);
    }
    if(d.result)WreckFrame(dt);
    UpdateDamage(dt);
    SyncPrimaryEnemyShipFields();
    FollowDeck(dt);
    if(d.time>=d.nextLog){d.nextLog=d.time+1;Log("track");}
}
// A second vessel carrying a stabilized lens, just above the wind sea.
// Measure the water beneath the observer, independent of the subject's
// pitch. A short baseline rejects chop without locking out the long swell.
void SeaObserver(XMMATRIX& view,XMMATRIX& projection,Vec& eye,float aspect){
    auto& d=duel;
    auto& rig=d.observer;
    const bool alongside=d.view==4;
    const float dt=std::max(0.f,d.time-rig.last);
    const bool cut=rig.mode!=d.view || dt>.30f || rig.last<0;
    rig.mode=d.view;rig.last=d.time;
    const auto follow=[&](float k){return cut?1.f:Blend(k,dt);};
    const float desired=g_game.shipYaw+(alongside?(d.observing?1.94f:2.29f):-.73f);
    rig.heading=WrapAngle(rig.heading+WrapAngle(desired-rig.heading)*follow(1.18f));
    const float yaw=rig.heading+d.look;
    // When looking out to sea, pan on the observing vessel. Turning
    // the lens must not sweep the hull along a 19-unit arc or change
    // which part of the swell supports its deck. The tracking lens
    // still orbits its subject, and gameplay retains its original rig.
    const float keel=d.observing && !alongside?rig.heading:yaw;
    const Vec f=ShipForward(yaw),along=ShipForward(keel),r=ShipRight(keel);
    const float back=alongside?(d.observing?61.f:57.f):-19.f;
    eye=Plus(Plus(Mine(),along,-back),r,alongside?-2.1f:-8.f);
    const auto surface=[](Vec p){return ShipPhysicsWaveHeightAt(p.x,p.z,g_game.timeSeconds);};
    const float center=surface(eye),low=surface(Plus(eye,r,-2.8f)),high=surface(Plus(eye,r,2.8f));
    const float local=.32f*center+.18f*(low+high)+.16f*(surface(Plus(eye,along,4.7f))+surface(Plus(eye,along,-4.7f)));
    const float vessel=CurrentShipVisualPose().bob;
    rig.heave+=follow(3.65f)*(local-rig.heave);
    rig.aim+=follow(2.25f)*(vessel-rig.aim);
    rig.roll+=follow(2.65f)*(std::clamp((low-high)*.026f,-.034f,.034f)-rig.roll);
    const float height=alongside?3.45f:2.72f;
    eye.y=std::max(height+.71f*rig.heave,center+1.12f);
    d.eye=eye;d.observed=true;
    Vec at=Plus(eye,f,1.f);
    const float rise=alongside?std::clamp((4.96f+.58f*rig.aim-eye.y)/back,-.054f,.097f):
        (-.093f-.009f*(eye.y-height));
    at.y+=rise+d.tilt;
    const Vec up{r.x*rig.roll,1.f,r.z*rig.roll};
    const float fov=(alongside?27.7f:31.5f)*d.zoom+std::max(0.f,1.58f-aspect)*15.f;
    auto camera=PirateRender::ResolveGameplayMainCameraMatricesFrame(eye,at,up,fov,aspect);
    view=camera.view;projection=camera.projection;
}
void Camera(XMMATRIX& view,XMMATRIX& projection,Vec& eye,float aspect){
    auto& d=duel;
    // Keep the authored Brio framing for story, ordinary chase controls
    // and the end of a match. The optional observation mode has its own rig.
    if(!d.observing && (InStory() || d.view<4 || d.result)){
        d.observer.mode=-1;
        DeckCamera(view,projection,eye,aspect);
        return;
    }
    if(d.result && d.wreck.autoShot && d.resultTime>.63f){
        EndingCamera(view,projection,eye,aspect);
        return;
    }
    if(!InStory() && (d.view==4 || d.view==5)){
        SeaObserver(view,projection,eye,aspect);return;
    }
    d.observer.mode=-1;
    float yaw=d.cameraYaw+d.look;
    Vec f=ShipForward(yaw),r=ShipRight(yaw),focus=Mine();
    float range=Range(),height=13.5f,back=29*d.zoom,shift=8.7f,pitch=.242f,fov=52;
    if(d.view==1){
        if(d.observing)range=35.f;
        else focus=Plus(focus,Sub3D(Theirs(),focus),.52f);
        height=(range*.79f+21)*d.zoom;back=height*.56f;shift=0;pitch=1.09f;fov=62;
        if(d.observing){
            // Keep the hull in the lower third as the horizon enters.
            height*=std::exp2(d.liftStops);
            const float x=std::clamp(d.liftStops/1.545f,0.f,1.f);
            const float reach=x*x*(3.f-2.f*x);
            back=height*(.56f+.59f*reach);
            pitch-=.565f*reach;fov+=4.f*reach;
        }
    }else if(d.view==2){
        back=25*d.zoom;height=2.7f+std::sin(d.time*1.4f)*.24f;shift=10.7f;pitch=-.100f;fov=58;
        if(d.observing){shift=5.8f;pitch=-.141f;}
    }else if(d.view==3){
        auto pos=ShipHullHelmLocalPosition(g_ownShipHullKind);
        pos.y+=1.47f;pos.x=(d.observing?1.f:Side())*.48f;
        if(Nightwatch::Enabled()){
            // The authored flagship places its helm at (0,5.453,-7.034).
            // Stand just forward and outboard of the wheel on the same
            // pitching transform. Cross the centreline without a side cut.
            const float beam=d.observing?1.f:std::sin(Yaw(Mine(),Theirs())-g_game.shipYaw);
            pos={std::clamp(beam*3.10f,-1.44f,1.44f),6.98f,-6.61f};
        }
        focus=ShipVisualLocalToWorld(pos,Mine(),g_game.shipYaw);
        yaw=(d.observing?g_game.shipYaw+.48f:Yaw(focus,Theirs()))+d.look;
        f=ShipForward(yaw);r=ShipRight(yaw);shift=back=height=0;pitch=Nightwatch::Enabled()?.146f:.104f;fov=67;
    }
    if(d.observing){
        if(d.view==3)fov*=d.zoom;
        pitch-=d.tilt;
    }
    if(d.view!=1)fov+=std::max(0.f,1.55f-aspect)*16;
    if(d.view==0 || d.view==2)shift*=std::min(1.f,aspect/1.6f);
    eye=Plus(Plus(focus,f,-back),r,shift);eye.y+=height;
    if(d.view==2)eye.y=std::max(eye.y,ShipPhysicsWaveHeightAt(eye.x,eye.z,g_game.timeSeconds)+.9f);
    float j=d.kick*.015f*std::sin(d.time*61.f)+d.shock*.023f*std::sin(d.time*53.f);
    d.eye=eye;d.observed=true;
    Vec at=Plus(eye,f,1);at.y-=std::tan(pitch+j);
    Vec up{0,1,0};
    auto camera=PirateRender::ResolveGameplayMainCameraMatricesFrame(eye,at,up,fov+d.boost*1.8f,aspect);
    view=camera.view;projection=camera.projection;
}
}
