#pragma once
#include "gameplay/runtime/pirate_camera_zoom.h"
#include "rendering/animation/pirate_sky_ravager_model.h"
#include "rendering/creatures/pirate_sky_ravager_effects.h"
#include "pirate_sky_ravager_water.h"
#include "rendering/creatures/pirate_sky_ravager_water_render.h"
#include "pirate_sky_ravager_bite.h"
#include "pirate_sky_ravager_bite_target.h"
#include "pirate_sky_ravager_flight_collision.h"
#include "rendering/creatures/pirate_sky_ravager_bite_render.h"
#include "pirate_sky_ravager_tail.h"
#include "rendering/creatures/pirate_sky_ravager_tail_render.h"
#include "pirate_sky_ravager_impact.h"

bool MouseMovePredatesCapture();
void ForgetLostGameplayMouseCapture();

// Flying form; the shared colossus scene owns its world and target vessel.
namespace PirateSkyRavager::Control
{
inline std::array<bool,7> held{};
inline constexpr float CruiseSpeed=35,FastSpeed=65,BoostSpeed=165,BrakeSpeed=12;
inline constexpr float MaxDepth=20,UnderwaterSpeedScale=2.0f/3.0f,SurfaceTransitionDepth=2;
inline float immersionBlend=0;
// Keep throttle speed in air-equivalent units; immersion scales movement once.
inline float speed=CruiseSpeed,heading=0,verticalSpeed=0,bank=0,phase=0;
inline float steering=0,steeringVelocity=0,lift=0,liftVelocity=0;
inline float bodyPitch=0,pitchVelocity=0,bankVelocity=0;
inline float flightPitch=0,flightPitchVelocity=0;
inline constexpr float CameraNearestOrbit=.75f;
// World-space orbit: steering toward the view must not rotate that view again.
inline float orbitYaw=DirectX::XM_PI,orbitPitch=0,zoom=CameraNearestOrbit;
inline float cameraBodyHeading=0;
inline constexpr float BoostCameraPullback=.18f;
inline float boostCameraBlend=0,boostCameraVelocity=0;
inline float tailViewHeading=0,tailViewVelocity=0,tailViewTargetHeading=0;
inline bool tailViewFollowing=false,tailCameraWasActive=false,tailImpactPlayed=false;
inline bool predatorVision=false,cameraReady=false,sessionSaved=false,blocked=false;
inline XMFLOAT3 velocity{},cameraFocus{};
inline float savedNear=.05f,savedFar=1200,savedSpeed=12;
inline bool savedFirstPerson=true,savedViewmodel=true;
inline bool savedSteering=true;
inline XMFLOAT3 savedCaptainLocal{};
inline constexpr float BoostStamina=8.0f,BoostRecoverySeconds=10.0f,BoostStartRatio=.20f;
inline float stamina=BoostStamina;
inline bool boosting=false,boostNeedsRelease=false,boostExhausted=false;
inline constexpr float Ceiling=1400,FlightRadius=4800;
inline constexpr float FlightTurnScale=1.50f,SteeringResponse=13.0f;
inline constexpr float AssaultSpeed=140.0f,AssaultTurnRate=5.5f;
inline constexpr float TailTravelSpeed=18.0f;
inline bool AssaultCommitted()
{return active && (BiteTarget::Active() || Tail::running || Tail::queued || Impact::Stopped());}

inline float Response(float rate,float dt) {return 1-std::exp(-rate*dt);}
inline float StaminaRatio() {return std::clamp(stamina/BoostStamina,0.0f,1.0f);}
inline void ReleaseBoost() {boosting=false;boostNeedsRelease=false;boostExhausted=false;}
inline void ResetBoostSession() {stamina=BoostStamina;ReleaseBoost();}
inline void AdvanceBoost(float dt,bool tailing)
{
    if(tailing) {
        boosting=false;
        stamina=std::min(BoostStamina,stamina+dt*BoostStamina/BoostRecoverySeconds);
        return;
    }
    const bool committed=BiteTarget::Active();
    // An actual boost stays committed until contact, but its existing stamina
    // and exhaustion gate still apply. A released key cannot become stuck on.
    if(!held[6] && !(committed && boosting))ReleaseBoost();
    else if(held[1] && !committed)boosting=false;
    else if(!boosting && !boostNeedsRelease) {
        if(stamina>=BoostStamina*BoostStartRatio)boosting=true;
        else boostNeedsRelease=true;
    }
    if(boosting) {
        stamina=std::max(0.0f,stamina-dt);
        if(stamina<=1.e-5f) {stamina=0;boosting=false;boostNeedsRelease=boostExhausted=true;}
    } else stamina=std::min(BoostStamina,stamina+dt*BoostStamina/BoostRecoverySeconds);
}
inline void Smooth(float target,float rate,float dt,float& value,float& rateOfChange)
{
    // Exact critically damped response to this step's target. Keeping the
    // derivative avoids a hard start/stop each time a key changes direction.
    const float offset=value-target,impulse=rateOfChange+rate*offset;
    const float decay=std::exp(-rate*dt);
    value=target+(offset+impulse*dt)*decay;
    rateOfChange=(rateOfChange-rate*impulse*dt)*decay;
}
inline XMFLOAT3 Lerp(const XMFLOAT3& a,const XMFLOAT3& b,float t)
{return Model::Add(a,Model::Mul(Model::Sub(b,a),t));}
inline bool UiModal()
{
    return PirateGraphics::parameterComparisonHeld || PirateColossusFormWheel::open || g_game.flow!=GameFlow::Playing || g_game.pauseMenuOpen || g_game.debugPanelOpen ||
        g_game.narrative.open || g_game.questBoard.open || g_game.inventoryOpen ||
        g_game.shopOpen || g_game.lootContainerOpen || g_game.saveMenuOpen ||
        g_cabinMenu.open || PirateGraphics::workbench.open || g_game.arrivalTransitionActive;
}
inline bool Modal() {return UiModal();}
inline void SuspendTailCamera()
{
    if(tailViewFollowing)orbitYaw=std::remainder(orbitYaw+
        std::remainder(tailViewHeading-tailViewTargetHeading,DirectX::XM_2PI),DirectX::XM_2PI);
    tailViewFollowing=tailCameraWasActive=false;cameraBodyHeading=heading;
}
inline void SuspendInput()
{
    predatorVision=false;BiteTarget::Clear();Bite::Cancel();
    Tail::Cancel();TailRender::Reset();tailImpactPlayed=false;
    Impact::Reset();
    Water::Suspend();
    SuspendTailCamera();
    held.fill(false);
    ReleaseBoost();
    steering=steeringVelocity=lift=liftVelocity=verticalSpeed=0;
    flightPitch=flightPitchVelocity=0;
    PirateGraphics::flyCamera.look=false;
    PirateGraphics::flyCamera.rawX=PirateGraphics::flyCamera.rawY=0;
    if(active && g_game.mouseCaptured && g_renderer.hwnd)CaptureMouse(g_renderer.hwnd,false);
}
inline float AdvanceImpactFrame(float simulationDt,float frameDt)
{
    if(!active || UiModal() || !g_renderer.hwnd || GetForegroundWindow()!=g_renderer.hwnd) {
        Impact::Reset();return simulationDt;
    }
    const float stopped=Impact::AdvanceFrame(frameDt);
    return frameDt>0?simulationDt*std::clamp(1-stopped/frameDt,0.0f,1.0f):simulationDt;
}
inline int KeySlot(WPARAM key)
{
    switch(key) {
    case 'W':return 0;case 'S':return 1;case 'A':return 2;case 'D':return 3;
    case VK_SPACE:return 4;case 'C':return 5;case VK_SHIFT:case VK_LSHIFT:case VK_RSHIFT:return 6;
    default:return -1;
    }
}


inline float WaterHeight(float x,float z)
{
    const float height=SeaWaveHeightAt(x,z,g_game.timeSeconds);
    return std::isfinite(height)?height:0.0f;
}

inline float ImmersionAt(const XMFLOAT3& position)
{
    // A shallow smoothstep band and a time response prevent wave crossings
    // from abruptly toggling between air and water speeds.
    const float t=std::clamp((WaterHeight(position.x,position.z)-position.y)/SurfaceTransitionDepth,0.0f,1.0f);
    return t*t*(3-2*t);
}

inline void RecenterCamera()
{orbitYaw=heading+DirectX::XM_PI;orbitPitch=0;zoom=CameraNearestOrbit;cameraReady=false;
    cameraBodyHeading=heading;
    tailViewHeading=tailViewTargetHeading=heading;tailViewVelocity=0;
    tailViewFollowing=tailCameraWasActive=false;g_renderer.cloudHistoryValid=false;}


inline bool WithinFlightDomain(const XMFLOAT3& position)
{
    if(!Model::Finite(position))return false;
    if(PirateColossusTest::navalForms) {
        const float extent=float(kWorldGridRadius)*kWorldGridStep;
        return std::abs(position.x)<=extent && std::abs(position.z)<=extent;
    }
    return std::hypot(position.x,position.z)<=FlightRadius;
}
inline bool EntryPosition(const XMFLOAT3& origin,XMFLOAT3& start)
{
    if(!WithinFlightDomain(origin))return false;
    if(origin.y>Ceiling || origin.y<WaterHeight(origin.x,origin.z)-MaxDepth)return false;
    // Transform at the accepted source position, including its true height.
    // Never displace the player for an entrance animation.
    start=origin;
    return true;
}

inline void EnterAt(const XMFLOAT3& start,float yaw)
{
    if(!PirateColossusHealth::CanUseSky())return;
    BiteTarget::Clear();Bite::Reset();Tail::Reset();TailRender::Reset();Impact::Reset();
    tailImpactPlayed=false;
    auto& camera=PirateGraphics::flyCamera;
    savedNear=camera.nearClip;savedFar=camera.farClip;savedSpeed=camera.speed;
    savedFirstPerson=g_game.firstPerson;savedViewmodel=PirateGraphics::showcase.viewmodel;
    savedSteering=g_game.mode==PlayerMode::ShipSteering;
    savedCaptainLocal=(savedSteering || CaptainHasOwnShipDeckSupport())?g_game.captainLocal:ShipHelmLocalPosition();
    sessionSaved=true;
    active=true;
    held.fill(false);speed=CruiseSpeed;heading=yaw;verticalSpeed=bank=phase=0;velocity={};
    immersionBlend=ImmersionAt(start);
    ReleaseBoost(); // Form changes clear held boost, not this session's stamina.
    boostCameraBlend=boostCameraVelocity=0;
    steering=steeringVelocity=lift=liftVelocity=bodyPitch=pitchVelocity=bankVelocity=0;
    flightPitch=flightPitchVelocity=0;
    predatorVision=false;blocked=false;viewReady=false;
    Model::ResetMotion(speed/BoostSpeed,heading);
    Model::Pose(start,heading,0,0,0,speed/BoostSpeed,0);
    focusPosition=Model::root;
    Water::Detach();
    Effects::Reset();
    camera.enabled=camera.initialized=true;camera.look=false;camera.rawX=camera.rawY=0;
    camera.nearClip=.3f;camera.farClip=6000;camera.speed=0;
    PirateGraphics::returnGameplayInputRequested=false;
    PirateGraphics::showcase.viewmodel=false;g_game.firstPerson=false;
    if(!PirateColossusTest::navalForms)StopShipMotion();
    PirateColossusTest::Control::InterruptCaptainActions();
    g_game.playerThirdPersonCameraValid=false;g_game.cameraDesiredInitialized=false;
    RecenterCamera();ResetGameKeys();
}

inline void Advance(float frameDt)
{
    CreaturePerformanceTimer observer(CreatureCpuStage::SkyControl);
    if(!active || !Model::ready)return;
    if(UiModal() || !g_renderer.hwnd || (!PiratePrologue::ReviewingForms() && GetForegroundWindow()!=g_renderer.hwnd)) {SuspendInput();return;}
    if(!std::isfinite(frameDt) || frameDt<=0)return;
    if(!BiteTarget::Active() && !Tail::running && !Tail::queued)
        PrepareSkyRavagerIslandTargets(Model::root,viewReady?viewPosition:Model::root);
    // Bounded fixed substeps keep steering, trail sampling and elastic ribbons
    // stable after a long frame. Pauses never catch up hidden movement.
    const float dt=std::min(frameDt,.1f);
    Water::Advance(dt);
    const int steps=std::max(1,int(std::ceil(dt*120)));
    const float h=dt/float(steps);
    blocked=false;
    for(int step=0;step<steps;++step) {
        const auto old=Model::root;
        const auto previousPose=Model::CapturePose();
        const auto previousProbes=FlightCollision::Capture();
        const auto previousTip=Model::biteTip;
        const auto previousTail=Model::tailPoints;
        const auto previousVelocity=velocity;
        const bool wasTailing=Tail::running || Tail::queued;
        Tail::Advance(h);TailRender::Advance(h);
        const bool tailing=Tail::running || (wasTailing && Tail::elapsed>=TailMotion::Duration);
        const bool wasGuided=BiteTarget::Active();
        if(wasGuided && !BiteTarget::Advance(h))Bite::Cancel();
        XMFLOAT3 attackPoint{};
        const bool guided=BiteTarget::Active() && BiteTarget::AimPoint(attackPoint);
        immersionBlend+=(ImmersionAt(old)-immersionBlend)*Response(8.0f,h);
        immersionBlend=std::clamp(immersionBlend,0.0f,1.0f);
        const float movementScale=1-(1-UnderwaterSpeedScale)*immersionBlend;
        AdvanceBoost(h,tailing);
        const bool action=guided || tailing;
        const bool braking=held[1] && !action;
        // A rising column in the finale keeps a first-time pilot above the
        // storm. Request climb through the same speed and collision solver
        // as manual flight. Yaw, camera orbit and faster ascents stay free.
        const bool finale=PiratePrologue::Active() && PiratePrologue::Stage()==8 && !action;
        const float liftStart=PiratePrologue::Auto()?27.f:9.f;
        const float storyTime=finale?PiratePrologue::Elapsed():0.f;
        const float help=finale?std::clamp((storyTime-liftStart)/3.f,0.f,1.f):0.f;
        const float departure=finale && !PiratePrologue::Auto() && storyTime>1.1f && storyTime<5.2f?
            25.f*std::min(1.f,(storyTime-1.1f)*1.6f):0.f;
        const float minimumClimb=std::max(departure,help*std::clamp((1150.f-old.y)/std::max(1.f,36.f-storyTime),-15.f,58.f));
        const float pilotSpeed=tailing?TailTravelSpeed:braking?BrakeSpeed:boosting?BoostSpeed:guided?AssaultSpeed:held[0]?FastSpeed:CruiseSpeed;
        const float desired=std::max(pilotSpeed,minimumClimb*1.09f);
        speed+=(desired-speed)*Response(tailing?16.0f:braking?2.8f:guided?8.0f:1.25f,h);
        const float sideInput=float(held[3])-float(held[2]);
        const bool cameraDriven=!action && (held[0] || sideInput!=0 || boosting);
        float desiredYaw=heading,desiredPitch=0;
        if(cameraDriven) {
            // Mouse orbit is the player's intent. The final rendered view is
            // sea-clamped and shaken, so its pitch must never steer a dive.
            const float viewYaw=orbitYaw+DirectX::XM_PI;
            const float lookPitch=-orbitPitch;
            const float forwardInput=held[0] || sideInput==0?1.0f:0.0f;
            const XMFLOAT3 aim{
                std::sin(viewYaw)*std::cos(lookPitch)*forwardInput+std::cos(viewYaw)*sideInput,
                std::sin(lookPitch)*forwardInput,
                std::cos(viewYaw)*std::cos(lookPitch)*forwardInput-std::sin(viewYaw)*sideInput};
            const auto direction=Model::Unit(aim);
            desiredYaw=std::atan2(direction.x,direction.z);
            desiredPitch=std::asin(std::clamp(direction.y,-1.0f,1.0f));
        }
        const float yawError=std::remainder(desiredYaw-heading,DirectX::XM_2PI);
        Smooth(cameraDriven?std::clamp(yawError*2.0f,-1.0f,1.0f):0.0f,
            SteeringResponse,h,steering,steeringVelocity);
        Smooth(action?0.0f:float(held[4])-float(held[5]),10.0f,h,lift,liftVelocity);
        Smooth(cameraDriven?desiredPitch:0.0f,7.0f,h,flightPitch,flightPitchVelocity);
        steering=std::clamp(steering,-1.0f,1.0f);lift=std::clamp(lift,-1.0f,1.0f);
        if(tailing) {
            const float turn=Tail::running?Tail::Motion().turn:1.0f;
            heading=std::remainder(Tail::startHeading+Tail::side*DirectX::XM_PI*turn,DirectX::XM_2PI);
        } else if(guided) {
            const auto aim=Model::Sub(attackPoint,Model::biteTip);
            const float wanted=std::atan2(aim.x,aim.z);
            heading=std::remainder(heading+std::clamp(std::remainder(wanted-heading,DirectX::XM_2PI),
                -AssaultTurnRate*h,AssaultTurnRate*h),DirectX::XM_2PI);
        } else {
            float turn=steering*(.85f-.30f*speed/BoostSpeed)*FlightTurnScale*h;
            if(cameraDriven && turn*yawError>=0 && std::abs(turn)>std::abs(yawError))turn=yawError;
            heading=std::remainder(heading+turn,DirectX::XM_2PI);
        }
        Smooth(tailing?Tail::Motion().bank:-steering*.60f,8.0f,h,bank,bankVelocity);
        const float movementSpeed=speed*movementScale;
        const float auxiliaryLift=lift*(boosting?62.0f:32.0f)*movementScale;
        const float pilotLift=movementSpeed*std::sin(flightPitch)+auxiliaryLift;
        const float assisted=help>0?std::max(pilotLift,pilotLift*(1.f-help)+minimumClimb):pilotLift;
        const float verticalTarget=action?auxiliaryLift:std::clamp(assisted,-movementSpeed*.985f,movementSpeed*.985f);
        verticalSpeed+=(verticalTarget-verticalSpeed)*Response(action?3.3f:6.0f,h);
        if(!guided)verticalSpeed=std::clamp(verticalSpeed,-movementSpeed*.985f,movementSpeed*.985f);
        // Pitch shares the existing speed budget instead of adding free speed.
        const float planarTravel=std::sqrt(std::max(0.0f,
            movementSpeed*movementSpeed-verticalSpeed*verticalSpeed));
        XMFLOAT3 requested{std::sin(heading)*planarTravel,verticalSpeed,std::cos(heading)*planarTravel};
        if(guided) {
            const auto aim=Model::Sub(attackPoint,Model::biteTip);
            const float distance=std::sqrt(Model::Dot(aim,aim));
            const auto direction=Model::Unit(aim);
            const float alignment=Model::Dot(direction,Model::Unit(Model::Sub(Model::biteTip,Model::biteBase)));
            if(!Bite::running && !Bite::queued && alignment>=.90f &&
                distance<=movementSpeed*BiteMotion::Windup+Model::BiteRadius+4)
                Bite::Begin();
            // Turn toward a rear/side target before spending the short jaw
            // window. A turn does not translate sideways at assault speed.
            float travel=movementSpeed*std::clamp((alignment+.1f)/1.1f,0.0f,1.0f);
            if(Bite::running || Bite::queued) {
                const float remaining=std::max(h,BiteMotion::ActiveBegin-Bite::elapsed);
                travel=std::min(travel,std::max(0.0f,distance-Model::BiteRadius*.75f)/remaining);
            }
            const float flat=std::hypot(direction.x,direction.z);
            requested={std::sin(heading)*flat*travel,direction.y*travel,std::cos(heading)*flat*travel};
            verticalSpeed=requested.y;
        }
        Bite::Advance(h);
        auto candidate=Model::Add(old,Model::Mul(requested,h));
        if(!WithinFlightDomain(candidate)) {
            candidate.x=old.x;candidate.z=old.z;blocked=true;
            speed+=(BrakeSpeed-speed)*Response(5,h);
        }
        candidate.y=std::min(candidate.y,Ceiling);
        if(candidate.y>=Ceiling)verticalSpeed=std::min(0.0f,verticalSpeed);
        const float lowestY=WaterHeight(candidate.x,candidate.z)-MaxDepth;
        if(candidate.y<=lowestY) {
            candidate.y=lowestY;
            verticalSpeed=std::max(0.0f,verticalSpeed);
        }
        velocity=Model::Mul(Model::Sub(candidate,old),1/h);
        const float planarSpeed=std::hypot(velocity.x,velocity.z);
        const float drive=std::clamp(planarSpeed/BoostSpeed,0.0f,1.0f);
        // Integrate phase continuously through throttle changes. The slower
        // wave reads as gliding and travels rearward through the linked body.
        phase=std::remainder(phase+h*(1.25f+drive*1.15f),DirectX::XM_2PI);
        const float pitch=-std::atan2(velocity.y,std::max(planarSpeed,1.0f))*.80f;
        Smooth(pitch,6.0f,h,bodyPitch,pitchVelocity);
        Model::AdvanceMotion(h,drive,heading,steering,bodyPitch,bank);
        Model::Pose(candidate,heading,bodyPitch,bank,phase,drive,steering,Bite::Motion(),Tail::Motion());
        bool liftedByLand=false;
        const auto applyIslandFloor=[&]() {
            float lift=0;
            if(!FlightCollision::IslandLift(previousProbes,FlightCollision::Capture(),lift) ||
                candidate.y+lift>Ceiling)return false;
            if(lift>0) {
                liftedByLand=true;
                candidate.y+=lift;
                Model::Pose(candidate,heading,bodyPitch,bank,phase,drive,steering,Bite::Motion(),Tail::Motion());
            }
            return true;
        };
        bool validPose=applyIslandFloor();
        BiteCollision::Hit mouthHit;int actor=-1;
        const bool mouthContact=validPose && guided && Bite::FirstContact(previousTip,Model::biteTip,mouthHit,actor);
        const bool landContact=mouthContact && actor<0 && mouthHit.kind==BiteCollision::Kind::Land;
        const bool physicalContact=mouthContact && !landContact;
        if(landContact) {BiteTarget::Clear();Bite::Cancel();}
        if(physicalContact) {
            const auto acceptedTip=Lerp(previousTip,Model::biteTip,mouthHit.fraction);
            candidate=Model::Add(candidate,Model::Sub(acceptedTip,Model::biteTip));
            candidate.y=std::clamp(candidate.y,WaterHeight(candidate.x,candidate.z)-MaxDepth,Ceiling);
            if(!WithinFlightDomain(candidate)) {candidate.x=old.x;candidate.z=old.z;}
            Model::Pose(candidate,heading,bodyPitch,bank,phase,drive,steering,Bite::Motion(),Tail::Motion());
            validPose=applyIslandFloor();
            const auto& target=BiteTarget::committed;
            const bool intended=target.kind==BiteTarget::Kind::Actor?actor==target.index:
                actor<0 && mouthHit.kind==BiteCollision::Kind::EnemyShip && mouthHit.enemyIndex==target.index;
            if(!intended) {BiteTarget::Clear();Bite::Cancel();}
        }
        if(!validPose) {
            candidate=old;blocked=true;
            Model::ApplyPose(previousPose);
            if(guided) {BiteTarget::Clear();Bite::Cancel();}
            if(tailing)Tail::Cancel();
        }
        velocity=Model::Mul(Model::Sub(candidate,old),1/h);
        verticalSpeed=validPose && liftedByLand?std::max(0.0f,requested.y):velocity.y;
        focusPosition=Model::root;
        Bite::TrackWindupContact(validPose && physicalContact,previousVelocity,boosting);
        // Impact strength uses the incoming accepted step when the mouth was
        // physically stopped this step, never the unclamped movement request.
        const bool appliedDamage=validPose && Bite::CommitStep(previousTip,physicalContact?previousVelocity:velocity,boosting);
        const bool assaultImpact=guided && appliedDamage;
        if(assaultImpact)Impact::Trigger(Bite::lastMultiplier);
        const bool tailDamage=validPose && Tail::CommitStep(previousTail);
        for(std::size_t hit=0;hit<Tail::hitCount;++hit)TailRender::Hit(Tail::lastHitPoints[hit],1.0f);
        TailRender::Observe(Tail::running && Tail::windowEnd>Tail::windowBegin,h);
        const bool tailImpact=tailDamage && !tailImpactPlayed;
        if(tailImpact) {tailImpactPlayed=true;Impact::Trigger(1.0f);}
        Bite::AirSnapAt();
        if(guided && Bite::resolved)
            BiteTarget::Clear();
        Water::Observe(h,ShipWake::state.time-double(dt)+double(step+1)*double(h),boosting?1.0f:0.0f);
        Effects::Advance(h,velocity,{g_game.windDirection.x*g_game.windStrength*16,0,
            g_game.windDirection.y*g_game.windStrength*16},boosting);
        // Finish this exact contact once, then show it before spending any
        // more substeps. The main frame clock consumes the pause independently.
        if(assaultImpact || tailImpact)break;
    }
}

inline void UpdateCamera(float frameDt)
{
    if(!active || !Model::ready)return;
    auto& camera=PirateGraphics::flyCamera;
    camera.enabled=camera.initialized=true;camera.speed=0;camera.look=false;
    camera.rawX=camera.rawY=0;
    if(UiModal() || !g_renderer.hwnd || (!PiratePrologue::ReviewingForms() && GetForegroundWindow()!=g_renderer.hwnd)) {SuspendInput();return;}
    const float dt=Impact::Stopped()?0.0f:std::isfinite(frameDt)?std::clamp(frameDt,0.0f,.1f):0;
    // Keep the player's wheel zoom as the base distance. Actual stamina boost
    // adds a small, damped pullback that eases away after release/exhaustion.
    Smooth(boosting?1.0f:0.0f,boosting?9.0f:5.0f,dt,boostCameraBlend,boostCameraVelocity);
    boostCameraBlend=std::clamp(boostCameraBlend,0.0f,1.0f);
    if((boostCameraBlend<=0 && boostCameraVelocity<0) ||
        (boostCameraBlend>=1 && boostCameraVelocity>0))boostCameraVelocity=0;
    const auto target=Model::Add(Model::cameraTarget,Model::Mul(velocity,.09f));
    cameraFocus=cameraReady?Lerp(cameraFocus,target,Response(9,dt)):target;
    const bool tailAction=Tail::running || Tail::queued;
    float tailDisplayLag=0;
    if(tailViewFollowing) {
        // Freeze the accepted final pose once, including a safety cancellation.
        if(tailAction || tailCameraWasActive)tailViewTargetHeading=heading;
        Model::FollowAngle(tailViewTargetHeading,8.0f,dt,tailViewHeading,tailViewVelocity);
        tailDisplayLag=std::remainder(tailViewHeading-tailViewTargetHeading,DirectX::XM_2PI);
        if(!tailAction && std::abs(tailDisplayLag)<.005f && std::abs(tailViewVelocity)<.02f) {
            tailViewFollowing=false;
            tailDisplayLag=0;
        }
    }
    // Committed attacks retain their camera follow. Normal WASD turns the body
    // under a stable world-space view, avoiding a circular chase of the camera.
    if(tailAction || tailCameraWasActive || BiteTarget::Active() || Impact::Stopped())
        orbitYaw=std::remainder(orbitYaw+std::remainder(heading-cameraBodyHeading,DirectX::XM_2PI),DirectX::XM_2PI);
    cameraBodyHeading=heading;
    tailCameraWasActive=tailAction;
    // Tail follow is a display lag only. WASD keeps the final intent direction
    // and cannot pull the completed 180-degree turn back toward an old view.
    const float yaw=orbitYaw+tailDisplayLag;
    const float distance=Model::length*1.80f*std::max(zoom, CameraNearestOrbit)*(1+BoostCameraPullback*boostCameraBlend);
    auto eye=Model::Add(cameraFocus,{std::sin(yaw)*std::cos(orbitPitch)*distance,
        std::sin(orbitPitch)*distance,std::cos(yaw)*std::cos(orbitPitch)*distance});
    eye=Model::Add(eye,Impact::CameraOffset(heading));
    eye.y=std::max(eye.y,WaterHeight(eye.x,eye.z)+1.0f);
    auto toward=Model::Sub(target,eye);
    if(Model::Dot(toward,toward)<.0001f)toward={std::sin(heading),0,std::cos(heading)};
    const auto direction=Model::Unit(toward);
    camera.pose.position={eye.x,eye.y,eye.z};camera.pose.yaw=std::atan2(direction.x,direction.z);
    camera.pose.pitch=std::asin(std::clamp(direction.y,-1.0f,1.0f));
    const float baseFov=66+std::clamp((speed-CruiseSpeed)/(BoostSpeed-CruiseSpeed),0.0f,1.0f)*8;
    camera.pose.fov=PirateCameraZoom::OrbitFov(baseFov, zoom, CameraNearestOrbit);
    camera.seed=camera.pose;camera.seedReady=true;cameraReady=true;
    viewPosition=eye;viewReady=true;
    if(predatorVision && !BiteTarget::Active())BiteTarget::Refresh(eye,direction,Model::biteTip,Model::root);
}
}

