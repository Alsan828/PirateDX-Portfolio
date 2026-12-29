#pragma once
#include "gameplay/runtime/pirate_camera_zoom.h"
#include "rendering/creatures/pirate_leviathan_roar_screen_fx.h"
#include "rendering/creatures/pirate_leviathan_transition_fx.h"

bool MouseMovePredatesCapture(); // Shared gameplay mouse capture epoch guard.
void ForgetLostGameplayMouseCapture();

// First reference-driven form: surface-floating leviathan with a bounded
// ballistic breach / held-space glide, with a free third-person orbit.
namespace PirateColossusTest::Control
{
inline constexpr float FlightDuration=6.0f,FlightRechargeDuration=8.0f,MinTakeoffRatio=.20f;
enum class FlightState { Ready,Preparing,Airborne,Falling };
inline FlightState flight=FlightState::Ready;
// Stamina belongs to this test session, not an individual transformation.
inline float stamina=FlightDuration,flightElapsed=0,fallElapsed=0;
inline float verticalVelocity=0,flightSpread=0,flightPitch=0;
inline float animationPhase=0,filteredSurface=0;
inline float roarTime=-1;
inline float dismissTime=-1,returnRevealTime=-1;
inline bool Dismissing(){return transformed && dismissTime>=0;}
inline bool Roaring(){return transformed && roarTime>=0 && roarTime<RoarMotion::Duration;}
inline float motionDrive=0,motionTurn=0;
// Accepted neck-follow state. Candidate retries sample from these same values.
inline float lookYaw=0,lookPitch=0;
inline float launchTime=-1,landingTime=-1,landingStrength=0,landingSpeed=0,descentBlend=0;
inline bool waterRecovery=false;
inline PirateLeviathanMotion::Pose flightAction{};
inline float flightActionWeight=0;
inline float supportRootY=0;
inline bool supportReady=false,groundTravel=false,onSupport=false;
struct LocomotionState
{
    float forward=1,side=0,start=1,stop=1,speed=0;
    bool moving=false,braking=false;
};
inline LocomotionState locomotion;
inline XMFLOAT3 velocity{};
inline std::array<bool,5> held{};
inline bool blocked=false,sessionSaved=false,cameraReady=false;
inline constexpr float CameraNearestOrbit=.5f;
inline float orbitYaw=0,orbitPitch=.14f,orbitDistance=1.10f,orbitZoom=CameraNearestOrbit;
inline XMFLOAT3 cameraFocus{};
inline XMFLOAT3 savedCaptainLocal{};
inline bool savedSteering=true,savedFirstPerson=true,savedViewmodel=true;
inline float normalNear=.05f,normalFar=1200,normalSpeed=12;
inline float sessionNear=.05f,sessionFar=1200,sessionSpeed=12;

inline float Response(float rate,float dt) {return 1-std::exp(-rate*dt);}
inline XMFLOAT3 Lerp(const XMFLOAT3& a,const XMFLOAT3& b,float t)
{return Model::Add(a,Model::Mul(Model::Sub(b,a),t));}

inline bool UiModal()
{
    return PirateGraphics::parameterComparisonHeld || g_game.flow!=GameFlow::Playing || g_game.pauseMenuOpen || g_game.debugPanelOpen ||
        g_game.narrative.open || g_game.questBoard.open || g_game.inventoryOpen ||
        g_game.shopOpen || g_game.lootContainerOpen || g_game.saveMenuOpen ||
        g_cabinMenu.open || PirateGraphics::workbench.open || g_game.arrivalTransitionActive ||
        PirateColossusFormWheel::open;
}
// Keep the zero-argument gameplay gate used by the form wheel and shared
// input dispatch. The entrance itself and its free camera use UiModal().
inline bool Modal(){return Roaring() || Dismissing() || returnRevealTime>=0 || UiModal();}
inline void RecordTransformationDecision(const char* reason)
{
    char detail[640]{};
    std::snprintf(detail,sizeof(detail),
        "reason=%s active=%d encounter=%d transformed=%d ready=%d flow=%d hp=%d death=%d modal=%d arrival=%d pause=%d debug=%d narrative=%d quest=%d inventory=%d shop=%d loot=%d save=%d cabin=%d workbench=%d roar=%.3f dismiss=%.3f reveal=%.3f",
        reason,active,encounterMode,transformed,Model::ready,static_cast<int>(g_game.flow),
        g_game.playerHealth,PirateVoyage::runtime.personalDeathPending,Modal(),g_game.arrivalTransitionActive,
        g_game.pauseMenuOpen,g_game.debugPanelOpen,g_game.narrative.open,g_game.questBoard.open,
        g_game.inventoryOpen,g_game.shopOpen,g_game.lootContainerOpen,g_game.saveMenuOpen,
        g_cabinMenu.open,PirateGraphics::workbench.open,roarTime,dismissTime,returnRevealTime);
    WriteRuntimeDiagnostic("colossus_transform",detail);
}
inline void ClearInput() {held.fill(false);}
inline void SuspendInput()
{
    ClearInput();velocity={};
    if(processingNpc) {Water::Suspend();LeviathanAudio::Silence();return;}
    PirateGraphics::flyCamera.look=false;
    // Freeze the accepted animation state during a pause/focus interruption.
    // Cleared physical velocity eases its pose back toward idle on resuming;
    // neither clip clocks nor gestures catch up over the suspended interval.
    Water::Suspend();
    Beam::Cancel();
    LeviathanAudio::Silence();
    PirateGraphics::flyCamera.rawX=PirateGraphics::flyCamera.rawY=0;
    if(OwnsPlayer() && g_game.mouseCaptured && g_renderer.hwnd)CaptureMouse(g_renderer.hwnd,false);
}
inline int KeySlot(WPARAM key)
{
    switch(key){case 'W':return 0;case 'S':return 1;case 'A':return 2;
        case 'D':return 3;case VK_SPACE:return 4;default:return -1;}
}
inline void InterruptCaptainActions()
{
    ClearPlayerMeleeAction();ClearPlayerItemUseAction();ClearPlayerThrowAction();
    EndPlayerRangedAim();EndPlayerGuard();StopPlayerHullRepair();StopPlayerPlanarMovement();
    g_game.playerNormalAttackHeld=g_game.playerSpecialHeld=false;
    g_game.playerGrappleActive=g_game.playerGrappleFiring=g_game.playerGrappleRetracting=false;
    g_game.playerGrappleHasAnchor=g_game.playerGrapplePullsTarget=false;
    g_game.playerGrappleVelocity=g_game.playerKnockbackVelocity={};
    g_game.playerGrappleMomentumTimer=0;g_game.playerClimbingShipLadder=false;
    g_game.playerBoardShipTimer=0;g_game.townLadder={};
    g_game.playerDodgeActive=false;g_game.playerDodgeTimer=g_game.playerDodgeApplied=0;
    g_game.playerDodgeInputBufferTimer=g_game.playerGuardInputBufferTimer=0;
    g_game.playerBowCharging=g_game.playerBowExplosiveCharging=false;g_game.playerBowCharge=0;
    g_game.jumpVelocity=g_game.playerJumpBufferTimer=g_game.playerCoyoteTimer=0;
    g_game.playerJumpAnimationActive=g_game.playerWasAirborne=false;
    g_game.playerJumpAnimationTimer=g_game.playerPeakFallSpeed=g_game.playerAirborneTimer=0;
    g_game.playerCombatHitStopTimer=g_game.playerControlLockTimer=0;
    g_game.playerMovementLeanPitch=g_game.playerMovementLeanRoll=0;
    g_game.playerMoving=false;ResetGameKeys();
}

inline void ResetMotion()
{
    ClearInput();velocity={};blocked=false;flight=FlightState::Ready;
    roarTime=dismissTime=returnRevealTime=-1;LeviathanAudio::ResetRoar();
    flightElapsed=fallElapsed=verticalVelocity=flightSpread=flightPitch=animationPhase=0;cameraReady=false;
    motionDrive=motionTurn=lookYaw=lookPitch=0;launchTime=landingTime=-1;
    if(!processingNpc)Model::acceptedTwist={};
    landingStrength=landingSpeed=descentBlend=flightActionWeight=0;
    waterRecovery=false;flightAction={};viewReady=false;locomotion={};
    supportRootY=0;supportReady=groundTravel=onSupport=false;
    Water::DetachBody();
    if(!processingNpc)Beam::Reset();
    LeviathanAudio::Silence();
    orbitYaw=0;orbitPitch=.14f;orbitDistance=1.10f;orbitZoom=CameraNearestOrbit;cameraFocus={};
}

inline bool SurfaceHeight(const XMFLOAT3& center,float yaw,float length,float& surface)
{
    const std::array<XMFLOAT3,5> points{{{0,0,0},{0,0,.13f},{0,0,-.36f},{-.12f,0,0},{.12f,0,0}}};
    float total=0;
    for(const auto& point:points) {
        const auto position=Model::Add(center,Model::RotateYaw(Model::Mul(point,length),yaw));
        const float height=Contacts::AmbientHeight(position);
        if(!std::isfinite(height))return false;
        total+=height;
    }
    surface=total/float(points.size());return std::isfinite(surface);
}

inline bool FloatingPose(XMFLOAT3 position,float yaw,float length,float phase,float surface,
    Model::PoseFrame& candidate,const Model::MotionFrame& motion=Model::MotionFrame{},
    float flightBlend=0,float pitch=0)
{
    position.y=Model::FloatingRootY(surface,length);
    float groundLift=0;
    return Model::Finite(position) && Model::BuildPose(position,yaw,length,phase,flightBlend,candidate,pitch,0,motion) &&
        Navigation::SupportGround(candidate,groundLift);
}
inline void Commit(const Model::PoseFrame& pose)
{Model::CommitPose(pose);focusPosition=Model::root;}

inline void InitializeNavalSession()
{
    // Resource setup borrows the existing battle. It never relocates the ship
    // or chooses a laboratory starting pose, weather or captain loadout.
    transformed=false;Water::Reset();ResetMotion();stamina=FlightDuration;
    sessionNear=PirateGraphics::flyCamera.nearClip;sessionFar=PirateGraphics::flyCamera.farClip;
    sessionSpeed=PirateGraphics::flyCamera.speed;sessionSaved=true;
    inspectSeabed=false;viewReady=false;
}
inline void Initialize()
{
    transformed=false;Water::Reset();ResetMotion();stamina=FlightDuration;
    sessionNear=PirateGraphics::flyCamera.nearClip;sessionFar=PirateGraphics::flyCamera.farClip;
    sessionSpeed=PirateGraphics::flyCamera.speed;sessionSaved=true;
    const auto& island=g_game.islands.front();
    bool placed=false;
    for(const float radius:{960.0f,1120.0f,1280.0f}) {
        XMFLOAT3 position{island.position.x+radius*.35f,0,island.position.z-radius*.93675f};
        float surface=0;Model::PoseFrame pose;
        if(SurfaceHeight(position,0,Model::length,surface) &&
            FloatingPose(position,0,Model::length,0,surface,pose)) {
            Commit(pose);filteredSurface=surface;placed=true;break;
        }
    }
    if(!placed)throw std::runtime_error("No clear floating leviathan start inside the sample sea.");
    const auto captain=CaptainWorldPositionFromShipLocal();
    g_game.shipPosition.x+=Model::root.x-captain.x;
    g_game.shipPosition.z+=Model::root.z-captain.z;
    g_game.captainPosition=CaptainWorldPositionFromShipLocal();g_game.captainY=g_game.captainPosition.y;
    SyncShipGridFromWorldPosition();StopShipMotion();
    PirateGraphics::flyCamera.enabled=false;PirateGraphics::flyCamera.look=false;
    PirateGraphics::flyCamera.initialized=false;PirateGraphics::flyCamera.seedReady=false;
    inspectSeabed=false;
}

inline void ReturnToShip(bool preserveTarget=false)
{
    if(!transformed)return;
    // NPC teardown has no saved captain/camera transaction to restore.
    if(processingNpc) {transformed=false;ResetMotion();return;}
    if(!preserveTarget)BeamCollision::ClearTargets();
    transformed=false;ResetMotion();InterruptCaptainActions();
    g_game.captainLocal=savedCaptainLocal;
    g_game.mode=savedSteering?PlayerMode::ShipSteering:PlayerMode::DeckWalk;
    g_game.scene=SceneKind::WorldMap;g_game.shipArea=ShipArea::Deck;
    g_game.landedIslandIndex=g_game.activeWorldIslandIndex=-1;
    g_game.captainPosition=CaptainWorldPositionFromShipLocal();g_game.captainY=g_game.captainPosition.y;
    g_game.firstPerson=savedFirstPerson;PirateGraphics::showcase.viewmodel=savedViewmodel;
    g_game.cameraDesiredInitialized=false;g_game.playerThirdPersonCameraValid=false;
    auto& camera=PirateGraphics::flyCamera;
    camera.enabled=camera.look=camera.seedReady=false;camera.rawX=camera.rawY=0;
    camera.nearClip=normalNear;camera.farClip=normalFar;camera.speed=normalSpeed;
    PirateGraphics::returnGameplayInputRequested=true;
    inspectSeabed=false;if(!navalForms)StopShipMotion();g_renderer.cloudHistoryValid=false;
    if(navalForms) {
        g_navalCaptainLocation={};g_navalGrappleShip=-1;g_navalBoarding={};
        UpdateNavalCaptainLocation();
    }
}

// Only an intentional sea-form -> captain request waits for this action.
// Forced cleanup and sea/sky transactions keep using immediate ReturnToShip.
inline bool RequestDismiss()
{
    if(!OwnsPlayer() || Modal() || g_game.playerHealth<=0 ||
        PirateVoyage::runtime.personalDeathPending)return false;
    dismissTime=0;returnRevealTime=-1;
    ClearInput();ResetGameKeys();Beam::Cancel();LeviathanAudio::Silence();
    // A not-yet-launched breach may be cancelled; an actual airborne root
    // continues its gravity, contact and recovery through the ordinary step.
    if(flight==FlightState::Preparing) {flight=FlightState::Ready;launchTime=-1;verticalVelocity=0;}
    return true;
}

inline void Shutdown()
{
    ReturnToShip();ResetMotion();Water::Reset();
    LeviathanAudio::Shutdown();
    if(sessionSaved) {
        PirateGraphics::flyCamera.nearClip=sessionNear;PirateGraphics::flyCamera.farClip=sessionFar;
        PirateGraphics::flyCamera.speed=sessionSpeed;sessionSaved=false;
    }
}

inline void PresetCamera()
{
    cameraReady=false;orbitZoom=CameraNearestOrbit;
    // Heading is sampled only for an explicit preset. The chosen azimuth is
    // world-relative thereafter, including while the leviathan turns/swims.
    if(Model::cameraIndex==1) {
        orbitYaw=Model::heading+1.97f;orbitPitch=.20f;orbitDistance=1.05f;
    } else if(Model::cameraIndex==2) {
        orbitYaw=Model::heading+3.00f;orbitPitch=.075f;orbitDistance=.90f;
    } else {
        orbitYaw=Model::heading+DirectX::XM_PI;orbitPitch=.14f;orbitDistance=1.10f;
    }
    orbitYaw=std::remainder(orbitYaw,DirectX::XM_2PI);
    auto& camera=PirateGraphics::flyCamera;
    camera.enabled=camera.initialized=true;camera.look=false;camera.rawX=camera.rawY=0;
    camera.speed=0;camera.nearClip=.4f;camera.farClip=3600.0f;
    if(!UiModal() && g_renderer.hwnd && GetForegroundWindow()==g_renderer.hwnd &&
        (!g_game.mouseCaptured || GetCapture()!=g_renderer.hwnd))CaptureMouse(g_renderer.hwnd,true);
    // F6 stays an explicit observation choice; normal sea rendering is default.
    g_renderer.cloudHistoryValid=false;
}

// Commit only after the caller has resolved terrain support and restored the
// captain's camera baseline. Switching forms must not save another form's view.
inline bool EnterPose(const Model::PoseFrame& pose,float surface)
{
    if(!RuntimeEnabled() || !PirateColossusHealth::CanUseSea() || transformed || PirateSkyRavager::OwnsPlayer() || !Model::ready || Modal() ||
        g_game.playerHealth<=0 || PirateVoyage::runtime.personalDeathPending ||
        !Navigation::ValidSupportPose(pose) || !std::isfinite(surface) ||
        !std::isfinite(pose.heading) || !std::isfinite(pose.length) || pose.length<=0)return false;
    savedSteering=g_game.mode==PlayerMode::ShipSteering;
    savedCaptainLocal=(savedSteering || CaptainHasOwnShipDeckSupport())?g_game.captainLocal:ShipHelmLocalPosition();
    savedFirstPerson=g_game.firstPerson;savedViewmodel=PirateGraphics::showcase.viewmodel;
    normalNear=PirateGraphics::flyCamera.nearClip;normalFar=PirateGraphics::flyCamera.farClip;
    normalSpeed=PirateGraphics::flyCamera.speed;
    ResetMotion();filteredSurface=surface;transformed=true;Commit(pose);roarTime=0;
    supportRootY=pose.root.y;supportReady=onSupport=true;
    groundTravel=supportRootY>Model::FloatingRootY(surface,pose.length)+.5f;
    if(!navalForms)StopShipMotion();InterruptCaptainActions();PirateGraphics::showcase.viewmodel=false;
    Model::cameraIndex=0;PresetCamera();
    BeamCollision::CreateTarget(Model::root,Model::heading,Beam::MouthPosition());
    return true;
}

inline void Enter()
{
    if(!RuntimeEnabled() || !PirateColossusHealth::CanUseSea() || transformed || PirateSkyRavager::OwnsPlayer() || !Model::ready || Modal() || g_game.playerHealth<=0 ||
        PirateVoyage::runtime.personalDeathPending) {
        RecordTransformationDecision("reject_enter_gate");
        LogMessage(!Model::ready ? L"巨像模型尚未就绪，请重新进入变身测试。" :
            (g_game.playerHealth<=0 || PirateVoyage::runtime.personalDeathPending ?
                L"船长正在死亡或恢复状态，暂不能变身。" : L"当前状态暂不能变身，已记录具体原因。"));
        return;
    }
    const float yaw=g_game.mode==PlayerMode::ShipSteering?g_game.shipYaw:g_game.captainYaw;
    const float length=Model::Lengths[Model::lengthIndex];
    float surface=0;Model::PoseFrame pose;bool placed=false;
    // Emerge beside the captain. Terrain under that body supports it instead
    // of rejecting transformation or imposing a pre-emptive shore barrier.
    // The two castaways are caught by the ridge as the flagship sails away.
    const bool rescue=PiratePrologue::WreckAge()>=0 && PiratePrologue::Stage()==7 &&
        g_game.enemyShipCount>0 && g_game.enemyShips[0].active;
    for(const float side:{1.0f,-1.0f}) {
        auto position=Model::Add(g_game.captainPosition,Model::RotateYaw({side*length*.65f,0,0},yaw));
        float facing=yaw;
        if(rescue && side>0){
            const auto target=g_game.enemyShips[0].worldPosition;
            const auto rescuePoint=PiratePrologue::Castaway();
            facing=std::atan2(target.x-rescuePoint.x,target.z-rescuePoint.z);
            position=Model::Add(rescuePoint,Model::RotateYaw({0,0,-length*.028f},facing));
        }
        if(!SurfaceHeight(position,facing,length,surface))
            {RecordTransformationDecision("reject_surface_sample");continue;}
        if(FloatingPose(position,facing,length,0,surface,pose)) {placed=true;break;}
        RecordTransformationDecision("reject_pose_or_ground_support");
    }
    if(!placed) {
        blocked=true;LogMessage(L"当前位置无法建立巨像支撑，请移动船只后重试。");return;
    }
    if(EnterPose(pose,surface))RecordTransformationDecision("entered");
}

inline bool InAir()
{return flight==FlightState::Airborne || flight==FlightState::Falling;}
inline bool Gliding() {return InAir() && held[4] && stamina>0;}
inline bool Recovering() {return landingTime>=0 && landingTime<FlightMotion::RecoverySeconds;}

inline void RequestFlight()
{
    if(!transformed || Modal())return;
    // A fresh press requests one complete launch. Holding through touchdown
    // cannot repeat it, and a second launch cannot cut the buoyant recovery.
    if(flight!=FlightState::Ready || !onSupport || Recovering() ||
        stamina<FlightDuration*MinTakeoffRatio)return;
    flight=FlightState::Preparing;launchTime=0;flightElapsed=fallElapsed=0;
    verticalVelocity=0;
}

inline float FlightBlend() {return std::clamp(flightSpread,0.0f,1.0f);}
inline float SurfaceActionOffset()
{
    if(flight==FlightState::Preparing) {
        const float wave=std::sin(DirectX::XM_PI*std::clamp(launchTime/FlightMotion::PreparationSeconds,0.0f,1.0f));
        return -Model::length*.012f*wave*wave;
    }
    if(!waterRecovery || !Recovering())return 0;
    // Real root displacement: a quick, velocity-shaped plunge followed by a
    // much slower rise. No positive overshoot that could start another fall.
    const float depth=Model::length*(.025f+.055f*landingStrength);
    const float sinkSeconds=.65f+.20f*landingStrength;
    if(landingTime<sinkSeconds) {
        const float t=landingTime/sinkSeconds,t2=t*t,t3=t2*t;
        const float slope=std::clamp(landingSpeed*sinkSeconds/depth,1.0f,2.5f);
        return -depth*((-2*t3+3*t2)+(t3-2*t2+t)*slope);
    }
    const float t=std::clamp((landingTime-sinkSeconds)/(FlightMotion::RecoverySeconds-sinkSeconds),0.0f,1.0f);
    return -depth*(1-t*t*(3-2*t));
}
// Advance clocks once, before either candidate attempt. Height is published
// only by an accepted pose; failed support queries cannot accumulate a teleport.
inline float AdvanceFlightClock(float dt)
{
    float step=0;
    if(Recovering()) {
        landingTime=std::min(FlightMotion::RecoverySeconds,landingTime+dt);
        if(!Recovering()){landingTime=-1;waterRecovery=false;}
    }
    if(launchTime>=0)launchTime=std::min(FlightMotion::LaunchSeconds,launchTime+dt);
    if(flight==FlightState::Preparing && launchTime>=FlightMotion::PreparationSeconds) {
        // One breach impulse. Holding/re-pressing Space in the air never adds lift.
        flight=FlightState::Airborne;onSupport=false;
        verticalVelocity=std::clamp(Model::length*.18f,18.0f,26.0f);
    }
    if(InAir()) {
        stamina=std::max(0.0f,stamina-dt);flightElapsed+=dt;
        const bool glide=held[4] && stamina>0;
        flight=glide?FlightState::Airborne:FlightState::Falling;
        fallElapsed=glide?0.0f:std::min(1.0f,fallElapsed+dt);
        float remaining=dt;
        // Both inputs follow the same ballistic ascent. Split at the apex so
        // the reduced downward gravity cannot extend the upward launch.
        if(verticalVelocity>0) {
            const float rising=std::min(remaining,verticalVelocity/9.81f);
            step+=verticalVelocity*rising-.5f*9.81f*rising*rising;
            verticalVelocity=std::max(0.0f,verticalVelocity-9.81f*rising);
            remaining-=rising;
        }
        if(remaining>0) {
            const float before=verticalVelocity;
            if(glide && before<-18.0f) {
                // Deploying late slows a fast fall continuously, with no upward
                // impulse, instant velocity clamp or extra takeoff opportunity.
                const float blend=Response(3.0f,remaining);
                step+=-18.0f*remaining+(before+18.0f)*blend/3.0f;
                verticalVelocity+=(-18.0f-before)*blend;
            } else {
                const float gravity=glide?6.0f:9.81f;
                const float limit=glide?18.0f:55.0f;
                verticalVelocity=std::max(-limit,before-gravity*remaining);
                step+=(before+verticalVelocity)*.5f*remaining;
            }
        }
    } else verticalVelocity=0;
    const float spreadTarget=Gliding()?1.0f:0.0f;
    flightSpread+=(spreadTarget-flightSpread)*Response(InAir()?5.0f:1.8f,dt);
    const float descent=InAir()?std::clamp(-verticalVelocity/(Model::length*.16f),0.0f,1.0f):0.0f;
    descentBlend+=(descent-descentBlend)*Response(3.5f,dt);
    const float pitch=!InAir()?0.0f:
        std::clamp(-verticalVelocity/(Model::length*.16f)*.06f,-.08f,.09f);
    flightPitch+=(pitch-flightPitch)*Response(4.0f,dt);
    return step;
}

inline bool CandidateAt(const XMFLOAT3& position,float yaw,float surface,float phase,
    Model::PoseFrame& output,const Model::MotionFrame& motion,float dt,float& nextSupportY,
    float& contactSupportY,bool& supportedByGround)
{
    // Apply the real immersion path BEFORE support. The same matrices feed
    // terrain clearance, mouth/camera anchors and mesh-shaped water contacts.
    auto supportPosition=position;
    supportPosition.y=Model::FloatingRootY(surface,Model::length)+SurfaceActionOffset();
    Model::PoseFrame landing;float groundLift=0;
    if(!Model::BuildPose(supportPosition,yaw,Model::length,phase,FlightBlend(),landing,
        flightPitch,0,motion) || !Navigation::SupportGround(landing,groundLift))return false;
    supportedByGround=groundLift>.5f;
    contactSupportY=landing.root.y;nextSupportY=contactSupportY;
    if(InAir())nextSupportY=std::max(nextSupportY,position.y);
    else if(supportReady && (groundTravel || (flight!=FlightState::Preparing && !Recovering())))
        nextSupportY=std::max(nextSupportY,supportRootY-Model::length*.10f*dt);
    if(!Navigation::RaisePose(landing,nextSupportY-landing.root.y))return false;
    output=landing;return true;
}

inline Model::MotionFrame MotionAt(const XMFLOAT3& planar,float yaw,float turn,float maxSpeed,float dt,
    LocomotionState& next)
{
    next=locomotion;
    const float speed=std::sqrt(Model::Dot(planar,planar));
    const float amount=std::clamp(speed/maxSpeed,0.0f,1.0f);
    const float drive=motionDrive+(amount-motionDrive)*Response(3.0f,dt);
    const float turning=motionTurn+(turn-motionTurn)*Response(4.0f,dt);
    if(speed>.05f) {
        const auto local=Model::RotateYaw(planar,-yaw);
        next.forward+=(local.z/speed-next.forward)*Response(5.0f,dt);
        next.side+=(local.x/speed-next.side)*Response(5.0f,dt);
    }
    next.start=std::min(1.0f,next.start+dt/PirateLeviathanMotion::View(PirateLeviathanMotion::Clip::Start).duration);
    next.stop=std::min(1.0f,next.stop+dt/PirateLeviathanMotion::View(PirateLeviathanMotion::Clip::Stop).duration);
    if(!next.moving && amount>.08f) {
        next.moving=true;next.braking=false;
        if(next.start>=1)next.start=0;
    }
    if(locomotion.moving && locomotion.speed>.18f && amount<locomotion.speed-.012f && !next.braking) {
        next.braking=true;if(next.stop>=1)next.stop=0;
    }
    if(next.moving && amount<.035f) {
        next.moving=false;next.braking=false;
        if(next.stop>=1)next.stop=0;
    }
    if(amount>locomotion.speed+.012f)next.braking=false;
    next.speed=amount;
    Model::MotionFrame result;
    result.drive=drive;result.turn=turning;result.forward=next.forward;result.side=next.side;
    result.startProgress=next.start;result.stopProgress=next.stop;
    const auto target=FlightMotion::Sample(launchTime,FlightBlend(),descentBlend,landingTime,landingStrength,InAir());
    result.flightPose=PirateLeviathanMotion::Mix(flightAction,target,Response(9.0f,dt));
    const float weight=flight==FlightState::Preparing || InAir()?1.0f:
        (Recovering()?1-PirateLeviathanMotion::Smooth(2.0f,FlightMotion::RecoverySeconds,landingTime):0.0f);
    result.flightWeight=flightActionWeight+(weight-flightActionWeight)*Response(6.0f,dt);
    // Orbit direction is the view into the scene, not the eye's offset from
    // the body. Sine eases back toward neutral behind the shoulders and stays
    // continuous across +/- pi; the neck never snaps from one limit to the other.
    const float relativeLook=std::remainder(orbitYaw+DirectX::XM_PI-yaw,DirectX::XM_2PI);
    const bool follow=OwnsPlayer() && !Dismissing();
    const float yawTarget=follow?.22f*std::sin(relativeLook):0.0f;
    const float pitchTarget=follow?std::clamp((orbitPitch-.14f)*.35f,-.10f,.12f):0.0f;
    result.lookYaw=lookYaw+(yawTarget-lookYaw)*Response(4.0f,dt);
    result.lookPitch=lookPitch+(pitchTarget-lookPitch)*Response(4.0f,dt);
    if(!processingNpc && Nightwatch::Enabled()){
        result.twist=Model::acceptedTwist;
        // A scouting glance stays high. Steering loads all six links.
        const float command=turn*.912f+yawTarget*(1.24f-.906f*std::abs(turn));
        result.twist.Step(command,dt);
    }
    if(Dismissing())result.dismissSeconds=std::min(DismissMotion::Duration,dismissTime+dt);
    return result;
}
inline float NextMotionPhase(const Model::MotionFrame& motion,float dt)
{
    using namespace PirateLeviathanMotion;
    const float fast=Smooth(.35f,.9f,motion.drive);
    float swimHz=(1-fast)/View(Clip::SlowSwim).duration+fast/View(Clip::FastSwim).duration;
    const float back=Smooth(-.2f,.2f,-motion.forward);
    swimHz+=(1/View(Clip::Backstroke).duration-swimHz)*back;
    const float side=std::clamp(std::abs(motion.side)/std::max(.0001f,std::abs(motion.forward)+std::abs(motion.side)),0.0f,1.0f);
    swimHz+=(1/View(Clip::SideRight).duration-swimHz)*side;
    const float pivotTurn=std::abs(motion.turn)*(1-Smooth(.05f,.35f,motion.drive));
    swimHz+=(1/View(Clip::TurnRight).duration-swimHz)*pivotTurn;
    const float activity=std::max(motion.drive,std::abs(motion.turn)*.7f);
    const float blend=Smooth(0,.7f,activity);
    const float hz=(1-blend)/View(Clip::Idle).duration+blend*swimHz;
    return std::remainder(animationPhase+dt*DirectX::XM_2PI*hz,DirectX::XM_2PI);
}

inline void AdvanceRoar(float dt)
{
    ClearInput();velocity={};if(!processingNpc)Beam::Reset();
    const float nextTime=std::min(RoarMotion::Duration,roarTime+dt);
    Model::MotionFrame motion;motion.roarSeconds=nextTime;
    const float phase=NextMotionPhase(motion,dt);
    float actual=filteredSurface;
    if(!SurfaceHeight(Model::root,Model::heading,Model::length,actual))
        {blocked=true;Water::Suspend();LeviathanAudio::Silence();return;}
    const float delta=(actual-filteredSurface)*Response(1.3f,dt);
    const float surface=filteredSurface+std::clamp(delta,-3.0f*dt,3.0f*dt);
    float nextSupportY=supportRootY,contactSupportY=supportRootY;bool ground=false;
    Model::PoseFrame candidate;
    if(!CandidateAt(Model::root,Model::heading,surface,phase,candidate,motion,dt,
        nextSupportY,contactSupportY,ground))
        {blocked=true;Water::Suspend();LeviathanAudio::Silence();return;}
    Commit(candidate);roarTime=nextTime;animationPhase=phase;filteredSurface=surface;
    lookYaw=lookPitch=0;
    supportRootY=nextSupportY;supportReady=true;groundTravel=ground;
    onSupport=candidate.root.y<=contactSupportY+.12f;blocked=false;
    if(onSupport)stamina=std::min(FlightDuration,stamina+dt*FlightDuration/FlightRechargeDuration);
    // The same animated skin touches the water throughout the entrance.
    Water::Observe(dt,false,.75f,0.0f,false,true);
    if(nextTime>=RoarMotion::Duration) {
        roarTime=-1;ClearInput();if(OwnsPlayer())ResetGameKeys();if(!processingNpc)Beam::Reset();LeviathanAudio::ResetRoar();
    }
}

inline void Advance(float frameDt)
{
    CreaturePerformanceTimer observer(CreatureCpuStage::SeaControl);
    if(UiModal() || !g_renderer.hwnd || (!PiratePerformanceSuite::OwnsGameplayInput() && !PiratePrologue::ReviewingForms() && GetForegroundWindow()!=g_renderer.hwnd)) {SuspendInput();return;}
    const float dt=std::clamp(frameDt,0.0f,.1f);
    if(dt<=0)return;
    // Existing splash trajectories age even when a new movement candidate
    // is rejected by terrain. Only accepted poses can emit a new wake.
    Water::Advance(dt);
    if(!processingNpc)BeamCollision::AdvanceTargets(dt);
    if(Roaring()) {AdvanceRoar(dt);if(!processingNpc && !navalForms)UpdateProjectiles(dt);return;}
    if(Dismissing())ClearInput();
    // A rejected horizontal move must NEVER postpone descent or recharge.
    const bool beganInAir=InAir();
    const bool beganPreparing=flight==FlightState::Preparing;
    const float priorLaunch=launchTime,priorLanding=landingTime;
    const bool priorWaterRecovery=waterRecovery;
    const float priorStamina=stamina,priorFlightElapsed=flightElapsed,priorFallElapsed=fallElapsed;
    const float priorSpread=flightSpread,priorPitch=flightPitch,priorDescent=descentBlend;
    const float verticalStep=AdvanceFlightClock(dt);
    const float incomingWaterSpeed=beganInAir?std::max(0.0f,-verticalVelocity):0.0f;
    const float forward=processingNpc?Encounter::drive:float(held[0])-float(held[1]);
    float turn=processingNpc?Encounter::turn:float(held[3])-float(held[2]);
    const float speed=Model::length*(InAir()?.12f:.075f);
    const float aimYaw=std::remainder(orbitYaw+DirectX::XM_PI,DirectX::XM_2PI);
    float yawDelta=turn*.48f*dt;
    if(!processingNpc && (Beam::fireQueued || Beam::phase==Beam::Phase::Firing))
    {
        // The camera remains free; shooting owns the body's forward heading.
        yawDelta=0;turn=0;
    }
    const float nextYaw=std::remainder(Model::heading+yawDelta,DirectX::XM_2PI);
    // Retain acceleration/braking along the body, but A/D never commands a
    // side translation. A turn carries the existing forward speed with it.
    float forwardSpeed=Model::RotateYaw(velocity,-Model::heading).z;
    forwardSpeed+=(forward*speed-forwardSpeed)*Response(forward!=0?3.0f:4.5f,dt);
    velocity=Model::RotateYaw({0,0,std::abs(forwardSpeed)<.05f?0.0f:forwardSpeed},nextYaw);
    if(!processingNpc)Beam::Prepare(dt,nextYaw,aimYaw,orbitPitch);
    auto proposed=Model::Add(Model::root,Model::Mul(velocity,dt));
    proposed.y+=verticalStep;
    LocomotionState nextLocomotion;
    auto motion=MotionAt(velocity,nextYaw,turn,speed,dt,nextLocomotion);
    float phase=NextMotionPhase(motion,dt);
    const auto filtered=[&](float actual) {
        const float delta=(actual-filteredSurface)*Response(1.3f,dt);
        return filteredSurface+std::clamp(delta,-3.0f*dt,3.0f*dt);
    };
    Model::PoseFrame candidate;
    float actual=filteredSurface,newSurface=filteredSurface,supportSurface=filteredSurface;
    float nextSupportY=supportRootY,contactSupportY=supportRootY;
    bool accepted=false,candidateGround=false;
    if(SurfaceHeight(proposed,nextYaw,Model::length,actual)) {
        newSurface=filtered(actual);
        supportSurface=InAir()?actual:newSurface;
        accepted=CandidateAt(proposed,nextYaw,supportSurface,
            phase,candidate,motion,dt,nextSupportY,contactSupportY,candidateGround);
    }
    blocked=!accepted;
    if(!accepted) {
        velocity={};
        // Only invalid support data can reject a move; terrain height itself
        // never blocks it. Keep the last position and continue the flight clock.
        XMFLOAT3 verticalOnly=Model::root;verticalOnly.y+=verticalStep;
        if(SurfaceHeight(verticalOnly,Model::heading,Model::length,actual)) {
            newSurface=filtered(actual);
            supportSurface=InAir()?actual:newSurface;
            motion=MotionAt({},Model::heading,0,speed,dt,nextLocomotion);
            phase=NextMotionPhase(motion,dt);
            accepted=CandidateAt(verticalOnly,Model::heading,supportSurface,
                phase,candidate,motion,dt,nextSupportY,contactSupportY,candidateGround);
        }
    }
    if(!accepted) {
        // Surface action trajectories advance only with a committed root.
        // Otherwise a failed query could skip the slow rise and snap upward
        // on recovery. Already-airborne gravity/stamina continue normally.
        landingTime=priorLanding;waterRecovery=priorWaterRecovery;
        if(beganPreparing) {
            flight=FlightState::Preparing;launchTime=priorLaunch;verticalVelocity=0;
            stamina=priorStamina;flightElapsed=priorFlightElapsed;fallElapsed=priorFallElapsed;
            flightSpread=priorSpread;flightPitch=priorPitch;descentBlend=priorDescent;
        }
        // Existing impact tails must still age when a movement pose is rejected.
        // The normal UpdateProjectiles call below is skipped by this return.
        if(!processingNpc && !navalForms)UpdateMaterialExplosionEffects(dt);
        onSupport=false;if(!processingNpc)Beam::DiscardStep();return;
    }
    Commit(candidate);filteredSurface=newSurface;animationPhase=phase;
    // Neither input, render callbacks nor a rejected support candidate can
    // advance the departure or hide a body that has not actually moved.
    if(Dismissing())dismissTime=motion.dismissSeconds;
    supportRootY=nextSupportY;supportReady=true;
    groundTravel=candidateGround;
    motionDrive=motion.drive;motionTurn=motion.turn;locomotion=nextLocomotion;
    if(!processingNpc)Model::acceptedTwist=motion.twist;
    lookYaw=motion.lookYaw;lookPitch=motion.lookPitch;
    flightAction=motion.flightPose;flightActionWeight=motion.flightWeight;
    onSupport=candidate.root.y<=contactSupportY+.12f;
    const bool waterLanding=beganInAir && onSupport && !groundTravel && verticalVelocity<=0;
    if(InAir() && onSupport && verticalVelocity<=0) {
        landingSpeed=std::min(Model::length*.30f,std::max(Model::length*.04f,incomingWaterSpeed*.85f));
        landingStrength=std::clamp(incomingWaterSpeed/(Model::length*.35f),.25f,1.0f);
        waterRecovery=waterLanding;
        if(!waterRecovery)landingStrength*=.35f;
        // Start at the accepted water plane, avoiding a filtered-height snap.
        filteredSurface=supportSurface;
        flight=FlightState::Ready;verticalVelocity=0;landingTime=0;launchTime=-1;
    } else if((flight==FlightState::Ready || flight==FlightState::Preparing) && !onSupport) {
        // Leaving a terrain edge is a fall, not free unsupported recharge.
        flight=FlightState::Falling;fallElapsed=0;launchTime=landingTime=-1;waterRecovery=false;
    }
    // No recharge on the landing step: its whole time already drained once.
    if(!beganInAir && flight==FlightState::Ready && onSupport)
        stamina=std::min(FlightDuration,stamina+dt*FlightDuration/FlightRechargeDuration);
    // Water still owns real cut-line contact/spray. The old arc percentage is
    // replaced only by ascent/descent intent; actual relative speed gates it.
    Water::Observe(dt,InAir(),verticalVelocity>.1f?.25f:.75f,
        incomingWaterSpeed,waterLanding);
    // An encounter NPC only advances its own motion/water. The ordinary ship
    // world still owns the one projectile/damage/explosion step.
    if(!processingNpc) {Beam::CommitStep();if(!navalForms)UpdateProjectiles(dt);}
    if(Dismissing() && dismissTime>=DismissMotion::Duration) {
        // Recheck the delayed transaction against the live session. Existing
        // death/scene cleanup must never be superseded by an old request.
        if(!RuntimeEnabled() || g_game.flow!=GameFlow::Playing || g_game.playerHealth<=0 ||
            PirateVoyage::runtime.personalDeathPending) {
            dismissTime=-1;ClearInput();ResetGameKeys();return;
        }
        ReturnToShip(); // Resolves saved deck-local position on the CURRENT ship.
        returnRevealTime=0;
        SetWindowTitle();
    }
}

inline float FlightSecondsRemaining() {return std::clamp(stamina,0.0f,FlightDuration);}
inline float StaminaRatio() {return FlightSecondsRemaining()/FlightDuration;}
inline bool FlightAirborne() {return flight==FlightState::Preparing || flight==FlightState::Airborne;}
inline bool FlightFalling() {return flight==FlightState::Falling;}
inline bool FlightRecharging()
{return flight==FlightState::Ready && onSupport && stamina<FlightDuration;}
inline const char* StatusText()
{
    if(!transformed)return blocked?"TRANSFORM UNAVAILABLE - TRY AGAIN":"CAPTAIN FORM - G: TRANSFORM";
    if(flight==FlightState::Preparing)return "LEVIATHAN - TAKEOFF";
    if(Recovering())return "LEVIATHAN - TOUCHDOWN RECOVERY";
    if(InAir() && verticalVelocity>0)return "LEVIATHAN - BREACH";
    if(Gliding())return "LEVIATHAN - GLIDING";
    if(FlightFalling())return "LEVIATHAN - FALLING";
    if(blocked)return "GROUND SUPPORT UNAVAILABLE";
    if(FlightRecharging())return "LEVIATHAN - GLIDE STAMINA RECHARGING";
    if(groundTravel)return "LEVIATHAN - GROUND TRAVEL";
    return "LEVIATHAN - SURFACE SWIMMING";
}

inline void UpdateCamera(float frameDt)
{
    if(!OwnsPlayer() || !Model::ready)return;
    auto& camera=PirateGraphics::flyCamera;
    camera.enabled=camera.initialized=true;camera.speed=0;
    if(UiModal() || !g_renderer.hwnd || (!PiratePerformanceSuite::OwnsGameplayInput() && !PiratePrologue::ReviewingForms() && GetForegroundWindow()!=g_renderer.hwnd)) {
        if(cameraReady && camera.seedReady)camera.pose=camera.seed;
        SuspendInput();return;
    }
    const float dt=std::clamp(frameDt,0.0f,.1f);
    // Gameplay WM_MOUSEMOVE owns the orbit, exactly as on the ship. Keep the
    // observer's raw-input/right-drag path idle so it cannot apply it twice.
    camera.look=false;camera.rawX=camera.rawY=0;
    const float length=Model::length;
    const auto right=Model::RotateYaw({1,0,0},orbitYaw+DirectX::XM_PI);
    const auto aimTarget=Model::Add(Beam::MouthPosition(),
        Model::Add(Model::Mul(right,length*.12f),{0,length*.065f,0}));
    // headPosition is the crown tip; frame the face between it and the
    // real mouth anchor, using the committed head pose rather than the torso.
    const auto headTarget=Lerp(Beam::MouthPosition(),Model::headPosition,.35f);
    const auto target=Lerp(headTarget,aimTarget,Beam::aimBlend);
    if(!cameraReady)cameraFocus=target;
    else cameraFocus=Lerp(cameraFocus,target,Response(6.0f,dt));
    const float entryScale=Roaring()?TransitionFx::EntryOrbitScale(roarTime):1.0f;
    const float distance=length*orbitDistance*std::max(orbitZoom, CameraNearestOrbit)*(1-Beam::aimBlend*.28f)*entryScale;
    const float horizontal=distance*std::cos(orbitPitch);
    // Smooth only the followed centre. Interpolating eye positions across a
    // large orbit would cut through the body instead of travelling around it.
    XMFLOAT3 eye=Model::Add(cameraFocus,{std::sin(orbitYaw)*horizontal,
        std::sin(orbitPitch)*distance,std::cos(orbitYaw)*horizontal});
    // Surface viewing stays above water even at the lowest orbit elevation.
    const float water=Contacts::AmbientHeight(eye);
    if(std::isfinite(water))eye.y=std::max(eye.y,water+4.0f);
    // Free orbit follows the damped head centre in both position and look
    // direction. Full beam aim retains its existing exact shoulder target.
    const auto lookTarget=Lerp(cameraFocus,target,Beam::aimBlend);
    const auto direction=Model::Unit(Model::Sub(lookTarget,eye));
    camera.pose.position={eye.x,eye.y,eye.z};
    camera.pose.yaw=std::atan2(direction.x,direction.z);
    camera.pose.pitch=std::clamp(std::asin(std::clamp(direction.y,-1.0f,1.0f)),-1.50f,1.50f);
    camera.pose.fov=PirateCameraZoom::OrbitFov(62.0f-Beam::aimBlend*7.0f, orbitZoom, CameraNearestOrbit);
    camera.seed=camera.pose;camera.seedReady=true;cameraReady=true;
    // Keep orbit, terrain, water contact and beam aim on the unshaken baseline.
    if(Roaring() && !blocked) {
        const auto fx=RoarScreenFx::Sample(roarTime);
        camera.pose.yaw+=fx.yawRadians;
        camera.pose.pitch=std::clamp(camera.pose.pitch+fx.pitchRadians,-1.50f,1.50f);
        camera.pose.fov+=fx.fovDegrees;
    }
    if(Beam::PulseFiring() && Beam::pathValid && Beam::pulseResolved) {
        // Short cannon-like release kick, presentation only: the stored camera
        // seed, head lock, aim direction and committed beam path remain stable.
        const float kick=1-Beam::Ease(Beam::PulseVisualAge()/.13f);
        const float power=std::clamp(Beam::shotCharge,0.0f,1.0f);
        camera.pose.pitch=std::clamp(camera.pose.pitch-kick*(.003f+.007f*power),-1.50f,1.50f);
        camera.pose.fov+=kick*(.85f+1.85f*power);
    }
    viewPosition=eye;viewReady=true;
}
}

