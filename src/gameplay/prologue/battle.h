#pragma once
// The prologue borrows ordinary voyage encounters and the two naval player
// forms. No laboratory world, clock, save, or second simulation loop.
namespace PiratePrologue {
namespace Blockade {
namespace Sea=PirateColossusTest;
namespace Sky=PirateSkyRavager;
using Form=PirateColossusFormWheel::Form;
struct Escort {
    XMFLOAT3 position{},drift{},foam{};
    float yaw=0,pitch=0,heel=0,turn=0,radius=0,angle=0,scale=0;
    float caught=-1,strength=0,fall=1,scare=-10;
    unsigned long long seen=0;
    bool retreat=false;
};
struct Session {
    std::array<Escort,4> cutters{};
    ShipVisualPose flagshipMotion{};
    bool surfaceReady=false;
    float reportMotionAt=0;
    bool running=false, sighted=false, awakened=false;
    float lastLaunch=-20, skyEntry=-1, retry=0, blockedTime=0;
    float initialCourse=0;
    int volleys=0;
    XMFLOAT3 sinking{};
    int misses=0;
    int friendlyShots=0,hostileShots=0;
    unsigned long long beamSerial=0;
    float lastDischarge=-1, nextSnapshot=0, lastDischargeAim=0;
    int cue=60;
    float beat=0;
    XMFLOAT3 anchor{}, flagPosition{};
    float heading=0, flagYaw=0;
    bool secondary=false;
    Tidebreak::Wave response;
    float replyAt=-1.f;
    bool replied=false;
};
inline Session run;
#include "escorts.h"

inline void ReportFleet(const char* reason) {
    const auto& a=g_game.enemyShips[0];
    const auto& b=g_game.enemyShips[1];
    int guards=0;
    for(const auto& actor:g_game.footUnits)
        if(actor.team==UnitTeam::Enemy && actor.alive && actor.health>0 && actor.hostile)++guards;
    char msg[640]{};
    std::snprintf(msg,sizeof(msg),
        "%s stage=%d t=%.2f phase=%d island=%d own=(%.1f,%.1f) live=%d guards=%d "
        "a=(%.1f,%.1f hp=%d active=%d surrendered=%d) b=(%.1f,%.1f hp=%d active=%d surrendered=%d) "
        "ownShots=%d enemyShots=%d beam=%llu state=%d charge=%.2f target=%d modal=%d crew=%d",
        reason,Stage(),Elapsed(),int(g_game.shipBattlePhase),g_game.autoLoadedWorldIslandIndex,
        g_game.shipPosition.x,g_game.shipPosition.z,ActiveShipBattleEnemyCount(),guards,
        a.worldPosition.x,a.worldPosition.z,a.hull,int(a.active),int(a.surrendered),
        b.worldPosition.x,b.worldPosition.z,b.hull,int(b.active),int(b.surrendered),
        run.friendlyShots,run.hostileShots,Sea::Beam::releaseId,int(Sea::Beam::phase),Sea::Beam::elapsed,
        NearestNavalTarget(),int(Sea::Control::Modal()),ActiveCrewCount());
    WriteRuntimeDiagnostic("prologue_fleet",msg);
}

inline void ObserveShots() {
    float stamp=run.lastDischarge;
    for(const auto& blast:g_game.navalCannonDischarges)if(blast.started>run.lastDischarge) {
        if(blast.owner<0)++run.friendlyShots;
        else ++run.hostileShots;
        stamp=std::max(stamp,blast.started);
    }
    if(stamp>run.lastDischarge) {run.lastDischarge=stamp;ReportFleet("volley");}
    if(run.beamSerial!=Sea::Beam::releaseId) {
        run.beamSerial=Sea::Beam::releaseId;
        ReportFleet("beam_change");
    }
    if(Elapsed()>=run.nextSnapshot) {run.nextSnapshot=Elapsed()+4.f;ReportFleet("track");}
}

inline void Muster() {
    // Carry Joe and Lora into the native crew jobs when Bell takes the helm.
    g_game.crew.sailors=2;
    g_game.crew.gunners=2;
    g_game.crewFollowMode=false;
    g_game.crewBehaviorState=CrewBehaviorState::FreeAction;
    g_game.crewCommand=CrewCommand::Hold;
    for(int i=0;i<ActiveCrewCount();++i) {
        auto& member=g_game.crewMembers[static_cast<size_t>(i)];
        member=CrewMember{};
        member.workPriority=CrewWorkPriority::Cannon;
        std::snprintf(member.name,sizeof(member.name),"%s",i==0?"Joe":"Lora");
        member.appearance=Cove::MateLook(i);
        if(g_renderer.device)RebuildCrewCharacterMesh(i);
        member.followCombat=false;
        auto post=FixedShipPoint({i%2 ? .72f : -.72f,1.6f,-.7f+.8f*float(i/2)});
        FixedShipLocalSupport(post,(OwnShipIsWarship()?5.8f:2.f)*kFixedShipAssetScale,post.y);
        g_game.deckCrewPositions[static_cast<size_t>(i)]=post;
        g_game.deckCrewAreas[static_cast<size_t>(i)]=ShipArea::Deck;
    }
    for(int slot=0;slot<4;++slot) {
        if(std::any_of(g_game.shipStations.begin(),g_game.shipStations.end(),
            [slot](const ShipStation& post){return NavalCannonStationSlot(post)==slot;}))continue;
        ShipStation post;
        post.stableId=g_game.nextShipStationId++;
        post.kind=ShipStationKind::Cannon;
        post.builtIn=true;
        post.cannonLoaded=OwnShipIsWarship();
        post.position=NavalPlayerCannonMount(slot);
        post.yaw=(slot%2 ? 1.f : -1.f)*XM_PIDIV2;
        g_game.shipStations.push_back(post);
    }
    RefreshMountedCannons();
    g_game.shipPhysics.signature=0;
    g_game.ship.roundShot=144;
    g_game.ship.food=30;
    g_game.playerHunger=g_game.playerHydration=1.f;
    g_game.shipMaterials=18;
    g_game.shipAnchorDeployed=false;
    g_game.shipAnchorDrop=0;
    g_game.fixedShipSailOpen=g_game.fixedShipSailTarget=1;
}

inline void Disengage() {
    Tidebreak::EndPassage();
    if(!IsShipBattleActive() && !g_navalVoyageActive)return;
    ReportFleet("release");
    // This encounter lasts one chapter. Leaving it is not a voyage payout,
    // and must not reset the creature, the atmosphere, or the camera.
    ReturnShipBattleCrewAboard();
    ClearFormalNavalSession();
    g_game.shipBattleActive=false;
    g_game.shipBattlePhase=ShipBattlePhase::None;
    g_game.shipBattleWon=g_game.shipBattleLost=false;
    g_game.shipBattleScuttling=false;
    g_game.shipBattleBoardersSpawned=false;
    g_game.enemyShips={};
    g_game.enemyShipCount=0;
    g_game.activePirateGridIndex=-1;
    SyncPrimaryEnemyShipFields();
    g_game.seaEncounter.choiceOpen=false;
    g_game.seaEncounter.protectionDistance=3000.f;
    g_game.footUnits.clear();
    g_game.footShots.clear();
    g_game.deckHazards.clear();
    g_game.projectiles.clear();
    g_game.navalCannonDischarges.clear();
    g_game.grappleActive=g_game.playerGrappleActive=false;
    g_game.playerGrappleFiring=g_game.playerGrappleRetracting=false;
    g_game.navalHudHidden=false;
    g_loadedWorldIslandInteractions=-1;
}

inline void Intercept(bool flagship, bool approach=false) {
    // The cove may have streamed back in on the way out. Unload BEFORE
    // BeginFormalNavalSession spawns guards. Otherwise the next autoload pass
    // clears their shared actor vector and every guard post surrenders.
    ReportFleet("before_handoff");
    if(g_game.autoLoadedWorldIslandIndex>=0 || g_loadedWorldIslandInteractions>=0)
        ClearLoadedWorldIslandInteractions();
    ShipEncounterSpec contact{};
    contact.seed=flagship ? 0x731du : 0x1212u;
    contact.tier=flagship ? 4 : 1;
    contact.enemyCount=flagship ? 1 : 2;
    contact.openingDistance=flagship ? 126.f : 96.f;
    contact.forced=true;
    g_game.seaEncounter.pending=contact;
    StartPendingShipEncounter(approach ? ShipBattlePhase::Preparation : ShipBattlePhase::Combat);
    if(approach)g_game.seaEncounter.preparationTimer=12.f;
    run.sighted=true;
    // Keep the encounter out of the cove. A diagonal approach gives the
    // helmsman time to see both ships before the two batteries bear.
    for(int i=0;i<contact.enemyCount;++i) {
        auto& ship=g_game.enemyShips[static_cast<size_t>(i)];
        const float sign=ShipBattleSideSign(ship.side);
        const XMFLOAT3 offset=flagship ? XMFLOAT3{38.f,0,22.f} :
            XMFLOAT3{sign*(i==0?26.f:42.f),0,i==0?52.f:66.f};
        ship.worldPosition=ShipLocalToWorld(offset,g_game.shipPosition,g_game.shipYaw);
        ship.worldPosition.y=0;
        ship.position=ShipVisualWorldToLocal(ship.worldPosition,g_game.shipPosition,g_game.shipYaw);
        ship.tactic=EnemyShipTactic::Gunner;
        ship.cannons=flagship ? 6 : 2;
        ship.reload=flagship ? 999.f : 2.f+i*2.6f;
        if(flagship){
            run.flagPosition=ship.worldPosition;
            run.flagYaw=ship.yaw=WrapAngle(g_game.shipYaw-std::atan2(offset.z,offset.x));
            ship.worldVelocity={};ship.angularVelocity=0;
        }else{
            ship.hull=ship.maxHull=Tidebreak::patrolHealth;
        }
    }
    bool castFlagCaptain=flagship;
    for(auto& actor:g_game.footUnits){
        if(actor.team==UnitTeam::Enemy && actor.navalFrameShip>0){
            actor.gullhookFlagCaptain=castFlagCaptain;
            castFlagCaptain=false;
            PublishNavalActorPose(actor);
        }
    }
    SyncPrimaryEnemyShipFields();
    g_navalCommand.intent=NavalSailingIntent::KeepDistance;
    g_game.navalHudHidden=false;
    if(Stage()==6)Tidebreak::OpenPassage(flagship);
    ReportFleet(flagship?"flagship":"patrol");
    if(Auto() || Review())CaptureMouse(g_renderer.hwnd,false);
}

inline void AssistShip() {
    if(!Tidebreak::InStory() && g_game.ship.hull>0)
        g_game.ship.hull=std::max(g_game.ship.hull,MaxHull()/3);
    g_game.playerFlooding=std::min(g_game.playerFlooding,.32f);
    if(IsShipBattleActive()) {
        // The story resolves this encounter. No intervening loot screen.
        if(g_game.shipBattlePhase==ShipBattlePhase::VictoryChoice) {
            if(Stage()==7){
                // Read the flagship's final hull before the common cleanup
                // retires the ship array. Let its sinking animation finish.
                if(story.hullGoneAt>=0 && Elapsed()-story.hullGoneAt>5.8f)Disengage();
            }else if(Stage()!=6 || run.cue!=61)Disengage();
        }
        else g_game.shipBattleEscapeTimer=0;
    }
}

inline void Beat(int cue,const char* name){
    run.cue=cue;
    if(cue==67)story.contactAt=Elapsed();
    run.beat=Elapsed();
    ReportFleet(name);
}
inline void Blast(float z,float radius){
    auto p=ShipVisualLocalToWorld({0,1.6f,z},run.anchor,run.heading);
    SpawnMaterialExplosion(p,1.8f,radius,run.heading,ExplosionStyle::HighExplosive,
        {0,1,0},0.f,static_cast<int>(ExplosionSurfaceKind::Wood));
}
inline void Wreck(){
    story.wreckAt=Total();
    g_game.grappleActive=g_game.playerGrappleActive=false;
    g_game.playerGrappleFiring=g_game.playerGrappleRetracting=false;
    g_game.deckHazards.clear();
    g_game.projectiles.clear();
    g_game.navalCannonDischarges.clear();
    g_game.ship.roundShot=0;
    g_game.ship.cannons=0;
    g_game.shipMaterials=0;
    g_game.fixedShipSailTarget=0;
    ResetRebuiltShipWake();
    Beat(65,"ship_explodes");
    Blast(1.4f,5.2f);
}
inline void HoldFlagship(){
    StopShipMotion();
    g_game.shipPosition=run.anchor;g_game.shipYaw=run.heading;
    auto& ship=g_game.enemyShips[0];
    ship.worldPosition=run.flagPosition;ship.yaw=run.flagYaw;
    if(Stage()==7 && !run.awakened){
        // Show the flagship making way while the crew is in the water.
        // Keep a stable firing lane even if the player waits indefinitely for G.
        const float u=Clamp01(Elapsed()/10.5f);
        const float drift=29.f*u*u*(3.f-2.f*u);
        const auto dir=ShipForward(run.flagYaw+XM_PIDIV2);
        ship.worldPosition.x+=drift*dir.x;ship.worldPosition.z+=drift*dir.z;
        ship.yaw+=1.14f*std::sin(u*XM_PI);
    }
    ship.worldVelocity={};ship.angularVelocity=0;
    ship.position=ShipVisualWorldToLocal(ship.worldPosition,run.anchor,run.heading);
    ship.reload=999.f;
    g_game.navalHudHidden=false;
}
inline void Patrol(){
    const float t=Elapsed(),age=t-run.beat;
    switch(run.cue){
    case 60:
        if(t>=(Auto()?24.5f:6.f) && g_game.shipPosition.z<320.f){
            Intercept(false,true);
            Beat(67,"contact");
        }
        break;
    case 67:
        // Use the encounter's own approach simulation and retain both ship identities.
        if(age>=10.f){
            AdvanceShipEncounterPhase(ShipBattlePhase::Combat);
            g_game.seaEncounter.preparationTimer=0.f;
            Tidebreak::EnterExchange();
            Beat(61,"two_sloops");
        }
        break;
    case 61:
        if(Tidebreak::PassageClear() && t-story.victoryAt>=1.9f && (!Auto() || t>=66.f)){
            story.victoryAt=t;
            Beat(62,"patrol_won");
            ExitPlayerCannon(false);
            story.broadside=true;
            run.anchor=g_game.shipPosition;run.heading=g_game.shipYaw;
            Cove::Helm(run.anchor,run.heading,0.f);
        }else if(!IsShipBattleActive()){
            // Recover a cancelled encounter through the same ten-second
            // approach so the new ships can never remain in preparation.
            Disengage();
            Intercept(false,true);
            Beat(67,"reacquire");
        }
        break;
    case 62:
        StopShipMotion();
        if(age>=3.3f){
            Disengage();
            Cove::Helm(run.anchor,run.heading,0.f);
            Intercept(true);
            Beat(63,"warship_arrives");
        }
        break;
    case 63:
        HoldFlagship();
        // The fifth arc lands at the cut. Begin the new system's warning
        // in advance, so the same projectiles are visible over both shots.
        if(age>=6.38f)Tidebreak::Curtain();
        if(age>=8.f){
            Beat(64,"warship_fires");
        }
        break;
    case 64:
        HoldFlagship();
        // The director advances on this very tick. Play the second burst
        // behind the flying crew with both shots on one continuous clock.
        if(age>=1.55f){Wreck();Next();}
        break;
    }
}
inline void PerformSea(float dt) {
    namespace C=PirateColossusTest::Control;
    namespace B=PirateColossusTest::Beam;
    if(!Sea::OwnsPlayer() || C::Modal())return;
    const float t=Elapsed()-story.rescuedAt;
    C::held.fill(false);
    const int target=NearestNavalTarget();
    if(target>=0) {
        const XMFLOAT3 p=g_game.enemyShips[static_cast<size_t>(target)].worldPosition;
        const auto& root=Sea::Model::root;
        const auto mouth=B::MouthPosition();
        const float heading=std::atan2(p.x-root.x,p.z-root.z);
        const float error=WrapAngle(heading-Sea::Model::heading);
        C::held[2]=error<-.08f;
        C::held[3]=error>.08f;
        C::held[0]=std::abs(error)<.5f && Length2D(p,root)>150.f;
        const float yaw=std::atan2(p.x-mouth.x,p.z-mouth.z)+XM_PI;
        const auto deck=NavalTransformPoint({0,3.15f,0},NavalEnemyWorldMatrix(g_game.enemyShips[size_t(target)]));
        const float bob=std::sin(2.43f*t)*1.8f;
        const float pitch=std::clamp(std::atan2(mouth.y-deck.y-bob,std::max(5.f,Length2D(mouth,p))),-.08f,.55f);
        C::orbitYaw=WrapAngle(C::orbitYaw+WrapAngle(yaw-C::orbitYaw)*C::Response(3.f,dt));
        C::orbitPitch+=(pitch-C::orbitPitch)*C::Response(3.f,dt);
        const float next=run.volleys==0 ? 14.5f : run.volleys==1 ? 21.8f : run.lastLaunch+1.2f;
        if(Auto() && t>=next && B::phase==B::Phase::Idle) B::Begin();
        if(Auto() && B::phase==B::Phase::Charging && B::elapsed>=B::ChargeDuration &&
            ((B::pathValid && B::path.kind==Sea::BeamCollision::Kind::EnemyShip) ||
             (std::abs(error)<.24f && t-next>5.0f))) {
            if(Review()){
                char msg[256]{};
                std::snprintf(msg,sizeof(msg),"t=%.1f root=(%.1f,%.1f) mouth=(%.1f,%.1f,%.1f) target=(%.1f,%.1f) contact=%d end=(%.1f,%.1f,%.1f)",
                    t,root.x,root.z,mouth.x,mouth.y,mouth.z,p.x,p.z,int(B::path.kind),B::path.point.x,B::path.point.y,B::path.point.z);
                WriteRuntimeDiagnostic("prologue_aim",msg);
            }
            B::Fire(Sea::Model::world[static_cast<size_t>(Sea::Model::Part::Head)]);
            B::Release();
            run.lastLaunch=t;++run.volleys;
        }
    } else {
        if(B::phase==B::Phase::Charging)B::Release();
        C::orbitYaw=WrapAngle(C::orbitYaw+.105f*dt);
        C::orbitPitch+=(.17f-C::orbitPitch)*C::Response(1.5f,dt);
        C::held[0]=false;
    }
    C::held[4]=false;
}

// Recover from an occupied gun, a defeated body or a form with no valid
// support at the current spot. A retry still uses the normal placement and
// ownership checks. The fallback after repeated rejection is a known helmsman
// checkpoint, never a forced transform into an unchecked pose.
inline void RequestForm(Form requested) {
    if(Elapsed()<run.retry || Sea::Control::UiModal())return;
    run.retry=Elapsed()+1.f;
    if(PlayerCannonActive())ExitPlayerCannon(false);
    if(PirateColossusHealth::DefeatPending())return;
    if(!Sea::navalForms)PrepareNavalColossusForms();
    if(!PirateColossusHealth::CanUseSea() || !PirateColossusHealth::CanUseSky())
        PirateColossusHealth::ResetSession();
    if(SwitchColossusForm(requested)) {
        run.misses=0;
        return;
    }
    if(++run.misses<3)return;
    WriteRuntimeDiagnostic("prologue_form","retry from open sea");
    run.misses=0;
    if(Sky::OwnsPlayer())LeaveSkyRavagerForm();
    if(Sea::OwnsPlayer())Sea::Control::ReturnToShip();
    Disengage();
    Cove::Helm({0,0,60.f},XM_PI,1.f);
    ResetRebuiltShipWake();
    if(requested==Form::Leviathan)Intercept(true);
}

inline void Rise(float dt) {
    namespace C=PirateSkyRavager::Control;
    const auto& p=Sky::Model::root;
    const float flight=Elapsed()-run.skyEntry;
    // Pitch and lift are requested through the flight controller. Collision,
    // stamina, immersion and climb limits still apply to every substep.
    // Crest the storm at about 07:40. Start from the riders' real altitude.
    C::held.fill(false);
    const float gap=1280.f-p.y;
    const float ascent=SmoothStep01(Clamp01(flight/3.0f));
    C::held[0]=true;
    C::held[4]=flight>1.1f && gap>48.f;
    const float targetPitch=gap>80.f?-.34f*ascent:std::clamp((p.y-1280.f)*.004f,-.04f,.17f);
    C::orbitPitch+=(targetPitch-C::orbitPitch)*C::Response(2.f,dt);
    // A low bank during the break into sunlight gives the tail a real
    // turn to follow. Heading west is an explicit choice by the navigator.
    const float west=story.sunAt<0 ? 0.f : SmoothStep01(Clamp01((Elapsed()-story.sunAt-2.70f)/2.5f));
    const float approach=SmoothStep01(Clamp01((flight-7.5f)/15.f));
    const float from=story.sunAt>=0 ? run.initialCourse :
        story.boardingYaw+WrapAngle(.72f-story.boardingYaw)*approach+.21f*std::sin(flight*.33f);
    const float home=from+WrapAngle(-XM_PIDIV2-from)*west;
    C::orbitYaw=WrapAngle(C::orbitYaw+WrapAngle(home+XM_PI-C::orbitYaw)*C::Response(1.4f,dt));
}
} // namespace Blockade

inline int BattleCue() {
    if(Stage()==6)return Blockade::run.cue;
    if(Stage()==7)return !PirateColossusTest::OwnsPlayer()?(story.lit?70:66):HasShipBattleEnemyShipThreats()?71:72;
    if(!PirateSkyRavager::OwnsPlayer())return 80;
    return PirateSkyRavager::Model::root.y>1010.f?82:81;
}
inline bool BattleTarget(XMFLOAT3& point) {
    if(Stage()<6 || Stage()>7 || !IsShipBattleActive())return false;
    const int target=NearestNavalTarget();
    if(target<0)return false;
    point=g_game.enemyShips[static_cast<size_t>(target)].worldPosition;
    if(Stage()==7)point=NavalTransformPoint({0,3.15f,0},NavalEnemyWorldMatrix(g_game.enemyShips[size_t(target)]));
    else point.y+=6.f;
    return true;
}
inline void BattleHelm(float& throttle,float& rudder) {
    if(ShipDisabled()){throttle=rudder=0;return;}
    if(Tidebreak::Exchange() || !Auto() || Stage()!=6 || !Blockade::run.running)return;
    const float t=Elapsed();
    throttle=t<15 ? 1.f : t<43 ? .52f : .15f;
    rudder=t>13 && t<19 ? .32f : t>26 && t<33 ? -.36f : 0.f;
}
inline void EndBattle() {
    if(!Blockade::run.running)return;
    EndNavalColossusForms();
    Blockade::Disengage();
    Blockade::run={};
}
inline void BeginBattle(int stage) {
    if(!Active())return;
    using namespace Blockade;
    if(stage==6) {
        EndBattle();
        run.running=true;
        Muster();
        g_game.seaEncounter.protectionDistance=3000.f;
    } else if(stage==7) {
        Tidebreak::EndPassage();
        run.nextSnapshot=0;
        if(!run.sighted) {
            // Direct chapter jump. The normal route stays at the real helm.
            Cove::Helm({0,0,60.f},XM_PI,1.f);
            g_game.previousShipPosition=g_game.shipPosition;
            ResetRebuiltShipWake();
            run.anchor=g_game.shipPosition;run.heading=g_game.shipYaw;
            story.broadside=true;
            Intercept(true);
            Wreck();
        }
        ExitPlayerCannon(false);
        story.castYaw=WrapAngle(run.heading+XM_PIDIV2);
        story.drift=ShipLocalToWorld({5.53f,0.f,.39f},run.anchor,run.heading);
        story.drift.y=2.147f;
        if(Review()){
            char event[165]{};
            std::snprintf(event,sizeof(event),"wreck=%.5f fall=%.5f yaw=%.5f",WreckAge(),FallSeconds(),story.castYaw);
            WriteRuntimeDiagnostic("overboard_sync",event);
        }
        story.rescued=story.lit=story.activate=false;
        story.flareAt=-1.f;story.compassLight={};
        ReportFleet("overboard");
        PrepareNavalColossusForms();
        Tidebreak::Chime::Prepare();
        story.boardingYaw=std::atan2(run.flagPosition.x-story.drift.x,run.flagPosition.z-story.drift.z);
        run.retry=0;
    } else if(stage==8) {
        // Close the previous form's beam at the cut to flight. A surviving
        // low-altitude scar forces full-resolution integration across the sky.
        PirateBeamLight::Clear();
        PirateAtmosphereCut::Reset();
        // A normal transition is possible only after hull destruction. A
        // developer checkpoint has no incoming round or surrender to settle.
        if(story.checkpoint==8 && !Sea::OwnsPlayer())Disengage();
        run.retry=0;
        run.misses=0;
        run.skyEntry=-1;
        if(Sea::OwnsPlayer())Sea::Control::ClearInput();
    }
}
inline void TickBattle(float dt) {
    using namespace Blockade;
    if(!Active() || !run.running)return;
    const float t=Elapsed();
    if(Stage()==6 || Stage()==7)ObserveShots();
    AssistShip();
    if(Stage()==6) {
        Patrol();
    } else if(Stage()==7) {
        if(!run.secondary && t>=.31f){Blast(-1.7f,4.52f);run.secondary=true;}
        if(!run.awakened)HoldFlagship();
        // Hold the broadside during the reveal, then let the bow wave
        // carry it out to the same firing lane before control is handed back.
        else if(Witness::part() && Crest()<=12.12f){
            auto& ship=g_game.enemyShips[0];
            const auto d=ShipForward(run.flagYaw+XM_PIDIV2);
            const float push=29.f+55.f*Becoming::ease(Crest(),3.986f,11.83f);
            ship.worldPosition.x=run.flagPosition.x+push*d.x;
            ship.worldPosition.z=run.flagPosition.z+push*d.z;
            ship.position=ShipVisualWorldToLocal(ship.worldPosition,run.anchor,run.heading);
            ship.worldVelocity={};
        }
        FloatFlagship(dt);
        if(Witness::part() && (Crest()<Witness::homeEnd() || story.atRail)){
            for(auto& guard:g_game.footUnits){
                if(guard.team!=UnitTeam::Enemy || guard.gullhookFlagCaptain || !guard.alive ||
                   guard.navalFrameShip<=0)continue;
                if(!story.atRail){
                    story.lookoutPost=guard.navalDeckLocal;
                    story.lookoutYaw=guard.navalDeckYaw;
                    story.atRail=true;
                }
                if(Crest()<Witness::homeEnd()){
                    // The lookout has a clear port quarter station between
                    // the two sets of shrouds. Keep him in the ship's frame.
                    auto p=story.lookoutPost;
                    p.x=-1.481f;p.z=-2.31f;
                    float height=0.f;
                    if(ShipHullLocalSupport(NavalShipHullKind(guard.navalFrameShip),p,p.y+.39f,height)){
                        p.y=height;
                        guard.navalDeckLocal=p;
                    }
                    guard.navalDeckYaw=-1.917f;
                }else{
                    guard.navalDeckLocal=story.lookoutPost;
                    guard.navalDeckYaw=story.lookoutYaw;
                    story.atRail=false;
                }
                PublishNavalActorPose(guard);
                break;
            }
        }
        if(!story.lit && t>=7.25f){story.lit=true;ReportFleet("relic_unlocked");}
        if(Auto() && story.lit && t>=Becoming::autoCue)story.activate=true;
        if(story.activate && story.lit && story.flareAt<0.f){
            story.flareAt=Auto()?Becoming::autoCue:t;
            if(Review())ReportFleet("bell_transforms");
        }
        if(!Sea::OwnsPlayer() && (run.awakened || (story.lit && story.activate && t>=story.flareAt+Becoming::rise)))
            RequestForm(Form::Leviathan);
        if(Sea::OwnsPlayer()) {
            if(!run.awakened){
                g_game.enemyShips[0].reload=21.f;
                story.support=Castaway();
                story.boardingYaw=Sea::Model::heading;
                story.rescued=true;
                story.rescuedAt=t;
                ReportFleet("awakened");
            }
            run.awakened=true;
            auto& foe=g_game.enemyShips[0];
            if(foe.active && !IsShipBattleEnemySinking(foe)){
                run.sinking=foe.worldPosition;
                // Redbeard's flagship turns to face the new threat, away
                // from the empty position of the sunken player ship.
                if(Crest()<15.f){
                    const auto& at=Sea::Model::root;
                    const float face=std::atan2(at.x-foe.worldPosition.x,at.z-foe.worldPosition.z)+XM_PIDIV2;
                    foe.yaw=WrapAngle(foe.yaw+WrapAngle(face-foe.yaw)*std::min(1.f,dt*4.8f));
                    foe.angularVelocity=0;
                }
                // One last volley when the flagship takes damage. Reuse
                // the opening wave only after all its impacts have resolved.
                if(run.replyAt<0 && foe.hull<foe.maxHull)run.replyAt=t+.98f;
                if(run.replyAt>0 && t>=run.replyAt && !run.replied && run.response.total==Tidebreak::count){
                    run.response={};
                    run.replied=true;
                }
                if(Crest()>=12.46f && run.response.total<Tidebreak::count)
                    Tidebreak::ResponseWave(run.response,dt,Sea::Model::root,Sea::Model::heading);
            }
            if(story.hullGoneAt<0 && (foe.hull<=0 || IsShipBattleEnemySinking(foe))){
                story.hullGoneAt=t;
                story.exitAim=run.sinking;
                ReportFleet("flag_broken");
            }
            TickEscorts(dt);
            if(Auto() || Introducing())PerformSea(dt);
            else if(foe.active && story.hullGoneAt<0.f && !Sea::Control::Modal()){
                // Follow a nearby deck only while charging and already
                // looking at it. A deliberate turn breaks the assist.
                namespace C=PirateColossusTest::Control;
                namespace B=PirateColossusTest::Beam;
                if(B::phase==B::Phase::Charging){
                    const auto mouth=B::MouthPosition();
                    const auto aim=NavalTransformPoint({0,3.15f,0},NavalEnemyWorldMatrix(foe));
                    const float yaw=std::atan2(aim.x-mouth.x,aim.z-mouth.z)+XM_PI;
                    const float pitch=std::atan2(mouth.y-aim.y,std::max(5.f,Length2D(mouth,aim)));
                    const float dx=WrapAngle(yaw-C::orbitYaw),dy=pitch-C::orbitPitch;
                    if(std::abs(dx)<.125f && std::abs(dy)<.19f){
                        C::orbitYaw=WrapAngle(C::orbitYaw+dx*C::Response(4.8f,dt));
                        C::orbitPitch+=dy*C::Response(4.8f,dt);
                    }
                    if(Review() && B::elapsed>=B::ChargeDuration && t>=run.lastDischargeAim){
                        char msg[144]{};
                        std::snprintf(msg,sizeof(msg),"t=%.2f contact=%d yaw=%.3f pitch=%.3f error=(%.3f,%.3f)",t,int(B::path.kind),C::orbitYaw,C::orbitPitch,dx,dy);
                        WriteRuntimeDiagnostic("gullhook_aim",msg);
                        run.lastDischargeAim=t+.3f;
                    }
                }
            }
        }
        if(run.awakened && story.hullGoneAt>=0){
            // The player has all the time needed to win. Only the reel has
            // a fixed slot for the quiet 13 seconds between the two forms.
            const float respite=Auto()?std::max(story.hullGoneAt+2.f,story.rescuedAt+29.f):story.hullGoneAt+3.1f;
            if(t>=respite && !story.returnBegan){
                story.returnBegan=true;story.surfAt=t;ReportFleet("both_safe");
                Sea::Control::ClearInput();
            }
            if(story.returnBegan && t-story.surfAt>=12.98f)Next();
        }
    } else if(Stage()==8) {
        if(!Sky::OwnsPlayer() && t>=.08f){
            if(Sea::OwnsPlayer())SetDeparture();
            RequestForm(Form::SkyRavager);
        }
        if(Sky::OwnsPlayer()) {
            if(run.skyEntry<0){
                run.skyEntry=t;
                story.boardingYaw=Sky::Control::heading;
                ReportFleet("airborne");
            }
            if(Review() && Total()>=story.nextLog){
                char sample[100]{};
                std::snprintf(sample,sizeof(sample),"t=%.2f altitude=%.1f climb=%.1f yaw=%.3f",t,Sky::Model::root.y,Sky::Control::verticalSpeed,Sky::Control::heading);
                WriteRuntimeDiagnostic("prologue_flight",sample);
            }
            // A rejected pose above an island can prevent all motion. Retry
            // only if altitude really stalled; a world-edge turn alone is OK.
            run.blockedTime=(t>12.f && Sky::Control::blocked && Sky::Model::root.y<970.f &&
                Sky::Control::verticalSpeed<1.f) ? run.blockedTime+dt : 0.f;
            if(run.blockedTime>3.f) {
                WriteRuntimeDiagnostic("prologue_form","flight blocked, resume above open sea");
                LeaveSkyRavagerForm();
                Disengage();
                Cove::Helm({0,0,60.f},XM_PI,1.f);
                ResetRebuiltShipWake();
                run.blockedTime=0;
                run.skyEntry=-1;
                return;
            }
            if(Sky::Model::root.y>430.f)Disengage();
            // Absorb small variations in combat duration in the final aerial hold.
            // Keep the full ascent and never skip a gameplay event.
            const float finish=Auto() && story.checkpoint==0 ?
                std::clamp(468.f-(Total()-t),34.f,56.f):35.f;
            if(story.takeoffAt<0 && t>=2.16f && Sky::Control::verticalSpeed>4.f)story.takeoffAt=t;
            if(story.sunAt<0 && t>=26.96f && Sky::Model::root.y>970.f){
                story.sunAt=t;
                run.initialCourse=Sky::Control::heading;
            }
            if(t>=finish && story.sunAt>=0 && t>=story.sunAt+7.84f && Sky::Model::root.y>970.f){
                Sky::Control::held.fill(false);
                Sky::Control::ReleaseBoost();
                Next();
            }
        }
    }
}
} // namespace PiratePrologue