void LeaveSkyRavagerForm()
{
    using namespace PirateSkyRavager;
    if(!active && !Control::sessionSaved)return;
    Control::SuspendInput();active=false;viewReady=false;
    BiteTarget::Clear();Bite::Reset();
    Water::Detach();
    Effects::Reset();
    auto& camera=PirateGraphics::flyCamera;
    camera.enabled=camera.look=camera.seedReady=camera.initialized=false;
    camera.rawX=camera.rawY=0;
    if(Control::sessionSaved) {
        camera.nearClip=Control::savedNear;camera.farClip=Control::savedFar;camera.speed=Control::savedSpeed;
        g_game.firstPerson=Control::savedFirstPerson;PirateGraphics::showcase.viewmodel=Control::savedViewmodel;
        g_game.captainLocal=Control::savedCaptainLocal;
        g_game.mode=Control::savedSteering?PlayerMode::ShipSteering:PlayerMode::DeckWalk;
        g_game.scene=SceneKind::WorldMap;g_game.shipArea=ShipArea::Deck;
        g_game.landedIslandIndex=g_game.activeWorldIslandIndex=-1;
        g_game.captainPosition=CaptainWorldPositionFromShipLocal();g_game.captainY=g_game.captainPosition.y;
        Control::sessionSaved=false;
    }
    Control::predatorVision=false;Control::cameraReady=false;
    Control::immersionBlend=0;
    Control::boostCameraBlend=Control::boostCameraVelocity=0;
    Control::bodyPitch=Control::pitchVelocity=Control::bankVelocity=Control::bank=0;
    Control::flightPitch=Control::flightPitchVelocity=0;
    Model::ResetMotion();
    PirateColossusTest::Control::InterruptCaptainActions();
    g_game.playerThirdPersonCameraValid=false;g_game.cameraDesiredInitialized=false;
    g_renderer.cloudHistoryValid=false;ShipAudio::Silence();ResetGameKeys();
    PirateGraphics::returnGameplayInputRequested=true;
    if(PirateColossusTest::navalForms) {
        g_navalCaptainLocation={};g_navalGrappleShip=-1;g_navalBoarding={};
        UpdateNavalCaptainLocation();
    }
}