void ToggleColossusTestTransformation()
{
    using namespace PirateColossusTest;
    Control::RecordTransformationDecision("request");
    if(!RuntimeEnabled() || processingNpc || Control::Modal()) {
        Control::RecordTransformationDecision("reject_toggle_gate");
        if(!RuntimeEnabled()) LogMessage(L"当前场景尚未启用巨像变身。");
        else if(Control::Roaring()) LogMessage(L"变身登场动画尚未结束，请稍候。");
        else if(Control::Dismissing() || Control::returnRevealTime>=0) LogMessage(L"返回船上的动画尚未结束，请稍候。");
        else if(g_game.flow!=GameFlow::Playing) LogMessage(L"当前尚未进入游戏，暂不能变身。");
        else if(g_game.arrivalTransitionActive) LogMessage(L"到港过渡尚未结束，暂不能变身。");
        else if(g_game.pauseMenuOpen) LogMessage(L"请先关闭暂停菜单，再按 G 变身。");
        else if(g_game.debugPanelOpen) LogMessage(L"请先关闭调试面板，再按 G 变身。");
        else if(g_game.narrative.open) LogMessage(L"请先结束对话，再按 G 变身。");
        else if(g_game.questBoard.open) LogMessage(L"请先关闭任务板，再按 G 变身。");
        else if(g_game.inventoryOpen) LogMessage(L"请先关闭背包，再按 G 变身。");
        else if(g_game.shopOpen) LogMessage(L"请先关闭商店，再按 G 变身。");
        else if(g_game.lootContainerOpen) LogMessage(L"请先关闭拾取界面，再按 G 变身。");
        else if(g_game.saveMenuOpen) LogMessage(L"请先关闭存档菜单，再按 G 变身。");
        else if(g_cabinMenu.open) LogMessage(L"请先离开船舱菜单，再按 G 变身。");
        else if(PirateGraphics::workbench.open) LogMessage(L"请先关闭开发工作台，再按 G 变身。");
        return;
    }
    if(PirateColossusTest::transformed)PirateColossusTest::Control::RequestDismiss();
    else PirateColossusTest::Control::Enter();
}
void CycleColossusTestCamera()
{
    if(!PirateColossusTest::OwnsPlayer())return;
    auto& index=PirateColossusTest::Model::cameraIndex;index=(index+1)%3;
    PirateColossusTest::Control::PresetCamera();
}
void ToggleColossusTestScale()
{
    using namespace PirateColossusTest;
    if(!RuntimeEnabled() || processingNpc || !Model::ready)return;
    if(Beam::Aiming() || Control::Roaring() || Control::Dismissing())return;
    if(transformed && (Control::flight!=Control::FlightState::Ready || Control::Recovering() ||
        Model::Dot(Control::velocity,Control::velocity)>.0625f))return;
    const int next=1-Model::lengthIndex;
    if(transformed) {
        Model::PoseFrame candidate;float surface=0;
        if(!Control::SurfaceHeight(Model::root,Model::heading,Model::Lengths[next],surface) ||
            !Control::FloatingPose(Model::root,Model::heading,Model::Lengths[next],Control::animationPhase,surface,candidate))
            {Control::blocked=true;return;}
        Water::DetachBody();Control::Commit(candidate);Control::filteredSurface=surface;Control::cameraReady=false;
        Control::supportRootY=candidate.root.y;Control::supportReady=Control::onSupport=true;
        Control::groundTravel=candidate.root.y>Model::FloatingRootY(surface,Model::length)+.5f;
    }
    Model::lengthIndex=next;
}

