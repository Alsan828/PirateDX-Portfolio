// Locomotion consumes the travelled distance, never the keyboard. Keep contacts
// in the frame of the current support (island or ship), independent of render passes.
inline float Dot3(XMVECTOR a,XMVECTOR b){return XMVectorGetX(XMVector3Dot(a,b));}
inline float Magnitude(XMVECTOR a){return XMVectorGetX(XMVector3Length(a));}
inline XMVECTOR CentreOf(const Library& m,int i){return XMLoadFloat3(&m.joints[i].centre);}
inline XMVECTOR AroundY(float angle){return XMQuaternionRotationRollPitchYaw(0,angle,0);}
inline XMVECTOR GroundVector(XMVECTOR v){return XMVectorSetW(XMVectorSetY(v,0),0);}
inline XMVECTOR LimitLength(XMVECTOR v,float dist){
    const float d=Magnitude(v);
    return d>dist?v*(dist/std::max(.000001f,d)):v;
}
inline void Swivel(JointPose& j,XMVECTOR q){
    j.p=XMVector3Rotate(j.p,q);
    j.q=XMQuaternionMultiply(j.q,q);
}
inline XMVECTOR SwingBetween(XMVECTOR from,XMVECTOR to){
    const auto a=XMVector3Normalize(from),b=XMVector3Normalize(to);
    const float w=1.f+Dot3(a,b);
    const auto v=XMVector3Cross(a,b);
    if(w<.00002f){
        auto axis=XMVector3Cross(a,XMVectorSet(1,0,0,0));
        if(Dot3(axis,axis)<.002f)axis=XMVector3Cross(a,XMVectorSet(0,0,1,0));
        return XMVector3Normalize(axis);
    }
    return XMQuaternionNormalize(XMVectorSetW(v,w));
}
// The runtime uses bind-space deltas. Each parent precedes the child.
// Validate the loaded joint names as well as their count before accepting a table.
inline const signed char* StoryParents(const Library& m){
    if(m.joints.size()==62 && m.Joint("pelvis")==1 && m.Joint("head")==6 && m.Joint("upperarm_r")==8 && m.Joint("thigh_r")==28 && m.Joint("hand_l")==36 && m.Joint("foot_l")==56 && m.Joint("satchel")==61){
        static constexpr signed char chain[]={-1,0,1,2,3,4,5,4,7,8,9,8,9,10,13,14,10,16,17,10,19,20,10,22,23,10,25,26,1,28,29,30,6,4,33,34,35,34,35,36,39,40,36,42,43,36,45,46,36,48,49,36,51,52,1,54,55,56,6,1,59,1};
        return chain;
    }
    if(m.joints.size()==67 && m.Joint("pelvis")==1 && m.Joint("head")==6 && m.Joint("upperarm_r")==8 && m.Joint("thigh_r")==28 && m.Joint("hand_l")==36 && m.Joint("foot_l")==56 && m.Joint("streamer_05")==66){
        static constexpr signed char chain[]={-1,0,1,2,3,4,5,4,7,8,9,8,9,10,13,14,10,16,17,10,19,20,10,22,23,10,25,26,1,28,29,30,6,4,33,34,35,34,35,36,39,40,36,42,43,36,45,46,36,48,49,36,51,52,1,54,55,56,6,1,59,1,6,62,63,64,65};
        return chain;
    }
    if(m.joints.size()==71 && m.Joint("pelvis")==1 && m.Joint("head")==6 && m.Joint("upperarm_r")==8 && m.Joint("thigh_r")==28 && m.Joint("hand_l")==40 && m.Joint("foot_l")==60 && m.Joint("streamer_03")==70){
        static constexpr signed char chain[]={-1,0,1,2,3,4,5,4,7,8,9,8,9,10,13,14,10,16,17,10,19,20,10,22,23,10,25,26,1,28,29,30,1,32,1,34,6,4,37,38,39,38,39,40,43,44,40,46,47,40,49,50,40,52,53,40,55,56,1,58,59,60,1,62,1,64,6,1,6,68,69};
        return chain;
    }
    if(m.joints.size()==69 && m.Joint("pelvis")==1 && m.Joint("head")==6 && m.Joint("upperarm_r")==8 && m.Joint("thigh_r")==28 && m.Joint("hand_l")==40 && m.Joint("foot_l")==60 && m.Joint("sash_02")==68){
        static constexpr signed char chain[]={-1,0,1,2,3,4,5,4,7,8,9,8,9,10,13,14,10,16,17,10,19,20,10,22,23,10,25,26,1,28,29,30,1,32,1,34,6,4,37,38,39,38,39,40,43,44,40,46,47,40,49,50,40,52,53,40,55,56,1,58,59,60,1,62,1,64,6,1,67};
        return chain;
    }
    if(m.joints.size()==64 && m.Joint("pelvis")==1 && m.Joint("head")==6 && m.Joint("upperarm_r")==8 && m.Joint("thigh_r")==28 && m.Joint("hand_l")==36 && m.Joint("foot_l")==56 && m.Joint("streamer_03")==63){
        static constexpr signed char chain[]={-1,0,1,2,3,4,5,4,7,8,9,8,9,10,13,14,10,16,17,10,19,20,10,22,23,10,25,26,1,28,29,30,6,4,33,34,35,34,35,36,39,40,36,42,43,36,45,46,36,48,49,36,51,52,1,54,55,56,6,1,59,6,61,62};
        return chain;
    }
    return nullptr;
}
inline XMVECTOR RelativeRotor(const Pose& a,int j,const signed char* parent){
    return j<2?a.bone[j].q:XMQuaternionMultiply(a.bone[j].q,XMQuaternionConjugate(a.bone[parent[j]].q));
}
inline void BindPosition(const Library& m,Pose& p,int j,int k){
    p.bone[j].p=p.bone[k].p+XMVector3Rotate(CentreOf(m,j)-CentreOf(m,k),p.bone[k].q);
}
// Blend rotations down the hierarchy. Wrists remain attached to elbows and the
// first strand follows its temple throughout a change of direction. The support
// solver needs the unmodified boot targets until it rolls them onto the ground.
inline void ChainMix(const Library& m,Pose& a,const Pose& b,float amount,const signed char* parent){
    if(amount<=0.f)return;
    if(!parent || amount>=1.f){Mix(m,a,b,amount);return;}
    for(int i=int(m.joints.size())-1;i>=0;--i){
        auto& j=a.bone[i];
        j.q=BlendRotation(RelativeRotor(a,i,parent),RelativeRotor(b,i,parent),amount);
        j.p=XMVectorLerp(j.p,b.bone[i].p,amount);
    }
    for(int i=2;i<int(m.joints.size());++i){
        auto& j=a.bone[i];
        j.q=XMQuaternionNormalize(XMQuaternionMultiply(j.q,a.bone[parent[i]].q));
        if(m.joints[i].source<16)BindPosition(m,a,i,parent[i]);
    }
    for(size_t i=0;i<m.keys.size();++i)a.value[i]+=(b.value[i]-a.value[i])*amount;
}
inline void ChainLayer(const Library& m,Pose& p,std::string_view name,float time,float weight,const signed char* parent){
    if(weight<=0.f)return;
    if(weight>=1.f){Layer(m,p,name,time,1.f,true);return;}
    Pose sample;
    if(Layer(m,sample,name,time,1.f,true))ChainMix(m,p,sample,weight,parent);
}
#include "studio_room.h"
struct GroundBoot {
    int upper=-1,lower=-1,shoe=-1,tip=-1;
    float femur=0.f,shin=0.f;
    struct Stud { XMFLOAT3 foot,toe,point{};float low=0.f; };
    std::vector<Stud> tread;
    XMFLOAT3 pole{0,0,1},carry{};
    XMVECTOR goal{},step{};
    float priorHeight=.3f,height=0.f,plant=0.f;
    bool known=false;
    XMVECTOR previous{};
    float trail=0.f,unwind=0.f,rock=0.f;
    bool rightFoot=false;
    void Fit(const Library& m,int side){
        const bool right=side==0;
        rightFoot=right;
        upper=m.Joint(right?"thigh_r":"thigh_l");lower=m.Joint(right?"calf_r":"calf_l");
        shoe=m.Joint(right?"foot_r":"foot_l");tip=m.Joint(right?"ball_r":"ball_l");
        if(std::min({upper,lower,shoe,tip})<0)return;
        femur=Magnitude(CentreOf(m,lower)-CentreOf(m,upper));
        shin=Magnitude(CentreOf(m,shoe)-CentreOf(m,lower));
        for(const auto& v:m.points){
            if(v.xyz.y>.044f || !(v.joints[0]==shoe || v.joints[0]==tip))continue;
            float a=0.f,b=0.f;
            const float w[4]={v.weights.x,v.weights.y,v.weights.z,v.weights.w};
            for(int k=0;k<4;++k){
                if(v.joints[k]==shoe)a+=w[k];
                if(v.joints[k]==tip)b+=w[k];
            }
            if(a+b<.97f)continue;
            Stud item{};
            XMStoreFloat3(&item.foot,(XMLoadFloat3(&v.xyz)-CentreOf(m,shoe))*(a/(a+b)));
            XMStoreFloat3(&item.toe,(XMLoadFloat3(&v.xyz)-CentreOf(m,tip))*(b/(a+b)));
            item.low=b/(a+b);tread.emplace_back(item);
        }
    }
    XMVECTOR Point(const Pose& p,const Stud& v)const{
        const auto& a=p.bone[shoe];const auto& b=p.bone[tip];
        return XMVectorLerp(a.p,b.p,v.low)+XMVector3Rotate(XMLoadFloat3(&v.foot),a.q)+XMVector3Rotate(XMLoadFloat3(&v.toe),b.q);
    }
    // The current contact is retained during braking until the other shoe takes the weight.
    JointPose brakeShoe{},brakeToe{};
    XMVECTOR ankleSpeed{},sweepSpeed{};
    float brakingTime=0.f;
    float brakeHeight=0.f; XMVECTOR landing{},draw{},origin{};
    bool docked=false;
    void Capture(const Pose& p){
        sweepSpeed=ankleSpeed;brakingTime=0.f;
        brakeShoe=p.bone[shoe];brakeToe=p.bone[tip];brakeHeight=priorHeight;docked=false;draw=origin=XMVectorZero();
    }
    float Return(const Library& m,Pose& p,XMVECTOR oldFrame,XMVECTOR delta,float u,bool planted,float strength,const Pose& idle,float release,float dt){
        auto& ankle=p.bone[shoe];auto& toe=p.bone[tip];
        const auto animated=ankle.p;
        trail=unwind=rock=0.f;
        brakeShoe.p=XMVector3Rotate(brakeShoe.p,oldFrame)-delta;
        brakeShoe.q=XMQuaternionMultiply(brakeShoe.q,oldFrame);
        brakeToe.q=XMQuaternionMultiply(brakeToe.q,oldFrame);
        auto start=brakeShoe.p;
        // Continue the airborne step through the first braking frames.
        // Contacted soles have zero velocity in the support frame.
        brakingTime+=dt;
        sweepSpeed=XMVector3Rotate(sweepSpeed,oldFrame);
        const float flow=Rise(brakeHeight,.015f,.099f)*Rise(Magnitude(sweepSpeed),2.44f,8.152f);
        const float coast=std::min(brakingTime,.057f);
        const float recover=flow*(planted?coast*(1.f-coast/.114f):brakingTime*std::exp(-brakingTime*19.32f));
        const auto onward=LimitLength(GroundVector(sweepSpeed),12.1f)*recover;
        start+=onward;
        // Once the new placement is chosen, rotation of the actor must not
        // drag the grounded sole. Inherit any remaining yaw through the live contact.
        if(docked)landing=XMQuaternionMultiply(landing,oldFrame);
        else if(u>.554f){landing=XMQuaternionIdentity();docked=true;}
        const auto spinTo=docked?landing:XMQuaternionIdentity();
        // The body can still coast during a stop. Measure the original
        // landing once in world space. Freeze the second boot at footfall.
        origin=XMVector3Rotate(origin+idle.bone[shoe].p,oldFrame)-delta-idle.bone[shoe].p;
        draw=XMVector3Rotate(draw,oldFrame)-delta*Rise(u,.533f,.695f);
        const auto original=XMVector3Rotate(idle.bone[shoe].p,spinTo)+draw;
        const float catchUp=planted?Rise(brakeHeight,.0098f,.046f):0.f;
        if(planted){
            const auto offset=GroundVector(start-idle.bone[shoe].p-origin);
            // Land beneath the projected hip if still in the air when
            // deceleration starts. Never redirect a shoe that has weight.
            const float a=catchUp*Rise(strength,.017f,.802f);
            start+=(LimitLength(offset,.215f)-offset)*a;
        }
        const float length=Magnitude(GroundVector(original-start));
        const float moving=planted?0.f:std::max(release,Rise(brakeHeight,.004f,.046f));
        const float move=Rise(u,.197f-(planted?0.f:Rise(brakeHeight,.013f,.037f)*.139f),.76f);
        const float relax=Rise(u,.194f-(planted?0.f:Rise(brakeHeight,.017f,.047f)*.101f),.76f);
        ankle.q=BlendRotation(brakeShoe.q,XMQuaternionMultiply(idle.bone[shoe].q,spinTo),relax);
        toe.q=BlendRotation(brakeToe.q,XMQuaternionMultiply(idle.bone[tip].q,spinTo),relax);
        ankle.p=original;
        toe.p=ankle.p+XMVector3Rotate(CentreOf(m,tip)-CentreOf(m,shoe),ankle.q);
        float y=1.f;
        for(const auto& v:tread)y=std::min(y,XMVectorGetY(Point(p,v)));
        const float h0=brakeHeight*(1.f-Rise(u,.0f,.927f));
        const float sweep=std::sin(XM_PI*Clamp01(u));
        const float arc=1.f-std::abs(XMVectorGetX(XMVector4Dot(brakeShoe.q,XMQuaternionMultiply(idle.bone[shoe].q,spinTo))));
        const float lift=(.044f+.035f*Rise(length,.061f,.341f))*std::max(Rise(length,.001f,.015f),Rise(arc,.000005f,.00041f));
        const float descent=std::max(0.f,brakeHeight)*(1.f-strength);
        const float clearance=std::min(.014f,brakeHeight)*(1.f-Rise(strength,.801f,1.f));
        const float pass=std::clamp(XMVectorGetY(sweepSpeed),-1.8f,1.38f)*recover*(1.f-strength);
        const float heightNow=std::max(0.f,(planted?std::max(clearance,descent):h0)+sweep*sweep*lift+pass);
        // A released ankle may travel up and in as momentum carries the hips
        // forward. A planted one still owns the patch it touched.
        goal=original+GroundVector(start-original)*(1.f-move)+XMVectorSet(0,heightNow-y,0,0);
        height=heightNow;step=GroundVector(goal-animated);XMStoreFloat3(&carry,step);
        const auto hip=p.bone[upper].p;
        if(!planted && release>0.f){
            const float light=Rise(heightNow,.0104f,.027f);
            const float retreat=std::max(0.f,XMVectorGetZ(hip-goal)-.412f);
            const float support=Rise(strength,0.f,.971f)*release*light;
            goal=XMVectorSetZ(goal,XMVectorGetZ(goal)+retreat*support);
        }
        const auto run=GroundVector(goal-hip);
        const float reach=femur+shin-.0012f;
        const float excess=std::max(0.f,XMVectorGetY(hip-goal)-std::sqrt(std::max(.0001f,reach*reach-Dot3(run,run))));
        const float away=planted?0.f:Rise(XMVectorGetZ(hip-goal),.23f,.393f);
        // When easing out of a walk, let the front foot land first.
        // The recovering foot still supports the pelvis during that catch.
        const float receive=1.f-(1.f-Rise(brakeHeight,.003f,.010f))*(1.f-Rise(strength,.919f,1.f))*(1.f-release);
        const float free=(1.f-Rise(u,.427f,.964f))*std::max(moving,away)*receive;
        const float ease=excess*free;
        goal=XMVectorSetY(goal,XMVectorGetY(goal)+ease);
        return std::clamp(excess-ease,0.f,.168f);
    }
    float Aim(const Library& m,Pose& p,XMVECTOR oldFrame,XMVECTOR delta,float dt,float speed,float release,float flight,bool supported,bool turnStep=false,bool departing=false,float tight=0.f){
        if(tread.empty())return 0.f;
        const auto hip=p.bone[upper].p;
        auto& ankle=p.bone[shoe];
        auto& toe=p.bone[tip];
        toe.p=ankle.p+XMVector3Rotate(CentreOf(m,tip)-CentreOf(m,shoe),ankle.q);
        // When the hips lead a turn, roll onto the forefoot before
        // pivoting. Use the actual sole vertices so the new pivot is
        // still compared with the same patch of ground below.
        if(departing || rock>.0001f){
            float press=departing?Rise(std::abs(trail),.172f,.714f)*(1.f-Rise(priorHeight,.009f,.061f)):0.f;
            rock+=std::clamp(press-rock,-dt*8.834f,dt*12.f);
            if(rock>.0001f){
                float h=2.f;
                for(auto& v:tread)h=std::min(h,XMVectorGetY(Point(p,v)));
                // A heel pivot swings the toe out of the partner's path.
                // With the other boot loaded, push off the ball instead.
                const float outside=Rise(rightFoot?-trail:trail,-.246f,.246f);
                const float roll=rock*(rightFoot?-.044f:.044f);
                auto heel=XMQuaternionRotationRollPitchYaw((.169f-.304f*outside)*rock,0.f,roll);
                auto ball=XMQuaternionRotationRollPitchYaw((.087f-.224f*outside)*rock,0.f,roll);
                ankle.q=XMQuaternionMultiply(heel,ankle.q);
                toe.q=XMQuaternionMultiply(ball,toe.q);
                toe.p=ankle.p+XMVector3Rotate(CentreOf(m,tip)-CentreOf(m,shoe),ankle.q);
                float low=2.f;
                for(auto& v:tread)low=std::min(low,XMVectorGetY(Point(p,v)));
                auto offset=XMVectorSet(0,h-low,0,0);
                ankle.p+=offset;toe.p+=offset;
            }
        }
        height=10.f;float oldLow=1.f;
        for(auto& pt:tread){
            height=std::min(height,XMVectorGetY(Point(p,pt)));
            oldLow=std::min(oldLow,pt.point.y);
        }
        auto diff=XMVectorZero();
        float weight=0.f;
        float confidence=0.f;
        // In a side shuffle the toe of a high boot may pass only 16 mm above
        // the boards. Use lift timing to distinguish that from a loaded heel.
        const bool support=departing && unwind<.0001f && !supported && release<.14f && priorHeight<.010f && flight<.003f && height<.033f;
        const float clearance=support?0.f:std::max(height,flight);
        const float easing=turnStep?.049f:.0205f;
        plant=1.f-Rise(clearance,.0101f,easing);
        if(known){
            const auto heading=[](XMVECTOR q){
                const auto z=XMVector3Rotate(XMVectorSet(0,0,1,0),q);
                return std::atan2(XMVectorGetX(z),XMVectorGetZ(z));
            };
            const float angle=std::remainder(heading(XMQuaternionMultiply(previous,oldFrame))-heading(ankle.q),XM_2PI);
            const float ease=turnStep?.048f:.0215f;
            const float locked=(1.f-Rise(clearance,.0101f,ease))*(1.f-Rise(priorHeight,.0101f,ease));
            const float bias=trail*std::exp(-dt*(turnStep?13.f:15.f));
            const float turnOver=departing?Rise(rock,.19f,.97f)*std::clamp((std::abs(angle)-.41f)*12.3f,0.f,4.08f)*dt:0.f;
            const float maximum=departing?2.366f:1.204f;
            const float target=std::clamp(angle-std::copysign(turnOver,angle),-maximum,maximum)*.9997f;
            trail=bias+locked*(target-bias);
            if(departing){
                const auto last=XMQuaternionMultiply(previous,oldFrame);
                const auto ankleDelta=XMQuaternionMultiply(XMQuaternionConjugate(last),ankle.q);
                const float advance=std::remainder(trail+2.f*std::atan2(XMVectorGetY(ankleDelta),XMVectorGetW(ankleDelta)),XM_2PI);
                trail+=std::clamp(advance,-dt*15.85f,dt*15.85f)-advance;
            }
            auto q=AroundY(trail);
            ankle.q=XMQuaternionMultiply(ankle.q,q);
            toe.q=XMQuaternionMultiply(toe.q,q);
            toe.p=ankle.p+XMVector3Rotate(CentreOf(m,tip)-CentreOf(m,shoe),ankle.q);
        }
        if(known && plant>.001f){
            // Compare the same points on the two successive soles. The support
            // rolls from heel to ball, so selecting just one fixed pivot slides.
            for(const auto& v:tread){
                const auto at=Point(p,v);
                const float h=std::max(XMVectorGetY(at)-height,v.point.y-oldLow);
                // The heel rim lifts on a fast pivot. The outer edge of the sole
                // is not load bearing once it is a millimetre above the tread.
                const float f=1.f-Rise(h,.00053f,.001f);
                if(f<=0.f)continue;
                const auto old=XMVector3Rotate(XMLoadFloat3(&v.point),oldFrame)-delta;
                diff+=(old-at)*f;weight+=f;
            }
            confidence=plant*(1.f-Rise(priorHeight,.0101f,easing));
            if(weight>.001f)diff=GroundVector(diff)/weight;
            else{
                // A fast rocker can leave no common point inside the support band.
                // Use the point with the smallest maximum deviation from the two contact planes.
                float minimum=1e6f;
                for(const auto& v:tread){
                    const auto at=Point(p,v);
                    const float h=std::max(XMVectorGetY(at)-height,v.point.y-oldLow);
                    if(h<minimum){
                        minimum=h;diff=GroundVector(XMVector3Rotate(XMLoadFloat3(&v.point),oldFrame)-delta-at);
                    }
                }
            }
        }
        // Limit the correction on an abrupt reversal or a cut. The actor's
        // actual location is never changed. Lift the trailing shoe to release it.
        const float cap=departing?.673f:std::max(.215f+.056f*Rise(speed,1.f,3.f),
            std::min(.659f,Magnitude(XMLoadFloat3(&carry))+.041f));
        // Roll off the support before the yaw limit or the reach limit is hit.
        // Release the offset once the sole has cleared the surface.
        if(supported && unwind<=0.f && known && confidence>.93f && (std::abs(trail)>.723f || Magnitude(diff)>cap*(.771f-.17f*Rise(speed,1.59f,1.916f))))
            unwind=.198f;
        const float u=Clamp01(1.f-unwind/.198f);
        const float unload=std::max(Window(u,0.f,.24f,.41f,1.f),release);
        unwind=std::max(0.f,unwind-dt);
        const auto drift=XMVector3Rotate(XMLoadFloat3(&carry),oldFrame);
        const auto steady=LimitLength(diff,cap+.082f*(1.f-Rise(priorHeight,.010f,.028f)))*(1.f-std::min(1.f,dt*(.027f+Rise(priorHeight,.009f,.026f)*unload*11.5f)));
        step=XMVectorLerp(drift*std::exp(-dt*(departing?11.34f:15.3f)),steady,confidence);
        XMStoreFloat3(&carry,step);
        goal=ankle.p+step;
        const float amplitude=PiratePrologue::Anchorage::shore()?(turnStep?.68f:departing?.79f:.88f):1.f;
        const float lift=support?0.f:std::max(flight,std::min(.061f-.0408f*tight,unload*.061f)*amplitude);
        const float dh=support || height<0.f?-height:std::max(0.f,.003f-height)*-.16f*Rise(height,0,.003f);
        // Reduce the free leg's arc before the anatomical solve. Leave
        // weight-bearing heels, toe roll and the floor constraints intact.
        const float level=height+XMVectorGetY(goal-ankle.p);
        const float lower=(1.f-amplitude)*std::max(0.f,level-.011f);
        goal=XMVectorSetY(goal,XMVectorGetY(goal)+std::max(dh-lower,lift-height));
        const float reach=femur+shin-.0012f;
        const float horizontal=Dot3(GroundVector(goal-hip),GroundVector(goal-hip));
        const float required=XMVectorGetY(hip-goal)-std::sqrt(std::max(.0001f,reach*reach-horizontal));
        const float back=XMVectorGetZ(hip-goal);
        const float unloadRear=std::max(Rise(speed,1.691f,3.247f),Rise(back,.352f,.431f))*Rise(back,.284f,.45f);
        const float air=Rise(std::max(clearance,lift),.0023f,.018f);
        const float move=support?0.f:supported?std::max(unloadRear,air):Rise(back,.328f,.391f)*unloadRear;
        const float gap=.017f*unloadRear;
        const float fit=.5f*(required+std::sqrt(required*required+gap*gap));
        float raise=move*std::min(.174f,fit);
        if(tight>.0001f){
            const float limit=std::max(0.f,priorHeight+dt*1.792f-height-XMVectorGetY(goal-ankle.p));
            raise-=tight*std::max(0.f,raise-limit);
        }
        // A toe which has rolled free stays released for one swing.
        // The jog-to-walk blend may move the contact limit back over
        // the same toe, notably one simulation step after a hillside stop.
        if(known && unloadRear>.19f && raise>.0068f && unwind<=0.f && back>.246f && speed>.46f)
            unwind=.174f;
        goal=XMVectorSetY(goal,XMVectorGetY(goal)+raise);
        return std::clamp(required-raise,0.f,.146f+.045f*tight);
    }
    void Plant(const Library& m,Pose& p,bool record=true){
        if(tread.empty())return;
        auto& thigh=p.bone[upper];auto& knee=p.bone[lower];
        auto& ankle=p.bone[shoe];auto& toe=p.bone[tip];
        const auto hip=thigh.p;
        const auto a0=CentreOf(m,lower)-CentreOf(m,upper),b0=CentreOf(m,shoe)-CentreOf(m,lower);
        const auto u=XMVector3Rotate(a0,thigh.q);
        const auto v=XMVector3Rotate(b0,knee.q);
        auto raw=goal-hip;
        const float maximum=femur+shin-.0006f;
        const float dy=std::clamp(XMVectorGetY(raw),-maximum,maximum);
        raw=XMVectorSetY(LimitLength(GroundVector(raw),std::sqrt(std::max(0.f,maximum*maximum-dy*dy))),dy);
        const float d=std::max(.00001f,Magnitude(raw));
        const float along=(d*d+femur*femur-shin*shin)/(2.f*d);
        const auto axis=raw/d;
        const auto planePoint=[&](XMVECTOR x){return x-Dot3(axis,x)*axis;};
        // First rotate the source bend plane to the target direction. This
        // avoids a knee reversal when a fully extended leg is shortened.
        auto bend=planePoint(XMVector3Rotate(u,SwingBetween(u+v,raw)));
        if(Magnitude(bend)<.011f){
            bend=planePoint(XMVector3Rotate(XMVectorSet(0,0,1,0),ankle.q));
            if(Magnitude(bend)<.023f)bend=planePoint(XMLoadFloat3(&pole));
        }
        bend=XMVector3Normalize(bend);
        const auto first=axis*along+bend*std::sqrt(std::max(0.f,femur*femur-along*along));
        thigh.q=XMQuaternionMultiply(thigh.q,SwingBetween(u,first));
        knee.q=XMQuaternionMultiply(knee.q,SwingBetween(v,raw-first));
        knee.p=hip+first;
        ankle.p=hip+raw;
        toe.p=ankle.p+XMVector3Rotate(CentreOf(m,tip)-CentreOf(m,shoe),ankle.q);
        if(!record)return;
        XMStoreFloat3(&pole,bend);
        priorHeight=1.f;
        for(auto& item:tread){
            XMStoreFloat3(&item.point,Point(p,item));
            priorHeight=std::min(priorHeight,item.point.y);
        }
        previous=ankle.q;
        known=true;
    }
};


