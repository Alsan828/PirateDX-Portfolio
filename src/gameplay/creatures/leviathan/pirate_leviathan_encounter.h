#pragma once
#include "pirate_leviathan_encounter_runtime.h"
#include "pirate_leviathan_encounter_swell.h"
#include "pirate_leviathan_encounter_feedback.h"

// One independent, non-attacking sea actor in the existing temporary lab.
// Only its controller is shared with the player form; the ship world keeps
// ownership of movement, input, camera, wave history and projectile simulation.
namespace PirateColossusTest::Encounter
{
inline XMFLOAT3 home{},goal{};
inline bool ready=false,goalReady=false,lastActionWasRoar=false;
inline float goalAge=0,jumpWait=0,roarWait=0,actionGap=0;
inline std::uint32_t randomState=0x454e4331u;
// A course is a fixed heading followed by a long straight leg, not a point
// continuously chased by the bow. The player controller's turn scale is .48.
inline constexpr float PatrolDrive=.65f,PatrolTurnLimit=.05f,PatrolTurnSlew=.025f;
inline float courseYaw=0,legLength=0,legTravel=0,turnCommand=0,planWait=0,probeWait=0;
inline float avoidHold=0,avoidYaw=0;
inline bool turning=false,pivoting=false,shipAvoiding=false,patrolRootReady=false;
inline XMFLOAT3 patrolPreviousRoot{};

inline float Random()
{randomState=randomState*1664525u+1013904223u;return float(randomState>>8u)/16777216.0f;}
inline float DistanceXZ(const XMFLOAT3& a,const XMFLOAT3& b)
{const float x=a.x-b.x,z=a.z-b.z;return std::sqrt(x*x+z*z);}
inline void Reset()
{
    PirateLeviathanRider::Reset();
    EncounterFeedback::Reset();
    wander=true;repeatJump=repeatRoar=jumpQueued=roarQueued=false;
    drive=turn=goalAge=jumpWait=roarWait=actionGap=0;
    ready=goalReady=lastActionWasRoar=false;home=goal={};randomState=0x454e4331u;
    courseYaw=legLength=legTravel=turnCommand=planWait=probeWait=avoidHold=avoidYaw=0;
    turning=pivoting=shipAvoiding=patrolRootReady=false;patrolPreviousRoot={};
}
inline bool OpenSea(const XMFLOAT3& p)
{
    if(!Model::Finite(p))return false;
    const float margin=Model::length*.70f;
    for(const auto offset:std::array<XMFLOAT3,5>{{{0,0,0},{margin,0,0},{-margin,0,0},{0,0,margin},{0,0,-margin}}}) {
        const auto floor=SurfaceAt(p.x+offset.x,p.z+offset.z);
        if(!std::isfinite(floor.waterDepth)||floor.waterDepth<Model::length*.22f)return false;
    }
    return true;
}
inline bool PatrolSea(const XMFLOAT3& p)
{
    return OpenSea(p) && DistanceXZ(p,home)<=Model::length*6.0f &&
        !g_game.islands.empty() && DistanceXZ(p,g_game.islands.front().position)<SeabedRadius-Model::length*.8f;
}
inline bool ClearCourse(float heading,float distance,XMFLOAT3& endpoint,bool stationaryTurn=false)
{
    // Four points along the intended broad turn plus five along the straight
    // leg reject obviously unsafe courses; close-range checks remain live.
    const float delta=std::remainder(heading-Model::heading,DirectX::XM_2PI);
    const float radius=stationaryTurn?0.0f:Model::length*.075f*PatrolDrive/(.48f*PatrolTurnLimit);
    const float sign=delta<0?-1.0f:1.0f;
    const float shipStart=DistanceXZ(Model::root,g_game.shipPosition);
    const auto clear=[&](const XMFLOAT3& p) {
        const float shipDistance=DistanceXZ(p,g_game.shipPosition);
        return PatrolSea(p) && (shipDistance>=Model::length*.65f+20 || shipDistance>=shipStart);
    };
    XMFLOAT3 turnEnd=Model::root;
    for(int i=1;i<=4;++i) {
        const float yaw=Model::heading+delta*(float(i)/4);
        turnEnd=Model::Add(Model::root,{sign*radius*(std::cos(Model::heading)-std::cos(yaw)),0,
            sign*radius*(std::sin(yaw)-std::sin(Model::heading))});
        if(!clear(turnEnd))return false;
    }
    const auto forward=Model::RotateYaw({0,0,1},heading);
    for(int i=1;i<=5;++i) {
        endpoint=Model::Add(turnEnd,Model::Mul(forward,distance*(float(i)/5)));
        if(!clear(endpoint))return false;
    }
    return true;
}
inline void ChooseGoal()
{
    goalAge=legTravel=0;goalReady=false;planWait=3.0f;
    const auto inward=Model::Sub(home,Model::root);
    const float preferred=shipAvoiding?avoidYaw:DistanceXZ(home,Model::root)>Model::length*1.8f
        ?std::atan2(inward.x,inward.z)+(Random()-.5f)*.90f:Model::heading+(Random()-.5f)*.64f;
    const float distance=Model::length*(2.0f+Random()*1.35f);
    float best=-1000;
    constexpr float offsets[]{0,.18f,-.18f,.38f,-.38f,.66f,-.66f,.98f,-.98f,1.30f,-1.30f,
        1.75f,-1.75f,2.25f,-2.25f,2.75f,-2.75f,DirectX::XM_PI};
    pivoting=false;
    for(int pass=0;pass<2 && !goalReady;++pass) {
        // Only when every translating arc fails may the body brake and turn
        // in place. Its existing OpenSea footprint must still be safely wet.
        const bool stationaryTurn=pass==1;
        if(stationaryTurn && !OpenSea(Model::root))break;
        for(const float offset:offsets) {
            const float heading=std::remainder(Model::heading+offset,DirectX::XM_2PI);
            XMFLOAT3 endpoint;
            if(!ClearCourse(heading,distance,endpoint,stationaryTurn))continue;
            const float alignment=std::cos(std::remainder(heading-preferred,DirectX::XM_2PI));
            const float score=alignment*3.0f-std::abs(offset)*.25f-DistanceXZ(endpoint,home)/(Model::length*12);
            if(score<=best)continue;
            best=score;courseYaw=heading;legLength=distance;goal=endpoint;goalReady=true;pivoting=stationaryTurn;
        }
    }
    turning=goalReady && std::abs(std::remainder(courseYaw-Model::heading,DirectX::XM_2PI))>.012f;
    pivoting=pivoting&&turning;
    // If no safe course is available, stop and retry after three seconds.
    // Neither a failed search nor proximity to the ship creates a teleport.
    if(goalReady)planWait=10.0f;
}
inline void AdvancePatrol(float dt)
{
    planWait=std::max(0.0f,planWait-dt);probeWait=std::max(0.0f,probeWait-dt);
    avoidHold=std::max(0.0f,avoidHold-dt);
    if(patrolRootReady && goalReady && !turning)legTravel+=DistanceXZ(Model::root,patrolPreviousRoot);
    patrolPreviousRoot=Model::root;patrolRootReady=true;
    const auto forward=Model::RotateYaw({0,0,1},Model::heading);
    const auto toShip=Model::Sub(g_game.shipPosition,Model::root);
    const float along=toShip.x*forward.x+toShip.z*forward.z;
    const float across=toShip.x*forward.z-toShip.z*forward.x;
    const float shipDistance=DistanceXZ(Model::root,g_game.shipPosition);
    const bool shipAhead=along>0 && along<Model::length*1.7f && std::abs(across)<Model::length*.48f+20;
    if(!shipAvoiding && shipAhead && shipDistance<Model::length*1.7f+30) {
        // One modest passing course, latched until the obstruction clears.
        // A boat approaching alongside or behind does not make it flee.
        shipAvoiding=true;avoidHold=12;
        avoidYaw=Model::heading+(across>=0?-.80f:.80f);
        if(!turning) {goalReady=false;planWait=0;}
    } else if(shipAvoiding && avoidHold<=0 &&
        (!shipAhead || shipDistance>Model::length*2.1f+35))shipAvoiding=false;
    const auto nearPoint=Model::Add(Model::root,Model::Mul(forward,Model::length*.55f));
    const bool nearSafe=PatrolSea(nearPoint);
    const bool shipClose=along>0 && along<Model::length*.55f+20 && std::abs(across)<Model::length*.45f+18;
    if(probeWait<=0) {
        probeWait=.75f;
        const auto ahead=Model::Add(Model::root,Model::Mul(forward,Model::length*2.4f));
        if(!turning && planWait<=0 && (!PatrolSea(ahead) || shipClose))goalReady=false;
    }
    if(goalReady && !turning && legTravel>=legLength) {goalReady=false;planWait=0;}
    if(!goalReady && planWait<=0)ChooseGoal();
    if(!goalReady) {turnCommand=0;return;}
    if(turning) {
        goalAge+=dt;
        const float delta=std::remainder(courseYaw-Model::heading,DirectX::XM_2PI);
        const float wanted=std::clamp(delta*1.6f,-PatrolTurnLimit,PatrolTurnLimit);
        turnCommand+=std::clamp(wanted-turnCommand,-PatrolTurnSlew*dt,PatrolTurnSlew*dt);
        if(std::abs(delta)<.012f && std::abs(turnCommand)<.006f) {
            turning=pivoting=false;turnCommand=0;goalAge=legTravel=0;
        } else if(goalAge>160) {
            // A support interruption cannot leave a stale course turning forever.
            goalReady=false;turnCommand=0;planWait=3;return;
        }
    } else turnCommand=0;
    turn=turnCommand;
    drive=nearSafe&&!shipClose&&!pivoting?PatrolDrive:0;
}
inline bool SpawnNear(const XMFLOAT3& position,float heading)
{
    if(!active || processingNpc || Active() || !Model::ready ||
        g_game.scene!=SceneKind::WorldMap || g_game.flow!=GameFlow::Playing ||
        !Model::Finite(position) || !std::isfinite(heading))return false;
    ScopedActor actor;
    Model::length=Model::Lengths[0];Model::lengthIndex=Model::cameraIndex=0;
    Model::PoseFrame pose;float surface=0;bool placed=false;
    // Clear authored sea locations near the requested observer, with no ship
    // movement or actor teleport after creation. Failed requests change nothing.
    for(const float distance:{2.0f,3.0f,4.0f}) {
        for(const float side:{1.0f,-1.0f}) {
            const auto candidate=Model::Add(position,
                Model::RotateYaw({side*Model::length*distance,0,Model::length*.7f},heading));
            if(g_game.islands.empty() ||
                DistanceXZ(candidate,g_game.islands.front().position)>=SeabedRadius-Model::length*.8f ||
                !OpenSea(candidate))continue;
            if(Control::SurfaceHeight(candidate,heading,Model::length,surface) &&
                Control::FloatingPose(candidate,heading,Model::length,0,surface,pose) &&
                Navigation::ValidSupportPose(pose)) {placed=true;break;}
        }
        if(placed)break;
    }
    if(!placed)return false;
    Reset();Control::ResetMotion();Water::Reset();PirateLeviathanContact::DeactivatePose();
    PirateLeviathanCombat::Reset();
    Control::stamina=Control::FlightDuration;transformed=true;
    Control::Commit(pose);Control::filteredSurface=surface;Control::supportRootY=pose.root.y;
    Control::supportReady=Control::onSupport=true;Control::groundTravel=false;
    home=Model::root;ready=true;
    encounterNpcPosition=Model::root;encounterNpcLength=Model::length;encounterNpcActive=true;
    ChooseGoal();return true;
}
inline bool Spawn()
{
    const auto position=PirateControlledCreature::OwnsPlayer()?
        PirateControlledCreature::FocusPosition():g_game.shipPosition;
    const float heading=PirateSkyRavager::OwnsPlayer()?PirateGraphics::flyCamera.pose.yaw:
        OwnsPlayer()?Model::heading:g_game.shipYaw;
    return SpawnNear(position,heading);
}
inline void Remove()
{
    if(processingNpc)return;
    encounterNpcActive=false;
    PirateLeviathanRider::Reset();
    PirateLeviathanContact::DeactivatePose();
    PirateLeviathanCombat::Reset();
    {
        ScopedActor actor;
        transformed=false;Control::ResetMotion();Water::Reset();
        // This State owns separate voices; no copied handle is ever destroyed.
        LeviathanAudio::Shutdown();
    }
    Reset();encounterNpcPosition={};encounterNpcLength=Model::Lengths[0];
}
inline void Initialize()
{
    if(!Spawn())throw std::runtime_error("No clear encounter leviathan start inside the sample sea.");
}
inline void Suspend()
{
    if(!Active() || processingNpc)return;
    ScopedActor actor;Control::SuspendInput();EncounterCamera::motion={};
}
inline void AppendObjects(const XMFLOAT3& eye)
{
    if(!Active() || processingNpc)return;
    ScopedActor actor;
    Model::AppendObjects();WaterRender::AddObjects(eye);
}
inline bool SafeActionBoundary()
{
    return !Control::Roaring() && !Control::InAir() && !Control::Recovering() &&
        Control::flight==Control::FlightState::Ready && Control::onSupport && !Control::blocked;
}
inline float AudienceGain()
{
    const float distance=std::sqrt(Model::Dot(Model::Sub(Model::headPosition,audiencePosition),
        Model::Sub(Model::headPosition,audiencePosition)));
    return 1-PirateLeviathanMotion::Smooth(Model::length,Model::length*7.0f,distance);
}
inline void Advance(float frameDt)
{
    if(!Active() || processingNpc || !ready || g_game.scene!=SceneKind::WorldMap)return;
    ScopedActor actor;
    if(Control::UiModal()||!g_renderer.hwnd||(!PiratePerformanceSuite::OwnsGameplayInput()&&GetForegroundWindow()!=g_renderer.hwnd)) {
        EncounterCamera::motion={};
        drive=turn=turnCommand=0;patrolRootReady=false;Control::SuspendInput();return;
    }
    if(!std::isfinite(frameDt)||frameDt<=0)return;
    const float dt=std::min(frameDt,.1f);
    EncounterFeedback::Advance(dt);
    jumpWait=std::max(0.0f,jumpWait-dt);
    roarWait=std::max(0.0f,roarWait-dt);actionGap=std::max(0.0f,actionGap-dt);
    Control::ClearInput();drive=turn=0; // Never read or write the captain's keys.
    if(SafeActionBoundary() && actionGap<=0) {
        const bool wantJump=jumpQueued||(repeatJump&&jumpWait<=0);
        const bool wantRoar=roarQueued||(repeatRoar&&roarWait<=0);
        // Alternate when both loops are enabled, so neither action starves.
        const bool doRoar=wantRoar&&(!wantJump||!lastActionWasRoar);
        if(doRoar) {
            Control::velocity={};Control::roarTime=0;LeviathanAudio::ResetRoar();
            roarQueued=false;roarWait=12;actionGap=1;lastActionWasRoar=true;
        } else if(wantJump) {
            Control::RequestFlight();
            if(Control::flight==Control::FlightState::Preparing) {
                jumpQueued=false;jumpWait=14;actionGap=1;lastActionWasRoar=false;
            }
        }
    }
    if(wander && !Control::Roaring() && !Control::Recovering() &&
        Control::flight!=Control::FlightState::Preparing)AdvancePatrol(dt);
    else {turnCommand=0;patrolRootReady=false;}
    const float beforeRoar=Control::roarTime;
    const bool wasAirborne=Control::InAir();
    PirateLeviathanRider::CaptureBeforePose();
    Control::Advance(dt); // NPC mode skips shared world/projectile advancement.
    PirateLeviathanRider::CarryAfterPose(dt);
    encounterNpcPosition=Model::root;encounterNpcLength=Model::length;
    if(wasAirborne && Control::waterRecovery && Control::landingTime==0) {
        EncounterSwell::EmitLanding(Model::root,Model::heading,Model::length,Control::landingStrength);
        EncounterFeedback::Landing(Model::root,Model::length,Control::landingStrength);
    }
    if(Control::Roaring()&&!Control::blocked) {
        const float gain=AudienceGain();LeviathanAudio::UpdateRoar(dt,Control::roarTime,gain);
        if(beforeRoar<RoarMotion::VoiceStart && Control::roarTime>=RoarMotion::VoiceStart && gain>.001f)
            EncounterFeedback::RoarPressure(Model::headPosition,Model::length);
    } else LeviathanAudio::Silence();
    EncounterFeedback::ResolveCamera();
}
}