bool HandleColossusTestInput(HWND hwnd,UINT message,WPARAM key,LPARAM flags)
{
    using namespace PirateColossusTest;
    // This adapter is called for every window message, including WM_SETTEXT
    // and paint notifications. A suite owns its gameplay commands internally;
    // an unrelated foreground window must not cancel its held beam charge.
    // Window lifetime/cancellation and raw foreground evidence stay in the
    // outer WindowProc; normal interactive input retains all existing gates.
    if(PiratePerformanceSuite::OwnsGameplayInput())return false;
    if(RuntimeEnabled() && Encounter::Active() && !PirateControlledCreature::OwnsPlayer()) {
        if(message==WM_KILLFOCUS || message==WM_CANCELMODE || (message==WM_ACTIVATEAPP&&!key))
            Encounter::Suspend();
        if(message==WM_KEYDOWN && (key==VK_ESCAPE || key==VK_F1))Encounter::Suspend();
        const bool hotkey=key==VK_F6 || key==VK_F7 || key==VK_F8;
        if(hotkey && (message==WM_KEYDOWN || message==WM_KEYUP) &&
            !Control::UiModal() && GetForegroundWindow()==hwnd) {
            if(message==WM_KEYDOWN && !(static_cast<uintptr_t>(flags)&(uintptr_t{1}<<30u))) {
                if(key==VK_F6)Encounter::wander=!Encounter::wander;
                else if(key==VK_F7)Encounter::repeatJump=!Encounter::repeatJump;
                else Encounter::repeatRoar=!Encounter::repeatRoar;
            }
            return true;
        }
        return false; // Ship WASD, mouse orbit, helm and combat keep ownership.
    }
    if(!RuntimeEnabled() || PirateSkyRavager::OwnsPlayer())return false;
    const int slot=Control::KeySlot(key);
    if(message==WM_KILLFOCUS || message==WM_CANCELMODE || (message==WM_ACTIVATEAPP&&!key))Control::SuspendInput();
    if(transformed && message==WM_CAPTURECHANGED) {
        Beam::Cancel();
        LeviathanAudio::Silence();
        PirateGraphics::flyCamera.look=false;PirateGraphics::flyCamera.rawX=PirateGraphics::flyCamera.rawY=0;
        if(g_game.mouseCaptured && GetCapture()!=hwnd) {
            Control::ClearInput();ForgetLostGameplayMouseCapture();
        }
    }
    if((message==WM_KEYUP || message==WM_SYSKEYUP) && slot>=0)Control::held[static_cast<std::size_t>(slot)]=false;
    // The isolated attract-mode pilot owns its simulated inputs, even
    // when window messages arrive on the background validation desktop.
    if(PiratePrologue::ReviewingForms() && !PiratePrologue::ReviewingInput() && GetForegroundWindow()!=hwnd)return false;
    if(Control::UiModal() || (!PiratePrologue::ReviewingInput() && GetForegroundWindow()!=hwnd)) {
        if(transformed)Control::SuspendInput();else Control::ClearInput();return false;
    }
    const bool repeat=(static_cast<uintptr_t>(flags)&(uintptr_t{1}<<30u))!=0;
    if(Control::Roaring() || Control::Dismissing() || PiratePrologue::Introducing() || (PiratePrologue::Active() && PiratePrologue::story.returnBegan)) {
        const bool actionKey=(message==WM_KEYDOWN || message==WM_KEYUP ||
            message==WM_SYSKEYDOWN || message==WM_SYSKEYUP) &&
            (slot>=0 || key=='Q' || key=='E' || key=='G' || key==VK_F8);
        const bool attack=message==WM_LBUTTONDOWN || message==WM_LBUTTONUP ||
            message==WM_RBUTTONDOWN || message==WM_RBUTTONUP;
        if(actionKey || attack) {
            // A focus-return click restores the free camera without becoming
            // a queued attack when the entrance gives control back.
            if(!PiratePrologue::ReviewingInput() && (message==WM_LBUTTONDOWN || message==WM_RBUTTONDOWN) &&
                (!g_game.mouseCaptured || GetCapture()!=hwnd))CaptureMouse(hwnd,true);
            Control::ClearInput();
            if(Control::Roaring())Beam::Reset();else Beam::Cancel();
            return true;
        }
    }
    if(message==WM_KEYDOWN) {
        if(key==VK_ESCAPE || key==VK_F1)Control::SuspendInput();
        if(key==VK_F6 || key==VK_F7 || key==VK_F8) {
            if(!repeat) {
                if(key==VK_F6) {inspectSeabed=!inspectSeabed;g_renderer.cloudHistoryValid=false;}
                else if(key==VK_F7)CycleColossusTestCamera();else ToggleColossusTestScale();
            }
            return true;
        }
        if(transformed && slot>=0) {
            if(!repeat) {
                Control::held[static_cast<std::size_t>(slot)]=true;
                if(key==VK_SPACE)Control::RequestFlight();
            }
            return true;
        }
    }
    if(!transformed)return false;
    if(message==WM_MOUSEMOVE) {
        if(g_game.mouseCaptured && GetCapture()==hwnd && !MouseMovePredatesCapture()) {
            POINT current{GET_X_LPARAM(flags),GET_Y_LPARAM(flags)};
            ClientToScreen(hwnd,&current);
            const float sensitivity=std::clamp(g_game.mouseSensitivity,.45f,2.0f);
            const float dx=float(current.x-g_game.lastMouse.x)*sensitivity;
            const float dy=float(current.y-g_game.lastMouse.y)*sensitivity;
            Control::orbitYaw=std::remainder(Control::orbitYaw+dx*.0025f,DirectX::XM_2PI);
            Control::orbitPitch=std::clamp(Control::orbitPitch+dy*.0025f,-.32f,1.40f);
            RECT rect{};GetClientRect(hwnd,&rect);
            POINT center{(rect.right-rect.left)/2,(rect.bottom-rect.top)/2};
            ClientToScreen(hwnd,&center);SetCursorPos(center.x,center.y);g_game.lastMouse=center;
        }
        return true;
    }
    if(!PiratePrologue::ReviewingInput() && (message==WM_LBUTTONDOWN || message==WM_RBUTTONDOWN) &&
        (!g_game.mouseCaptured || GetCapture()!=hwnd)){CaptureMouse(hwnd,true);return true;}
    if(message==WM_RBUTTONDOWN){Beam::Begin();return true;}
    if(message==WM_RBUTTONUP){Beam::Release();return true;}
    if(message==WM_LBUTTONDOWN)
    {
        Beam::Fire(Model::world[static_cast<std::size_t>(Model::Part::Head)]);return true;
    }
    if(message==WM_MOUSEWHEEL) {
        const float steps=float(static_cast<short>(HIWORD(key)))/float(WHEEL_DELTA);
        Control::orbitZoom=PirateCameraZoom::WheelScale(Control::orbitZoom, steps, Control::CameraNearestOrbit*.65f, 2.0f);
        return true;
    }
    if(message==WM_KEYDOWN || message==WM_KEYUP)return key!=VK_ESCAPE && key!=VK_F1 && key!=VK_F2;
    return message==WM_LBUTTONDOWN || message==WM_LBUTTONUP;
}

