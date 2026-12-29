#pragma once
#include "stride.h"
// Included inside GullhookArt. Only Joe's island escort has a nonzero crew
// pace. Bell already has a deck-relative distance clock in VoyageMotion.
struct MateTravel {
    float lateral=0.f,forward=1.f,grade=0.f;
    float yaw=0.f,turn=0.f,remaining=0.f,duration=0.f;
    bool tracked=false,moving=false,hasPose=false,assisting=false,striking=false,walking=false;
    CubeRigPose prior{},visible{};
};
inline MateTravel mateTravel;
inline void TrackMate(const XMFLOAT3& before,const XMFLOAT3& after,float yaw,
                      float pace,float dt,bool placed,float& radians) {
    const float dx=after.x-before.x,dz=after.z-before.z;
    const float distance=std::sqrt(dx*dx+dz*dz);
    // Ignore spawn and recovery snaps. A projected pier step may lose its
    // lateral component, so measure after projection instead of on approach.
    if(placed || distance>pace*dt+.12f){
        mateTravel={};escortDrive=WeightTransfer{};
        return;
    }
    auto& m=mateTravel;
    if(dt<=0.f)return;
    const float angle=m.tracked?std::remainder(yaw-m.yaw,XM_2PI):0.f;
    m.turn+=(std::clamp(angle/dt,-5.f,5.f)-m.turn)*(1.f-std::exp(-16.f*dt));
    m.yaw=yaw;
    m.tracked=true;
    escortDrive.Update(std::max(0.f,escortDrive.stamp)+dt,after,yaw,pace,m.turn,1);
    m.remaining=std::max(0.f,m.remaining-dt);
    if(distance<.00001f || pace<=.13f){
        m.grade*=std::exp(-16.f*dt);
        m.moving=false;
        return;
    }
    radians=XM_2PI*VoyageMotion::Cycle(radians/XM_2PI+distance/VoyageMotion::Stride(pace));
    // Re-express the filtered heading in the new body frame before
    // filtering. Otherwise each turn drags the knees toward the old yaw.
    const float c=std::cos(yaw),s=std::sin(yaw),weight=m.moving?1.f-std::exp(-22.f*dt):1.f;
    const float a=std::cos(angle),b=std::sin(angle),old=m.lateral;
    m.lateral=old*a-m.forward*b;
    m.forward=old*b+m.forward*a;
    m.moving=true;
    m.lateral+=weight*((dx*c-dz*s)/distance-m.lateral);
    m.forward+=weight*((dx*s+dz*c)/distance-m.forward);
    m.grade+=weight*(std::clamp((after.y-before.y)/distance,-.26f,.26f)-m.grade);
}

