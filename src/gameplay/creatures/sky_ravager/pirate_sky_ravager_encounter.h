#pragma once
#include "rendering/animation/pirate_sky_ravager_model.h"

// Independent presentation/patrol actor. Shared meshes are immutable; the
// scoped model pose never selects the player's controller, attacks or effects.
// Include after the test terrain and the Sky player form implementation.
namespace PirateSkyRavager::Encounter
{
enum class Action {None,Dive,Roar};
inline bool ready=false,wander=true,repeatRoar=false,diveRequested=false,roarRequested=false;
inline Action action=Action::None;
inline float actionAge=0,roarWait=14,actionGap=0;
inline Model::PoseState pose{};
inline XMFLOAT3 home{},position{};
inline float heading=0,course=0,speed=0,verticalSpeed=0,pitch=0,bank=0,phase=0;
inline float cruiseAltitude=65,actionAltitude=65,actionFloor=25,ambientAge=0,diveWait=24;
inline bool returning=false;
inline std::uint32_t randomState=0x534B594Eu;
inline RenderMesh eyeMesh;
inline constexpr float CruiseSpeed=25,TurnRate=.16f,OrbitRadius=205,ReturnRange=360,LeashRange=480;
inline constexpr float MaximumAltitude=1380;
inline constexpr float DiveDuration=7.0f,RoarDuration=3.2f;

inline bool Active() {return ready && PirateColossusTest::active && Model::ready;}
inline float Ease(float x)
{x=std::clamp(x,0.0f,1.0f);return x*x*x*(x*(x*6-15)+10);}
inline float Response(float rate,float dt) {return 1-std::exp(-rate*dt);}
inline float Random()
{randomState=randomState*1664525u+1013904223u;return float(randomState>>8u)/16777216.0f;}
inline float DistanceXZ(const XMFLOAT3& a,const XMFLOAT3& b)
{return std::hypot(a.x-b.x,a.z-b.z);}
inline bool InDomain(const XMFLOAT3& p)
{
    // The player can leave the authored seabed mesh while the ocean continues.
    // Keep the NPC near its audience, not tethered to the old spawn/world zero.
    return Model::Finite(p) && !g_game.islands.empty() &&
        std::abs(p.x)<100000 && std::abs(p.z)<100000;
}
inline XMFLOAT3 AudiencePosition()
{
    if(PirateControlledCreature::OwnsPlayer())return PirateControlledCreature::FocusPosition();
    return g_game.mode==PlayerMode::ShipSteering?g_game.shipPosition:g_game.captainPosition;
}
inline float MinimumAltitude(const XMFLOAT3& p)
{
    if(!InDomain(p))return MaximumAltitude+1;
    const float sea=SeaWaveHeightAt(p.x,p.z,g_game.timeSeconds);
    float floor=std::isfinite(sea)?sea:0;
    // A body-sized cross and a forward prediction below keep fins/tail clear
    // of the existing island. Height-only queries avoid computing normals.
    for(const auto offset:std::array<XMFLOAT3,5>{{{0,0,0},{30,0,0},{-30,0,0},{0,0,30},{0,0,-30}}}) {
        const float y=PirateColossusSeabed::HeightAt(g_game.islands.front(),
            PirateColossusTest::seabedConfig,p.x+offset.x,p.z+offset.z,
            SampleIslandCoastAtAngle,IslandLocalHeightAt);
        if(!std::isfinite(y))return MaximumAltitude+1;
        floor=std::max(floor,y);
    }
    float clearance=floor+25;
    // This non-combat patrol has no body/ship collision response yet. Keep
    // its dive above masts instead of passing through the observing vessel.
    if(DistanceXZ(p,g_game.shipPosition)<90)clearance=std::max(clearance,g_game.shipPosition.y+60);
    return clearance;
}
inline float OrbitCourse(const XMFLOAT3& audience)
{
    const float actualDistance=DistanceXZ(position,audience);
    if(actualDistance>ReturnRange)returning=true;
    else if(actualDistance<OrbitRadius+55)returning=false;
    if(returning)return std::atan2(audience.x-position.x,audience.z-position.z);
    auto outward=Model::Sub(position,home);outward.y=0;
    const float distance=std::hypot(outward.x,outward.z);
    outward=distance>1?Model::Mul(outward,1/distance):XMFLOAT3{std::cos(heading),0,-std::sin(heading)};
    // Tangent plus gentle radial correction yields a broad continuous orbit,
    // instead of repeatedly chasing a point and reversing the head/body.
    const float radius=OrbitRadius+22*std::sin(ambientAge*.045f);
    const float correction=std::clamp((radius-distance)/radius*1.65f,-1.5f,1.5f);
    const XMFLOAT3 direction{outward.z+outward.x*correction,0,-outward.x+outward.z*correction};
    return std::atan2(direction.x,direction.z);
}
inline RenderMesh MakeEyeMesh()
{
    CpuMesh cpu;
    constexpr int rows=8,columns=12;
    for(int y=0;y<=rows;++y)for(int x=0;x<=columns;++x) {
        const float latitude=DirectX::XM_PI*float(y)/rows,longitude=DirectX::XM_2PI*float(x)/columns;
        const XMFLOAT3 p{std::sin(latitude)*std::cos(longitude),std::cos(latitude),
            std::sin(latitude)*std::sin(longitude)};
        cpu.vertices.push_back({p,{3.4f,.085f,.025f,.30f},{0,0},{11,0}});
    }
    for(int y=0;y<rows;++y)for(int x=0;x<columns;++x) {
        const auto a=static_cast<std::uint16_t>(y*(columns+1)+x);
        const auto b=static_cast<std::uint16_t>(a+columns+1);
        for(auto index:std::array<std::uint16_t,6>{{a,static_cast<std::uint16_t>(a+1),b,
            static_cast<std::uint16_t>(a+1),static_cast<std::uint16_t>(b+1),b}})cpu.indices.push_back(index);
    }
    return CreateRenderMesh(std::move(cpu));
}
inline void Despawn()
{
    ready=false;wander=true;repeatRoar=diveRequested=roarRequested=false;
    action=Action::None;actionAge=actionGap=0;roarWait=14;pose={};home=position={};
    heading=course=speed=verticalSpeed=pitch=bank=phase=ambientAge=0;
    cruiseAltitude=actionAltitude=65;actionFloor=25;diveWait=24;returning=false;
    randomState=0x534B594Eu;eyeMesh={};
}
inline bool Spawn()
{
    if(Active())return true;
    if(!PirateColossusTest::active || !Model::ready || g_game.scene!=SceneKind::WorldMap ||
        g_game.flow!=GameFlow::Playing || g_game.islands.empty())return false;
    const bool controlled=PirateControlledCreature::OwnsPlayer();
    const auto origin=controlled?PirateControlledCreature::FocusPosition():g_game.captainPosition;
    const float yaw=controlled?PirateGraphics::flyCamera.pose.yaw:g_game.camera.yaw;
    if(!Model::Finite(origin)||!std::isfinite(yaw))return false;
    const XMFLOAT3 forward{std::sin(yaw),0,std::cos(yaw)},right{std::cos(yaw),0,-std::sin(yaw)};
    XMFLOAT3 start{};bool valid=false;
    constexpr std::array<XMFLOAT2,6> offsets{{{120,80},{120,-80},{80,120},{80,-120},{-80,120},{-80,-120}}};
    for(const auto offset:offsets) {
        auto candidate=Model::Add(origin,Model::Add(Model::Mul(forward,offset.x),Model::Mul(right,offset.y)));
        if(!InDomain(candidate))continue;
        const float floor=MinimumAltitude(candidate);
        candidate.y=std::max({floor+30,std::min(origin.y+35,MaximumAltitude),55.0f});
        if(candidate.y>MaximumAltitude || !Model::Finite(candidate))continue;
        start=candidate;valid=true;break;
    }
    if(!valid)return false;
    auto newEyes=MakeEyeMesh();
    Despawn();eyeMesh=std::move(newEyes);
    home=AudiencePosition();position=start;cruiseAltitude=start.y;
    heading=course=OrbitCourse(home);speed=CruiseSpeed;
    {
        Model::ScopedPose selected(pose);
        Model::ResetMotion(CruiseSpeed/165,heading);
        Model::Pose(position,heading,0,0,0,CruiseSpeed/165,0);
    }
    ready=true;
    return true;
}
inline bool Paused()
{
    return PirateColossusFormWheel::open || g_game.flow!=GameFlow::Playing || g_game.scene!=SceneKind::WorldMap ||
        g_game.pauseMenuOpen || g_game.debugPanelOpen || g_game.narrative.open || g_game.questBoard.open ||
        g_game.inventoryOpen || g_game.shopOpen || g_game.lootContainerOpen || g_game.saveMenuOpen ||
        g_cabinMenu.open || PirateGraphics::workbench.open || g_game.arrivalTransitionActive ||
        !g_renderer.hwnd || GetForegroundWindow()!=g_renderer.hwnd;
}
inline void Advance(float frameDt)
{
    if(!Active() || Paused() || !std::isfinite(frameDt) || frameDt<=0)return;
    const float dt=std::min(frameDt,.1f);
    const auto audience=AudiencePosition();
    if(!InDomain(audience))return;
    // The reference follows the real player/ship; only the reference moves
    // directly. The creature always travels through the bounded motion below.
    home=Model::Add(home,Model::Mul(Model::Sub(audience,home),Response(.85f,dt)));
    if(wander)ambientAge+=dt;
    actionGap=std::max(0.0f,actionGap-dt);
    if(repeatRoar) {roarWait=std::max(0.0f,roarWait-dt);if(roarWait<=0)roarRequested=true;}
    else roarWait=14;
    const float floor=MinimumAltitude(position);
    if(!std::isfinite(floor)||floor>MaximumAltitude)return;
    if(wander && action==Action::None && DistanceXZ(position,audience)<ReturnRange) {
        diveWait=std::max(0.0f,diveWait-dt);
        if(diveWait<=0) {
            if(position.y>floor+16)diveRequested=true;
            diveWait=24+Random()*14;
        }
    }
    const float altitudeWave=19*std::sin(ambientAge*.11f)+11*std::sin(ambientAge*.037f+.7f);
    const float wantedAltitude=std::clamp(audience.y+55+altitudeWave,
        std::min(floor+8,MaximumAltitude),MaximumAltitude);
    if(wander)cruiseAltitude+=(wantedAltitude-cruiseAltitude)*Response(.32f,dt);
    if(action==Action::None && actionGap<=0) {
        if(diveRequested) {
            diveRequested=false;action=Action::Dive;actionAge=0;actionAltitude=position.y;actionFloor=floor;
        } else if(roarRequested) {
            roarRequested=false;action=Action::Roar;actionAge=0;roarWait=14;
        }
    }
    // Terrain/water look-ahead is sampled once for this real simulation frame,
    // never once per animation substep. The movement below checks its bound.
    const float lookAhead=std::max(90.0f,speed*4);
    const auto ahead=Model::Add(position,{std::sin(heading)*lookAhead,0,std::cos(heading)*lookAhead});
    const float aheadFloor=InDomain(ahead)?MinimumAltitude(ahead):floor;
    const float safeAltitude=std::max(floor,aheadFloor);
    const int steps=std::max(1,int(std::ceil(dt*60)));
    const float h=dt/float(steps);
    Model::ScopedPose selected(pose);
    for(int n=0;n<steps;++n) {
        if(wander || action==Action::Dive)course=OrbitCourse(audience);
        const float yawError=std::remainder(course-heading,DirectX::XM_2PI);
        const float maxTurn=returning?.22f:TurnRate;
        const float turn=(wander || action==Action::Dive) && action!=Action::Roar?
            std::clamp(yawError,-maxTurn*h,maxTurn*h):0;
        heading=std::remainder(heading+turn,DirectX::XM_2PI);
        const float steering=turn/(TurnRate*h);
        const float distance=DistanceXZ(position,audience);
        const float approachSpeed=returning?CruiseSpeed+std::clamp((distance-260)*.16f,0.0f,65.0f):CruiseSpeed;
        // A rearward audience makes the body brake before turning back. Fast
        // catch-up only starts once the nose is actually pointing inward.
        const float alignment=std::clamp(std::cos(yawError),.12f,1.0f);
        float targetSpeed=wander?approachSpeed*alignment:0;
        float targetY=std::max(cruiseAltitude,safeAltitude+8);
        BiteMotion::Pose mouth{};
        float roarPitch=0;
        if(action==Action::Dive) {
            const float t=std::clamp(actionAge/DiveDuration,0.0f,1.0f);
            const float dive=std::pow(std::sin(t*DirectX::XM_PI),2.0f);
            const float depth=std::min(40.0f,std::max(0.0f,actionAltitude-actionFloor-6));
            targetY=std::max(safeAltitude+4,actionAltitude-depth*dive);
            targetSpeed=30*alignment;
        } else if(action==Action::Roar) {
            const float weight=Ease(actionAge/.65f)*(1-Ease((actionAge-2.1f)/1.1f));
            mouth.jaw=weight;mouth.coil=weight*.30f;roarPitch=-.18f*weight;
            targetSpeed=0;
        }
        if(position.y<aheadFloor+6)targetSpeed=std::min(targetSpeed,8.0f);
        speed+=(targetSpeed-speed)*Response(2.2f,h);
        const float desiredVertical=std::clamp((targetY-position.y)*1.2f,-15.0f,15.0f);
        verticalSpeed+=(desiredVertical-verticalSpeed)*Response(3.0f,h);
        auto next=Model::Add(position,{std::sin(heading)*speed*h,verticalSpeed*h,std::cos(heading)*speed*h});
        if(!InDomain(next) || DistanceXZ(next,audience)>std::max(distance,LeashRange)) {
            // Never allow self-propelled outward travel beyond the leash.
            // A player who moves/boosts faster can still outrun the NPC: it
            // turns and flies closer, never snaps to a new centre or position.
            next.x=position.x;next.z=position.z;speed=0;returning=true;
            course=std::atan2(audience.x-position.x,audience.z-position.z);
        }
        // Hard contact guard only at an unexpected rising surface; predicted
        // flight normally reaches its target long before this lower bound.
        next.y=std::clamp(next.y,floor,MaximumAltitude);
        if(next.y<=floor)verticalSpeed=std::max(0.0f,verticalSpeed);
        position=next;
        const float drive=std::clamp(speed/165,0.0f,1.0f);
        phase=std::remainder(phase+h*(1.25f+drive*1.15f),DirectX::XM_2PI);
        const float wantedPitch=-std::atan2(verticalSpeed,std::max(speed,12.0f))*.55f+roarPitch;
        pitch+=(wantedPitch-pitch)*Response(4,h);
        bank+=(-steering*.24f-bank)*Response(3,h);
        Model::AdvanceMotion(h,drive,heading,steering,pitch,bank);
        Model::Pose(position,heading,pitch,bank,phase,drive,steering,mouth);
        if(action!=Action::None) {
            actionAge+=h;
            const float duration=action==Action::Dive?DiveDuration:RoarDuration;
            if(actionAge>=duration) {action=Action::None;actionAge=0;actionGap=1.2f;}
        }
    }
}
inline void AppendObjects()
{
    if(!Active() || g_game.flow!=GameFlow::Playing || g_game.scene!=SceneKind::WorldMap)return;
    Model::ScopedPose selected(pose);
    Model::AppendObjects();
    for(const auto& eye:Model::eyes) {
        Object object;object.mesh=eyeMesh;object.position=eye;object.scale={.20f,.20f,.20f};
        object.graphicsGroup=PirateGraphics::RenderGroup::Actors;
        object.excludeFromWaterReflection=object.directionalShadowDisabled=true;
        object.alphaBlended=object.additiveBlended=object.renderAfterWeather=true;
        g_dynamicObjects.push_back(std::move(object));
    }
}
}
