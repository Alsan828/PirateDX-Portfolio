#pragma once

// Explicit no-save lab controller. A step has one fixed world-space support
// frame and one moving foot; model pose and step time commit together.
namespace PirateColossusTest::Control
{
using Frame=PirateColossusFootSupport::Frame;
inline constexpr float StepSeconds=1.10f;
inline bool stepping=false,rewinding=false,blocked=false,hardStop=false;
inline float phase=0;
inline int half=0,leadSide=0,lastCommand=0;
inline std::array<bool,6> held{}; // W,S,A,D,Q,E; physical message edges, not game keys.
inline XMFLOAT3 savedCaptainLocal{};
inline bool savedSteering=true,savedFirstPerson=true,savedViewmodel=true;
inline float normalNear=.05f,normalFar=1200,normalSpeed=12;

struct StepPlan
{
    std::array<Frame,2> startFeet{},targetFeet{};
    XMFLOAT3 startRoot{},endRoot{};
    float startYaw=0,yawDelta=0,height=960;
    int first=0;
};
inline StepPlan plan;

inline float Smooth(float t) { return t*t*(3.0f-2.0f*t); }
inline XMFLOAT3 Lerp(const XMFLOAT3& a,const XMFLOAT3& b,float t)
{ return Model::Add(a,Model::Mul(Model::Sub(b,a),t)); }
inline float AngleDelta(float a,float b)
{ return std::remainder(b-a,DirectX::XM_2PI); }

inline bool Modal()
{
    return g_game.flow!=GameFlow::Playing || g_game.pauseMenuOpen || g_game.debugPanelOpen ||
        g_game.narrative.open || g_game.questBoard.open || g_game.inventoryOpen ||
        g_game.shopOpen || g_game.lootContainerOpen || g_game.saveMenuOpen ||
        g_cabinMenu.open || PirateGraphics::workbench.open || g_game.arrivalTransitionActive;
}

inline void ClearInput() { held.fill(false); }
inline void SuspendInput()
{
    ClearInput();PirateGraphics::flyCamera.look=false;
    PirateGraphics::flyCamera.rawX=PirateGraphics::flyCamera.rawY=0;
}

inline void InterruptCaptainActions()
{
    ClearPlayerMeleeAction();ClearPlayerItemUseAction();ClearPlayerThrowAction();
    EndPlayerRangedAim();EndPlayerGuard();StopPlayerHullRepair();
    StopPlayerPlanarMovement();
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
inline int KeySlot(WPARAM key)
{
    switch(key) {case 'W':return 0;case 'S':return 1;case 'A':return 2;
        case 'D':return 3;case 'Q':return 4;case 'E':return 5;default:return -1;}
}
inline int Command()
{
    int bits=0;
    for(std::size_t i=0;i<held.size();++i)if(held[i])bits|=1<<i;
    return bits;
}

inline void ClearStep()
{
    stepping=rewinding=blocked=hardStop=false;phase=0;half=0;lastCommand=0;plan={};
    ClearInput();
}

inline void PresetCamera()
{
    Model::ApplyCamera();
    // Input belongs to the giant, while the existing raw-mouse observer
    // supplies only rotation. It must never translate independently on WASD.
    PirateGraphics::flyCamera.speed=0;
}

inline void FollowCamera(const XMFLOAT3& oldPelvis)
{
    auto& camera=PirateGraphics::flyCamera;
    const auto delta=Model::Sub(Model::pelvis,oldPelvis);
    if(Model::cameraIndex==3)
        camera.pose.position={g_game.shipPosition.x,g_game.shipPosition.y+8.0f,g_game.shipPosition.z-8.0f};
    else
        for(std::size_t axis=0;axis<3;++axis)
            camera.pose.position[axis]+=(axis==0?delta.x:axis==1?delta.y:delta.z);
    camera.enabled=true;camera.initialized=true;camera.speed=0;
    // Do not clear mouse deltas, game input, or cloud history during following.
}

inline void Initialize()
{
    transformed=false;ClearStep();leadSide=0;
    // Put the helm captain (not the vessel origin) above the known safe bed.
    const auto captain=CaptainWorldPositionFromShipLocal();
    g_game.shipPosition.x+=Model::pelvis.x-captain.x;
    g_game.shipPosition.z+=Model::pelvis.z-captain.z;
    g_game.captainPosition=CaptainWorldPositionFromShipLocal();
    g_game.captainY=g_game.captainPosition.y;
    SyncShipGridFromWorldPosition();StopShipMotion();
    PirateGraphics::flyCamera.enabled=false;PirateGraphics::flyCamera.look=false;
    PirateGraphics::flyCamera.initialized=false;PirateGraphics::flyCamera.seedReady=false;
    inspectSeabed=false;
}

inline void ReturnToShip()
{
    if(!transformed)return;
    transformed=false;ClearStep();
    InterruptCaptainActions();
    g_game.captainLocal=savedCaptainLocal;
    g_game.mode=savedSteering?PlayerMode::ShipSteering:PlayerMode::DeckWalk;
    g_game.scene=SceneKind::WorldMap;
    g_game.shipArea=ShipArea::Deck;g_game.landedIslandIndex=g_game.activeWorldIslandIndex=-1;
    g_game.captainPosition=CaptainWorldPositionFromShipLocal();
    g_game.captainY=g_game.captainPosition.y;g_game.playerMoving=false;
    g_game.firstPerson=savedFirstPerson;
    PirateGraphics::showcase.viewmodel=savedViewmodel;
    g_game.cameraDesiredInitialized=false;g_game.playerThirdPersonCameraValid=false;
    PirateGraphics::flyCamera.enabled=false;PirateGraphics::flyCamera.look=false;
    PirateGraphics::flyCamera.seedReady=false;
    PirateGraphics::flyCamera.rawX=PirateGraphics::flyCamera.rawY=0;
    PirateGraphics::flyCamera.nearClip=normalNear;PirateGraphics::flyCamera.farClip=normalFar;
    PirateGraphics::flyCamera.speed=normalSpeed;
    PirateGraphics::returnGameplayInputRequested=true;
    inspectSeabed=false;StopShipMotion();ResetGameKeys();
    g_renderer.cloudHistoryValid=false;
}

inline void Enter()
{
    if(!active || transformed || !Model::ready || Modal() || g_game.playerHealth<=0 ||
        PirateVoyage::runtime.personalDeathPending)return;
    const float yaw=g_game.mode==PlayerMode::ShipSteering?g_game.shipYaw:g_game.captainYaw;
    const XMFLOAT2 center{g_game.captainPosition.x,g_game.captainPosition.z};
    if(!Model::StandingAt(center,Model::Heights[Model::heightIndex],yaw)) {
        blocked=true;
        LogMessage(L"Colossus transformation blocked: both full soles need supported deep seabed here.");
        return;
    }
    savedSteering=g_game.mode==PlayerMode::ShipSteering;
    savedCaptainLocal=(savedSteering || CaptainHasOwnShipDeckSupport())?
        g_game.captainLocal:ShipHelmLocalPosition();
    savedFirstPerson=g_game.firstPerson;savedViewmodel=PirateGraphics::showcase.viewmodel;
    normalNear=PirateGraphics::flyCamera.nearClip;normalFar=PirateGraphics::flyCamera.farClip;
    normalSpeed=PirateGraphics::flyCamera.speed;
    ClearStep();transformed=true;StopShipMotion();
    InterruptCaptainActions();
    ResetGameKeys();PirateGraphics::showcase.viewmodel=false;
    Model::cameraIndex=0;PresetCamera();
}

inline bool Sample(const StepPlan& p,int stepHalf,float t,
    std::array<Frame,2>& outputFeet,XMFLOAT3& root,float& yaw)
{
    outputFeet=p.startFeet;
    if(stepHalf==1)outputFeet[static_cast<std::size_t>(p.first)]=p.targetFeet[static_cast<std::size_t>(p.first)];
    const int swing=stepHalf==0?p.first:1-p.first;
    const auto side=static_cast<std::size_t>(swing);
    const auto& from=p.startFeet[side];const auto& to=p.targetFeet[side];
    const float s=Smooth(t);
    const float progress=(float(stepHalf)+s)*.5f;
    root=Lerp(p.startRoot,p.endRoot,progress);yaw=p.startYaw+p.yawDelta*progress;
    if(t<=0)outputFeet[side]=from;
    else if(t>=1)outputFeet[side]=to;
    else {
        const auto center=Lerp(from.origin,to.origin,s);
        const float fromYaw=std::atan2(from.forward.x,from.forward.z);
        const float toYaw=std::atan2(to.forward.x,to.forward.z);
        Frame ground;
        if(!Model::ResolveFoot({center.x,center.z},p.height,fromYaw+AngleDelta(fromYaw,toYaw)*s,ground))return false;
        const float arc=std::sin(DirectX::XM_PI*t);
        const float lift=arc*arc*p.height*.025f;
        ground.origin.y+=lift;ground.minClearance+=lift;ground.maxGap+=lift;
        outputFeet[side]=ground;
    }
    return true;
}

inline bool PlanStep(float localX,float localZ,float turn)
{
    for(const float reduction:{1.0f,.5f,.25f})
    {
        StepPlan candidate;
        candidate.startFeet=Model::feet;candidate.startRoot=Model::pelvis;
        candidate.height=Model::height;candidate.startYaw=Model::heading;candidate.first=leadSide;
        candidate.yawDelta=turn*DirectX::XMConvertToRadians(8.0f)*reduction;
        const auto delta=Model::RotateYaw({localX*candidate.height*.05f*reduction,0,
            localZ*candidate.height*.05f*reduction},candidate.startYaw);
        candidate.endRoot=Model::Add(candidate.startRoot,delta);
        const float endYaw=candidate.startYaw+candidate.yawDelta;
        bool valid=true;
        for(std::size_t side=0;side<2;++side) {
            const auto offset=Model::RotateYaw(Model::Mul(PirateColossusBaseModel::kFootOffsets[side],candidate.height),endYaw);
            if(!Model::ResolveFoot({candidate.endRoot.x+offset.x,candidate.endRoot.z+offset.z},
                candidate.height,endYaw,candidate.targetFeet[side])) {valid=false;break;}
        }
        // This is runtime path planning, not an automated gameplay fixture.
        // The terrain is immutable for the whole accepted pair of steps.
        for(int segment=0;segment<2 && valid;++segment)
            for(int sample=0;sample<=24;++sample) {
                std::array<Frame,2> sampleFeet;XMFLOAT3 sampleRoot;float sampleYaw=0;
                if(!Sample(candidate,segment,float(sample)/24.0f,sampleFeet,sampleRoot,sampleYaw) ||
                    !Model::SolvePose(sampleFeet,sampleRoot,candidate.height,sampleYaw,false)) {valid=false;break;}
            }
        if(valid) {plan=candidate;stepping=true;rewinding=hardStop=blocked=false;half=0;phase=0;return true;}
    }
    blocked=true;return false;
}

inline void AdvanceStep(float dt)
{
    if(hardStop)return;
    const float increment=std::clamp(dt,0.0f,.05f)/StepSeconds;
    if(increment<=0)return;
    bool accepted=false;
    for(int retry=0;retry<5;++retry) {
        const float next=std::clamp(phase+(rewinding?-1.0f:1.0f)*increment/float(1<<retry),0.0f,1.0f);
        std::array<Frame,2> nextFeet;XMFLOAT3 nextRoot;float nextYaw=0;
        if(Sample(plan,half,next,nextFeet,nextRoot,nextYaw) &&
            Model::SolvePose(nextFeet,nextRoot,plan.height,nextYaw)) {
            phase=next;accepted=true;break;
        }
    }
    if(!accepted) {
        blocked=true;
        if(rewinding)hardStop=true;
        else rewinding=true;
        return; // Preserve last valid pose AND phase; never snap either foot.
    }
    if(rewinding && phase<=0) {
        if(half==1) {half=0;phase=1;}
        else {stepping=rewinding=false;phase=0;blocked=true;}
    } else if(!rewinding && phase>=1) {
        if(half==0) {half=1;phase=0;}
        else {stepping=false;phase=0;leadSide=1-leadSide;}
    }
}

inline void Advance(float dt)
{
    if(Modal() || !g_renderer.hwnd || GetForegroundWindow()!=g_renderer.hwnd) {SuspendInput();return;}
    const auto oldPelvis=Model::pelvis;
    const int command=Command();
    if(!stepping) {
        float x=float(held[3])-float(held[2]),z=float(held[0])-float(held[1]);
        const float turn=float(held[5])-float(held[4]);
        const float length=std::hypot(x,z);
        if(length>1) {x/=length;z/=length;}
        if(length>0 || turn!=0) {
            if(!blocked || command!=lastCommand)PlanStep(x,z,turn);
        } else blocked=false;
        lastCommand=command;
    }
    if(stepping)AdvanceStep(dt);
    FollowCamera(oldPelvis);
}

inline int SupportCount()
{ return !transformed?0:stepping && phase>0 && phase<1?1:2; }
inline float SupportGap()
{
    if(!transformed)return 0;
    if(SupportCount()==2)return std::max(Model::feet[0].maxGap,Model::feet[1].maxGap);
    const int swing=half==0?plan.first:1-plan.first;
    return Model::feet[static_cast<std::size_t>(1-swing)].maxGap;
}
inline const char* StatusText()
{
    if(!transformed)return blocked?"TRANSFORM BLOCKED - MOVE SHIP INTO DEEP WATER":"CAPTAIN FORM - G: TRANSFORM";
    if(rewinding)return "COLOSSUS RETURNING TO SAFE FOOTING";
    if(blocked)return "NO SAFE STEP - CHANGE DIRECTION OR G: SHIP";
    if(stepping)return "COLOSSUS WALKING - PLANTED FOOT LOCKED";
    return "COLOSSUS FORM - G: RETURN TO SHIP";
}
}

void ToggleColossusTestTransformation()
{
    if(!PirateColossusTest::active || PirateColossusTest::Control::Modal())return;
    if(PirateColossusTest::transformed)PirateColossusTest::Control::ReturnToShip();
    else PirateColossusTest::Control::Enter();
}

void CycleColossusTestCamera()
{
    if(!PirateColossusTest::OwnsPlayer())return;
    auto& index=PirateColossusTest::Model::cameraIndex;index=(index+1)%4;
    PirateColossusTest::Control::PresetCamera();
}

void ToggleColossusTestScale()
{
    using namespace PirateColossusTest;
    if(!active || !Model::ready || Control::stepping)return;
    const int next=1-Model::heightIndex;
    if(transformed && !Model::StandingAt({Model::pelvis.x,Model::pelvis.z},Model::Heights[next],Model::heading)) {
        Control::blocked=true;return;
    }
    Model::heightIndex=next;
    if(transformed)Control::PresetCamera();
}

bool HandleColossusTestInput(HWND hwnd,UINT message,WPARAM key,LPARAM flags)
{
    using namespace PirateColossusTest;
    if(!active)return false;
    const int slot=Control::KeySlot(key);
    if(message==WM_KILLFOCUS || message==WM_CANCELMODE ||
        (message==WM_ACTIVATEAPP&&!key))Control::SuspendInput();
    if(transformed && message==WM_CAPTURECHANGED) {
        PirateGraphics::flyCamera.look=false;
        PirateGraphics::flyCamera.rawX=PirateGraphics::flyCamera.rawY=0;
    }
    if(transformed && message==WM_RBUTTONUP) {
        const bool wasObserving=PirateGraphics::flyCamera.look;
        PirateGraphics::flyCamera.look=false;
        PirateGraphics::flyCamera.rawX=PirateGraphics::flyCamera.rawY=0;
        if(wasObserving && GetCapture()==hwnd)ReleaseCapture();
        // Let a modal UI receive its matching release; its pointer capture
        // does not belong to the observer after observation was suspended.
        if(!Control::Modal())return true;
    }
    if(message==WM_KEYUP && slot>=0)Control::held[static_cast<std::size_t>(slot)]=false;
    if(Control::Modal() || GetForegroundWindow()!=hwnd) {
        if(transformed)Control::SuspendInput();else Control::ClearInput();
        return false;
    }
    const bool repeat=(static_cast<uintptr_t>(flags)&(uintptr_t{1}<<30u))!=0;
    if(message==WM_KEYDOWN) {
        if(key==VK_ESCAPE || key==VK_F1)Control::SuspendInput();
        if(key=='G') {if(!repeat)ToggleColossusTestTransformation();return true;}
        if(key==VK_F6 || key==VK_F7 || key==VK_F8) {
            if(!repeat) {
                if(key==VK_F6) {inspectSeabed=!inspectSeabed;g_renderer.cloudHistoryValid=false;}
                else if(key==VK_F7)CycleColossusTestCamera();
                else ToggleColossusTestScale();
            }
            return true;
        }
        if(transformed && slot>=0) {
            if(!repeat)Control::held[static_cast<std::size_t>(slot)]=true;
            return true;
        }
    }
    if(!transformed)return false;
    if(message==WM_KEYDOWN || message==WM_KEYUP)
        return key!=VK_ESCAPE && key!=VK_F1 && key!=VK_F2;
    return message==WM_LBUTTONDOWN || message==WM_LBUTTONUP || message==WM_MOUSEWHEEL;
}

void UpdateColossusControlledWorld(float dt)
{
    using namespace PirateColossusTest;
    // Keep the original ocean and stationary reference vessel alive while
    // excluding all ordinary captain locomotion, survival and combat updates.
    StopShipMotion();g_game.playerMoving=false;
    BeginShipWaterFrameCache();UpdateShipBuoyancy(dt);
    UpdateShipWaterInteraction(dt);ShipWake::Advance(dt);SwimmerWater::Advance(dt);
    UpdateShipSprayParticles(dt);UpdateBowImpactEvents(dt);UpdateSideImpactEvents(dt);
    EmitShipWaterResponse(dt);
    g_game.captainPosition=CaptainWorldPositionFromShipLocal();
    g_game.captainY=g_game.captainPosition.y;
    UpdateFollowCamera(dt);
    Control::Advance(dt);
}
