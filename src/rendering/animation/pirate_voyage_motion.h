#pragma once

// Last-mile presentation for the 29-node rigid captain. The original clips
// remain the source for grip transforms, action markers and combat timing.
namespace VoyageMotion
{
using Id=CubeRigNodeId;
constexpr float unit=.66f*kCaptainVisualScale;
constexpr float sole=.085f+.03f/.66f;
inline float Ease(float x) { return CharacterPoseFade(x); }
inline float Cycle(float x) { return x-std::floor(x); }
struct Travel {
    XMFLOAT3 at{};
    float stamp=-1,phase=0,speed=0,turn=0,yaw=0,grade=0;
    float lateral=0,forward=1;
    PlayerMode mode=PlayerMode::IslandWalk;
};
inline Travel travel;
inline void Set(CubeRigPose& p,Id node,float rx,float ry=0,float rz=0) {
    XMStoreFloat4(&p.rotations[size_t(node)],XMQuaternionRotationRollPitchYaw(rx,ry,rz));
}
inline void Add(CubeRigPose& p,Id node,float rx,float ry=0,float rz=0) {
    auto& r=p.rotations[size_t(node)];
    XMStoreFloat4(&r,XMQuaternionNormalize(XMQuaternionMultiply(
        XMLoadFloat4(&r),XMQuaternionRotationRollPitchYaw(rx,ry,rz))));
}

inline float Stride(float speed) {
    return std::clamp(.57f+.345f*speed,.67f,2.20f);
}
inline void Advance(float time,bool walking) {
    auto& g=travel;
    const bool deck=g_game.mode==PlayerMode::DeckWalk && g_game.scene==SceneKind::WorldMap;
    const auto at=deck?g_game.captainLocal:g_game.captainPosition;
    const float yaw=g_game.captainYaw-(deck?g_game.shipYaw:0.f);
    const float dx=at.x-g.at.x,dz=at.z-g.at.z,dt=time-g.stamp;
    const float distance=std::sqrt(dx*dx+dz*dz);
    if (!g_arenaCharacterPoseBlend.initialized || g.mode!=g_game.mode || dt<0 ||
        dt>.35f || distance>1.9f || g.stamp<0) {
        g={}; g.stamp=time;g.at=at;g.mode=g_game.mode;g.yaw=yaw;
        return;
    }
    if(dt<.00001f)return;
    const float measured=walking?std::min(6.f,distance/dt):0.f;
    const float follow=1.f-std::exp(-dt*16.f);
    g.speed+=(measured-g.speed)*follow;
    const float angular=std::remainder(yaw-g.yaw,XM_2PI)/dt;
    g.turn+=(std::clamp(angular,-4.f,4.f)-g.turn)*follow;
    if (distance>.00001f && walking) {
        g.phase=Cycle(g.phase+distance/Stride(g.speed));
        const float c=std::cos(yaw),s=std::sin(yaw);
        g.lateral+=((dx*c-dz*s)/distance-g.lateral)*follow;
        g.forward+=((dx*s+dz*c)/distance-g.forward)*follow;
        const float rise=std::clamp((at.y-g.at.y)/distance,-.32f,.32f);
        g.grade+=(rise-g.grade)*follow;
    } else {
        g.grade*=1.f-follow;
        // Retain the planted side across stops and short interruptions.
    }
    g.stamp=time;g.at=at;g.yaw=yaw;
}

// Place a boot by solving the thigh and shin as a triangle in the sagittal
// plane. The pole is forward even when backing up. Derive joint-local
// rotations from the model-space frames, retaining all authored lengths.
inline void Leg(CubeRigPose& p,const XMMATRIX& pelvis,size_t i,
                float x,float y,float z,float toe,float splay) {
    const auto hip=XMVector3TransformCoord(XMLoadFloat3(&p.positions[i]),pelvis);
    const auto leg=XMVectorSet(x,y,z,1.f)-hip;
    const auto axis=XMVector3Normalize(leg);
    const float thigh=XMVectorGetX(XMVector3Length(XMLoadFloat3(&p.positions[i+1])));
    const float shin=XMVectorGetX(XMVector3Length(XMLoadFloat3(&p.positions[i+2])));
    const float d=std::clamp(XMVectorGetX(XMVector3Length(leg)),.10f,thigh+shin-.001f);
    const float along=.5f*(d+(thigh*thigh-shin*shin)/d);
    const auto front=XMVectorSet(splay,0,1,0);
    const auto pole=XMVector3Normalize(front-axis*XMVector3Dot(front,axis));
    const auto knee=axis*along+pole*std::sqrt(std::max(0.f,thigh*thigh-along*along));
    // Keep the knee hinge continuous even when the shin passes horizontal.
    const auto hinge=XMVector3Cross(axis,pole);
    const auto calf=axis*d-knee;
    const auto upper=XMMatrixTranspose(CubeRigCanonicalFrame(i+1))*CubeRigAnatomicalFrame(knee,XMVector3Cross(hinge,knee));
    const auto lower=XMMatrixTranspose(CubeRigCanonicalFrame(i+2))*CubeRigAnatomicalFrame(calf,XMVector3Cross(hinge,calf));
    auto parent=pelvis;parent.r[3]=XMVectorSet(0,0,0,1);
    auto store=[&](size_t n,const XMMATRIX& frame) {
        XMStoreFloat4(&p.rotations[n],XMQuaternionNormalize(XMQuaternionRotationMatrix(frame)));
    };
    store(i,upper*XMMatrixTranspose(parent));
    store(i+1,lower*XMMatrixTranspose(upper));
    store(i+2,XMMatrixRotationRollPitchYaw(toe,splay,0)*XMMatrixTranspose(lower));
}
// The cutlass mesh points along socket +Y. Transport the grip into a
// low, outward guard instead of inheriting the walking clip's wrist roll.
// Carry also supplies the ready pose at both ends of each cut.
inline void Carry(CubeRigPose& p,float swing,float run,float trail) {
    Set(p,Id::RightClavicle,.029f*trail,.054f*swing,-.018f*run);
    Set(p,Id::RightShoulder,.142f+swing*(.174f+.068f*run),.142f,.222f+.041f*run);
    Set(p,Id::RightElbow,-.81f-.185f*run+.095f*swing+.052f*trail,-.037f,.033f);
    Set(p,Id::RightWrist,.103f+.056f*trail,.071f-.049f*swing,-.047f);
    auto wrist=XMMatrixIdentity();
    for(auto n:{Id::RightHandSocket,Id::RightWrist,Id::RightElbow,Id::RightShoulder,Id::RightClavicle})
        wrist*=XMMatrixRotationQuaternion(XMLoadFloat4(&p.rotations[size_t(n)]));
    const auto axis=XMMatrixRotationX(1.769f-.093f*run+.079f*trail-.99f*std::max(0.f,travel.grade*travel.forward))*
        XMMatrixRotationY(.70f+.091f*run+.119f*swing);
    p.positions[size_t(Id::WeaponGrip)]={.003f,-.008f,.003f};
    XMStoreFloat4(&p.rotations[size_t(Id::WeaponGrip)],XMQuaternionNormalize(
        XMQuaternionRotationMatrix(axis*XMMatrixTranspose(wrist))));
}
inline void Gait(CubeRigPose& p,bool armed) {
    const auto& g=travel;
    const float run=Ease((g.speed-1.72f)/1.73f);
    const float weight=.10f+.90f*Ease(g.speed/1.15f);
    const float cycle=XM_2PI*g.phase;
    const float stride=Stride(g.speed);
    const float support=.26f/stride;
    const float drive=std::cos(cycle-support*XM_PI+XM_PIDIV2);
    const float sway=std::sin(cycle+.28f)*weight;
    const float bank=-.031f*g.turn*weight;
    const float lift=.5f+.5f*std::cos(cycle*2.f-support*XM_2PI);
    const float lean=.025f+.145f*run+.16f*g.grade;
    const float recoil=.015f*weight*std::sin(2.f*cycle-support*XM_2PI-.32f);
    const float lag=std::sin(cycle-.46f)*weight;
    p.positions[0]={-.038f*sway, -.116f-.020f*weight+(.047f+.014f*run)*lift*weight,0};
    Set(p,Id::Hips,.02f,.132f*drive*weight,.038f*sway);
    Set(p,Id::Spine,lean*.42f,-.144f*drive*weight,bank*.43f-.03f*sway);
    Set(p,Id::Chest,lean*.58f+recoil,-.143f*drive*weight+.032f*lag,bank*.57f-.03f*sway);
    Set(p,Id::Neck,-lean*.65f,.104f*drive*weight+.044f*g.turn,-bank*.47f);
    Set(p,Id::Head,-lean*.25f-recoil,.058f*drive*weight-.025f*lag,-bank*.24f);
    const auto pelvis=XMMatrixRotationQuaternion(XMLoadFloat4(&p.rotations[1]))*
        XMMatrixTranslation(p.positions[0].x,p.positions[1].y+p.positions[0].y,0.f);
    const bool twoHanded=armed && (PlayerRenderMeleeFamily()==WeaponFamily::Heavy || PlayerRenderMeleeFamily()==WeaponFamily::Long);
    for(int side:{-1,1}) {
        const float u=Cycle(g.phase+(side>0?.5f:0.f));
        const float t=std::clamp((u-support)/(1.f-support),0.f,1.f);
        const float arch=std::sin(XM_PI*t);
        // During stance, forward displacement is precisely cancelled by
        // backward motion of the planted foot. Match velocity at toe-off.
        const float follow=t*(1.f-t)*(2.f*t-1.f);
        const float offset=u<support ? (.13f-u*stride) :
            -.13f+.26f*Ease(t)+follow*stride*(1.f-support)*std::exp(-12.f*t*(1.f-t));
        const float travelZ=offset*weight/unit;
        const float toe=arch*(.14f+.35f*run+.58f*std::cos(XM_PI*t));
        const float rise=arch*arch*(.145f+.215f*run)*(1.35f-.78f*t);
        const float x=side*(.152f+.021f*arch)+travelZ*g.lateral;
        const float y=sole+rise+std::max(toe*.26f,-toe*.07f)+travelZ*g.grade;
        const float z=-.006f+travelZ*g.forward;
        Leg(p,pelvis,size_t(side<0?Id::LeftHip:Id::RightHip),x,y,z,toe-.8f*g.grade,.07f*side);
        if (twoHanded) continue;
        const float swing=-side*drive*weight;
        if(side>0 && armed && PlayerRenderMeleeFamily()==WeaponFamily::Cutlass) {
            Carry(p,swing,run,lag);
        } else if(side>0 && armed) {
            Add(p,Id::RightShoulder,swing*(.09f+.13f*run),-.035f*sway,-.072f*run);
            Add(p,Id::RightElbow,-.13f*run+.055f*swing);
            Add(p,Id::RightWrist,.035f*std::sin(cycle-.5f));
        } else {
            Set(p,side<0?Id::LeftClavicle:Id::RightClavicle,
                .025f*lag,.077f*drive*weight,.032f*sway);
            Set(p,side<0?Id::LeftShoulder:Id::RightShoulder,
                .085f+swing*(.45f+.255f*run),-.062f*side,side*(.14f+.05f*run));
            Set(p,side<0?Id::LeftElbow:Id::RightElbow,
                -.48f-.58f*run+.18f*swing,-.055f*side);
            Set(p,side<0?Id::LeftWrist:Id::RightWrist,
                .075f+.047f*side*std::sin(cycle-.8f),.02f*side);
        }
    }
}
// Presentation only. Use the same landmark in both views and for the crew.
// A single clock on both sides of impact avoids a change in angular velocity
// when the duration of the recovery changes with the actor's animation speed.
struct Beat {
    float turn, swing, reach, finish, settle, weight;
    bool high;
    float side;
};
inline Beat Rhythm(int variant,float elapsed,float impact,float duration) {
    const float lead=std::max(.001f,impact);
    const float tail=std::max(.001f,duration-impact);
    const float before=elapsed/lead, after=(elapsed-impact)/tail;
    const float u=1.f+(elapsed-impact)/std::min(lead,tail*1.8f);
    const bool high=variant==2;
    const float side=variant==1?-1.f:1.f;
    const float wind=Ease(before/.62f);
    const float turn=Ease((u-.42f)/.90f);
    const float swing=Ease((u-.54f)/.92f);
    const float reach=Ease((u-.54f)/.52f)*(1.f-Ease(after/.58f));
    const float finish=Ease((u-.76f)/.69f);
    const float settle=Ease((after-.09f)/.26f)*(1.f-Ease((after-.35f)/.52f));
    const float weight=wind*(1.f-Ease((after-(high?.24f:.17f))/(high?.76f:.83f)));
    return {turn,swing,reach,finish,settle,weight,high,side};
}
inline Beat PlayerBeat() {
    const auto& step=PlayerWeaponActionStep(g_game.playerWeaponAction,
        Item(g_game.playerMeleeItemIndex),true,g_game.playerMeleeComboIndex);
    return Rhythm(g_game.playerMeleeComboIndex,g_game.playerMeleeTimer,
        MeleeHitMomentSeconds(step),g_game.playerMeleeDuration);
}

// Solve the entire pose in actor space. Keep the support foot planted,
// with a small toe lift on the travelling foot before it accepts the weight.
inline void Cut(CubeRigPose& p,const Beat& b) {
    if(b.weight<=0.f)return;
    CubeRigPose pose=p;
    const float side=b.side;
    const float power=b.high?1.24f:1.f;
    const float twist=side*(b.high?.48f:1.f);
    const float load=1.f-b.turn;
    const float drive=b.turn-.23f*b.settle;
    const float hip=twist*(.245f*load-.305f*drive);
    const float chest=twist*(.32f-.76f*b.swing+.08f*b.settle);
    const float spine=twist*(.11f-.255f*b.turn);
    const float lean=power*(-.072f*load+.226f*drive+.048f*b.settle);
    pose.positions[0]={side*(.043f*load-.048f*drive),
        -.126f-.055f*load-.062f*b.finish*power+.020f*b.settle,
        -.055f*load+.103f*drive+.028f*b.reach};
    Set(pose,Id::Root,0.f);
    Set(pose,Id::Hips,.028f*drive,hip,-.026f*side*drive);
    Set(pose,Id::Spine,.44f*lean,spine,.024f*side*drive);
    Set(pose,Id::Chest,.56f*lean,chest,.073f*twist*(b.finish-load));
    Set(pose,Id::Neck,-.51f*lean,-.52f*(hip+chest+spine));
    Set(pose,Id::Head,-.27f*lean,-.24f*(hip+chest+spine),-.035f*twist*b.finish);
    Set(pose,Id::LeftClavicle,0.f,.115f*twist*(1.f-2.f*b.turn));
    Set(pose,Id::LeftShoulder,-.88f*load+.29f*drive-.18f*b.settle,.17f*drive,
        -.30f-.34f*b.finish);
    Set(pose,Id::LeftElbow,-.88f+.33f*b.finish);
    Set(pose,Id::LeftWrist,.09f,0.f,-.07f*drive);
    Set(pose,Id::RightClavicle,-.075f*load,-.10f*b.reach,.077f*load);
    const float arc=1.f-2.f*b.swing;
    if(b.high){
        Set(pose,Id::RightShoulder,-2.46f+1.63f*b.swing,-.24f,.23f-.16f*b.swing);
        Set(pose,Id::RightElbow,-.92f+.67f*b.swing-.24f*b.settle);
    } else {
        Set(pose,Id::RightShoulder,-1.23f+.45f*b.finish,
            side*.64f*arc-.10f,.18f+.21f*side*arc);
        Set(pose,Id::RightElbow,-.94f+.49f*b.swing+.21f*b.reach-.232f*b.settle);
    }
    Set(pose,Id::RightWrist,.142f-.19f*b.finish+.047f*b.settle,.103f*twist*arc,.07f*twist*b.finish);
    // Keep the hand socket coincident with the palm. The final rotation lags
    // the shoulders and the two horizontal arcs cross in opposite directions.
    const float yaw=b.high?-.13f:side*(1.18f-2.56f*b.swing)-.17f;
    const float pitch=b.high?-.28f+2.36f*b.swing:1.13f+.71f*b.swing+.14f*b.finish;
    const auto neutral=EvaluateCubeRigModelPose(p);
    const auto restRotations=p.rotations;
    const size_t grip=size_t(Id::WeaponGrip);
    pose.positions[grip]={.003f,-.008f,.003f};
    p=BlendCubeRigPose(p,pose,b.weight);

    // A moving wrist can pass the quaternion hemisphere boundary relative
    // to the grip. Blend in actor space through a fixed intermediate frame
    // and then solve the socket relative to the already blended wrist.
    const float w=b.weight;
    auto ready=neutral.nodes[grip];
    ready.r[3]=XMVectorSet(0,0,0,1);
    const auto pivot=XMMatrixRotationX(1.45f);
    const auto toPivot=XMMatrixRotationQuaternion(XMQuaternionSlerp(
        XMQuaternionNormalize(XMQuaternionRotationMatrix(ready)),XMQuaternionRotationMatrix(pivot),w));
    const auto axis=toPivot*XMMatrixTranspose(pivot)*XMMatrixRotationY((b.high?.22f:.76f*side)*w)*
        XMMatrixRotationX(1.45f+(pitch-1.45f)*w)*XMMatrixRotationY(yaw*w);
    auto wrist=XMMatrixIdentity();
    for(auto n:{Id::RightHandSocket,Id::RightWrist,Id::RightElbow,Id::RightShoulder,
                Id::RightClavicle,Id::Chest,Id::Spine,Id::Hips,Id::Root})
        wrist*=XMMatrixRotationQuaternion(XMLoadFloat4(&p.rotations[size_t(n)]));
    XMStoreFloat4(&p.rotations[grip],XMQuaternionNormalize(
        XMQuaternionRotationMatrix(axis*XMMatrixTranspose(wrist))));

    // Blend ankle targets, then solve. Blending two solved knee angles
    // instead makes the soles sink during the transfer of weight.
    const auto pelvis=XMMatrixRotationQuaternion(XMLoadFloat4(&p.rotations[1]))*
        XMMatrixTranslationFromVector(XMLoadFloat3(&p.positions[1]))*
        XMMatrixRotationQuaternion(XMLoadFloat4(&p.rotations[0]))*
        XMMatrixTranslationFromVector(XMLoadFloat3(&p.positions[0]));
    float stanceLift=0.f;
    for(int leg:{-1,1}) {
        const bool front=leg<0;
        const size_t i=size_t(front?Id::LeftHip:Id::RightHip);
        const float step=front?.14f*(.42f+.58f*b.turn):-.062f;
        const float lift=front?.038f*load:.026f*b.reach;
        auto ankle=neutral.nodes[i+2];
        XMFLOAT3 target;
        XMStoreFloat3(&target,XMVectorLerp(ankle.r[3],XMVectorSet(leg*.188f,sole+lift,step,1),w));
        const float toe=front?-.085f*load:.115f*b.reach;
        const float splay=leg*.125f;
        Leg(p,pelvis,i,target.x,target.y,target.z,toe,splay);
        ankle.r[3]=XMVectorSet(0,0,0,1);
        const auto foot=XMMatrixRotationRollPitchYaw(toe,splay,0.f);
        const auto rotation=XMMatrixRotationQuaternion(XMLoadFloat4(&p.rotations[i+2]));
        XMStoreFloat4(&p.rotations[i+2],XMQuaternionNormalize(XMQuaternionRotationMatrix(
            XMMatrixRotationQuaternion(XMQuaternionSlerp(
                XMQuaternionNormalize(XMQuaternionRotationMatrix(ankle)),XMQuaternionRotationMatrix(foot),w))*
            XMMatrixTranspose(foot)*rotation)));
        // A nearly straight leg has no stable pole at zero influence.
        // Fade in the solver's twist and bend only through the stance
        // transition. Preserve the full ankle solution during the step.
        if(w<.38f){
            const float ramp=1.f-w/.38f;
            const float blend=1.f-ramp*ramp*ramp;
            for(size_t n=i;n<=i+2;++n){
                auto& out=p.rotations[n];
                XMStoreFloat4(&out,XMQuaternionNormalize(XMQuaternionSlerp(
                    XMLoadFloat4(&restRotations[n]),XMLoadFloat4(&out),blend)));
            }
            auto soleAt=XMLoadFloat3(&p.positions[i+2]);
            for(size_t j:{i+1,i})soleAt=XMVector3Rotate(soleAt,XMLoadFloat4(&p.rotations[j]))+XMLoadFloat3(&p.positions[j]);
            const float delta=target.y-XMVectorGetY(XMVector3TransformCoord(soleAt,pelvis));
            // Ease off the common vertical residual as the leg reaches its
            // solved pose. Shifting both hips together preserves bone lengths.
            stanceLift+=.5f*delta;
        }
    }
    p.positions[0].y+=stanceLift;
}
inline void Flinch(CubeRigPose& p,float progress,float severity) {
    const float snap=Ease(progress/.22f)*(1.f-Ease((progress-.22f)/.49f));
    const float rebound=Ease((progress-.34f)/.34f)*(1.f-Ease((progress-.68f)/.32f));
    const float kick=severity*(snap-.34f*rebound);
    Add(p,Id::Spine,-.105f*kick);
    Add(p,Id::Chest,-.080f*kick,.066f*kick);
    Add(p,Id::Neck,.062f*kick,-.035f*kick);
    Add(p,Id::LeftShoulder,.19f*kick,0,-.135f*kick);
    Add(p,Id::RightElbow,-.14f*kick);
}

inline void Present(CubeRigPose& p,std::string_view action,float time) {
    const bool walking=action=="walk" || action=="run" || action=="armed_walk" || action=="armed_run";
    const bool cut=action=="armed_attack" && g_game.playerWeaponAction==PlayerWeaponAction::Normal &&
        PlayerRenderMeleeFamily()==WeaponFamily::Cutlass;
    Advance(time,walking || ((cut || action=="guard") && g_game.playerMoving));
    if (walking) {
        Gait(p,action=="armed_walk" || action=="armed_run");
    } else if(action=="idle" || action=="armed_idle") {
        const float breath=std::sin(2.11f*time);
        const float look=.10f*std::sin(.94f*time)+.035f*std::sin(1.73f*time);
        Add(p,Id::Chest,-.016f*breath,-.21f*look,.011f*std::sin(1.45f*time));
        Add(p,Id::Neck,.014f*breath,.42f*look);
        Add(p,Id::Head,.026f*std::sin(1.42f*time),.58f*look,-.015f*breath);
        if(action=="armed_idle" && PlayerRenderMeleeFamily()==WeaponFamily::Cutlass){
            Carry(p,.075f*breath,0.f,.166f*std::sin(2.11f*time-.32f));
        } else if(action=="armed_idle"){
            Add(p,Id::RightShoulder,.045f*breath,.026f*look);
            Add(p,Id::RightElbow,-.07f*std::sin(2.11f*time-.37f));
        }
    } else if(cut) {
        if(g_game.playerMoving) Gait(p,true);
        else Carry(p,.075f*std::sin(2.11f*time),0.f,.166f*std::sin(2.11f*time-.32f));
        Cut(p,PlayerBeat());
    } else if(action=="hit"){
        const float t=1.f-g_game.playerHitReactionTimer/std::max(.001f,g_game.playerHitReactionDuration);
        Flinch(p,t,.55f+.45f*Clamp01(g_game.playerHitReactionWeight));
    } else if(action=="guard"){
        const float pulse=std::sin(XM_PI*Clamp01(g_game.playerGuardImpactTimer/.20f));
        const float brace=Ease(g_game.playerGuardBlend);
        Add(p,Id::Spine,.067f*brace-.095f*pulse);
        Add(p,Id::Neck,-.048f*brace+.055f*pulse);
        Add(p,Id::LeftElbow,-.25f*brace-.09f*pulse);
    }
}
}