void PrepareSkyRavagerForm()
{
    using namespace PirateSkyRavager;
    Control::ResetBoostSession();
    Model::Initialize();Effects::Initialize();
    Bite::Reset();BiteTarget::Clear();BiteRender::Initialize();Impact::Reset();
    Tail::Reset();TailRender::Initialize();Control::tailImpactPlayed=false;
    Water::Reset();Water::Initialize();
    WaterRender::Initialize();
}

void ShutdownSkyRavagerForm()
{
    using namespace PirateSkyRavager;
    LeaveSkyRavagerForm();
    Water::Reset();
    WaterRender::Clear();
    Effects::Clear();Model::Clear();
    BiteRender::Clear();BiteTarget::Clear();Bite::Reset();Impact::Reset();
    Tail::Reset();TailRender::Clear();
    Control::immersionBlend=0;
    Control::boostCameraBlend=Control::boostCameraVelocity=0;
    Control::ResetBoostSession();
}

void AddSkyRavagerSceneObjects()
{
    if(!PirateColossusTest::RuntimeEnabled() || g_game.flow!=GameFlow::Playing || g_game.scene!=SceneKind::WorldMap)return;
    SceneRebuildObservation::DetailScope observer(SceneRebuildObservation::DetailStage::SkyAppend);
    PirateSkyRavager::Encounter::AppendObjects();
    PirateSkyRavager::WaterRender::AppendObjects(ResolveGameplayRenderEyePosition());
    if(!PirateSkyRavager::OwnsPlayer())return;
    PirateSkyRavager::Model::AppendObjects();
    PirateSkyRavager::Effects::AppendObjects(ResolveGameplayRenderEyePosition());
    PirateSkyRavager::BiteRender::AppendObjects(ResolveGameplayRenderEyePosition());
    PirateSkyRavager::TailRender::AppendObjects(ResolveGameplayRenderEyePosition());
}
void AdvanceSkyRavagerResidualWater(float dt)
{
    // Each world path has already advanced the shared wave clock exactly once.
    // Detached splashes keep falling after a form change; they never follow it.
    if(!PirateColossusTest::RuntimeEnabled() || PirateSkyRavager::OwnsPlayer() ||
        PirateSkyRavager::Control::Modal() || !g_renderer.hwnd ||
        GetForegroundWindow()!=g_renderer.hwnd || !std::isfinite(dt) || dt<=0)return;
    PirateSkyRavager::Water::Advance(std::min(dt,.1f));
}
void UpdateSkyRavagerWorld(float dt)
{
    CreaturePerformanceTimer observer(CreatureCpuStage::SkyWorld);
    if(!PirateSkyRavager::OwnsPlayer())return;
    if(PirateSkyRavager::Control::UiModal() || !g_renderer.hwnd || (!PiratePrologue::ReviewingForms() && GetForegroundWindow()!=g_renderer.hwnd)) {
        PirateSkyRavager::Control::SuspendInput();return;
    }
    StopShipMotion();g_game.playerMoving=false;
    // Advance the one history before support: boat and rendered wave use the
    // same time. New creature packets emitted below start at zero amplitude.
    ShipWake::Advance(dt);
    BeginShipWaterFrameCache();UpdateShipBuoyancy(dt);UpdateShipWaterInteraction(dt);
    SwimmerWater::Advance(dt);UpdateShipSprayParticles(dt);
    UpdateBowImpactEvents(dt);UpdateSideImpactEvents(dt);EmitShipWaterResponse(dt);
    g_game.captainPosition=CaptainWorldPositionFromShipLocal();g_game.captainY=g_game.captainPosition.y;
    AdvanceColossusTestUnits(dt);
    PirateSkyRavager::Control::Advance(dt);
    AdvanceColossusResidualWater(dt);
    PirateColossusTest::BeamCollision::AdvanceTargets(dt);
    // Already-fired cannon rounds keep moving while the player changes form.
    UpdateProjectiles(std::clamp(dt,0.0f,.1f));
}
void UpdateSkyRavagerCamera(float dt) {PirateSkyRavager::Control::UpdateCamera(dt);}

