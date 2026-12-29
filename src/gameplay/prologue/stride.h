#pragma once
// Pose response in the locomotion frame, never in camera space. The
// timestamp is the simulation sample, shared by shadow and colour passes.
struct WeightTransfer {
    struct Foot { float x=0,z=0,yaw=0;bool locked=false; };
    Foot support[2]{};
    XMFLOAT3 at{};
    float stamp=-1.f,yaw=0.f,speed=0.f,drive=0.f,settle=0.f,bank=0.f,brake=0.f;
    int space=-1;
    bool advancing=false;
    void Update(float time,const XMFLOAT3& pos,float heading,float pace,float steering,int frame){
        const float dt=time-stamp;
        const float dx=pos.x-at.x,dz=pos.z-at.z;
        if(stamp<0.f || frame!=space || dt<0.f || dt>.19f || dx*dx+dz*dz>1.15f){
            *this=WeightTransfer{};
            at=pos;space=frame;stamp=time;yaw=heading;speed=pace;
            return;
        }
        if(dt<.00001f)return;
        const float accel=std::clamp((pace-speed)/dt/9.6f,-1.f,1.f);
        const float push=1.f-std::exp(-dt*13.f);
        const float release=1.f-std::exp(-dt*6.8f);
        drive+=push*(accel-drive);
        settle+=release*(drive-settle);
        brake=std::max(brake*std::exp(-dt*8.f),std::max(0.f,-drive));
        const float corner=std::clamp(pace*steering*.084f,-1.f,1.f);
        bank+=(corner-bank)*(1.f-std::exp(-dt*9.f));
        at=pos;stamp=time;yaw=heading;speed=pace;
        advancing=pace>=.38f && dt<=.09f && (dx*dx+dz*dz)>1.e-10f;
        if(!advancing)Release();
    }
    void Release(){for(auto& f:support)f.locked=false;}
    void Contact(int i,float cycle,float duration,float scale,float weight,float& x,float& z,float& toe){
        Foot& f=support[i];
        if(!advancing || weight<.94f || cycle>=duration || speed<.4f){f.locked=false;return;}
        const float c=std::cos(yaw),s=std::sin(yaw);
        if(!f.locked){
            f={at.x+scale*(c*x+s*z),at.z+scale*(c*z-s*x),yaw+toe,true};
            return;
        }
        const float ax=(f.x-at.x)/scale,az=(f.z-at.z)/scale;
        const float dx=c*ax-s*az-x,dz=s*ax+c*az-z;
        const float r2=dx*dx+dz*dz;
        if(r2>.24f*.24f){f.locked=false;return;}
        // Soften release before toe-off. Large corrections are rejected
        // on abrupt direction changes, avoiding a crossed knee or pop.
        const float fade=SmoothStep01(Clamp01((duration-cycle)/(.20f*duration)))*
                         (1.f-SmoothStep01(Clamp01((r2-.005f)/.0526f)));
        x+=dx*fade;z+=dz*fade;
        toe+=std::clamp(std::remainder(f.yaw-yaw-toe,XM_2PI),-.24f,.24f)*fade;
    }
};
inline WeightTransfer captainDrive,escortDrive;
inline void LoadBody(CubeRigPose& p,const WeightTransfer& movement,float forward,float side,float amount,bool gear){
    if(amount<=.001f)return;
    using B=CubeRigNodeId;
    using VoyageMotion::Add;
    const float push=amount*(.107f*movement.drive+.041f*movement.settle);
    const float recoil=amount*.040f*(movement.drive-movement.settle);
    const float tilt=push*forward;
    const float roll=-push*side-.112f*movement.bank*amount;
    Add(p,B::Spine,.52f*tilt,0,.54f*roll);
    Add(p,B::Chest,.48f*tilt+recoil,0,.46f*roll);
    Add(p,B::Neck,-.36f*tilt-recoil,0,-.38f*roll);
    Add(p,B::Head,-.46f*tilt,0,-.35f*roll);
    // The trailing arm carries past the rib cage during a stop. Preserve
    // both wrist sockets while holding a tool or bracing a two-handed grip.
    if(!gear){
        Add(p,B::RightShoulder,-1.24f*recoil,0,-.32f*roll);
        Add(p,B::LeftShoulder,-1.24f*recoil,0,-.32f*roll);
        Add(p,B::LeftElbow,-.77f*push);
        Add(p,B::RightElbow,-.77f*push);
    }
}
// A deck-relative stance. Recompute from the clip on every pass so that a
// reflection, a paused frame or a seek cannot advance either support foot.
inline void PlantRest(CubeRigPose& p,Id who,float phase,float amount,bool armed=false) {
    if(amount<=0.f || p.nativeFrames || who>Raider)return;
    using B=CubeRigNodeId;
    using VoyageMotion::Add;
    using VoyageMotion::Set;
    CubeRigPose t=p;
    const bool captain=who==Bell, mate=who==Joe;
    const float cycle=phase*XM_2PI;
    const float breath=std::sin(cycle);
    const float load=mate || who==Raider?-1.f:1.f;
    const float rock=.006f*std::sin(cycle-.64f);
    const float shift=armed?.017f:captain?.047f:mate?.033f:who==Rex?.021f:.041f;
    const float twist=load*(armed?.027f:captain?.071f:mate?.085f:.095f);
    const float tilt=load*(armed?.022f:captain?.051f:.049f);
    const float span=armed?.196f:captain?.163f:mate?.145f:who==Lola?.117f:.176f;
    const float advance=armed?.134f:captain?.091f:mate?.072f:.054f;
    t.positions[0]={load*shift+rock,0.f,armed?.046f:.008f};
    Set(t,B::Hips,.012f,twist,tilt);
    Add(t,B::Spine,.005f*breath,-.68f*twist,-1.18f*tilt-rock);
    Add(t,B::Chest,-.012f-.012f*breath,-.56f*twist,-.36f*tilt);
    Add(t,B::Neck,.015f+.005f*breath,.17f*twist,.27f*tilt);
    Add(t,B::Head,.004f*breath,.07f*twist,.22f*tilt);
    if(!armed && who<=Lola){
        Add(t,B::LeftClavicle,.013f*breath,.017f*load,.008f*breath);
        Add(t,B::RightClavicle,-.009f*breath,-.029f*load,-.011f*breath);
        Add(t,B::RightShoulder,captain?-.072f:.044f,0,.024f+.009f*breath);
        Add(t,B::RightElbow,captain?.079f:-.098f-.017f*breath);
        Add(t,B::LeftElbow,captain?-.026f:-.049f+.012f*breath);
    }
    const auto pelvis=[&](){
        return XMMatrixRotationQuaternion(XMLoadFloat4(&t.rotations[1]))*
            XMMatrixTranslationFromVector(XMLoadFloat3(&t.positions[1]))*
            XMMatrixRotationQuaternion(XMLoadFloat4(&t.rotations[0]))*
            XMMatrixTranslationFromVector(XMLoadFloat3(&t.positions[0]));
    };
    const auto base=pelvis();
    const float ankle=.136f;
    float lift=1.f;
    float x[2],z[2],yaw[2];
    for(int i=0;i<2;++i){
        const float side=i?1.f:-1.f;
        const bool support=side==load;
        x[i]=side*span+load*(captain?-.023f:.005f);
        z[i]=-side*load*advance+(armed?.058f:.043f);
        yaw[i]=side*(support?.085f:.201f);
        const int j=16+4*i;
        const auto hip=XMVector3TransformCoord(XMLoadFloat3(&t.positions[j]),base);
        const float dx=x[i]-XMVectorGetX(hip), dz=z[i]-XMVectorGetZ(hip);
        const float reach=-t.positions[j+1].y+XMVectorGetX(XMVector3Length(XMLoadFloat3(&t.positions[j+2])))
            -(armed?.029f:.007f)-.002f*breath;
        lift=std::min(lift,ankle+std::sqrt(std::max(0.f,reach*reach-dx*dx-dz*dz))-XMVectorGetY(hip));
    }
    t.positions[0].y=lift;
    const auto frame=pelvis();
    for(int i=0;i<2;++i)VoyageMotion::Leg(t,frame,16+4*i,x[i],ankle,z[i],0.f,yaw[i]);
    p=amount>=1.f?t:BlendCubeRigPose(p,t,amount);
}