inline void GroundSteps(CubeRigPose& p,Id who,float speed,float phase,float lateral,
                        float forward,float grade,float weight,float turn=0.f,bool armed=false,
                        bool aiming=false,float visualScale=0.f,float upper=1.f,WeightTransfer* momentum=nullptr) {
    if(weight<=0.f){if(momentum)momentum->Release();return;}
    CubeRigPose target=p;
    if(who!=Bell)Fit(target,who);
    const float scale=.66f*(visualScale>.1f?visualScale:(who==Joe?CrewSize(0):kCaptainVisualScale));
    const float run=SmoothStep01(Clamp01((speed-1.65f)/1.7f));
    const float stride=VoyageMotion::Stride(speed);
    const float plant=.263f+.004f*run;
    const float contact=plant/stride;
    // Joe's authored arm swing crosses neutral near the first quarter.
    // Bell's shoulders come from VoyageMotion::Gait, centered at .13/stride.
    const float mid=who==Joe?.25f-.046f*run:.13f/stride;
    const float center=phase-mid;
    const float high=.5f+.5f*std::cos(2.f*XM_2PI*center);
    StrideBody(target,who,center,run,lateral,forward,grade,turn,armed,aiming,upper);
    if(momentum && !aiming)LoadBody(target,*momentum,forward,lateral,upper,armed);
    // Walk over a near-straight support leg, then lower into transfer.
    // Running reverses that rhythm: compress after touchdown and lengthen
    // the body through flight. Retain clearance on a lateral crossing.
    const float ahead=Clamp01(std::abs(forward));
    const float forwardDrive=Clamp01(forward);
    const float walkY=-.079f+(.059f+.016f*ahead)*high*high;
    const float sprint=SmoothStep01(Clamp01((speed-3.f)/2.4f));
    const float runY=-.116f-.009f*sprint+(.080f+.025f*forwardDrive+.009f*sprint)*
        (1.f-high)*(1.f-(.36f+.39f*sprint)*high);
    target.positions[0].y=walkY+(runY-walkY)*run;
    if(momentum){
        const float press=.017f*std::abs(momentum->drive)+.034f*momentum->brake;
        target.positions[0].y-=press;
        target.positions[0].x+=.033f*momentum->bank;
    }
    // Absorb part of the landing along the travel direction. This slows
    // knee flexion at high speed without moving the planted ankle or
    // introducing a second low point between touchdown and mid-stance.
    const float absorb=run*(.30f+.70f*sprint)*.034f*std::sin(2.f*XM_2PI*center);
    target.positions[0].x-=lateral*absorb;
    target.positions[0].z-=forward*absorb;
    const auto pelvis=[&](){
        return XMMatrixRotationQuaternion(XMLoadFloat4(&target.rotations[1]))*
            XMMatrixTranslationFromVector(XMLoadFloat3(&target.positions[1]))*
            XMMatrixRotationQuaternion(XMLoadFloat4(&target.rotations[0]))*
            XMMatrixTranslationFromVector(XMLoadFloat3(&target.positions[0]));
    };
    const auto frame=pelvis();
    struct Boot { float x,y,z,toe,splay; };
    Boot boots[2];
    float drop=0.f;
    for(int leg=0;leg<2;++leg) {
        const float side=leg?1.f:-1.f;
        const float u=VoyageMotion::Cycle(center+.5f*contact+.5f*leg);
        const float t=Clamp01((u-contact)/(1.f-contact));
        // During support the ankle travels at the negative of the actor's
        // velocity. Continue the same tangent beyond toe-off and before
        // touchdown. A longer rear excursion lets the shin trail the knee
        // instead of mirroring the forward reach like a pendulum.
        const float tail=t*(1.f-t);
        const float rear=11.2f-3.7f*run;
        const float front=12.f+7.f*run;
        const float sweep=tail*(2.f*t-1.f)*(stride-plant)*
            std::exp(-(rear+(front-rear)*t)*tail);
        const float distance=u<contact?.5f*plant-u*stride:
            -.5f*plant+plant*SmoothStep01(t)+sweep;
        const float travel=distance/scale;
        const float arc=std::sin(XM_PI*t);
        const float lift=arc*arc;
        // The heel leaves first. Fold the leg early, then release the
        // knee as it passes the planted leg. The reaching boot turns its
        // toe up before landing. Mirror that roll when walking backward.
        const float flex=SmoothStep01(Clamp01(t/.23f))*
            (1.f-SmoothStep01(Clamp01((t-.23f)/.43f)));
        const float lead=SmoothStep01(Clamp01((t-.54f)/.30f))*
            (1.f-SmoothStep01(Clamp01((t-.84f)/.16f)));
        const float pitch=((.49f+.38f*run)*flex-(.19f+.03f*run)*lead)*forward;
        const float early=6.75f*tail*(1.f-t);
        const float delayed=lift*lift;
        const float rise=early*early*(.052f+.172f*run)*(.84f+.16f*ahead)
            +.071f*run*delayed+.022f*lift*(1.f-ahead);
        // Heel and toe have different lever arms around the ankle.
        const float rocker=std::max(0.f,pitch)*.152f-std::min(0.f,pitch)*(.060f+.066f*run);
        auto& b=boots[leg];
        // Keep a boot's inside edge clear of the other on a lateral step.
        // Open the stance on a sidestep. Absorb the last few cm through
        // a soft knee instead of snapping the ankle against a hard clamp.
        const float width=figures[who].hip+.018f+.018f*lift+.073f*std::abs(lateral);
        const float inside=width+side*travel*lateral-.069f;
        const float spread=.069f+.5f*(inside+std::sqrt(inside*inside+.00048f));
        const float outside=.400f-spread;
        b.x=side*(.400f-.5f*(outside+std::sqrt(outside*outside+.00048f)));
        b.z=travel*forward+side*lateral*(.052f+.027f*lift);
        // Bind sole y=.0395, ankle y=.130, visual origin = -.03 * scale.
        b.y=.136f+rise+rocker+travel*grade;
        b.toe=pitch-std::atan(grade*forward);
        b.splay=.065f*side+.093f*lateral+.024f*turn*lift;
        if(momentum)momentum->Contact(leg,u,contact,scale,weight,b.x,b.z,b.splay);
        // Lower both hips together if a slope puts the planted ankle just
        // out of reach. Leave a small bend to avoid snapping through lock.
        const auto hip=XMVector3TransformCoord(XMLoadFloat3(&target.positions[16+4*leg]),frame);
        const float dx=b.x-XMVectorGetX(hip),dz=b.z-XMVectorGetZ(hip);
        // The knee needs more reserve at running speed. Ease into the
        // compression over a wider band before the rear foot lifts.
        const float reach=.786f-.006f*run+target.positions[16+4*leg].y+.08f;
        const float vertical=std::sqrt(std::max(0.f,reach*reach-dx*dx-dz*dz));
        const float over=XMVectorGetY(hip)-b.y-vertical;
        const float delta=drop-over;
        drop=.5f*(drop+over+std::sqrt(delta*delta+.00023f+.00064f*run+.00075f*sprint));
    }
    target.positions[0].y-=std::min(drop,.16f);
    const auto adjusted=pelvis();
    for(int leg=0;leg<2;++leg) {
        const auto& b=boots[leg];
        VoyageMotion::Leg(target,adjusted,16+4*leg,b.x,b.y,b.z,b.toe,b.splay);
    }
    p=weight>=1.f?target:BlendCubeRigPose(p,target,weight);
}

