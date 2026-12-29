#pragma once
// In GullhookArt::Studio. Keep a bounded time history on the posed surface.
// Emitters detach from the actor at birth. A dependent trail must not move in
// lockstep with either the head or the camera when the actor tumbles.
namespace AirPocket {
using P=XMFLOAT3;
enum Source { Lips,Chest,Hip,PalmR,PalmL,HeelR,HeelL,CuffR,CuffL,Cap,Points };
struct Trace {
    P v[Points]{};
    float t=-100.f;
};
inline P mix(P a,P b,float k){
    return {a.x+(b.x-a.x)*k,a.y+(b.y-a.y)*k,a.z+(b.z-a.z)*k};
}
struct Tape {
    static constexpr int capacity=320;
    Trace fixed[capacity],recent;
    int tick=0;
    void push(Trace a){
        const float prev=recent.t,rate=60.f;
        const int end=int(a.t*rate+.00001f);
        if(prev<0.f || a.t<prev-.0002f || a.t-prev>.8f){
            for(auto& sample:fixed)sample.t=-100.f;
            fixed[end%capacity]=a;recent=a;tick=end+1;
            return;
        }
        while(tick<=end){
            auto& out=fixed[tick%capacity];
            out.t=float(tick)/rate;
            const float f=Clamp01((out.t-prev)/std::max(a.t-prev,.000001f));
            for(int j=0;j<Points;++j)out.v[j]=mix(recent.v[j],a.v[j],f);
            ++tick;
        }
        recent=a;
    }
    bool get(float t,int source,P& p)const{
        if(t<0.f || recent.t<0.f || t<recent.t-5.21f)return false;
        const int i=int(t*60.f);
        const auto& a=fixed[i%capacity];
        if(t>=recent.t){p=recent.v[source];return true;}
        if(a.t<0 || std::abs(a.t-t)>.034f)return false;
        const auto& b=i+1>=tick?recent:fixed[(i+1)%capacity];
        p=mix(a.v[source],b.v[source],Clamp01((t-a.t)/std::max(.000001f,b.t-a.t)));
        return true;
    }
};
inline Tape track[3];
inline void Remember(Id id,float t,const Pose& p,const Library& m,XMMATRIX world){
    if(id>Lola)return;
    Trace q;q.t=t;
    auto at=[&](int key,const char* name,float x=0.f,float y=0.f,float z=0.f){
        const int j=m.Joint(name);
        if(j<0 || size_t(j)>=m.joints.size())return;
        const auto& b=p.bone[j];
        XMStoreFloat3(q.v+key,XMVector3TransformCoord(b.p+XMVector3Rotate(XMVectorSet(x,y,z,0.f),b.q),world));
    };
    at(Lips,"head",0,-.041f,.098f);
    at(Chest,"spine_03",0,.055f,.084f);
    at(Hip,"pelvis");
    at(PalmR,"hand_r");at(PalmL,"hand_l");
    at(HeelR,"foot_r");at(HeelL,"foot_l");
    at(CuffR,"lowerarm_r");at(CuffL,"lowerarm_l");
    at(Cap,"head",0,.108f,-.025f);
    track[id].push(q);
}
}