bool HandleSkyRavagerInput(HWND hwnd,UINT message,WPARAM key,LPARAM flags)
{
    using namespace PirateSkyRavager;
    if(!active)return false;
    const int slot=Control::KeySlot(key);
    if(message==WM_RBUTTONUP)Control::predatorVision=false;
    if(message==WM_LBUTTONUP)Bite::Release();
    if(message==WM_KILLFOCUS || message==WM_CANCELMODE || (message==WM_ACTIVATEAPP && !key))Control::SuspendInput();
    if(message==WM_CAPTURECHANGED && g_game.mouseCaptured && GetCapture()!=hwnd) {
        Control::held.fill(false);Control::ReleaseBoost();Control::predatorVision=false;
        BiteTarget::Clear();Bite::Cancel();Tail::Cancel();TailRender::Reset();Impact::Reset();ForgetLostGameplayMouseCapture();
        Control::SuspendTailCamera();
    }
    if((message==WM_KEYUP || message==WM_SYSKEYUP) && slot>=0) {
        Control::held[std::size_t(slot)]=false;
        if(slot==6 && !Control::AssaultCommitted())Control::ReleaseBoost();
    }
    // Background replay owns input. Ignore incidental window messages without
    // repeatedly zeroing simulated momentum when the hidden window repaints.
    if(PiratePrologue::ReviewingForms() && !PiratePrologue::ReviewingInput() && GetForegroundWindow()!=hwnd && !Control::UiModal())return false;
    if(Control::UiModal() || (!PiratePrologue::ReviewingInput() && GetForegroundWindow()!=hwnd)) {Control::SuspendInput();return false;}
    const bool repeat=(static_cast<uintptr_t>(flags)&(uintptr_t{1}<<30u))!=0;
    if(message==WM_KEYDOWN) {
        if(key==VK_ESCAPE || (key==VK_F1 && !Control::AssaultCommitted())) {Control::SuspendInput();return false;}
        if(key==VK_F1 && Control::AssaultCommitted())return true;
        if(key=='Q') {
            if(!repeat && !Control::AssaultCommitted() && !Bite::running && !Bite::queued) {
                const float direction=Control::held[2]?-1.0f:1.0f;
                if(Tail::Begin(Control::heading,direction)) {
                    BiteTarget::Clear();Control::ReleaseBoost();TailRender::Reset();Control::tailImpactPlayed=false;
                    const float lag=Control::tailViewFollowing?std::remainder(
                        Control::tailViewHeading-Control::tailViewTargetHeading,DirectX::XM_2PI):0.0f;
                    if(!Control::tailViewFollowing)Control::tailViewVelocity=0;
                    Control::tailViewHeading=Control::heading+lag;
                    Control::tailViewTargetHeading=Control::heading;
                    Control::tailViewFollowing=true;
                }
            }
            return true;
        }
        if(slot>=0) {
            // A Shift repeat after a modal/focus interruption cannot restart
            // boost without a fresh press. Ordinary movement keeps its input.
            if(slot!=6 || !repeat)Control::held[std::size_t(slot)]=true;
            return true;
        }
        if(key==VK_F7) {if(!repeat)Control::RecenterCamera();return true;}
    }
    if(message==WM_MOUSEMOVE) {
        if(g_game.mouseCaptured && GetCapture()==hwnd && !MouseMovePredatesCapture()) {
            POINT current{GET_X_LPARAM(flags),GET_Y_LPARAM(flags)};ClientToScreen(hwnd,&current);
            const float sensitivity=std::clamp(g_game.mouseSensitivity,.45f,2.0f);
            Control::orbitYaw=std::remainder(Control::orbitYaw+
                float(current.x-g_game.lastMouse.x)*sensitivity*.0025f,DirectX::XM_2PI);
            Control::orbitPitch=std::clamp(Control::orbitPitch+
                float(current.y-g_game.lastMouse.y)*sensitivity*.0025f,-1.20f,1.35f);
            RECT rect{};GetClientRect(hwnd,&rect);POINT centre{(rect.right-rect.left)/2,(rect.bottom-rect.top)/2};
            ClientToScreen(hwnd,&centre);SetCursorPos(centre.x,centre.y);g_game.lastMouse=centre;
        }
        return true;
    }
    if(!PiratePrologue::ReviewingInput() && (message==WM_LBUTTONDOWN || message==WM_RBUTTONDOWN) &&
        (!g_game.mouseCaptured || GetCapture()!=hwnd)) {
        CaptureMouse(hwnd,true);
        if(message==WM_RBUTTONDOWN) {Control::predatorVision=true;return true;}
    }
    if(message==WM_RBUTTONDOWN) {Control::predatorVision=true;return true;}
    if(message==WM_LBUTTONDOWN) {
        if(!Bite::running && !Bite::queued && !Control::AssaultCommitted()) {
            bool assault=false;
            if(Control::predatorVision) {
                const auto& camera=PirateGraphics::flyCamera;
                const auto direction=XMFLOAT3{std::sin(camera.pose.yaw)*std::cos(camera.pose.pitch),
                    std::sin(camera.pose.pitch),std::cos(camera.pose.yaw)*std::cos(camera.pose.pitch)};
                BiteTarget::Refresh({camera.pose.position[0],camera.pose.position[1],camera.pose.position[2]},
                    direction,Model::biteTip,Model::root);
                assault=BiteTarget::Begin();
            }
            if(!assault) {BiteTarget::Clear();Bite::Begin();}
        }
        return true;
    }
    if(message==WM_MOUSEWHEEL) {
        const float steps=float(static_cast<short>(HIWORD(key)))/float(WHEEL_DELTA);
        Control::zoom=PirateCameraZoom::WheelScale(Control::zoom, steps, Control::CameraNearestOrbit*.65f, 2.0f);return true;
    }
    if(message==WM_KEYDOWN || message==WM_KEYUP)return key!=VK_ESCAPE && key!=VK_F1 && key!=VK_F2;
    return message==WM_LBUTTONDOWN || message==WM_LBUTTONUP || message==WM_RBUTTONDOWN || message==WM_RBUTTONUP;
}