// Included from steps.h inside GullhookArt. The support midpoint and the
// arm driver share one clock. No wall clock or actor state is advanced here.
inline void StrideBody(CubeRigPose& p,Id who,float center,float run,float lateral,
                       float forward,float grade,float turn,bool armed,bool aiming,float upper) {
    using B=CubeRigNodeId;
    using VoyageMotion::Set;
    using VoyageMotion::Add;
    const float wave=XM_2PI*center;
    const float side=std::abs(lateral);
    const float sway=std::cos(wave-.13f);
    const float beat=std::sin(2.f*wave-.33f);
    const float reach=-std::sin(wave);
    const float drive=reach*forward;
    const float wind=std::clamp(turn,-4.f,4.f);
    const float load=(who==Rex?1.12f:who==Joe?.92f:1.f);
    const float shift=(.040f-.019f*run)*load;
    const float lean=(.042f+.209f*run)*forward+.14f*grade;
    const float bank=-.024f*wind-(.043f+.045f*run)*lateral;
    const float counter=(.107f+.035f*run)*drive;
    const float roll=(.032f-.014f*run)*sway;
    p.positions[0].x=-shift*sway+.009f*lateral*beat;
    p.positions[0].z=.009f*beat*forward+.02f*side*sway;
    Set(p,B::Hips,.016f+.008f*beat,counter+.063f*lateral-.013f*wind,roll);
    if(upper<=0.f)return;
    CubeRigPose torso=p;
    if(aiming){
        // Counter the hip motion at the waist, keeping the aim line steady.
        Add(torso,B::Spine,lean*.19f,-counter-.063f*lateral+.013f*wind,-roll+bank*.22f);
        Add(torso,B::Chest,-lean*.13f,0,-bank*.16f);
    }else{
        const float trail=-std::sin(wave-.34f)*forward;
        const float chest=.098f*trail+.025f*drive;
        Set(torso,B::Spine,.43f*lean,-counter-.031f*lateral,bank*.43f-.90f*roll);
        Set(torso,B::Chest,.57f*lean+.013f*beat,-chest+.014f*wind,bank*.57f-.73f*roll);
        Set(torso,B::Neck,-.37f*lean,.61f*chest+.027f*wind,-.53f*bank+.37f*roll);
        Set(torso,B::Head,-.39f*lean-.006f*beat,.33f*chest+.014f*wind,-.32f*bank+.21f*roll);
        const bool both=who==Bell && armed && (PlayerRenderMeleeFamily()==WeaponFamily::Long ||
                                               PlayerRenderMeleeFamily()==WeaponFamily::Heavy);
        // Let the shoulder follow the opposite leg, with the wrist trailing
        // the elbow. Preserve the captain's existing item grip and sockets.
        for(int hand=0;hand<2 && !both;++hand){
            const float sign=hand?1.f:-1.f;
            const float arm=-sign*(.70f*drive+.30f*trail);
            const float lag=sign*std::sin(wave-.48f)*forward;
            if(hand && armed){
                if(who!=Bell){
                    Add(torso,B::RightClavicle,0,.033f*trail,.012f*beat);
                    Add(torso,B::RightShoulder,.142f*arm,-.026f*side,.057f+.022f*run);
                    Add(torso,B::RightElbow,-.075f*run+.057f*lag);
                    Add(torso,B::RightWrist,-.032f*lag);
                }
                continue;
            }
            const auto j=hand?B::RightShoulder:B::LeftShoulder;
            Set(torso,hand?B::RightClavicle:B::LeftClavicle,.014f*lag,.054f*trail,.023f*sway);
            const float driveFront=.5f-.5f*arm;
            Set(torso,j,.095f+.076f*run+arm*(.357f+.299f*run)/load,
                -sign*(.044f+.126f*run*driveFront)+.047f*lateral,
                sign*(.131f+.081f*run*(1.f-driveFront)+.061f*side)-.068f*lateral*reach);
            Set(torso,hand?B::RightElbow:B::LeftElbow,
                -.352f-run*(.632f+.306f*driveFront)+.091f*lag,-sign*(.051f+.071f*run));
            Set(torso,hand?B::RightWrist:B::LeftWrist,.082f+.051f*lag,.021f*sign,.022f*sign*beat);
        }
    }
    p=upper>=1.f?torso:BlendCubeRigPose(p,torso,upper);
}
inline void TurnLead(CubeRigPose& p,float rate,float amount){
    const float turn=std::clamp(rate,-4.f,4.f)*amount;
    if(std::abs(turn)<.0001f)return;
    VoyageMotion::Add(p,CubeRigNodeId::Spine,0,.011f*turn,-.006f*turn);
    VoyageMotion::Add(p,CubeRigNodeId::Chest,0,.014f*turn);
    VoyageMotion::Add(p,CubeRigNodeId::Neck,0,.019f*turn);
    VoyageMotion::Add(p,CubeRigNodeId::Head,0,.020f*turn,.004f*turn);
}