struct StepClock {
    XMFLOAT3 at{};
    XMVECTOR drift{},inertia{},velocityLast{},ballast{};
    float time=-100.f,speed=0.f,phase=0.f,yaw=0.f,lateral=0.f,forward=1.f,angular=0.f;
    float mix=0.f,surge=0.f,elapsed=0.f,drop=0.f,rest=0.f,bank=0.f,course=0.f;
    float play=0.f,span=0.f,startAngle=0.f,plan=0.f,aim=0.f,lead=0.f,effort=0.f;
    float rendered=0.f,spin=0.f,priorLead=0.f;
    float hipYaw=0.f,hipRate=0.f;
    float openingAge=1.f,requestedTurn=0.f,corner=0.f,banking=0.f,cutBack=0.f;
    float Intent(float offset)const{
        return opening<0?std::remainder(offset,XM_2PI):requestedTurn+std::remainder(offset-requestedTurn,XM_2PI);
    }
    int opening=-1;
    Pose arrival{};
    float preparation=0.f,pilot=0.f,pilotRate=0.f,sight=0.f,entryRate=0.f;
    float arcHeight[2]{},lookAhead=0.f;
    bool rise=false,turning=false,half=false,finishing=false;
    bool braking=false,stopRun=false;
    float stopAge=2.f,idleStart=-100.f,reachAge=1.f;
    int stance=0,freeBoot=0;float brakeYaw=0.f,brakeForce=0.f;
    int room=-20;
    const signed char* parent=nullptr;
    GroundBoot sole[2];Pose seen{};
    ArmPassage sleeves;
    void Init(Library& m,int space,float now,XMFLOAT3 foot,float angle){
        *this=StepClock{};
        parent=StoryParents(m);room=space;time=now;at=foot;yaw=angle;rest=angle;rendered=angle;hipYaw=angle;
        for(int s=0;s<2;++s)sole[s].Fit(m,s);
        if(parent && space%8!=6)sleeves.Fit(m);
    }
    // nudge the chest first. Start a two- or three-step turn only after
    // crossing the dead band. Scale the swing arcs without rotating a planted boot.
    void Pivot(const Library& m,Pose& p,float dt,float angle){
        const float error=std::remainder(angle-rest,XM_2PI);
        const bool deck=room%8==6;
        // During the look, distinguish a quick glance from a continuing
        // turn. The pause falls inside the first transfer of weight.
        const float gate=PiratePrologue::Anchorage::shore() && !deck?.37f:.286f;
        if(!turning && std::abs(error)>gate){
            if(preparation<=0.f)entryRate=pilotRate;
            preparation+=dt;
        }else preparation=0.f;
        if(!turning && std::abs(error)>gate && (deck || preparation>=(PiratePrologue::Anchorage::shore()?.078f:.055f))){
            turning=true;startAngle=rest;play=0.f;aim=error;lead=priorLead;
            const float ahead=std::remainder(pilot-rest,XM_2PI);
            const float forecast=ahead+.23f*pilotRate+std::clamp(.43f*(pilotRate-angular),-.83f,.83f);
            const float projected=std::clamp(deck?error+.4f*angular:forecast,-XM_PI,XM_PI);
            // A gradual pull may still be gathering speed at the
            // opening heel. Estimate the turn size from the
            // angular acceleration observed during the look.
            const float gain=ahead*(pilotRate-entryRate);
            const bool building=preparation>dt && std::abs(pilotRate)>2.32f &&
                gain>.371f*pilotRate*pilotRate*(preparation-dt) && ahead*pilotRate>0.f;
            half=deck?(std::abs(projected)>1.86f && error*projected>0.f):
                ((std::abs(projected)>2.33f || building) && error*projected>0.f);
            plan=std::copysign(half?XM_PI:XM_PIDIV2,error);
            span=half?(deck?1.069f:1.139f):.608f+.23f*Rise(std::abs(projected),.61f,1.97f);
            // The marked deck turns ease in over about 1.4 s. Take one
            // connected pair of steps instead of restarting halfway through.
            if(room%8==6)span=half?1.287f:1.091f;
        }
        // Lead the head with the eyes. Hand the gaze to the authored
        // turn as soon as it takes over. The face mixer handles blinks.
        if(!deck){
            const float reach=std::remainder(pilot-rest,XM_2PI);
            const float seek=turning?0.f:std::clamp(-reach*1.04f-.116f*angular,-.515f,.515f);
            sight+=std::clamp((seek-sight)*(1.f-std::exp(-dt*(turning?8.3f:37.f))),-dt*6.7f,dt*6.7f);
            if(std::abs(sight)>.001f){
                const int l=m.Index("LookLeft"),r=m.Index("LookRight");
                if(l>=0 && r>=0){
                    const float amount=Rise(std::abs(sight),.012f,.25f);
                    const float look=(p.value[l]-p.value[r])*(1.f-.91f*amount)+sight;
                    p.value[l]=Clamp01(look);
                    p.value[r]=Clamp01(-look);
                }
            }
        }
        if(!turning){
            for(size_t i=0;i<m.joints.size();++i)Swivel(p.bone[i],AroundY(-error));
            priorLead+=std::clamp(error-priorLead,-dt*2.58f,dt*2.58f);
            Incline(m,p,0,.47f*priorLead,0);Gaze(m,p,AroundY(.52f*priorLead));return;
        }
        const float delta=std::remainder(angle-startAngle-aim,XM_2PI);
        if(play<(room%8==6?.79f:.57f)){
            const float limit=half?3.33f:2.42f;
            aim=std::clamp(aim+delta,-limit,limit);
        }
        play=Clamp01(play+dt/span);
        const float body=half?Rise(play,.095f,.883f):Rise(play,.122f,.77f);
        const float glance=half?Rise(play,.018f,.619f):Rise(play,.031f,.514f);
        const float chest=half?Rise(play,.049f,.699f):Rise(play,.072f,.648f);
        const float first=half?.456f*Rise(play,.072f,.333f)+.544f*Rise(play,.643f,.934f):Rise(play,.131f,.484f);
        const float next=half?.127f*Rise(play,.187f,.369f)+.846f*Rise(play,.336f,.631f)+.027f*Rise(play,.627f,.802f):
            .124f*Rise(play,.389f,.546f)+.876f*Rise(play,.498f,.899f);
        // In a three-step turn the opening boot must land across the
        // original axis before the trailing leg passes. A live command
        // may still be changing as that first heel comes down.
        const float arrive=half && room%8!=6?first*(0.0600f+0.9400f*Rise(play,.658f,.92f)):first;
        const float feet[2]={plan<0?arrive:next,plan<0?next:arrive};
        const float focus=Window(play,0,.235f,.736f,1.f);
        // Give the swing leg room to turn before the ankle passes
        // the stance foot. Both heels settle briefly between steps.
        if(room%8!=6){
            const int out=plan>0?0:1;
            auto lift=[&](float off,float down){
                return (PiratePrologue::Anchorage::shore()?.025f:.035f)*Window(play,off-.036f,off+.062f,down-.065f,down+.026f);
            };
            arcHeight[out]=half?lift(.091f,.339f)+lift(.664f,.941f):lift(.157f,.493f);
            arcHeight[1-out]=half?lift(.357f,.638f):lift(.527f,.909f);
            const float overlap=std::min(arcHeight[0],arcHeight[1]);
            for(auto& h:arcHeight)h-=overlap;
        }
        const auto nominal=AroundY(plan*body);
        for(size_t j=0;j<m.joints.size();++j)Swivel(p.bone[j],nominal);
        const char* source=half?(plan<0?"Pivot180":"Pivot180_R"):(plan<0?"Turn90_L":"Turn90_R");
        const float sampleTime=play*(half?1.4f:1.1f);
        // Let the free arm complete its last gesture as the feet open.
        // Afterwards the new heading owns the pose and starts a calm breath.
        if(parent && play<.409f){
            Pose arms=p;
            ChainLayer(m,arms,source,sampleTime,Rise(play,0,.409f),parent);
            ChainLayer(m,p,source,sampleTime,focus,parent);
            for(int j=2;j<int(m.joints.size());++j){
                const auto k=m.joints[j].source;
                if(k<6 || k>15)continue;
                p.bone[j].q=XMQuaternionMultiply(RelativeRotor(arms,j,parent),p.bone[parent[j]].q);
                BindPosition(m,p,j,parent[j]);
            }
        }else ChainLayer(m,p,source,sampleTime,focus,parent);
        float correction=aim-plan;
        const float rigid=std::remainder(startAngle-angle,XM_2PI);
        for(size_t j=0;j<m.joints.size();++j){
            const auto k=m.joints[j].source;
            float part=body;
            if(k==4 || k==5)part=glance;
            else if(k>=3 && k<16)part=chest;
            else if(k==17 || k==21)part=.5f*(body+feet[k==17?0:1]);
            else if(k==18 || k==22)part=feet[k==18?0:1];
            Swivel(p.bone[j],AroundY(rigid+correction*part));
        }
        const float memory=lead*(1.f-Rise(play,0.f,.344f));
        Incline(m,p,0,.47f*memory,0.f);Gaze(m,p,AroundY(.52f*memory));
        rest=std::remainder(startAngle+aim*body,XM_2PI);
        if(play>=1.f){turning=false;priorLead=0.f;rest=std::remainder(startAngle+aim,XM_2PI);}
    }
    // The runner drives a longer backward arc with speed. A slightly
    // later opening elbow lets the hand clear the belt on the recovery.
    // Include the roll joints and fingers in their respective arm frames.
    void Carry(const Library& m,Pose& p,float force,float intensity){
        if(!parent || force<.0002f)return;
        for(int side=0;side<2;++side){
            const int k=side?m.Joint("upperarm_l"):8;
            auto& b=p.bone;
            const auto d=b[k+1].p-b[k].p;
            const float trailing=-XMVectorGetZ(d)/std::max(.073f,Magnitude(d));
            const float open=Rise(trailing,-.472f,.834f);
            const float full=Rise(trailing,-.142f,.917f);
            const float shoulder=force*(open*(.155f+.017f*intensity)-.017f);
            const float elbow=force*((.319f-.033f*intensity)*full-.018f);
            const float lift=(side?-1.f:1.f)*force*open*.035f;
            const auto a=XMQuaternionRotationRollPitchYaw(shoulder,0.f,lift);
            const auto l=XMQuaternionRotationRollPitchYaw(shoulder+elbow,0.f,lift);
            const auto palm=XMQuaternionRotationRollPitchYaw(shoulder+.72f*elbow,0.f,lift);
            for(int i=k;i<k+20;++i){
                auto& joint=b[i];
                const auto r=(i==k || i==k+3)?a:(i==k+1 || i==k+4)?l:palm;
                joint.q=XMQuaternionNormalize(XMQuaternionMultiply(joint.q,r));
                BindPosition(m,p,i,parent[i]);
            }
        }
    }
    float drive=0.f,brakeLoad=0.f;
    void Walk(Library& m,Pose& p,float dt,float dist,float direction,bool walking){
        const float slope=std::abs(direction);
        const float reverse=Rise(slope,1.487f,2.978f);
        const float quick=Rise(effort,1.78f,3.25f);
        const float flank=(1.f-quick*(1.f-.644f*Rise(slope,1.077f,1.818f)))*(1.f-reverse);
        const float cross=Rise(slope,.088f,.656f)*flank;
        const float side=Rise(slope,.688f,1.39f)*flank;
        const bool left=direction<0.f;
        const float jog=Rise(effort,1.297f,2.96f);
        // A full-speed reversal needs one gathering step before the next
        // push. Do not throw the sprint heel out in the old direction.
        const float mismatch=std::abs(Intent(pilot-rendered));
        const float anticipate=opening<0 && room%8!=6 && walking?
            Rise(mismatch,.462f,1.474f)*Rise(forward,.54f,.982f)*Rise(effort,3.137f,5.644f):0.f;
        cutBack+=(anticipate-cutBack)*(1.f-std::exp(-dt*(anticipate>cutBack?27.82f:11.03f)));
        const float run=Rise(effort,2.92f,4.61f);
        const auto* dash=m.Find("Dash");
        const auto* sprint=m.Find("Sprint");
        const float fast=dash?Rise(effort,4.67f,6.89f):0.f;
        const Take* gait[7]={m.Find("Walk"),m.Find("Jog"),sprint,dash?dash:sprint,m.Find(left?"CrossStep_L":"CrossStep_R"),
                             m.Find(left?"Side_L":"Side_R"),m.Find("Reverse")};
        const float blend[7]={1.f,jog,run,fast,cross,side,reverse};
        // All cycles use the same contact convention. The right step lands
        // at zero and the left step lands at one half. Stance ends are
        // different for the leading and trailing leg of a lateral step.
        constexpr float toeOff[7][2]={{.595f,.595f},{.355f,.355f},{.283f,.283f},{.219f,.219f},
            {.561f,.595f},{.567f,.547f},{.624f,.624f}};
        float release[2]{},strideLength=0.f,swivel=0.f;
        for(int i=0;i<7;++i){
            if(!gait[i])return;
            const auto advance=gait[i]->tag.advance;
            const float size=std::sqrt(advance.x*advance.x+advance.z*advance.z);
            const float heading=std::atan2(std::abs(advance.x),advance.z);
            strideLength+=blend[i]*(size-strideLength);
            swivel+=blend[i]*(heading-swivel);
            for(int j=0;j<2;++j){
                const int sourceFoot=left?j:1-j;
                release[j]+=blend[i]*(toeOff[i][sourceFoot]-release[j]);
            }
        }
        const float compact=PiratePrologue::Anchorage::shore()?(.94f-.036f*Rise(std::abs(angular),1.f,3.2f)):1.f;
        const float stride=std::max(.46f,strideLength*compact);
        const float bearing=direction-std::copysign(swivel,direction);
        const float diff=std::remainder(bearing-course,XM_2PI);
        course=std::remainder(course+diff*(1.f-std::exp(-dt*21.f)),XM_2PI);
        const float advance=walking?dist:dt*(.47f*speed);
        float progress=std::min(2.42f*dt,advance/stride);
        // The outside leg has farther to travel on a tight walking arc.
        // Shorten the stride before the support passes under the other hip.
        const float edge=(room%8!=6 && opening<0 && walking)?Rise(forward,.56f,.933f):0.f;
        const float steerRate=std::max(std::abs(spin),std::abs(angular)*.831f);
        const float circle=Rise(std::max(steerRate,std::abs(Intent(pilot-rendered))*5.f),.654f,3.978f)*edge*(1.f-Rise(effort,1.56f,2.671f));
        progress=std::max(progress,dt*(1.85f+.184f*circle)*circle);
        if(opening>=0 && openingAge<1.f){
            progress=std::max(progress,dt*(.66f+.647f*(1.f-Rise(effort+.15f*surge,1.32f,2.617f))));
            openingAge=std::min(1.f,openingAge+progress/.339f);
        }
        if(((opening>=0 && openingAge>=1.f) || (opening<0 && banking>.003f)) && effort<2.49f){
            float catchUp=0.f;
            for(auto& support:sole){
                const float load=1.f-Rise(support.priorHeight,.009f,.031f);
                const float carried=forward*support.carry.z+lateral*support.carry.x;
                catchUp=std::max(catchUp,load*(-carried-.022f));
            }
            const float soft=Rise(reachAge,.246f,.38f)*(1.f-Rise(effort,1.60f,2.41f));
            progress=std::min(std::max(progress,dt*2.256f),progress+dt*std::min(1.07f,13.28f*catchUp/stride)*soft);
        }
        phase=std::fmod(phase+progress,1.f);
        for(int j=0;j<2;++j){
            const float legPhase=std::fmod(phase+(j?.5f:0.f),1.f);
            const float swingPhase=(legPhase-release[j])/(1.f-release[j]);
            const float arc=Window(swingPhase,0.f,.249f,.759f,1.f);
            arcHeight[j]=arc*(PiratePrologue::Anchorage::shore()?.0238f:.0305f)*Rise(mix,.168f,.824f);
        }
        Pose cycle;
        auto flow=[&](Pose& dest,float position){
            for(int i=0;i<7;++i)if(blend[i]>.00001f){
                if(i==0 || blend[i]>.99999f)Sample(m,dest,gait[i],position*gait[i]->Span(),true);
                else{
                    Pose layer;
                    Sample(m,layer,gait[i],position*gait[i]->Span(),true);
                    ChainMix(m,dest,layer,blend[i],parent);
                }
            }
        };
        flow(cycle,phase);
        if(PiratePrologue::Anchorage::shore()){
            // A shorter stride has a slightly faster cadence at the same
            // world speed. Keep the lateral base, especially in a crossover.
            for(const auto& boot:sole)if(boot.shoe>=0){
                auto& ankle=cycle.bone[boot.shoe];
                ankle.p=XMVectorSetZ(ankle.p,XMVectorGetZ(ankle.p)*compact);
            }
        }
        // Use the bearing of travel for the arriving boot. It will carry
        // the hips through the last part of the turn after heel contact.
        if(opening>=0){
            float error=Intent(pilot-rendered);
            const float forecast=std::clamp(.133f*angular,-.854f,.854f)*(1.f-Rise(effort,1.756f,3.358f));
            const float turn=std::clamp(error+forecast,-1.75f,1.75f);
            const float steer=Window(reachAge,.05f,.20f,.368f,.492f);
            auto& leg=sole[opening];
            auto& ankle=cycle.bone[leg.shoe];
            auto& toe=cycle.bone[leg.tip];
            const auto rotate=AroundY(turn*steer);
            auto anchor=XMVector3Rotate(ankle.p,rotate);
            float trim=.117f*(1.f-Rise(effort,1.31f,2.55f))*Window(reachAge,.03f,.16f,.348f,.5f);
            anchor-=XMVector3Rotate(XMVectorSet(0,0,trim*XMVectorGetZ(ankle.p),0),rotate);
            const float sign=opening?-1.f:1.f;
            const auto stepOut=std::max(.067f*Rise(std::abs(turn),.2f,.79f),sign*XMVectorGetX(anchor));
            ankle.p=XMVectorSetX(anchor,sign*stepOut);
            const auto heading=AroundY(turn*Window(reachAge,0.f,.129f,.34f,.49f));
            ankle.q=XMQuaternionMultiply(ankle.q,heading);
            toe.q=XMQuaternionMultiply(toe.q,heading);
        }
        // While running through a sharp change of course, the next heel
        // reaches across the bend before the pelvis is square to the exit.
        // Keep the other boot behind the hip until the toe rolls clear.
        const float aimAhead=room%8!=6 && opening<0 && walking?
            std::clamp(Intent(pilot-rendered)+angular*.107f*(1.f-Rise(effort,1.5f,2.31f)),-1.36f,1.36f)*Rise(forward,.44f,.871f)*Rise(speed,.16f,1.213f):0.f;
        corner+=std::clamp((aimAhead-corner)*(1.f-std::exp(-dt*18.6f)),-7.4f*dt,7.4f*dt);
        const float steering=room%8!=6 && opening<0 && walking?
            Rise(std::abs(spin),.74f,4.05f)*Rise(forward,.434f,.89f)*Rise(speed,.16f,1.213f):0.f;
        banking+=(steering-banking)*(1.f-std::exp(-dt*(steering>banking?24.63f:13.6f)));
        if(std::abs(corner)>.001f || banking>.001f){
            for(int j=0;j<2;++j){
                auto& ankle=cycle.bone[sole[j].shoe];
                auto& tip=cycle.bone[sole[j].tip];
                const float t=std::fmod(phase+(j?.5f:0.f),1.f);
                const float mobility=Rise(t,.586f,.932f)+1.f-Rise(t,.018f,.226f);
                const float s=j?-1.f:1.f;
                // Keep the outside boot parallel to the weight-bearing one until
                // it can sweep around the toe, then let it point into the bend.
                const float outside=Rise(-s*corner,.022f,.443f)*(1.f-Rise(effort,1.71f,2.89f));
                const float follow=.864f-.797f*outside;
                const auto q=AroundY(follow*corner*mobility);
                auto point=XMVector3Rotate(ankle.p,q);
                // Tuck the receiving knee closer to the hip for the catch.
                const float gather=cutBack*(.46f+.54f*mobility);
                point-=GroundVector(point)*(.677f*gather);
                const float space=XMVectorGetX(point)*s;
                const float soleEdge=XMVectorGetX(ankle.p)*s;
                const float use=Rise(-space,-.064f,.013f);
                const float reserve=space+use*std::max(0.f,std::min(soleEdge,.055f)-space);
                const float reach=.117f*banking*Rise(s*spin,.626f,5.23f)*mobility;
                ankle.p=XMVectorSetX(point,(reserve+reach)*s);
                ankle.q=XMQuaternionMultiply(ankle.q,q);
                tip.q=XMQuaternionMultiply(tip.q,q);
            }
        }
        // A walk swings the hands a little after the opposite thigh. At
        // speed the elbow leads that thigh, and the wrist follows the elbow.
        const float ahead=.0308f+.0475f*Rise(effort,2.16f,6.957f)*Rise(forward,.41f,.927f);
        const float armLead=std::min(.155f,ahead*effort/stride)*(.24f+.76f*Rise(reachAge,.205f,.724f));
        if(parent && armLead>.0002f){
            Pose arms;
            flow(arms,std::fmod(phase+armLead,1.f));
            for(int i=2;i<int(m.joints.size());++i){
                const int g=m.joints[i].source;
                if(g<6 || g>15)continue;
                const auto q=RelativeRotor(arms,i,parent);
                cycle.bone[i].q=XMQuaternionNormalize(XMQuaternionMultiply(q,cycle.bone[parent[i]].q));
                BindPosition(m,cycle,i,parent[i]);
            }
        }
        if(std::abs(course)>.00001f){
            const auto rotate=AroundY(course);
            for(size_t j=0;j<m.joints.size();++j)Swivel(cycle.bone[j],rotate);
            Incline(m,cycle,0,-std::clamp(course*.34f,-.53f,.53f),0.f);
            Gaze(m,cycle,AroundY(-std::clamp(course*.5f,-.66f,.66f)));
        }
        const float weight=Rise(mix,.017f,.977f);
        if(parent && reachAge<.362f){
            // The first foot must clear the ground before the opposite hand
            // has finished letting go of a resting gesture.
            Pose upper=p;
            ChainMix(m,upper,cycle,std::min(weight,Rise(reachAge,0.f,.318f)),parent);
            ChainMix(m,p,cycle,weight,parent);
            for(int j=2;j<int(m.joints.size());++j){
                const auto k=m.joints[j].source;
                if(k<6 || k>15)continue;
                const auto q=RelativeRotor(upper,j,parent);
                p.bone[j].q=XMQuaternionMultiply(q,p.bone[parent[j]].q);
                BindPosition(m,p,j,parent[j]);
            }
        }else ChainMix(m,p,cycle,weight,parent);
        bank+=(std::clamp(-angular*.047f,-.183f,.183f)*Rise(speed,.55f,3.f)-bank)*(1.f-std::exp(-dt*12.17f));
        const float push=weight*Rise(forward,.36f,.936f)*Rise(effort,.62f,3.55f);
        const float paceUp=Rise(effort,2.67f,7.396f);
        Carry(m,p,push*(.522f+.478f*paceUp),drive);
        const float pitch=push*(.051f-.029f*paceUp+drive*.219f+.098f*cutBack);
        Incline(m,p,pitch+std::clamp(surge*.011f,-.12f,.113f),.021f*angular*weight,bank);
        Gaze(m,p,XMQuaternionRotationRollPitchYaw(-.0041f*surge-.847f*pitch,.037f*angular*weight,-.56f*bank));
    }
    XMVECTOR Across(const Pose& p)const{
        const auto v=GroundVector(p.bone[sole[0].upper].p-p.bone[sole[1].upper].p);
        return XMVector3Normalize(v);
    }
    // The lifted boot travels around the stance leg. Check heel, instep and
    // toe in the pelvis frame before asking either knee to take the weight.
    void OpenLane(const Pose& p){
        const auto across=Across(p);
        const auto depth=XMVector3Cross(across,XMVectorSet(0,1,0,0));
        float free[2]{};
        XMVECTOR path[2][4];
        for(int j=0;j<2;++j){
            auto& leg=sole[j];const auto& ankle=p.bone[leg.shoe];
            const float h=braking?leg.height:leg.height+XMVectorGetY(leg.goal-ankle.p);
            free[j]=Rise(h,.009f,opening>=0?.038f:.058f-.038f*banking*(1.f-Rise(effort,1.65f,2.f)));
            const auto f=XMVector3Rotate(XMVectorSet(0,-.065f,-.036f,0),ankle.q)+leg.goal;
            const auto t=XMVector3Rotate(XMVectorSet(0,-.088f,.206f,0),ankle.q)+leg.goal;
            path[j][0]=leg.goal;path[j][1]=f;path[j][2]=.5f*(f+t);path[j][3]=t;
        }
        const float mobile=free[0]+free[1];
        if(mobile<.0002f)return;
        float width=0.f;
        for(auto a:path[0])for(auto b:path[1]){
            const auto v=a-b;
            const float x=Dot3(across,v),z=std::abs(Dot3(depth,v));
            const float y=std::abs(XMVectorGetY(v));
            const float d=(1.f-Rise(z,.061f,.211f))*(1.f-Rise(y,.083f,.297f));
            const float overlap=.152f+.014f*banking-x;
            if(overlap>0)width=std::max(width,overlap*d*Rise(overlap,0,.044f));
        }
        if(opening>=0 || banking>.001f){
            const float gap=Dot3(across,sole[0].goal-sole[1].goal);
            const auto a=sole[0].goal-sole[1].goal;
            const float shape=1.f-(1.f-.997f*banking)*Rise(std::abs(Dot3(depth,a)),.336f,.595f)*Rise(std::abs(XMVectorGetY(a)),.105f,.187f);
            const float clear=std::max(.878f*width,shape*(.132f+.036f*banking-gap));
            width+=(clear-width)*(opening>=0?1.f:banking);
        }
        const float yield=std::min(.246f,width)/std::max(1.f,mobile);
        sole[0].goal+=across*(yield*free[0]);
        sole[1].goal-=across*(yield*free[1]);
    }
    // Change the bend plane around the hip-to-ankle axis. Neither the boot
    // contact nor the length of the femur and shin is modified by this pass.
    void ClearCuffs(Pose& p)const{
        const auto side=Across(p);
        XMVECTOR hip[2],ankle[2],knee[2],axis[2],velocity[2];
        for(int j=0;j<2;++j){
            const auto& leg=sole[j];hip[j]=p.bone[leg.upper].p;
            ankle[j]=p.bone[leg.shoe].p;knee[j]=p.bone[leg.lower].p;
            axis[j]=XMVector3Normalize(ankle[j]-hip[j]);
            velocity[j]=XMVector3Cross(axis[j],knee[j]-hip[j]);
        }
        float strongest=0.f,draw[2]{};
        for(float a:{-.18f,.01f,.21f,.351f,.506f})for(float b:{-.18f,.01f,.21f,.351f,.506f}){
            const auto x=XMVectorLerp(knee[0],ankle[0],a);
            const auto y=XMVectorLerp(knee[1],ankle[1],b);
            const auto d=x-y;
            const float r0=(a<0?.077f:a<.13f?.089f:.107f);
            const float r1=(b<0?.077f:b<.13f?.089f:.107f);
            const float gap=Magnitude(d),limit=r0+r1;
            if(gap>=limit)continue;
            const auto dir=XMVector3Normalize((d+side*.047f));
            const float hug=(limit-gap)*Rise(limit-gap,0.f,.036f);
            const float a0=Dot3(velocity[0],dir)*(1.f-a),a1=-Dot3(velocity[1],dir)*(1.f-b);
            const float lever=.0012f+a0*a0+a1*a1;
            if(hug>strongest){
                strongest=hug;
                draw[0]=std::clamp(hug*a0/lever,-.586f,.586f);
                draw[1]=std::clamp(hug*a1/lever,-.586f,.586f);
            }
        }
        if(strongest<.00001f)return;
        for(int j=0;j<2;++j){
            const auto& leg=sole[j];
            auto& upper=p.bone[leg.upper];auto& lower=p.bone[leg.lower];
            const auto delta=XMQuaternionRotationNormal(axis[j],draw[j]);
            lower.p=hip[j]+XMVector3Rotate(knee[j]-hip[j],delta);
            upper.q=XMQuaternionMultiply(upper.q,SwingBetween(knee[j]-hip[j],lower.p-hip[j]));
            lower.q=XMQuaternionMultiply(lower.q,SwingBetween(ankle[j]-knee[j],ankle[j]-lower.p));
        }
    }
    // Cascade two rotary followers in parent space. Integrate a ramp between
    // samples, so a frame split does not change the timing of the arm swing.
    struct Follower {
        XMVECTOR target,leading,trailing;
        XMVECTOR Step(XMVECTOR q,float h,float e,float a,float b,bool first){
            if(first){target=leading=trailing=q;return q;}
            if(XMVectorGetX(XMVector4Dot(target,q))<0.f)q=-q;
            const auto along=q-target;
            trailing=XMQuaternionNormalize(trailing*e+leading*(h*e)+target*(1.f-(1.f+h)*e)+along*b);
            leading=XMQuaternionNormalize(leading*e+target*(1.f-e)+along*a);
            target=q;
            return trailing;
        }
    } swing[2][6]{};
    bool armCold=true;
    void FollowArm(const Library& m,Pose& p,float dt){
        if(!parent || dt<.00001f)return;
        const float h=std::max(.015f,dt*(49.45f-12.28f*Rise(forward,.59f,.911f)*(1.f-Rise(reachAge,.19f,.68f))));
        const float e=std::exp(-h),a=1.f-(1.f-e)/h,b=1.f+e-2.f*(1.f-e)/h;
        for(int s=0;s<2;++s){
            const int k=sleeves.shoulder[s]-1;
            if(k<0)continue;
            XMVECTOR sample[21];
            for(int j=k;j<k+21;++j)sample[j-k]=RelativeRotor(p,j,parent);
            for(int j=k;j<k+21;++j){
                const auto q=j<k+6?swing[s][j-k].Step(sample[j-k],h,e,a,b,armCold):sample[j-k];
                p.bone[j].q=XMQuaternionNormalize(XMQuaternionMultiply(q,p.bone[parent[j]].q));
                BindPosition(m,p,j,parent[j]);
            }
        }
        armCold=false;
    }
    // Approach the outside edge of the sash on a round arc, before the
    // detailed, moving contact profile has to deflect a descending finger.
    float corridor=0.f,openingRate=0.f;
    void ClearBelt(const Library& m,Pose& p,float dt){
        const float toward=(rise || (elapsed<.241f && corridor>.002f))?1.f:0.f;
        const float omega=toward?25.75f:14.4f;
        const float error=corridor-toward;
        const float accel=openingRate+error*omega;
        const float decay=std::exp(-omega*dt);
        corridor=toward+(error+accel*dt)*decay;
        openingRate=(openingRate-omega*accel*dt)*decay;
        if(!parent || corridor<.0001f)return;
        const bool bell=m.joints.size()==71;
        const bool lola=m.joints.size()==67;
        const auto chest=p.bone[4];
        const auto toChest=XMQuaternionConjugate(chest.q);
        for(int side=0;side<2;++side){
            auto& b=p.bone;
            const int k=sleeves.shoulder[side];
            if(k<0)continue;
            const float s=side?-1.f:1.f;
            const auto wrist=XMVector3Rotate(b[k+2].p-chest.p,toChest);
            const float x=XMVectorGetX(wrist)*s,y=XMVectorGetY(wrist),z=XMVectorGetZ(wrist);
            const float low=Rise(-y,-.069f,.232f);
            const float quick=Rise(effort,1.211f,3.477f);
            const float reduction=(1.f-quick)*(bell?.079f:lola?.055f:.062f);
            const float target=(bell?.355f:lola?.314f:(side?.365f:.328f))-reduction-.017f*Rise(z,.215f,.417f);
            const float d=std::sqrt(.002f+x*x+(z-.117f)*(z-.117f)*1.144f);
            const float gap=target-d;
            const float need=.5f*(gap+std::sqrt(gap*gap+.005f));
            const float angle=std::min(.538f,need/std::max(.301f,.048f-y));
            // The captain's long left coat tail rises past his relaxed hand
            // when he pivots out of a backstep. Give it a little extra room.
            const float skirt=bell && side?.038f*Rise(-y,.352f,.467f)*Window(z,-.202f,-.046f,.144f,.29f):0.f;
            // The fitted jacket flares between the buckle and the ribs.
            // Sample the forearm as well as the wrist: a bent elbow may
            // reach this point while the fingers are already well ahead.
            float elbowRoom=0.f;
            if(lola || bell){
                const auto forearm=XMVectorLerp(b[k+1].p,b[k+2].p,.243f);
                const auto v=XMVector3Rotate(forearm-chest.p,toChest);
                const float edge=(bell?.377f:.323f)-s*XMVectorGetX(v);
                const float waist=Window(XMVectorGetY(v),-.429f,-.334f,-.214f,-.135f);
                const float fold=Window(XMVectorGetZ(v),-.142f,-.039f,.134f,.264f);
                elbowRoom=waist*fold*std::min(.183f,1.668f*(edge+std::sqrt(edge*edge+.000447f)));
            }
            const float turn=(angle+skirt+elbowRoom)*low*Rise(x,-.087f,.135f)*corridor;
            const float sweep=Rise(z,.273f,.642f);
            const auto axis=XMVector3Rotate(XMVectorSet(-sweep,0,s*(1.f-.718f*sweep),0),chest.q);
            const auto step=XMQuaternionRotationAxis(axis,turn);
            const auto pivot=b[k].p;
            for(int j=k;j<k+20;++j){
                b[j].p=pivot+XMVector3Rotate(b[j].p-pivot,step);
                b[j].q=XMQuaternionMultiply(b[j].q,step);
            }
        }
    }
    // Move the elbow around the unbroken shoulder-to-wrist line. The
    // fingers, the wrist orientation, and both segment lengths are fixed.
    void ReelIn(const Library& m,Pose& p){
        if(!parent || corridor<.0001f)return;
        auto& b=p.bone;
        const auto acrossChest=XMVector3Rotate(XMVectorSet(1,0,0,0),b[4].q);
        const float home=m.joints.size()==71?.339f:m.joints.size()==67?.287f:.265f;
        for(int side=0;side<2;++side){
            const int k=sleeves.shoulder[side];
            if(k<0)continue;
            const float s=side?-1.f:1.f;
            const auto a=b[k].p;
            const auto line=b[k+2].p-a;
            const auto u=b[k+1].p-a;
            const auto axis=XMVector3Normalize(line);
            const float err=Dot3(acrossChest,b[k+1].p-b[4].p)*s-home;
            const float roll=Dot3(acrossChest,XMVector3Cross(axis,u));
            const float slack=.5f*(err+std::sqrt(err*err+.00094f));
            const float ready=Rise(roll,-.055f,.061f)*Rise(Magnitude(line),.191f,.411f);
            const float amount=.836f*std::tanh(7.75f*slack)*ready*corridor;
            if(amount<.00001f)continue;
            const auto turn=XMQuaternionRotationNormal(axis,-s*amount);
            const auto prev=b[k+1].p;
            b[k+1].p=a+XMVector3Rotate(u,turn);
            const auto low=SwingBetween(b[k+2].p-prev,b[k+2].p-b[k+1].p);
            const auto high=SwingBetween(u,b[k+1].p-a);
            for(int j:{k,k+1,k+3,k+4}){
                const auto q=(j==k+4)?low:(j==k)?BlendRotation(high,turn,.47f):turn;
                b[j].q=XMQuaternionMultiply(b[j].q,q);
            }
            BindPosition(m,p,k+3,k);
            BindPosition(m,p,k+4,k+1);
        }
    }
    // The clips already carry the walk cycle. Add only the part that
    // depends on the player's route and changes of speed. Integrating the
    // damped oscillator in closed form keeps it stable at a camera cut.
    struct Sway {
        XMVECTOR value{},rate{};
        XMVECTOR Move(XMVECTOR target,float freq,float dt){
            const float drag=freq*.64f;
            const float omega=freq*.76837491f;
            const float shrink=std::exp(-drag*dt);
            const float c=std::cos(omega*dt),s=std::sin(omega*dt)/omega;
            const auto off=value-target;
            value=target+(off*(c+drag*s)+rate*s)*shrink;
            rate=(rate*(c-drag*s)-off*(freq*freq*s))*shrink;
            return value;
        }
    } wave[5]{};
    void FollowWake(const Library& m,Pose& p,float dt){
        if(!parent)return;
        const bool lola=m.joints.size()==67;
        const bool bell=m.joints.size()==71;
        if(!bell && !lola)return;
        const int root=lola?62:68,count=lola?5:3;
        const float lean=std::clamp(angular*.113f,-1.f,1.f);
        const float press=std::clamp(surge*.077f,-1.f,1.f);
        const float quick=Rise(speed,1.26f,6.84f)*Rise(forward,.16f,.874f);
        const float stream=std::max(0.f,forward)*Rise(speed,.2f,5.8f);
        const float s=lola?1.f:-1.f;
        // As the right shoulder comes back, centrifugal motion carries
        // the loose end of the ponytail above the rising sleeve.
        const float fan=lola?.337f*banking*Rise(spin,1.621f,6.747f)*Rise(speed,1.35f,3.165f):0.f;
        const auto driver=XMVectorSet(.023f*stream+.014f*press*forward,
            s*(.36f*quick+.164f*stream+.119f*press*forward)-.293f*lean,
            s*(.306f*quick+.072f*press)-.074f*lean-.098f*lateral*press+fan,0.f)*(bell?.427f:1.f);
        auto next=driver;
        XMVECTOR local[5];
        for(int k=0;k<count;++k)local[k]=RelativeRotor(p,root+k,parent);
        for(int k=0;k<count;++k){
            const int j=root+k;
            const float a=float(k)/float(count-1);
            const float weight=(1.63f-1.26f*a)/float(count);
            next=wave[k].Move(XMVectorLerp(next,driver,.205f),32.f-11.3f*a,dt);
            const auto q=XMQuaternionMultiply(local[k],p.bone[parent[j]].q);
            p.bone[j].q=XMQuaternionNormalize(XMQuaternionMultiply(q,XMQuaternionRotationRollPitchYawFromVector(next*weight)));
            BindPosition(m,p,j,parent[j]);
        }
    }
    void BalanceCorner(const Library& m,Pose& p,XMVECTOR origin,XMVECTOR dx,
                       XMVECTOR bias,float angle,int type,bool go,float dt){
        // Aim for the projected hip at mid-stance.
        // A short step into a tight bend needs room for both halves of
        // the pelvis to pass the same patch on the ground.
        if(go && banking>.001f && type!=6 && opening<0){
            const float stepIn=banking*(1.f-Rise(effort,1.56f,2.671f));
            const float before=std::clamp(Intent(angle-rendered),-2.59f,2.59f);
            const float future=std::clamp(before+.086f*angular,-.573f,.573f);
            const float carry=std::clamp(before+.036f*angular,-.75f,.75f);
            const auto turn=AroundY(future-before);
            const auto heading=AroundY(carry-before);
            for(int j=0;j<2;++j){
                auto& limb=sole[j];
                auto& ankle=p.bone[limb.shoe];
                const float sign=j?-1.f:1.f;
                const float position=std::fmod(phase+(j?.5f:0.f),1.f);
                const float pass=Rise(position,.61f,.761f)+1.f-Rise(position,.17f,.589f);
                const float target=stepIn*pass;
                const float inch=std::clamp(.227f-position+(position>.585f?1.f:0.f),-.267f,.274f);
                auto point=XMVector3Rotate(XMVectorSet(sign*.197f,0,0,0),turn)
                    +XMVector3Rotate(XMVectorSet(0,0,.317f*inch,0),heading);
                ankle.p+=GroundVector(point+.765f*bias-ankle.p)*target;
            }
        }
        // Shift the body over the planted boot before changing support.
        // Only the pose moves. The controller keeps its world path.
        XMVECTOR shift=XMVectorZero();
        const float balance=go && !braking && opening<0 && type!=6?
            Rise(banking,.065f,.59f)*(1.f-Rise(effort,1.62f,2.47f)):0.f;
        if(balance>.001f){
            const auto cross=XMVector3Rotate(Across(p),AroundY(.064f*spin));
            const auto front=XMVector3Cross(cross,XMVectorSet(0,1,0,0));
            float total=0.f;
            for(int j=0;j<2;++j){
                const auto& foot=sole[j];
                const float pressure=1.f-Rise(foot.priorHeight,.002f,.020f);
                const auto v=XMVector3Rotate(seen.bone[foot.shoe].p,origin)-dx-p.bone[1].p;
                const float sign=j?-1.f:1.f;
                const float base=sign*Dot3(v,cross);
                const float depth=Dot3(v,front);
                const float displacement=std::min(base-.077f,0.f)+std::max(base-.219f,0.f);
                const float support=depth-std::clamp(depth,-.254f,.234f);
                shift+=(cross*(displacement*sign)+front*support)*pressure;
                total+=pressure;
            }
            shift=LimitLength(shift*(balance/std::max(1.f,total)),.184f);
        }
        ballast=XMVector3Rotate(ballast,origin);
        ballast+=LimitLength((shift-ballast)*(1.f-std::exp(-dt*(balance>.25f?19.2f:13.f))),dt*1.66f);
        for(size_t j=0;j<m.joints.size();++j)p.bone[j].p+=ballast;
    }
    void ReleaseForTurn(const Pose& p,XMVECTOR origin,XMVECTOR dx,int j,int type,bool go,float tight){
        // Roll off a loaded heel before the pelvis crosses it. The swing
        // boot can then receive the turn on the far side of the sole.
        const bool exchange=type!=6 && ((go && opening<0 && banking>.024f) || (!go && mix>.208f && reachAge>.259f && std::abs(spin)>2.33f));
        if(exchange && sole[j].unwind<=0.f && sole[j].priorHeight<.022f){
            const auto across=Across(p);
            const float sign=j?-1.f:1.f;
            const auto point=XMVector3Rotate(seen.bone[sole[j].shoe].p,origin)-dx;
            const auto other=XMVector3Rotate(seen.bone[sole[1-j].shoe].p,origin)-dx;
            const float side=sign*Dot3(across,point-p.bone[1].p);
            const float channel=sign*Dot3(across,point-other);
            const float inside=spin*sign;
            const auto face=XMVector3Cross(across,XMVectorSet(0,1,0,0));
            const float approach=Dot3(face,point-p.bone[1].p)*inside;
            const float rear=Rise(-Dot3(face,point-p.bone[1].p),.210f,.327f);
            const float speedOff=Rise(approach,.088f,.534f);
            const float progress=std::fmod(phase+(j?.5f:0.f),1.f);
            const bool otherFree=sole[1-j].unwind<.036f && (sole[1-j].priorHeight<.025f || channel<.147f || side<-.014f || rear>.48f);
            const bool phaseReady=progress>.327f && progress<.828f;
            const bool aboutToCross=side<.038f*speedOff-.067f
                || (channel<.124f && side<.069f && approach>.123f);
            const bool trailing=tight>.29f && rear>.397f && progress>.401f && sole[1-j].priorHeight<.018f;
            if((!go || effort>1.86f || (otherFree && phaseReady)) &&
                ((aboutToCross && speedOff>.015f) || trailing))sole[j].unwind=.19f;
        }
    }
    void FollowAnkles(const Pose& p,XMVECTOR origin,XMVECTOR dx,float dt,bool go){
        OpenLane(p);
        if(go && banking>.001f){
            const auto across=Across(p);
            float free[2]{};
            for(int j=0;j<2;++j){
                auto& leg=sole[j];
                const auto pos=XMVector3Rotate(seen.bone[leg.shoe].p,origin)-dx;
                const float below=leg.height+XMVectorGetY(leg.goal-p.bone[leg.shoe].p);
                const auto next=pos+XMVector3Rotate(leg.ankleSpeed,origin)*dt*Rise(below,.009f,.048f);
                const float motion=Rise(std::max(below,leg.priorHeight),.007f,.031f);
                const float touch=Rise(leg.priorHeight,.010f,.021f)*(1.f-Rise(below,.006f,.027f));
                const float mild=std::max(std::exp(-dt*32.68f)*motion,.812f*touch*std::max(1.f-Rise(effort,1.66f,2.73f),cutBack))*banking;
                const auto difference=GroundVector(next-leg.goal);
                leg.goal+=LimitLength(difference,.209f)*mild;
                const float bend=motion*Rise(banking,.043f,.398f)*(1.f-Rise(effort,1.67f,2.079f));
                const auto stroke=GroundVector(leg.goal-pos);
                leg.goal+=(LimitLength(stroke,dt*6.714f)-stroke)*bend;
                free[j]=Rise(below,.011f,.052f);
            }
            // Momentum can erase the passing space between two airborne
            // boots on a sprint reversal. Constrain only that component.
            const auto delta=sole[0].goal-sole[1].goal;
            const float gap=Dot3(across,delta);
            const float loss=std::clamp(.182f-gap,0.f,.236f);
            const auto forwardAxis=XMVector3Cross(across,XMVectorSet(0,1,0,0));
            const float close=1.f-Rise(std::abs(Dot3(forwardAxis,delta)),.177f,.431f);
            const float keep=loss*close*Rise(cutBack,.052f,.478f)/std::max(1.f,free[0]+free[1]);
            sole[0].goal+=across*(keep*free[0]);
            sole[1].goal-=across*(keep*free[1]);
        }
    }
    void Evaluate(Library& m,Pose& p,const XMMATRIX& frame,bool walking,int type,float now){
        const int space=Stage()*8+type;
        float dt=now-time;
        if(dt==0.f && space==room){
            for(size_t i=0;i<m.joints.size();++i)p.bone[i]=seen.bone[i];
            for(size_t i=0;i<m.keys.size();++i)p.value[i]=seen.value[i];
            return;
        }
        const float unit=std::max(.15f,ScaleOf(frame));
        XMFLOAT3 foot{};XMStoreFloat3(&foot,frame.r[3]);
        const float angle=std::atan2(XMVectorGetX(frame.r[2]),XMVectorGetZ(frame.r[2]));
        const bool cut=room!=space || dt<=0.f || dt>.215f ||
            Magnitude(GroundVector(XMLoadFloat3(&foot)-XMLoadFloat3(&at)))>1.65f;
        if(cut){Init(m,space,now,foot,angle);dt=1.f/60.f;}
        if(sole[0].tread.empty()||sole[1].tread.empty())return;
        const auto step=GroundVector(XMLoadFloat3(&foot)-XMLoadFloat3(&at))/unit;
        const auto dx=XMVector3Rotate(step,AroundY(-angle));
        const auto origin=AroundY(std::remainder(yaw-angle,XM_2PI));
        const float len=Magnitude(dx);
        const float rate=1.f-std::exp(-dt*18.74f);
        const float velocity=walking?std::min(len/dt,11.f):0.f;
        const float old=speed;
        speed+=rate*(velocity-speed);
        const float a=std::clamp((speed-old)/dt,-15.f,15.f);
        surge+=rate*(a-surge);
        pilot=angle;pilotRate=std::clamp(std::remainder(angle-yaw,XM_2PI)/dt,-7.65f,7.65f);
        angular+=rate*(pilotRate-angular);
        if(walking && len>.00001f){
            const float dir=std::atan2(XMVectorGetX(dx),XMVectorGetZ(dx));
            const float before=std::atan2(lateral,forward);
            const float f=speed<.12f || !rise?1.f:1.f-std::exp(-dt*35.f);
            const float delta=std::remainder(dir-before,XM_2PI);
            const float bound=!rise && mix<.054f?XM_2PI:dt*9.62f;
            const float heading=before+std::clamp(delta*f,-bound,bound);
            lateral=std::sin(heading);forward=std::cos(heading);
        }
        // Catch the last weight transfer while there is still a little
        // travel. Hysteresis prevents a slow joystick release from starting
        // a new step while the opposite heel is coming down.
        const bool slowing=velocity+.00081f<Magnitude(velocityLast);
        const float endGate=rise?(-surge>.927f && slowing?std::clamp(-surge*.127f,.363f,.572f):.075f)
                                :(braking?.577f:.075f);
        const bool go=walking && velocity>endGate;
        // A command can reverse in one input tick. Follow it with a bounded
        // angular speed, leaving a fraction of the error for the head to lead.
        if(go!=rise){
            if(mix<.067f || (go && reachAge>.393f) || (!go && std::abs(angular)<.25f))opening=-1;
            if(type!=6 && go && mix<.067f && sole[0].known){
                const float base=turning?startAngle:rest;
                float waiting=std::remainder(angle-base,XM_2PI);
                if(turning && std::abs(waiting)>2.741f && waiting*plan<0.f)waiting+=std::copysign(XM_2PI,plan);
                waiting-=std::remainder(hipYaw-base,XM_2PI);
                if(turning || std::abs(std::remainder(angle-base,XM_2PI))>.13f || std::abs(pilotRate)>.27f){
                    opening=(std::abs(waiting)<.24f && std::abs(pilotRate)>.34f?pilotRate:waiting)>0.f?0:1;
                    requestedTurn=waiting;
                    if(std::abs(sole[0].priorHeight-sole[1].priorHeight)>.018f)
                        opening=sole[0].priorHeight>sole[1].priorHeight?0:1;
                    for(auto& leg:sole){
                        leg.carry={};leg.unwind=0.f;leg.trail=0.f;
                    }
                    rendered=hipYaw;spin=hipRate;openingAge=0.f;
                    const auto inverse=AroundY(yaw-hipYaw);
                    arrival=seen;
                    for(size_t j=0;j<m.joints.size();++j)Swivel(arrival.bone[j],inverse);
                }
            }
        }
        const float pending=Intent(angle-rendered);
        requestedTurn=pending;
        const float pace=Rise(velocity+.15f*surge,1.85f,3.314f);
        const float gather=std::max(pace,Rise(openingAge,.73f,1.f));
        const float bound=5.06f+5.18f*gather;
        const float slowBend=(go && type!=6 && mix>.61f && opening<0)?Rise(forward,.42f,.92f)*(1.f-Rise(effort,1.48f,2.729f)):0.f;
        const float swivelSpeed=8.91f-3.629f*slowBend;
        const float wanted=opening>=0?std::clamp(pending*10.6f,-bound,bound):std::clamp(pending*18.3f,-swivelSpeed,swivelSpeed);
        const float boost=71.f-slowBend*46.87f;
        spin+=std::clamp(wanted-spin,-dt*boost,dt*boost);
        float turn=spin*dt;
        if(std::abs(turn)>std::abs(pending) && pending*turn>=0){turn=pending;spin=0;}
        rendered=std::remainder(rendered+turn,XM_2PI);
        if(go){sight=0.f;preparation=0.f;}
        if(go!=rise){
            if(go && mix<.067f){
                const float jog=Rise(velocity,1.48f,2.85f);
                const float cross=Rise(std::abs(lateral),.14f,.54f)*(1.f-Rise(std::abs(lateral),.69f,.984f));
                const auto base=seen.bone[sole[0].shoe].p-seen.bone[sole[1].shoe].p;
                const float look=XMVectorGetZ(base)*forward+XMVectorGetX(base)*lateral;
                freeBoot=std::abs(lateral)>.34f && forward>=-.61f && jog<.7f?(lateral<0.f?1:0):(look>0.f?1:0);
                if(opening>=0)freeBoot=opening;
                const float arc=forward<-.61f?.147f:.031f+.13f*Rise(forward,.21f,.75f)+.031f*cross;
                phase=(freeBoot?.0f:.5f)+arc*(1.f-jog)+.05f*jog;
            }
            if(!go){
                if(mix>.957f && reachAge>.33f)idleStart=now+.46f;
                if(effort>.72f && forward>.7f && mix>.28f){
                    stopAge=0.f;stopRun=effort>2.87f;
                }
            }
            if(go && mix<.12f)reachAge=0.f;
            finishing=go && mix<.19f && opening<0;
            braking=!go && mix>.1f && std::abs(angular)<.25f && sole[0].known && sole[1].known;
            if(braking){
                // Choose a low boot under the predicted centre, preferring a heel ahead of the hips.
                float contactScore[2]{};
                brakeForce=Rise(std::max(effort,old),4.35f,7.12f);
                for(int j=0;j<2;++j){
                    auto& leg=sole[j];leg.Capture(seen);
                    const auto d=GroundVector(leg.brakeShoe.p);
                    contactScore[j]=leg.brakeHeight+.069f*Magnitude(d)-(.092f+.345f*brakeForce)*(lateral*XMVectorGetX(d)+forward*XMVectorGetZ(d))
                        +.675f*brakeForce*Rise(-XMVectorGetZ(d)+XMVectorGetZ(dx),.139f,.352f);
                }
                stance=contactScore[1]<contactScore[0]?1:0;
                brakeYaw=angle;
            }
            elapsed=0.f;
        }
        if(go){
            const float accel=Rise(speed,1.77f,4.59f)*Rise(velocity,3.59f,6.54f);
            const float target=effort+(1.f-std::exp(-dt*(11.75f+9.8f*accel)))*(velocity-effort);
            effort=(!rise && mix<.09f)?velocity:effort+std::clamp(target-effort,-dt*7.6f,dt*(8.73f+9.11f*accel));
        }
        drive+=(Rise(surge,.82f,8.628f)-drive)*(1.f-std::exp(-dt*9.789f));
        rise=go;elapsed+=dt;
        mix+=std::clamp((go?Rise(speed,.05f,.82f):0.f)-mix,-dt*3.57f,dt*5.86f);
        stopAge+=dt;reachAge+=dt;
        if(turning && play>.417f && play<.69f && mix<.013f)
            idleStart=now+span*(1.f-play);
        if(go && mix>.99f && reachAge>.343f)idleStart=now+.43f;
        if(type!=6 && idleStart>-50.f)Layer(m,p,"Breathe",now-idleStart);
        if(stopAge<.61f){
            const float u=Clamp01(stopAge/.602f);
            const float strength=.778f*Window(u,0,.276f,.65f,1.f);
            ChainLayer(m,p,stopRun?"RunStop":"Stop",(stopRun?1.2f:.86667f)*(.476f+.524f*u),strength,parent);
        }
        arcHeight[0]=arcHeight[1]=0.f;
        if(opening>=0 && (reachAge>1.10f || (!go && mix<.013f)))opening=-1;
        if(opening>=0 && reachAge<.37f){
            for(size_t j=0;j<m.joints.size();++j)p.bone[j]=arrival.bone[j];
        }
        if(mix>.013f || go){
            if(finishing && mix<.974f){
                Pivot(m,p,dt,rendered);
            }else{
                finishing=false;turning=false;rest=rendered;priorLead=0.f;
            }
            Walk(m,p,dt,len,std::atan2(lateral,forward),go);
        }else{
            // Let steering die away even when no travel clip is sampled.
            banking*=std::exp(-dt*13.6f);
            corner*=std::exp(-dt*18.6f);
            cutBack*=std::exp(-dt*11.03f);
            Pivot(m,p,dt,rendered);
        }
        const float lag=-Intent(angle-rendered);
        if(std::abs(lag)>.00001f){
            const auto rotate=AroundY(lag);
            for(size_t j=0;j<m.joints.size();++j)Swivel(p.bone[j],rotate);
        }
        const float glance=std::clamp(-lag*.31f,-.258f,.258f);
        lookAhead+=std::clamp((glance-lookAhead)*(1.f-std::exp(-dt*16.2f)),-dt*2.34f,dt*2.34f);
        Gaze(m,p,AroundY(opening>=0?lookAhead*Rise(reachAge,.029f,.246f):lookAhead));
        // Critically damp only the velocity discontinuity at a start, reversal
        // or stop. No smoothing offset accumulates during a constant-speed run.
        const auto velocityNow=step/dt;
        inertia+=velocityLast-velocityNow;
        velocityLast=velocityNow;
        const float lambda=11.94f-6.61f*slowBend*std::max(banking,Rise(std::abs(pending),.17f,1.04f));
        const auto impulse=inertia+drift*lambda;
        drift=LimitLength((drift+impulse*dt)*std::exp(-lambda*dt),.253f);
        inertia=(inertia-impulse*(lambda*dt))*std::exp(-lambda*dt);
        const auto bias=XMVector3Rotate(drift,AroundY(-angle));
        for(size_t j=0;j<m.joints.size();++j)p.bone[j].p+=bias;
        if(parent)for(int j=2;j<int(m.joints.size());++j){
            const int k=m.joints[j].source;
            if(k!=18 && k!=22)BindPosition(m,p,j,parent[j]);
        }
        if(opening>=0 && reachAge<.426f){
            auto& limb=sole[opening];
            auto& goal=p.bone[limb.shoe].p;
            const float sign=opening?-1.f:1.f;
            const float weight=Window(reachAge,.074f,.211f,.298f,.426f)*Rise(forward,.55f,.90f);
            const float flare=std::clamp(angular*sign*.021f,0.f,.145f)*(1.f-Rise(effort,1.76f,2.97f));
            const auto anchor=XMVector3Rotate(seen.bone[sole[1-opening].shoe].p,origin)-dx;
            const float rollAcross=std::clamp(sign*XMVectorGetX(anchor)+.047f,0.f,.13f);
            const float reserve=rollAcross*(1.f-Rise(sole[1-opening].priorHeight,.008f,.079f))*(1.f-Rise(effort,1.65f,2.413f));
            const auto& other=seen.bone[sole[1-opening].shoe];
            const auto toe=anchor+XMVector3Rotate(XMVectorSet(0.f,-.091f,.222f,0.f),XMQuaternionMultiply(other.q,origin));
            const float forwardGap=std::abs(XMVectorGetZ(goal-toe));
            const float crossing=(1.f-Rise(forwardGap,.212f,.398f))*(1.f-Rise(sole[1-opening].priorHeight,.01f,.077f));
            const float shelf=std::clamp(.151f+sign*XMVectorGetX(toe),0.f,.331f)*crossing*(1.f-Rise(velocity,1.51f,2.30f));
            const float pad=std::max(.138f+flare+reserve,shelf)-sign*XMVectorGetX(goal);
            goal+=XMVectorSet(sign*std::clamp(pad,0.f,.22f)*weight,0.f,0.f,0.f);
        }
        BalanceCorner(m,p,origin,dx,bias,angle,type,go,dt);
        float settle=0.f;
        // A full reversal may start one tick after forward speed reaches zero.
        // Detect that command before the first braking heel is planted.
        const float brakeTurn=std::abs(std::remainder(angle-brakeYaw,XM_2PI));
        if(braking && (elapsed>.616f || brakeTurn>.734f || (elapsed<=.078f && brakeTurn>.029f && std::abs(angular)>1.12f)))
            braking=false;
        if(braking){
            Pose idle;
            Sample(m,idle,m.Find("Breathe"),0.f);
            for(int j=0;j<2;++j){
                const bool hold=j==stance;
                const float wait=.041f*(1.f-Rise(effort,1.62f,2.16f))*(1.f-Rise(sole[j].brakeHeight,.003f,.010f))*Rise(sole[stance].brakeHeight,.002f,.009f);
                const float u=hold?(elapsed-.263f)/.309f:(elapsed-.03f-wait+std::max(brakeForce,Rise(sole[j].brakeHeight,.011f,.043f))*.046f)/(.258f-wait);
                settle=std::max(settle,sole[j].Return(m,p,origin,dx,u,hold,Rise(elapsed,0,.07f+.069f*brakeForce),idle,brakeForce,dt));
            }
        }else for(int j=0;j<2;++j){
            const float tight=opening<0 && go?Rise(banking,.01f,.157f)*(1.f-Rise(effort,1.65f,2.f)):0.f;
            const bool canLift=!go || speed>1.941f || (surge<-.824f && effort>.211f) || (effort>1.815f && surge<-3.3f) || (arcHeight[1-j]<.003f && sole[1-j].priorHeight<.007f);
            float off=(go || opening>=0) && j==freeBoot?Window(reachAge,.0f,.071f,.136f,.293f):0.f;
            if(opening>=0 && j==opening)off*=1.f-Rise(openingAge,.51f,.931f);
            if(opening>=0 && j!=opening){
                const float goAround=Rise(std::abs(sole[j].trail),.394f,.74f);
                const bool pushOff=(velocity>1.656f && speed>.66f) || speed>1.68f;
                if(reachAge<.32f && goAround>.15f && sole[j].unwind<=0.f && pushOff)sole[j].unwind=.198f;
            }
            ReleaseForTurn(p,origin,dx,j,type,go,tight);
            const bool oppositeLow=banking>.258f && arcHeight[1-j]<.005f
                && sole[1-j].unwind<.025f && sole[1-j].priorHeight<.013f;
            const bool anchor=opening>=0 && j!=opening && openingAge<.979f && effort<1.656f;
            const bool turningOut=(opening>=0 && (reachAge<.697f || effort<2.161f))
                || (banking>.002f && effort<2.32f);
            settle=std::max(settle,sole[j].Aim(m,p,origin,dx,dt,speed,off,arcHeight[j],
                (canLift || oppositeLow) && !anchor,turning && !go && type!=6,turningOut,tight));
        }
        if(!braking && go && speed<1.86f && effort<1.98f && std::abs(angular)<.22f && sole[0].unwind<=0.f && sole[1].unwind<=0.f && arcHeight[0]<.003f && arcHeight[1]<.003f){
            float gap=.043f;
            for(auto& boot:sole)if(boot.shoe>=0)gap=std::min(gap,boot.height+XMVectorGetY(boot.goal-p.bone[boot.shoe].p));
            const float pressure=(1.f-Rise(speed,1.57f,1.86f))*(1.f-Rise(effort,1.59f,1.98f));
            const auto down=XMVectorSet(0,pressure*std::max(0.f,gap),0,0);
            for(size_t j=0;j<m.joints.size();++j)p.bone[j].p-=down;
            for(auto& boot:sole)boot.goal-=down;
        }
        FollowAnkles(p,origin,dx,dt,go);
        // Compress after heel arrival and extend through the airborne
        // interval. Do this in the support solve, before fitting the knees.
        const float active=Rise(mix,.26f,.958f)*Rise(effort,.36f,1.24f)*Rise(forward,.382f,.941f);
        const float flight=Rise(effort,1.86f,3.457f);
        const float bottom=.047f+.077f*flight;
        const float push=.5f+.5f*std::cos(2.f*XM_2PI*(phase-bottom));
        const float compress=active*(.012f+.0268f*flight)*push;
        const float arrest=braking?(.013f+.025f*brakeForce)*Window(elapsed,0.f,.119f,.156f,.375f):0.f;
        drop=std::max(settle,drop*std::exp(-dt*14.1f));
        // Release remaining load when a fresh command interrupts a stop.
        brakeLoad=std::max(arrest,brakeLoad*std::exp(-dt*12.18f));
        const float settleHeight=drop+(compress+brakeLoad+.046f*cutBack)*(PiratePrologue::Anchorage::shore()?.79f:1.f);
        for(size_t j=0;j<m.joints.size();++j){
            const auto k=m.joints[j].source;
            if(k!=17 && k!=18 && k!=21 && k!=22)p.bone[j].p-=XMVectorSet(0,settleHeight,0,0);
        }
        for(auto& leg:sole)leg.Plant(m,p);
        ClearCuffs(p);
        if(type!=6){FollowArm(m,p,dt);FollowWake(m,p,dt);}
        if(type!=6){ClearBelt(m,p,dt);sleeves.Guide(m,p,dt);ReelIn(m,p);}
        if(!cut && type!=6)for(auto& leg:sole){
            const auto before=XMVector3Rotate(seen.bone[leg.shoe].p,origin)-dx;
            leg.ankleSpeed=(p.bone[leg.shoe].p-before)/dt;
        }
        for(size_t i=0;i<m.joints.size();++i)seen.bone[i]=p.bone[i];
        for(size_t i=0;i<m.keys.size();++i)seen.value[i]=p.value[i];
        if(type!=6){
            const auto front=XMVector3Rotate(XMVectorSet(0,0,1,0),p.bone[1].q);
            const float compass=angle+std::atan2(XMVectorGetX(front),XMVectorGetZ(front));
            hipRate=std::clamp(std::remainder(compass-hipYaw,XM_2PI)/dt,-6.3f,6.3f);
            hipYaw=compass;
        }
        at=foot;yaw=angle;time=now;
    }
    void Advance(Library& m,Pose& p,const XMMATRIX& frame,bool walking,int type,Id id){
        const float now=Total(),t0=time,dt=now-t0;
        // Balance at the simulation rate even when QA or a slow frame skips
        // the whole footfall in a single draw. No change to simulation time.
        const auto begin=XMLoadFloat3(&at);
        if(room==Stage()*8+type && dt>.0207f && dt<.216f && Magnitude(GroundVector(frame.r[3]-begin))<1.65f){
            const float angle=yaw;
            const float end=std::atan2(XMVectorGetX(frame.r[2]),XMVectorGetZ(frame.r[2]));
            const float turn=std::remainder(end-angle,XM_2PI);
            const float unit=ScaleOf(frame);
            const int pieces=std::clamp(int(std::ceil(dt*60.f-.012f)),2,13);
            for(int i=1;i<pieces;++i){
                const float step=float(i)/pieces,t=t0+dt*step;
                const auto transform=XMMatrixScaling(unit,unit,unit)*XMMatrixRotationY(angle+turn*step)
                    *XMMatrixTranslationFromVector(XMVectorLerp(begin,frame.r[3],step));
                Pose temp;
                Layer(m,temp,"Breathe",t+float(id)*.937f);
                Evaluate(m,temp,transform,walking,type,t);
            }
        }
        Evaluate(m,p,frame,walking,type,now);
    }
};
inline StepClock pace[3];
inline void Step(Library& m,Pose& p,Id id,const XMMATRIX& world,bool moving){
    auto frame=world;
    if(id==Bell && g_game.mode==PlayerMode::DeckWalk)
        frame=world*XMMatrixInverse(nullptr,ShipVisualWorldMatrix(g_game.shipPosition,g_game.shipYaw));
    pace[id].Advance(m,p,frame,moving,int(g_game.mode),id);
}