void UpdateColossusCamera(float dt) {PirateColossusTest::Control::UpdateCamera(dt);}
void AdvanceColossusResidualWater(float dt)
{
    using namespace PirateColossusTest;
    // The normal simulation branch calls this after its one shared wave step.
    // The transformed branch has already returned and owns its original call.
    if(!RuntimeEnabled() || OwnsPlayer() || Control::UiModal() || !g_renderer.hwnd ||
        (!PiratePerformanceSuite::OwnsGameplayInput() && !PiratePrologue::ReviewingForms() && GetForegroundWindow()!=g_renderer.hwnd) || !std::isfinite(dt) || dt<=0)return;
    const float step=std::min(dt,.1f);
    Water::Advance(step);
    // ReturnToShip has already released the creature controller. This clock
    // belongs to the ordinary world branch, so the short reveal cannot stick.
    if(Control::returnRevealTime>=0) {
        Control::returnRevealTime+=step;
        if(Control::returnRevealTime>=TransitionFx::ReturnCoverDuration)Control::returnRevealTime=-1;
    }
}
void UpdateColossusPlayerAudio(float dt)
{
    using namespace PirateColossusTest;
    if(OwnsPlayer()&&!Control::UiModal()&&g_renderer.hwnd&&(PiratePerformanceSuite::OwnsGameplayInput()||GetForegroundWindow()==g_renderer.hwnd)&&
        (!Beam::Aiming()||Beam::pathValid)) {
        if(Control::Roaring()) {
            if(!Control::blocked)LeviathanAudio::UpdateRoar(dt,Control::roarTime);
            else LeviathanAudio::Silence();
        } else LeviathanAudio::Update(dt,Beam::phase==Beam::Phase::Charging,
            Beam::phase==Beam::Phase::Firing&&Beam::fireStep>0,Beam::charge,
            Beam::shotRadius/Beam::BeamRadius,Beam::releaseId,Beam::shotMode==Beam::FireMode::Sustained);
    } else LeviathanAudio::Silence();
}

void UpdateColossusControlledWorld(float dt)
{
    CreaturePerformanceTimer observer(CreatureCpuStage::SeaWorld);
    StopShipMotion();g_game.playerMoving=false;
    // Advance the one history before support: boat and rendered wave use the
    // same time. New creature packets emitted below start at zero amplitude.
    ShipWake::Advance(dt);
    BeginShipWaterFrameCache();UpdateShipBuoyancy(dt);UpdateShipWaterInteraction(dt);
    SwimmerWater::Advance(dt);UpdateShipSprayParticles(dt);
    UpdateBowImpactEvents(dt);UpdateSideImpactEvents(dt);EmitShipWaterResponse(dt);
    g_game.captainPosition=CaptainWorldPositionFromShipLocal();g_game.captainY=g_game.captainPosition.y;
    AdvanceColossusTestUnits(dt);
    PirateColossusTest::Control::Advance(dt);
    AdvanceSkyRavagerResidualWater(dt);
    UpdateColossusPlayerAudio(dt);
}
