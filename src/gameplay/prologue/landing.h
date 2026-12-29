#pragma once
// Voyage-local state only. Never keep an Island, FootUnit or scene pointer
// across a checkpoint rebuild. All station coordinates are world X/Z.
namespace PiratePrologue
{
namespace Cove
{
struct Escort
{
    XMFLOAT3 feet{};
    float phase=0, yaw=0, pace=0;
    float vx=0,vz=0;
    bool visible=false;
};
struct Route
{
    int island = -1;
    bool pilot = true;
    bool berthed = false;
    bool ashore = false;
    bool shrineOpen = false;
    RenderMesh relic;
    bool guardsSpawned = false;
    unsigned returnGroups = 0;
    int returnLeg = 0;
    float approachSeconds = 0;
    float attackWait = 0;
    float tracksAt=-1, clearAt=-1, hailAt=-1;
    float banterAt=-1.f, ordersAt=-1.f;
    int foe=-1;
    float swing=-1, recovery=0;
    bool strikeDone=false, armedOnce=false;
    float boardingWait = 0;
    float crossing = -1.f;
    float shrineWait = 0;
    float walkingSpeed = 0;
    float startDistance = 0;
    std::array<Escort,2> escorts{};
    float turn=0, travelYaw=0;
    XMFLOAT3 priorFeet{};
    bool tracking=false;
};
inline Route route;
inline bool Valid() { return IsValidWorldIslandIndex(route.island); }

inline XMFLOAT3 Point(float x, float z)
{
    const auto& island = g_game.islands[static_cast<size_t>(route.island)];
    return {x, IslandWorldHeightAt(island, x, z), z};
}
inline XMFLOAT3 Camp() { return Point(0.f, 420.f); }
inline XMFLOAT3 Shrine() { return Point(0.f, 463.f); }
inline XMFLOAT3 Beach() { return Point(0.f, 361.f); }
inline XMFLOAT3 Berth() { return {0.f, 0.f, 352.f - std::abs(ShipHullWaterlineBowZ())}; }
inline XMFLOAT3 Departure() { return {0.f,0.f,352.f-std::abs(ShipHullWaterlineSternZ())}; }
inline XMFLOAT3 PierHead() { return Point(PirateGullhook::PierX,361.f); }
inline XMFLOAT3 Homeward()
{
    if (route.returnLeg == 0) return Point(-16.f, 441.f);
    if (route.returnLeg == 1) return Point(-16.f, 390.f);
    return PierHead();
}
inline int NearestGuard()
{
    int target = -1;
    float best = 1e6f;
    for (int i=0; i<static_cast<int>(g_game.footUnits.size()); ++i)
    {
        const auto& u=g_game.footUnits[static_cast<size_t>(i)];
        if (!u.alive || u.team != UnitTeam::Enemy ||
            (u.kind != FootUnitKind::Pirate && u.kind != FootUnitKind::PirateGunner)) continue;
        const float d=Length2D(u.position,g_game.captainPosition);
        if (d < best) { best=d; target=i; }
    }
    return target;
}

inline void Face(float yaw, float pitch)
{
    g_game.firstPerson = false;
    g_game.captainYaw = g_game.camera.yaw = yaw;
    g_game.camera.pitch = pitch;
    g_game.playerThirdPersonCameraValid = false;
}
inline void Helm(XMFLOAT3 pos, float yaw, float speed)
{
    CancelCabinMenuForTransition();
    ClearPlayerMeleeAction();
    StopPlayerPlanarMovement();
    g_game.playerClimbingShipLadder = false;
    g_game.scene = SceneKind::WorldMap;
    g_game.mode = PlayerMode::ShipSteering;
    g_game.shipArea = ShipArea::Deck;
    g_game.landedIslandIndex = g_game.activeWorldIslandIndex = -1;
    g_game.shipPosition = pos;
    g_game.shipYaw = yaw;
    StopShipMotion();
    g_game.shipSpeed = speed;
    SyncShipVelocityFromScalarSpeed();
    g_game.shipAnchorDeployed = speed == 0.f;
    g_game.shipAnchorDrop = speed == 0.f ? 1.f : 0.f;
    g_game.captainLocal = ShipHelmLocalPosition();
    g_game.captainPosition = CaptainWorldPositionFromShipLocal();
    g_game.captainY = g_game.captainLocal.y;
    g_game.jumpVelocity = 0.f;
    Face(yaw,-.16f);
    SyncShipGridFromWorldPosition();
    MarkCurrentGridVisited();
    UpdateWorldShipDeckColliderTransforms();
}
inline void Dock()
{
    Helm(Berth(),0.f,0.f);
    EnterDeckWalk();
    Face(0.f,-.12f);
    g_game.messageTimer = 0.f;
    route.berthed=true;
    route.boardingWait=0.f;
    route.turn=0.f;
}
inline bool Land(XMFLOAT3 pos)
{
    const int index=route.island;
    if (IsWorldIslandLandingBlockedByStreaming(index)) return false;
    g_game.scene=SceneKind::WorldMap;
    g_game.mode=PlayerMode::IslandWalk;
    g_game.shipArea=ShipArea::Deck;
    g_game.activeWorldIslandIndex=g_game.autoLoadedWorldIslandIndex=g_game.landedIslandIndex=index;
    g_game.islands[static_cast<size_t>(index)].visited=true;
    PrepareWorldIslandInteractions(index);
    RebuildWorldIslandInteractionColliders(index);
    StopPlayerPlanarMovement();
    g_game.playerClimbingShipLadder=false;
    g_game.playerSwimAnimationBlend=0.f;
    g_game.playerBoardShipTimer=0.f;
    g_game.jumpVelocity=0.f;
    g_game.playerWasAirborne=g_game.playerJumpAnimationActive=false;
    g_game.islandSupportContinuity={};
    g_game.captainPosition=pos;
    g_game.captainY=pos.y;
    g_game.firstContract.phase=Stage()==5 ? FirstContractPhase::TrophyRecovered : FirstContractPhase::AtBanditIsland;
    Face(0.f,-.08f);
    route.ashore=true;
    return true;
}
inline XMFLOAT3 OnPier(float u)
{
    auto p=PirateGullhook::PierPoint(u);
    const auto& c=g_game.islands[static_cast<size_t>(route.island)].position;
    p.x+=c.x; p.z+=c.z;
    return p;
}
// Hold station against wind while the shore party is away. The watch
// turns the bow out in the deep part of the cove during the camp scene.
inline void Moor(float dt)
{
    if(Stage()==4) route.turn=std::min(1.f,route.turn+dt/17.f);
    if(Stage()==5) route.turn=1.f;
    const float turn=SmoothStep01(route.turn);
    auto pos=Berth();
    pos.z+=(Departure().z-pos.z)*turn;
    pos.x-=6.f*std::sin(XM_PI*turn);
    StopShipMotion();
    g_game.shipPosition=pos;
    g_game.shipYaw=-XM_PI*turn;
    g_game.shipAnchorDeployed=true;
    g_game.shipAnchorDrop=1.f;
    UpdateWorldShipDeckColliderTransforms();
}
inline bool BesideShip()
{
    return Length2D(g_game.captainPosition,OnPier(0.f))<=2.2f || IsWorldDeckWalk();
}
// Keep the boardwalk usable even when high waves temporarily switch the
// captain into swimming. Never take over forward or backward movement.
inline void PierRails()
{
    const auto a=OnPier(0.f),b=OnPier(1.f);
    auto& p=g_game.captainPosition;
    if(p.z<a.z-.42f || p.z>b.z || std::abs(p.x-a.x)>.76f || g_game.jumpVelocity>0.f)return;
    if(!IsWorldIslandWalk() && !IsWorldSwimming())return;
    const float z=std::max(a.z+.25f,p.z);
    auto step=OnPier((z-a.z)/(b.z-a.z));
    step.x+=std::clamp(p.x-a.x,-.29f,.29f);
    if(!IsWorldIslandWalk()){
        if(!Land(step))return;
        Face(Stage()==5?XM_PI:0.f,-.10f);
    }
    p.x=step.x;p.z=z;
    if(p.y<=step.y+.08f){
        g_game.captainY=p.y=step.y;
        g_game.jumpVelocity=0.f;
    }
}
inline void CrossPier(float dt)
{
    // A match cut to the starboard landing, followed by continuous walking
    // on the actual pier surface. No synthetic keyboard state is retained.
    const bool inbound=Stage()==3;
    constexpr float length=PirateGullhook::PierInner-PirateGullhook::PierOuter;
    float& t=route.crossing;
    const float progress=t*length;
    // Short lead-in at the match cut. Blend into the walking pace on land.
    const float lead=inbound?1.10f:1.35f;
    const float speed=std::min(2.45f,std::min(
        std::sqrt(lead*lead+18.f*std::max(0.f,progress-(inbound?.04f*length:0.f))),
        std::sqrt((inbound?2.04f:1.f)+20.f*std::max(0.f,length-progress))));
    const float advance=std::min(1.f-t,dt*speed/length);
    const auto p=OnPier(inbound?t+advance:1.f-t-advance);
    if(!IsWorldIslandWalk() || g_game.activeWorldIslandIndex!=route.island)
    {
        if(!Land(p)) return;
    }
    t+=advance;
    g_game.captainPosition=p;
    g_game.captainY=p.y;
    g_game.jumpVelocity=0.f;
    g_game.playerWasAirborne=g_game.playerJumpAnimationActive=false;
    g_game.captainYaw=inbound?0.f:XM_PI;
    g_game.camera.yaw=g_game.captainYaw;
    g_game.playerMoving=true;
    g_game.playerMovementDebug.running=false;
    g_game.playerMoveAnim+=advance*length*XM_2PI/VoyageMotion::Stride(speed);
    if(inbound)route.walkingSpeed=speed;
    if(t>=1.f)
    {
        t=-1.f;
        StopPlayerPlanarMovement();
        if(!inbound) { PiratePrologue::LeaveCove(); Next(); }
    }
}
inline void Guards()
{
    uint32_t seed=0x43414d50u;
    const XMFLOAT3 stations[] = { Point(-2.7f,415.f),Point(3.7f,420.f),Point(-1.f,426.f) };
    for(int i=0;i<3;++i)
    {
        AddFirstContractBanditUnit(seed,i,i==2,stations[i]);
        auto& guard=g_game.footUnits.back();
        guard.yaw=XM_PI;
        guard.health=guard.maxHealth=i==2?22:28;
    }
    route.guardsSpawned=true;
}
inline void ReturnReinforcements()
{
    // These stations follow the existing dry west trail. Activate each group
    // only as Bell approaches it; nobody appears directly on the pier.
    constexpr float stops[][2]={{-16.f,441.f},{-16.f,406.f},{-13.f,377.f}};
    for (unsigned group=0;group<3;++group) {
        const unsigned bit=1u<<group;
        if (route.returnGroups&bit) continue;
        const auto center=Point(stops[group][0],stops[group][1]);
        if (Length2D(g_game.captainPosition,center)>19.f) continue;
        route.returnGroups|=bit;
        uint32_t seed=0x731f3b81u+group*997u;
        for (int j=0;j<2;++j) {
            const auto feet=Point(center.x+(j?2.0f:-2.0f),center.z+(j?2.f:-2.f));
            AddFirstContractBanditUnit(seed,3+2*static_cast<int>(group)+j,false,feet);
            auto& guard=g_game.footUnits.back();
            guard.yaw=std::atan2(g_game.captainPosition.x-feet.x,g_game.captainPosition.z-feet.z);
            guard.health=guard.maxHealth=22;
        }
        const char* label=group==0?"west_upper_spawned":group==1?"west_middle_spawned":"west_shore_spawned";
        WriteRuntimeDiagnostic("prologue_return",label);
    }
}
inline void Unseal()
{
    route.shrineOpen=true;
    route.clearAt=Total();
    if(Review())WriteRuntimeDiagnostic("prologue_joe","regroup");
    route.foe=-1;
    route.swing=-1;
    route.relic=GullhookArt::Has(GullhookArt::Compass)?GullhookArt::Get(GullhookArt::Compass).mesh:CreateRenderMesh(PirateGullhook::RelicMesh());
    g_game.firstContract.objectiveFlags|=FirstContractBanditsDefeated;
    SpawnFirstContractTrophyPickup(Shrine());
    for (auto& p : g_game.scenePickups)
        if (p.kind==PickupKind::QuestItem && p.itemIndex==kGangTokenItemIndex)
            p.position=Shrine();
}
inline void TakeRelic()
{
    // The quest journal retains proof even when a scavenger has filled all
    // backpack cells. Never overwrite or discard the player's existing loot.
    if (!PlayerInventoryHasItem(kGangTokenItemIndex))
        PiratePickupNotifications::CollectItem(kGangTokenItemIndex,-1,0u);
    g_game.firstContract.objectiveFlags|=FirstContractBanditsDefeated|FirstContractTrophySecured;
    g_game.firstContract.phase=FirstContractPhase::TrophyRecovered;
    for(auto& p:g_game.scenePickups)
        if(p.kind==PickupKind::QuestItem && p.itemIndex==kGangTokenItemIndex) p.collected=true;
    g_game.mapHasSelection=false;
    g_game.messageTimer=0.f;
}

// Attract mode follows the clear lanes agreed with the authored terrain.
// Face the route gradually, advance the real locomotion phase and ground
// the captain on the same height field that supports manual walking.
inline void WalkTo(const XMFLOAT3& target,float speed,float dt,float stop)
{
    auto& p=g_game.captainPosition;
    const float d=Length2D(p,target);
    if (d<.001f) { route.walkingSpeed=0;g_game.playerMoving=false;return; }
    const float yaw=std::atan2(target.x-p.x,target.z-p.z);
    g_game.camera.yaw=WrapAngle(g_game.camera.yaw + WrapAngle(yaw-g_game.camera.yaw)*Clamp01(dt*3.f));
    if (g_game.playerControlLockTimer>0.f || g_game.playerMeleeActive) {
        route.walkingSpeed=0.f;
        return;
    }
    const float turn=WrapAngle(yaw-g_game.captainYaw);
    const float rotate=std::clamp(turn*(1.f-std::exp(-15.f*dt)),-6.8f*dt,6.8f*dt);
    g_game.captainYaw=WrapAngle(g_game.captainYaw+rotate);
    if (d<=stop) {
        route.walkingSpeed=0.f;g_game.playerMoving=false;g_game.playerMovementDebug.running=false;
        return;
    }
    // Slow down before reaching the inspection mark instead of cutting
    // straight from the walk loop to a planted pose on the next tick.
    const float freeRun=Stage()==3 && route.tracksAt<0.f ?
        std::min(d-stop,std::max(.016f,363.025f-p.z)):d-stop;
    const float exitSpeed=Stage()==5 && route.returnLeg>=2?1.35f:0.f;
    const float desired=std::min(speed,std::sqrt(exitSpeed*exitSpeed+17.f*freeRun))*
        std::max(0.f,std::cos(turn-rotate));
    route.walkingSpeed+=std::clamp(desired-route.walkingSpeed,-16.f*dt,10.f*dt);
    const float step=std::min(d-stop,route.walkingSpeed*dt);
    p=Point(p.x+(target.x-p.x)*step/d,p.z+(target.z-p.z)*step/d);
    g_game.captainY=p.y;
    g_game.playerMoving=step>.00001f;
    g_game.playerMovementDebug.running=route.walkingSpeed>2.7f;
    g_game.playerMoveAnim+=step*XM_2PI/VoyageMotion::Stride(route.walkingSpeed);
}
// Round the two bends of the west path before changing targets. Blend
// headings, not waypoint coordinates: the far waypoint must not pull Bell
// off the path as soon as the turn starts.
inline XMFLOAT3 ReturnLead(const XMFLOAT3& p)
{
    auto end=OnPier(1.f);
    if(route.returnLeg>=2){
        // Draw the last part of the approach onto the boardwalk axis
        // before switching to the one-dimensional crossing.
        end.x+=(end.x-p.x)*(1.f-PirateGullhook::Ramp(.15f,5.f,p.z-end.z));
        return end;
    }
    const auto here=Homeward();
    const float d=Length2D(here,p);
    if(p.z-here.z>=5.f)return here;
    const auto next=route.returnLeg==0?Point(-16.f,390.f):end;
    const float w=1.f-PirateGullhook::Ramp(.75f,5.f,p.z-here.z);
    const float k=w*d/std::max(.01f,Length2D(next,p));
    return {p.x+(here.x-p.x)*(1.f-w)+(next.x-p.x)*k,0.f,
            p.z+(here.z-p.z)*(1.f-w)+(next.z-p.z)*k};
}
inline void Navigate(float dt)
{
    if (Use() && !Auto()) route.pilot=!route.pilot;
    const bool guide=Auto() || route.pilot;
    if (g_game.mode!=PlayerMode::ShipSteering)
    {
        if (guide) Helm(g_game.shipPosition,g_game.shipYaw,ShipVelocityMagnitude());
        else return;
    }
    const float d=Length2D(g_game.shipPosition,Berth());
    // Free sailing can cover the passage much sooner than the pilot.
    // Shorten only the two silences. Latch an absolute origin so that
    // braking or doubling back never replays or accelerates a spoken line.
    if(!Auto()){
        if(Stage()==1 && route.banterAt<0.f && Elapsed()>=27.35f && (d<=430.f || Elapsed()>=42.f))
            route.banterAt=Total()-std::max(0.f,Elapsed()-42.f);
        if(Stage()==2 && route.ordersAt<0.f && Elapsed()>=20.65f &&
           (d<=23.f+16.2f*ShipVelocityMagnitude() || Elapsed()>=27.f))
            route.ordersAt=Total()-std::max(0.f,Elapsed()-27.f);
    }
    if (Stage()==1 && d < 270.f) { Next(); return; }
    if (Stage()==2 && d < 23.f) { Next(); return; }
    if (!guide) return;

    // A/D, braking or anchoring take control back. F can then recover a
    // lost heading. Correct the actual helm, retaining hull and wake physics.
    if (!Auto() && (g_game.keys['A'] || g_game.keys['D'] || g_game.keys['S'] || g_game.keys[VK_SPACE]))
    {
        route.pilot=false;
        return;
    }
    g_game.shipAnchorDeployed=false;
    g_game.shipAnchorDrop=0.f;
    const auto& ship=g_game.shipPosition;
    const float yaw=std::atan2(-ship.x,Berth().z-ship.z);
    const float turn=WrapAngle(yaw-g_game.shipYaw);
    g_game.shipYaw=WrapAngle(g_game.shipYaw+std::clamp(turn,-.5f*dt,.5f*dt));
    g_game.shipAngularVelocity=0.f;
    const float endDistance=Stage()==1?270.f:23.f;
    const float duration=Stage()==1?70.f:(Stage()==2 && Auto()?58.f:50.f);
    const float cruise=std::clamp((d-endDistance)/std::max(1.f,duration-Elapsed()),2.f,7.8f);
    const float target=cruise*std::max(0.f,std::cos(turn));
    g_game.shipSpeed+=(target-g_game.shipSpeed)*Clamp01(dt*4.f);
    g_game.shipVelocity={std::sin(g_game.shipYaw)*g_game.shipSpeed,std::cos(g_game.shipYaw)*g_game.shipSpeed};
    // On slow GPU frames the simulation intentionally caps ship substeps.
    // Recover just the missing distance on the authored attract-mode track.
    if (Auto())
    {
        const float station=route.startDistance+(endDistance-route.startDistance)*Clamp01(Elapsed()/duration);
        const float lag=d-station;
        if (lag>.025f)
        {
            auto desired=ship;
            desired.z+=std::min(lag,dt*7.8f);
            MoveShipWithTerrainCollision(desired,g_game.shipYaw);
            SyncShipGridFromWorldPosition();
        }
    }
}
inline XMFLOAT3 DeckPost(int i){
    // With Joe on shore Lora can stand watch at the open rail, clear of the stairs.
    const bool forward=i==0 || (route.ashore && Stage()!=6);
    auto post=FixedShipPoint({forward?-.74f:.76f,1.6f,forward?1.36f:-1.45f});
    FixedShipLocalSupport(post,(OwnShipIsWarship()?5.8f:2.f)*kFixedShipAssetScale,post.y);
    return ShipVisualLocalToWorld(post,g_game.shipPosition,g_game.shipYaw);
}
#include "companion.h"
} // namespace Cove

inline float InvestigationAge(){
    return Active() && Stage()==3 && Cove::route.tracksAt>=0.f?Total()-Cove::route.tracksAt:-1.f;
}
inline void AddCompanions()
{
    if(!Active() || !story.started || Stage()>6 || (Stage()==6 && WreckAge()>=0.f))return;
    PirateGraphicsDX11::GroupScope actors(g_dynamicObjects,PirateGraphics::RenderGroup::Actors);
    for(int i=0;i<2;++i){
        if(Cove::CrewSlot(i)<ActiveCrewCount())continue;
        const auto& route=Cove::route;
        const bool ashore=Stage()!=6 && i==0 && route.ashore;
        const auto& mate=route.escorts[i];
        if(ashore && !mate.visible)continue;
        const float scale=GullhookArt::CrewSize(i);
        const bool call=i==1 && Stage()==5 && route.hailAt>=0;
        const float callAge=call?Total()-route.hailAt:-1.f;
        auto p=mate.feet;
        float yaw=mate.yaw;
        if(!ashore){
            p=Cove::DeckPost(i);
            yaw=g_game.shipYaw+(i==0?1.05f:-.63f);
            const auto cue=DeckClock();
            if(cue.chapter==2 && i==0)yaw-=.90f*Logbook::Envelope(cue.seconds,.35f,34.f,2.32f);
            if(cue.chapter>=1 && cue.chapter<=3){
                const auto other=Cove::DeckPost(1-i);
                const auto helm=ShipVisualLocalToWorld(ShipHelmLocalPosition(),g_game.shipPosition,g_game.shipYaw);
                const auto at=(cue.chapter>=2 || cue.seconds>37.f)?helm:other;
                float face=std::atan2(at.x-p.x,at.z-p.z);
                if(i==1 && cue.chapter==1){
                    // On her answer Lora turns back to Joe before the cut.
                    // Neither her feet nor the camera need to cross the stairs.
                    const float across=std::atan2(other.x-p.x,other.z-p.z);
                    face=WrapAngle(face+WrapAngle(across-face)*Logbook::Envelope(cue.seconds,53.02f,59.1f,1.12f));
                }
                const float u=cue.chapter==3?1.f:cue.chapter==2?Logbook::Envelope(cue.seconds,25.1f,68.f,1.4f):
                    std::max(Logbook::Envelope(cue.seconds,5.f,28.f,1.4f),Logbook::Envelope(cue.seconds,40.f,62.f,1.4f));
                yaw=WrapAngle(yaw+WrapAngle(face-yaw)*u);
            }
            // Lora calls back across the port rail, clear of the new
            // companionway. Her glance leads the turn of the shoulders.
            if(i==1 && (cue.chapter==2 || cue.chapter==3)){
                const float come=cue.chapter==3?1.f:Logbook::Envelope(cue.seconds,25.4f,68.f,1.4f);
                yaw=WrapAngle(yaw+WrapAngle(g_game.shipYaw-1.14f-yaw)*come);
            }
            if(Stage()==6){
                const float alarm=story.broadside==false?0.f:Logbook::Envelope(Elapsed()-story.victoryAt,3.52f,14.f,1.55f);
                yaw=g_game.shipYaw+(i==0?2.76f-.81f*alarm:-1.01f+1.66f*alarm);
            }
            if(call)yaw=std::atan2(g_game.captainPosition.x-p.x,g_game.captainPosition.z-p.z);
        }
        p.y+=CharacterVisualRootLift(scale);
        const float lean=ashore && Stage()==3 && route.tracksAt>=0 ?
            Logbook::Envelope(Total()-route.tracksAt,.1f,3.7f,.6f):0.f;
        AddCubeRigAmbientCrewObjects(Cove::CrewSlot(i),p,yaw,{scale,scale,scale},
            g_game.timeSeconds+.38f*float(i),ashore && mate.pace>.13f,mate.phase,
            ashore && Stage()==4 && !route.shrineOpen,ashore?route.swing:-1.f,lean,callAge,ashore?mate.pace:0.f);
    }
}

inline void AddRelic()
{
    if(!Cove::route.shrineOpen || !Cove::Valid())return;
    Object stone;
    stone.mesh=Cove::route.relic;
    stone.position=Cove::Shrine();
    if(stone.mesh.authoredSurface){stone.position.y+=1.85f;stone.scale={.82f,.82f,.82f};}
    stone.position.y+=.09f*std::sin(g_game.timeSeconds*2.1f);
    // Settle toward the south cove as Bell and Joe approach.
    const float turn=PirateGullhook::Ramp(0.f,3.6f,Cove::route.shrineWait);
    const float angle=(g_game.timeSeconds-Cove::route.shrineWait)*1.2f;
    stone.rotation.y=g_game.timeSeconds*1.2f*(1.f-turn)+
        (angle+XM_2PI+WrapAngle(XM_PI-angle))*turn;
    g_dynamicObjects.push_back(std::move(stone));
}

inline bool PilotEnabled() { return Auto() || Cove::route.pilot; }

inline void SetupIsland()
{
    if (!Active()) return;
    Cove::route={};
    const int index=IslandIndexAtGrid(kFirstContractIslandGridX,kFirstContractIslandGridZ);
    Cove::route.island=index;
    if (!Cove::Valid()) return;
    auto& island=g_game.islands[static_cast<size_t>(index)];
    island.stableIslandId=0;
    island.seed=0x47554c4cu;
    island.position={0.f,0.f,420.f};
    island.radius=90.f;
    island.kind=IslandKind::Wild;
    island.sizeKind=IslandSizeKind::Large;
    island.ecosystem=IslandEcosystem::TropicalMeadow;
    island.banditCamp=true;
    island.charted=true;
    island.resourceCount=0;
    // Leave indices and place IDs intact. Only the dormant home port can
    // share the northbound channel in the fixed 12 December grid.
    for (auto& other : g_game.islands)
        if (&other!=&island && std::abs(other.position.x)<other.radius+75.f &&
            other.position.z>-850.f && other.position.z<380.f)
            other.position.x=-315.f;
    g_game.seaEncounter.protectionDistance=100000.f;
    g_game.seaEncounter.nextEncounterDistance=100000.f;
}

inline int LandingCue()
{
    using namespace Cove;
    switch (Stage())
    {
        case 1: case 2: return Stage();
        case 3: return !route.berthed ? 3 : (!route.ashore?4:5);
        case 4: return route.shrineOpen?7:6;
        case 5: return !Valid()?8:BesideShip()?9:
            IsWorldIslandWalk() && Length2D(g_game.captainPosition,PierHead())<13.f?10:8;
        default:return 0;
    }
}
inline bool LandingTarget(XMFLOAT3& pos)
{
    using namespace Cove;
    if (!Active() || !Valid()) return false;
    switch(LandingCue())
    {
        case 1: case 2: case 3:pos=Berth();return true;
        case 4: case 9: case 10:pos=OnPier(0.f);return true;
        case 5:pos=Camp();return true;
        case 6:{
            const int i=NearestGuard();
            pos=i>=0?g_game.footUnits[static_cast<size_t>(i)].position:Camp();
            return true;
        }
        case 7:pos=Shrine();return true;
        case 8:pos=Homeward();return true;
        default:return false;
    }
}

inline void LeaveCove()
{
    if (!Active()) return;
    ClearLoadedWorldIslandInteractions();
    g_game.firstContract.phase=FirstContractPhase::Completed;
    Cove::Helm(Cove::Departure(),XM_PI,3.5f);
    g_game.previousShipPosition=g_game.shipPosition;
    ResetRebuiltShipWake();
    g_game.seaEncounter.protectionDistance=3000.f;
    g_game.seaEncounter.nextEncounterDistance=1500.f;
}

inline void BeginLanding(int stage)
{
    using namespace Cove;
    if (!Active() || !Valid()) return;
    // Checkpoints can enter directly, without replaying previous chapters.
    if (stage==0 || stage==1)
    {
        if(stage==0) PrepareEscorts();
        g_game.firstContract.phase=FirstContractPhase::Accepted;
        g_game.mapSelectedX=kFirstContractIslandGridX;
        g_game.mapSelectedZ=kFirstContractIslandGridZ;
        g_game.mapHasSelection=true;
        if(stage==0 || g_game.shipPosition.z > -100.f)
            Helm({0.f,0.f,-360.f},0.f,6.f);
        if(stage==1) Face(g_game.shipYaw,-.2f);
        g_game.playerEquipment.melee=1;
        InitializeDefaultHeldItemSlots();
        SelectHeldItemSlot(PlayerHeldItemSlotCount()-1);
    }
    if(stage==2 && Length2D(g_game.shipPosition,Berth())>310.f)
        Helm({0.f,0.f,Berth().z-270.f},0.f,6.f);
    if(stage==1 || stage==2) route.startDistance=Length2D(g_game.shipPosition,Berth());
    if(stage==3)
    {
        if(Length2D(g_game.shipPosition,Berth())>28.f) Dock();
    }
    if(stage==4 || stage==5)
    {
        if (!route.berthed) Dock();
        if (!route.ashore) Land(stage==4?Point(0.f,401.f):Point(0.f,460.f));
        if(stage==4)
        {
            if(route.ashore && !route.guardsSpawned) Guards();
            if(Auto())SelectHeldItemSlot(0);
        }
        else
        {
            Moor(0.f);
            TakeRelic();
            route.returnLeg=0;
            if(!Auto()) Face(XM_PI,-.10f);
        }
    }
}

inline void TickLanding(float dt)
{
    using namespace Cove;
    if(!Active() || !Valid()) return;
    const int stage=Stage();
    if(stage==1 || stage==2) { Navigate(dt);return; }
    if(stage<3 || stage>5) return;
    const bool demo=Auto();
    // A line already started at the shrine should finish even if the
    // player walks away. The actual pickup stays gated by proximity.
    if(stage==4 && route.shrineWait>0.f)route.shrineWait+=dt;
    if(route.berthed){
        Moor(dt);
        if(route.ashore && !demo && stage!=4) PierRails();
        if(route.ashore) FollowEscorts(dt);
    }
    if (demo && stage==4) g_game.playerHealth=std::max(g_game.playerHealth,g_game.playerMaxHealth/2);
    if (route.crossing>=0.f) { CrossPier(dt);return; }
    if(stage==3 && !route.berthed)
    {
        // Decelerate through the last few boat lengths before snapping lines.
        const float d=Length2D(g_game.shipPosition,Berth());
        if(Use() || demo || route.pilot)
        {
            route.pilot=true;
            route.approachSeconds+=dt;
            const float step=std::min(d,std::clamp(d*.55f,.7f,3.1f)*dt);
            if(d>.05f)
            {
                g_game.shipPosition.x+=-g_game.shipPosition.x*step/d;
                g_game.shipPosition.z+=(Berth().z-g_game.shipPosition.z)*step/d;
                g_game.shipYaw=WrapAngle(g_game.shipYaw+WrapAngle(-g_game.shipYaw)*Clamp01(2.f*dt));
                StopShipMotion();
                SyncShipGridFromWorldPosition();
            }
            if(d<.55f || route.approachSeconds>=11.f) Dock();
        }
        return;
    }
    if(stage==3 && !route.ashore)
    {
        route.boardingWait+=dt;
        if (IsWorldIslandWalk() && g_game.activeWorldIslandIndex==route.island)
            route.ashore=true;
        else if((Use() || (demo && route.boardingWait>=5.f)) && Land(OnPier(.04f)))
            route.crossing=demo?.04f:-1.f;
        return;
    }
    if(!IsWorldIslandWalk() || g_game.activeWorldIslandIndex!=route.island)
    {
        if (stage==5 && !demo && Use() && BesideShip()) { LeaveCove();Next();return; }
        if(!demo && !Use() && (route.ashore || IsWorldSwimming()))return;
        // F recovers an overboard player to the beach only. Boarding still
        // requires a separate press beside the outer end of the pier.
        const auto shore=stage==5 ? PierHead() : Beach();
        const auto resume=demo && stage!=3 ? Point(0.f,stage==4?401.f:460.f) : shore;
        if(Land(resume) && !demo){
            if(stage==5){
                Face(XM_PI,-.11f);
                route.returnLeg=2;
            }
            if(Review())WriteRuntimeDiagnostic("prologue_shore","recover");
        }
        return;
    }
    if(stage==3)
    {
        if(route.tracksAt<0 && g_game.captainPosition.z>363.f){
            // A sprint to the pier must not swallow Joe's reply.
            // Only defer the dialogue, never the player or the landing.
            route.tracksAt=(!demo && route.ordersAt>=0.f)?
                std::max(Total(),route.ordersAt+14.68f):Total();
            if(Review())WriteRuntimeDiagnostic("prologue_story","tracks");
        }
        const float age=route.tracksAt<0?-1.f:Total()-route.tracksAt;
        story.inspectTrail=demo?Logbook::Envelope(age,.28f,3.55f,.75f):0.f;
        if(demo && age>=10.1f && !route.armedOnce){
            SelectHeldItemSlot(0);
            route.armedOnce=true;
        }
        if(demo && age>=0 && age<3.5f){
            StopPlayerPlanarMovement();
            route.walkingSpeed=0;
        }else if(demo) WalkTo(Camp(),1.43f,dt,15.f);
        if(Length2D(g_game.captainPosition,Camp())<19.f ||
            (g_game.captainPosition.z>409.f && std::abs(g_game.captainPosition.x)<26.f))
            Next();
        return;
    }
    if(stage==4)
    {
        if(!route.guardsSpawned) Guards();
        const int i=NearestGuard();
        if(i>=0)
        {
            if(!demo) return;
            // Request regular melee combos. A distant/routing guard is
            // recalled to the camp if the automatic tour runs out of time.
            auto& guard=g_game.footUnits[static_cast<size_t>(i)];
            if (Elapsed()>32.f && Length2D(guard.position,g_game.captainPosition)>5.f)
            {
                const auto& p=g_game.captainPosition;
                guard.position=Point(p.x,p.z+2.3f);
                guard.commandPosition=guard.position;
            }
            WalkTo(guard.position,2.1f,dt,1.0f);
            route.attackWait-=dt;
            if(Length2D(g_game.captainPosition,guard.position)<1.75f && route.attackWait<=0.f)
            {
                route.attackWait=.66f;
                RequestPlayerMeleeAttack();
                if(Elapsed()>33.f) DamageFootUnit(static_cast<size_t>(i),guard.health,g_game.captainPosition,.4f);
            }
            return;
        }
        if (!route.shrineOpen) Unseal();
        if(demo) WalkTo(Shrine(),1.5f,dt,2.5f);
        if(Length2D(g_game.captainPosition,Shrine())<4.7f)
        {
            if(route.shrineWait<=0.f)route.shrineWait=dt;
            if (Use() || (demo && route.shrineWait>=8.5f) ||
                (g_game.firstContract.objectiveFlags&FirstContractTrophySecured)!=0)
            {
                Next();
            }
        }
        return;
    }
    if(stage==5)
    {
        if(demo && Elapsed()<10.f) return;
        const auto& p=g_game.captainPosition;
        if(route.hailAt<0 && Length2D(p,PierHead())<26.f)route.hailAt=Total();
        while (route.returnLeg<2){
            const auto bend=Homeward();
            const bool passed=demo?p.z<bend.z+.75f:p.z<bend.z-3.f || Length2D(p,bend)<4.f;
            if(!passed)break;
            ++route.returnLeg;
        }
        if (!demo){
            ReturnReinforcements();
            if (Use() && BesideShip()) { LeaveCove();Next(); }
            return;
        }
        WalkTo(ReturnLead(p),3.09f,dt,0.f);
        if (route.returnLeg>=2 && Length2D(g_game.captainPosition,OnPier(1.f))<.003f && Elapsed()>=36.f)
        {
            Face(XM_PI,-.11f);
            route.crossing=0.f;
        }
    }
}
} // namespace PiratePrologue
