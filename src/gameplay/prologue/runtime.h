#pragma once
// Included after the app's resource, camera and input policies.
namespace PiratePrologue {
#include "locomotion.h"
inline void Report(const char* event) {
    const auto& p=g_game.captainPosition;
    const auto& h=g_game.shipPosition;
    const auto& c=g_game.camera.position;
    char line[448]{};
    std::snprintf(line,sizeof(line),"%s stage=%d t=%.2f total=%.2f auto=%d ship=(%.1f,%.1f) captain=(%.1f,%.1f,%.1f) view=(%.1f,%.1f,%.1f) hp=%d enemies=%d form=%d cue=%d",
        event,Stage(),Elapsed(),Total(),int(Auto()),h.x,h.z,p.x,p.y,p.z,c.x,c.y,c.z,int(g_game.playerHealth),
        g_game.enemyShipCount,int(PirateControlledCreature::OwnsPlayer()),
        Stage()>=6 && Stage()<=8 ? BattleCue() : Stage()>=1 && Stage()<=5 ? LandingCue() : -1);
    WriteRuntimeDiagnostic("prologue",line);
    if(Review() && Stage()>=3 && Stage()<=5 && Cove::route.ashore){
        const auto& a=Cove::route.escorts[0];const auto& b=Cove::route.escorts[1];
        std::snprintf(line,sizeof(line),"crew=%d stage=%d mode=%d captain=(%.1f,%.1f) joe=(%.1f,%.1f) watch=deck joeTarget=%d blade=%d",
             int(a.visible)+int(b.visible),Stage(),int(g_game.mode),p.x,p.z,a.feet.x,a.feet.z,Cove::route.foe,g_game.heldItemSlot);
        WriteRuntimeDiagnostic("prologue_ashore",line);
    }
}
// Switch on the same tick as the pier, the pickup insert or boarding.
// Keep the native eye, shadow-only captain and first-person item renderer.
inline void SyncCoveView(){
    if(!Anchorage::shore() || !Cove::route.ashore || !IsWorldIslandWalk())return;
    const bool walk=Anchorage::control();
    if(g_game.firstPerson==walk)return;
    g_game.firstPerson=walk;
    g_game.firstPersonLookSwayPitch=g_game.firstPersonLookSwayYaw=0.f;
    g_game.playerThirdPersonCameraValid=false;
    g_game.cameraDesiredInitialized=false;
    if(walk)PublishPlayerThirdPersonCamera(CaptainVisualBasePosition(),
        CameraForward(g_game.camera.yaw,g_game.camera.pitch));
}
inline void Enter(int chapter) {
    if(chapter==6){
        story.fromShore=Stage()==5;
        story.shoreRain=story.fromShore?Elapsed():0.f;
    }
    story.chapter=chapter;
    Dialogue::shown=-1;
    if(chapter==0 || !story.started)Dialogue::lastPresented=-1;
    story.elapsed=0;
    story.advance=story.use=false;
    if(chapter==0)Passage::crew={};
    if(chapter<6)BeginLanding(chapter);
    else if(chapter<=8)BeginBattle(chapter);
    if(chapter==5){
        story.pickup=g_game.captainPosition;
        story.pickupYaw=std::atan2(-story.pickup.x,463.f-story.pickup.z);
        g_game.captainYaw=story.pickupYaw;
    }
    BeginCinema(chapter);
    SyncCoveView();
    if(chapter==9){ResetGameKeys();CaptureMouse(g_renderer.hwnd,false);}
    Report("enter");
}
inline decltype(g_game.appearance) savedAppearance{};
inline void Finish() {
    if(!Active())return;
    if(story.started){
        Report("end");
        if(Stage()>=6)EndBattle();
        EndCinema();
    }
    Tidebreak::Chime::Silence();
    Dialogue::lastPresented=-1;
    Cove::route={};
    PirateRender::prologueDisplay=false;
    enabled=false;
    g_game.appearance=savedAppearance;
    story={};
    ClearFormalNavalSession();
    PirateVoyage::ResetForNewGame();
    ResetGameKeys();
    CaptureMouse(g_renderer.hwnd,false);
    g_game.flow=GameFlow::MainMenu;
    g_game.inventoryOpen=g_game.pauseMenuOpen=g_game.shopOpen=g_game.lootContainerOpen=false;
    g_game.saveMenuOpen=g_game.questBoard.open=g_game.debugPanelOpen=false;
    g_game.shipBattleActive=false;
    g_game.narrative.open=false;
    ResetMainMenuIntro();
    SetWindowTitle();
}
inline void Launch(bool automatic,int checkpoint){
    if(g_deferredLaunchPlan.kind!=DeferredLaunchKind::None || g_startupLoading.active)return;
    if(Active())Finish();
    story={};
    story.automatic=automatic;
    story.checkpoint=std::clamp(checkpoint,0,8);
    PirateRender::prologueDisplay=true;
    enabled=true;
    savedAppearance=g_game.appearance;
    g_game.appearance.hat=0;g_game.appearance.beard=2;
    g_game.selectedOrigin=g_game.selectedAspiration=g_game.selectedSeaValue=0;
    g_game.selectedAdventurePriority=g_game.selectedKeepsake=0;
    wcsncpy_s(g_game.captainName,L"Bell",_TRUNCATE);
    ResetGameKeys();
    BeginDeferredLaunch(DeferredLaunchKind::NewGame);
}
inline void Ready(){
    story.started=true;
    LoadLines();
    Tidebreak::Chime::Prepare();
    PrepareAbyss();
    GullhookArt::PrepareEnsemble();
    LoadEnemyShipAsset(ShipHullKind::Adventurer);
    LoadEnemyShipAsset(ShipHullKind::Warship);
    Enter(0);
    const int target=story.checkpoint;
    if(target>=6){
        LeaveCove();
        for(int i=6;i<=target;++i)Enter(i);
    } else if(target)Enter(target);
    if(Auto() || Review())CaptureMouse(g_renderer.hwnd,false);
}
inline bool Blocked(){
    return g_game.pauseMenuOpen || g_game.inventoryOpen || g_game.shopOpen || g_game.lootContainerOpen ||
        g_game.saveMenuOpen || g_game.narrative.open || g_game.questBoard.open || g_cabinMenu.open ||
        g_navalWheel.open || PirateColossusFormWheel::open || g_game.debugPanelOpen;
}
inline bool Key(WPARAM key,bool repeat){
    if(g_game.flow==GameFlow::MainMenu && !PirateVoyage::runtime.showGameOver && (key=='P'||key=='O'||key=='B')){
        if(!repeat){
            if(key=='B')Tidebreak::Launch(false);
            else Launch(key=='O');
        }
        return true;
    }
    if(!Active() || !story.started || g_game.flow!=GameFlow::Playing || Blocked())return false;
    if(key>=VK_NUMPAD0 && key<=VK_NUMPAD8 && story.controlDown){
        if(!repeat)Launch(Auto(),int(key-VK_NUMPAD0));
        return true;
    }
    if(Stage()==9 && (key=='P' || key=='F' || key==VK_ESCAPE)){
        if(!repeat){if(key=='P')Launch(false);else Finish();}
        return true;
    }
    if(Auto() && key==VK_ESCAPE){
        if(!repeat)Finish();
        return true;
    }
    if(key=='J' && !Auto() && Cove::Valid() &&
        (Stage()<=2 || (Stage()==3 && !Cove::route.ashore && !Cove::route.berthed))){
        if(!repeat){
            ResetGameKeys();
            Cove::route.banterAt=Cove::route.ordersAt=-1.f;
            if(Stage()!=3)Enter(3);
            if(!Cove::route.berthed)Cove::Dock();
            g_game.previousShipPosition=g_game.shipPosition;
            ResetRebuiltShipWake();
            Report("skip_to_pier");
        }
        return true;
    }
    if(key=='V' && Anchorage::shore() && IsWorldIslandWalk())return true;
    if(key=='G'){
        if(!repeat && Immersion() && story.lit && !story.activate && !Auto()){
            story.activate=true;Report("activate");
        }
        return true;
    }
    if(ShipDisabled() && (Stage()==6 || (Stage()==7 && !PirateColossusTest::OwnsPlayer())) &&
        (key=='F' || key=='E' || key=='R' || key=='Q' || key==VK_SPACE))return true;
    if(key=='F'){
        if(!repeat)story.use=true;
        return true;
    }
    return false;
}
inline void Tick(float dt){
    if(!Active() || !story.started)return;
    if(g_game.flow!=GameFlow::Playing){Finish();return;}
    if(dt<=0 || Blocked()){story.use=false;return;}
    if(Stage()!=9 && (g_game.playerHealth<=0 || g_game.ship.hull<=0 || PirateVoyage::runtime.shipLossPending)){
        Report("retry");
        Launch(Auto(),Stage()>=6?6:Stage()>=3?3:1);
        return;
    }
    story.elapsed+=dt; story.total+=dt;
    TickCinema(dt);
    const int stage=Stage();
    if(stage==0){if(Use()||Elapsed()>=20.f)Next();}
    else if(stage==5 && PickupAge()<2.4f){
        g_game.captainPosition=story.pickup;g_game.captainYaw=story.pickupYaw;
        StopPlayerPlanarMovement();
    }else if(stage<=5){
          if(stage==5 && !Auto() && Elapsed()-dt<2.4f){
              const auto goal=Cove::Homeward();
              Cove::Face(std::atan2(goal.x-story.pickup.x,goal.z-story.pickup.z),-.12f);
          }
          TickLanding(dt);
      }
    else if(stage<=8)TickBattle(dt);
    else if(Auto() && Elapsed()>=12.f){Launch(true);return;}
    story.use=false;
    if(story.advance && stage<9) Enter(stage+1);
    SyncCoveView();
    RideStep(dt);
    UpdateScore();
    CaptureUnitTravel(dt);
    TickLines();
    if(Review() && Total()>=story.nextLog){
        Report("sample");
        story.nextLog=Total()+(GetEnvironmentVariableW(L"PIRATEDX_PROLOGUE_DENSE",nullptr,0)?.20f:2.f);
    }
}
}
