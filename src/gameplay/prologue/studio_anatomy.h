#pragma once
// The blockout characters supply intentions, expressed as world-space
// rotations and endpoints. Rebuild the figure on the individual's own bones.
namespace Studio {
namespace Anatomy {
inline float Span(const Library& m,int a,int b){return Magnitude(CentreOf(m,a)-CentreOf(m,b));}
inline XMVECTOR Segment(const Library& m,const Pose& p,int j,int k){
    return XMVector3Rotate(CentreOf(m,k)-CentreOf(m,j),p.bone[j].q);
}
// Swing the bend plane with the link. Near an extended arm there may be
// no useful pole in the input. Continue through it using a relaxed pole.
inline void Fold(const Library& m,Pose& p,int j,XMVECTOR at,XMVECTOR pole,bool arm){
    auto& first=p.bone[j];auto& mid=p.bone[j+1];auto& end=p.bone[j+2];
    const auto a=Segment(m,p,j,j+1),b=Segment(m,p,j+1,j+2);
    const float upper=Magnitude(a),lower=Magnitude(b);
    const auto delta=at-first.p;
    const float reach=Magnitude(delta);
    if(reach<.00001f){
        mid.p=first.p+a;end.p=mid.p+b;
        return;
    }
    const auto axis=delta/reach;
    const float minReach=std::abs(upper-lower)+.0007f;
    const float maxReach=upper+lower-(arm?.00036f:.00052f);
    const float softness=arm?.0093f:0.f;
    float d=std::clamp(reach,minReach,maxReach);
    if(arm && reach>maxReach-softness){
        d=maxReach-softness*std::exp(-(reach-maxReach+softness)/softness);
    }
    const auto plane=[&](XMVECTOR v){return v-axis*Dot3(axis,v);};
    auto bend=plane(XMVector3Rotate(a,SwingBetween(a+b,axis)));
    pole=plane(pole);
    if(Dot3(pole,pole)<.014f)pole=plane(XMVectorSet(0,-1,0,0));
    const float support=arm?.034f:.042f;
    const auto favour=XMVector3Normalize(pole);
    const float strength=1.f-Rise(Magnitude(bend),.009f,support);
    bend+=favour*(support*strength);
    if(Magnitude(bend)<.00031f)bend=favour;
    if(!arm && Dot3(bend,favour)<0.f)bend=favour;
    bend=XMVector3Normalize(bend);
    const float x=(d*d+upper*upper-lower*lower)/(2.f*d);
    const auto segment=axis*x+bend*std::sqrt(std::max(.0000001f,upper*upper-x*x));
    const auto rot=SwingBetween(a,segment);
    const auto flex=SwingBetween(b,axis*d-segment);
    mid.p=first.p+segment;end.p=first.p+axis*d;
    first.q=XMQuaternionNormalize(XMQuaternionMultiply(first.q,rot));
    mid.q=XMQuaternionNormalize(XMQuaternionMultiply(mid.q,flex));
    if(arm){
        p.bone[j+3].q=XMQuaternionNormalize(XMQuaternionMultiply(p.bone[j+3].q,rot));
        p.bone[j+4].q=XMQuaternionNormalize(XMQuaternionMultiply(p.bone[j+4].q,flex));
    }
}
struct Posture{
    float time=-97.f;
    XMFLOAT3 aim{},lead{};
    XMVECTOR Approach(XMVECTOR target,float response){
        const float now=Total(),dt=now-time;
        time=now;
        if(dt<-.000001f || dt>.14f){
            XMStoreFloat3(&aim,target);lead=aim;
        }else if(dt>0.f){
            const float k=1.f-std::exp(-dt*response);
            XMStoreFloat3(&lead,XMVectorLerp(XMLoadFloat3(&lead),target,k));
            XMStoreFloat3(&aim,XMVectorLerp(XMLoadFloat3(&aim),XMLoadFloat3(&lead),k));
        }
        return XMLoadFloat3(&aim);
    }
};
inline Posture posture[3];
inline void Fit(const Library& m,Pose& p,Id id,std::string_view take){
    const bool moving=take=="TravelWithProp" || take=="RestWithProp";
    const bool scripted=take=="Script" || take=="Watch" ||
              (id>=Rex && (take=="Signal" || take=="Answer" || take=="Breathe"));
    if(!moving && !scripted)return;
    const auto parent=StoryParents(m);
    if(!parent)return;
    const int shoulder[]={m.Joint("upperarm_r"),m.Joint("upperarm_l")};
    const int leg[]={m.Joint("thigh_r"),m.Joint("thigh_l")};
    if(shoulder[0]<1 || shoulder[1]<1 || leg[0]<1 || leg[1]<1)return;
    XMVECTOR hands[2],feet[2];
    float sit=0.f;
    for(int side=0;side<2;++side){
        const int j=leg[side];
        hands[side]=p.bone[shoulder[side]+2].p;
        feet[side]=p.bone[j+2].p;
        if(moving)continue;
        const float span=Span(m,j,j+1)+Span(m,j+1,j+2)-.002f;
        const auto reach=p.bone[1].p+Segment(m,p,1,j)-feet[side];
        const auto level=GroundVector(reach);
        const float high=std::sqrt(std::max(.000001f,span*span-Dot3(level,level)));
        sit=std::max(sit,XMVectorGetY(reach)-high);
    }
    const auto mark=p.bone[4].p;
    if(moving && id<=Lola){
        // First let the ribs take the lateral lean of the performance.
        // A yielding knee keeps a low reach from shortening the spine.
        const auto trunk=Segment(m,p,2,3)+Segment(m,p,3,4);
        const auto pivot=p.bone[1].p+Segment(m,p,1,2);
        const auto current=pivot+trunk;
        const auto offset=posture[int(id)].Approach(mark-current,id==Bell?10.63f:32.73f);
        const auto asked=mark-current;
        const auto goal=current+offset+GroundVector(asked-offset)*(id==Joe?.782f:.083f);
        const auto axis=XMVectorSetY(LimitLength(GroundVector(goal-pivot),id==Joe?.212f:.163f),
                                      std::max(.191f,XMVectorGetY(goal-pivot)));
        const auto orient=BlendRotation(XMQuaternionIdentity(),SwingBetween(trunk,axis),id==Joe?.891f:.79f);
        for(int j=2;j<5;++j)p.bone[j].q=XMQuaternionNormalize(XMQuaternionMultiply(p.bone[j].q,orient));
        const auto rib=pivot+XMVector3Rotate(trunk,orient);
        const float over=XMVectorGetY(rib-goal)-.04f;
        const float need=.5f*(over+std::sqrt(over*over+.0029f));
        sit=std::min(.184f,.873f*need);
    }
    p.bone[1].p-=XMVectorSet(0,std::min(sit,.193f),0,0);
    // The chest follows the pelvis. Temple locks, collar, satchel and coat
    // follow their original parents. Keep the already planted legs intact.
    for(int i=2;i<int(m.joints.size());++i){

        BindPosition(m,p,i,parent[i]);
    }
    for(int side=0;side<2;++side){
        const int a=shoulder[side],h=leg[side];
        const float s=side?-1.f:1.f;
        {
            Fold(m,p,h,feet[side],XMVector3Rotate(XMVectorSet(0,0,1,0),p.bone[h+2].q),false);
            BindPosition(m,p,h+3,h+2);
        }
        // Allow the collarbone to travel when the wrist would lie beyond
        // full extension. The elbow completes the remaining distance.
        const float extent=Span(m,a,a+1)+Span(m,a+1,a+2);
        auto& clav=p.bone[a-1];
        const auto reach=hands[side]-p.bone[a].p;
        const float extra=Magnitude(reach)-extent;
        if(extra>-.101f){
            const auto line=p.bone[a].p-clav.p;
            const auto rot=SwingBetween(line,hands[side]-clav.p);
            const float available=Span(m,a-1,a);
            const float angle=std::acos(std::clamp(std::abs(XMVectorGetW(rot)),0.f,1.f))*2.f;
            const float room=std::min(1.f,.392f/std::max(.001f,angle));
            const float u=std::min(room,(extra+.101f)/std::max(.011f,angle*available));
            const auto lift=BlendRotation(XMQuaternionIdentity(),rot,u*Rise(extra,-.101f,.068f));
            clav.q=XMQuaternionNormalize(XMQuaternionMultiply(clav.q,lift));
            BindPosition(m,p,a,a-1);
        }
        const auto relaxed=XMVector3Rotate(XMVectorSet(.55f*s,-.264f,-.81f,0),p.bone[4].q);
        Fold(m,p,a,hands[side],relaxed,true);
        for(int j=a+3;j<a+20;++j)BindPosition(m,p,j,parent[j]);
    }
}
}
}