template<class Travel>
inline void EnemySteps(CubeRigPose& p,Id who,const Travel& g,float scale,bool armed,bool aiming){
    if(!PiratePrologue::Active() || p.nativeFrames || !g.tracked)return;
    const float move=SmoothStep01(Clamp01(g.speed/.93f));
    if(!aiming){
        Fit(p,who);
        PlantRest(p,who,g.phase,1.f-move,armed);
        TurnLead(p,g.turn,1.f-move);
    }
    GroundSteps(p,who,g.speed,g.phase,g.lateral,g.forward,g.grade,move,g.turn,armed,aiming,scale);
}

inline void StepPose(CubeRigPose& p,float pace,float phase,bool assist,float swing,float inspect,
                     bool armed=false,bool aiming=false) {
    if(p.nativeFrames || !PiratePrologue::Active() || !Has(Joe))return;
    float upper=1.f-inspect;
    inspect*=1.f-SmoothStep01(Clamp01((pace-.13f)/.95f));
    float weight=SmoothStep01(Clamp01((pace-.13f)/.79f))*(1.f-inspect);
    if(assist && swing>=0.f) {
        const float strike=SmoothStep01(Clamp01(swing/.14f))*SmoothStep01(Clamp01((.62f-swing)/.23f));
        weight*=1.f-strike*SmoothStep01(Clamp01((1.6f-pace)/1.3f));
        upper*=1.f-strike;
    }
    if(!aiming)TurnLead(p,mateTravel.turn,(1.f-weight)*upper);
    GroundSteps(p,Joe,pace,phase/XM_2PI,mateTravel.lateral,mateTravel.forward,mateTravel.grade,weight,
                mateTravel.turn,armed||assist,aiming,0.f,upper,mateTravel.tracked?&escortDrive:nullptr);
    auto& m=mateTravel;
    if(!m.tracked)return;
    // Bridge discrete pose changes from the last visible pose, never
    // filter continuous foot contacts or retime an authored strike.
    const bool walk=pace>.13f, strike=assist && swing>=0.f;
    if(m.hasPose && (assist!=m.assisting || (!strike && (m.striking || walk!=m.walking)))){
        m.prior=m.visible;
        m.remaining=m.duration=assist?.09f:(m.assisting?.19f:.12f);
    }
    if(strike && swing>=.14f)m.remaining=0.f;
    if(m.remaining>0.f)
        p=BlendCubeRigPose(m.prior,p,SmoothStep01(1.f-m.remaining/m.duration));
    m.visible=p;
    m.hasPose=true;
    m.assisting=assist;
    m.striking=strike;
    m.walking=walk;
}

inline void CaptainSteps(CubeRigPose& p,bool moving,bool armed=false) {
    if(p.nativeFrames || !PiratePrologue::Active() || g_game.actionTestArena ||
       (g_game.mode!=PlayerMode::IslandWalk && g_game.mode!=PlayerMode::DeckWalk) || !Has(Bell))return;
    const auto& g=VoyageMotion::travel;
    auto& transition=g_arenaCharacterPoseBlend;
    captainDrive.Update(g.stamp,g.at,g.yaw,g.speed,g.turn,int(g.mode));
    if(!moving){
        const float settle=transition.initialized?
            SmoothStep01(Clamp01((g.stamp-transition.changedAt)/.21f)):1.f;
        captainDrive.Release();
        PlantRest(p,Bell,g.stamp*.435f,settle,armed);
        LoadBody(p,captainDrive,g.forward,g.lateral,settle,armed);
        TurnLead(p,g.turn,1.f);
        if(transition.initialized){
            transition.visible.positions[0]=p.positions[0];
            for(int i:{1,2,3,4,5,16,17,18,20,21,22})transition.visible.rotations[i]=p.rotations[i];
        }
        return;
    }
    float weight=SmoothStep01(Clamp01(g.speed/.92f));
    if(transition.initialized)
        weight*=SmoothStep01(Clamp01((g.stamp-transition.changedAt)/std::max(.001f,transition.duration)));
    const float armEase=transition.initialized?
        SmoothStep01(Clamp01((g.stamp-transition.changedAt)/.19f)):1.f;
    GroundSteps(p,Bell,g.speed,g.phase,g.lateral,g.forward,g.grade,weight,g.turn,armed,false,0.f,armEase,&captainDrive);
    // Begin the next stop or action blend from the visible legs. Keep
    // adapted shoulder transforms and bone lengths out of the source clip.
    if(transition.initialized && weight>0.f){
        transition.visible.positions[0]=p.positions[0];
        for(int i:{1,2,3,4,5,6,7,8,9,11,12,13,14,16,17,18,20,21,22})
            transition.visible.rotations[i]=p.rotations[i];
    }
}
