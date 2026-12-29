#pragma once
// Upper body in deck coordinates. Replayable pure pose correction; no gameplay timer.
namespace Studio { namespace Balance {
struct Pressure {
    float shelter=0,turn=0,lean=0,impact=0,side=0,elbows=0;
};
// Independent lead, weight shift and arm follow-through. The caller and
// renderer can sample at different rates without advancing an envelope.
inline Pressure Resolve(float delay,float duration,float cover,float shock,float turn,float bank,float roll,float kick,float side){
    const float age=duration-cover-delay;
    const float bend=Rise(age,0.f,.217f)*Rise(cover,0.f,.354f);
    const float arms=Rise(age,.026f,.411f)*Rise(cover,0.f,.434f);
    const float contact=Rise(.56f-shock,delay,.14f+delay)*Rise(shock,0.f,.391f);
    const float lean=bank-.124f*roll*contact;
    const float relief=kick<=0.f?0.f:std::sin(XM_PI*Clamp01((.38f-kick-.53f*delay)/(.38f-.53f*delay)));
    return {std::max(bend,.446f*contact),turn,std::clamp(lean,-.145f,.145f),
            std::max(0.f,relief)*std::max(0.f,relief),side,arms};
}
inline int Joint(const Library& m,unsigned code){
    for(size_t i=0;i<m.joints.size();++i)
        if(m.joints[i].source==code)return int(i);
    return -1;
}
inline void Rebase(JointPose& k,XMVECTOR a,XMVECTOR b,XMVECTOR change){
    k.p=b+XMVector3Rotate(k.p-a,change);
    k.q=XMQuaternionMultiply(k.q,change);
}
// Two linked segments with an immovable hand or boot. Use the animated elbow
// (or knee) as pole and carry its bending plane to the new axis by shortest arc.
inline bool Hinge(const Library& m,Pose& p,unsigned code,XMVECTOR shift){
    const int a=Joint(m,code),b=Joint(m,code+1),c=Joint(m,code+2);
    if(a<0 || b<0 || c<0)return false;
    const XMVECTOR base=p.bone[a].p,hinge=p.bone[b].p,tip=p.bone[c].p;
    const auto u=hinge-base,v=tip-hinge,newBase=base+shift;
    const auto target=tip-newBase;
    const float d=Magnitude(target),aa=Dot3(u,u),bb=Dot3(v,v);
    if(d<.001f || aa<.0001f || bb<.0001f)return false;
    const float k=(aa-bb+d*d)/(2.f*d);
    if(k*k>=aa)return false;
    const auto axis=target/d;
    const auto along=XMVector3Rotate(u,SwingBetween(tip-base,target));
    auto bend=along-axis*Dot3(along,axis);
    if(Dot3(bend,bend)<.0000001f){
        const auto pole=XMVectorSet(0,-.23f,code>=16?1.f:-1.f,0);
        bend=pole-axis*Dot3(pole,axis);
    }
    const auto first=axis*k+XMVector3Normalize(bend)*std::sqrt(aa-k*k);
    const auto delta1=SwingBetween(u,first),delta2=SwingBetween(v,target-first);
    for(size_t i=0;i<m.joints.size();++i){
        const auto j=m.joints[i].source;
        if(j==code)Rebase(p.bone[i],base,newBase,delta1);
        if(j==code+1)Rebase(p.bone[i],hinge,newBase+first,delta2);
    }
    return true;
}
inline void Lower(const Library& m,Pose& p,XMVECTOR shift,bool wheel=false){
    if(Dot3(shift,shift)<.0000000001f)return;
    // Check both chains first. Never move only one hip on an alternate skeleton.
    for(unsigned code:{16u,20u}){
        const int a=Joint(m,code),b=Joint(m,code+1),c=Joint(m,code+2);
        if(a<0||b<0||c<0)return;
        const auto u=p.bone[b].p-p.bone[a].p,v=p.bone[c].p-p.bone[b].p;
        const float reach=Magnitude(u+v-shift);
        if(reach>=Magnitude(u)+Magnitude(v)-.00001f || reach<=std::abs(Magnitude(u)-Magnitude(v))+.00001f)return;
    }
    Hinge(m,p,16,shift);
    Hinge(m,p,20,shift);
    for(size_t i=0;i<m.joints.size();++i){
        const auto group=m.joints[i].source;
        if(group>=1 && group<16 && (!wheel || group<=6 || group==11))p.bone[i].p+=shift;
    }
}
// Match only the upper-body gesture. Different planted stances and the
// animated catch step in the long take are intentionally left independent.
inline void OfferArm(const Library& m,Pose& p,const Pose& cover,unsigned code,float blend){
    if(blend<=.0001f)return;
    const int chest=Joint(m,3),a=Joint(m,code),b=Joint(m,code+1),c=Joint(m,code+2);
    if(chest<0||a<0||b<0||c<0)return;
    const auto chestChange=XMQuaternionMultiply(XMQuaternionConjugate(cover.bone[chest].q),p.bone[chest].q);
    auto landing=p.bone[a].p;
    const int joints[]={a,b,c};
    for(int k=0;k<3;++k){
        const int at=joints[k];
        const auto start=p.bone[at];
        const auto want=XMQuaternionMultiply(cover.bone[at].q,chestChange);
        const auto q=BlendRotation(start.q,want,blend);
        const auto change=XMQuaternionMultiply(XMQuaternionConjugate(start.q),q);
        for(size_t i=0;i<m.joints.size();++i)if(m.joints[i].source==code+unsigned(k)){
            auto& joint=p.bone[i];
            Rebase(joint,start.p,landing,change);
            if(k==2 && i!=size_t(at)){
                const auto palm=XMQuaternionMultiply(XMQuaternionConjugate(cover.bone[at].q),q);
                const auto finger=landing+XMVector3Rotate(cover.bone[i].p-cover.bone[at].p,palm);
                joint.p=XMVectorLerp(joint.p,finger,blend);
                joint.q=BlendRotation(joint.q,XMQuaternionMultiply(cover.bone[i].q,palm),blend);
            }
        }
        if(k!=2)landing+=XMVector3Rotate(p.bone[joints[k+1]].p-start.p,change);
    }
}
inline void Tension(const Library& m,Pose& p,float strength,float side){
    auto push=[&](std::string_view tag,float w){
        const int j=m.Index(tag);
        if(j>=0)p.value[j]=std::max(p.value[j],Clamp01(w));
    };
    push("LidTight",.59f*strength);
    push("BrowKnit",.71f*strength);
    push("LookLeft",-.29f*side);
    push("LookRight",.29f*side);
}
inline void Crew(Library& m,Pose& p,Id id,const Pressure& r,float time){
    const bool joe=id==Joe;
    const float h=r.shelter;
    const float impact=r.impact*(joe?1.f:.68f);
    const float lean=r.lean*(joe?.97f:1.14f);
    if(r.elbows>.0001f){
        Pose gesture;
        if(Sample(m,gesture,m.Find("Brace"),(joe?1.13f:1.23f)+.061f*std::sin(2.07f*time))){
            OfferArm(m,p,gesture,7,r.elbows*(joe?.87f:.79f));
            OfferArm(m,p,gesture,12,r.elbows*(joe?.79f:.94f));
        }
    }
    Lower(m,p,XMVectorSet(.14f*lean+.015f*r.side*impact,-h*(joe?.118f:.099f)-impact*.021f-.112f*std::abs(lean),-.043f*h,0));
    Incline(m,p,(joe?.215f:.255f)*h-.094f*impact,.062f*r.turn-.066f*r.side*impact,.76f*lean+.083f*r.side*impact);
    Gaze(m,p,XMQuaternionRotationRollPitchYaw(.077f*h+.05f*impact,.061f*r.turn*(1.f-h),-.63f*lean-.049f*r.side*impact));
    Tension(m,p,.91f*h+.45f*impact,r.turn);
}
inline void Helm(const Library& m,Pose& p,const Pressure& r,XMVECTOR breath){
    const auto waist=p.bone[m.Joint("pelvis")].p;
    const float h=r.shelter,impact=r.impact;
    // Keep the ribcage on the spine during an inhale. At the sternum
    // this is a four-millimetre roll, carried through the collarbones.
    const auto pump=XMQuaternionRotationRollPitchYaw(1.50f*XMVectorGetZ(breath)+.57f*XMVectorGetY(breath),0,-2.18f*XMVectorGetX(breath));
    const auto shelter=XMQuaternionRotationRollPitchYaw(.186f*h+.027f*impact,.034f*r.turn,.71f*r.lean+.054f*impact*r.side);
    const auto pivot=XMQuaternionMultiply(pump,shelter);
    const auto offset=XMVectorSet(.12f*r.lean,-h*.068f-.009f*impact,-.026f*h-.007f*impact,0);
    // Use only the measured change in hip position if a leg reaches its limit.
    Lower(m,p,offset,true);
    const auto hip=p.bone[m.Joint("pelvis")].p;
    for(unsigned code:{7u,12u}){
        const int j=Joint(m,code);if(j<0)continue;
        // Keep the palm, fingers, Palm, Wheel and Grip values on the sampled rim.
        const auto from=p.bone[j].p;
        const auto aim=hip+XMVector3Rotate(from-waist,pivot);
        Hinge(m,p,code,aim-from);
    }
    for(size_t i=0;i<m.joints.size();++i){
        const auto g=m.joints[i].source;
        if(g<2 || (g>6 && g!=11))continue;
        auto& j=p.bone[i];
        Rebase(j,hip,hip,pivot);
    }
    Tension(m,p,.84f*h+.43f*impact,r.turn);
}
} }
