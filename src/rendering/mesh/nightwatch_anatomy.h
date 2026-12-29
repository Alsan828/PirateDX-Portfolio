#pragma once
// Included inside Nightwatch. Axes measured in bind space, before the
// model matrices and the common launch displacement are applied.
namespace Anatomy {
struct Orbit { XMFLOAT3 pivot,hinge,iris,out;float width,depth; };
inline constexpr Orbit sea[]={
    {{0.02177735f,0.39199713f,0.31221965f},{-0.12649594f,-0.26776846f,0.95514336f},{0.02886311f,0.39528615f,0.31583989f},{0.88350080f,0.40738829f,0.23121660f},0.01371623f,0.01035301f},
    {{0.03063644f,0.38080764f,0.29739048f},{0.21152260f,-0.15688438f,0.96469968f},{0.03573796f,0.38124246f,0.29751849f},{0.97618969f,0.08246905f,-0.20063039f},0.00924724f,0.00612331f},
    {{-0.00917838f,0.38339638f,0.34385738f},{0.44178829f,-0.39516179f,0.80540068f},{-0.01380209f,0.38522980f,0.34921566f},{-0.76281348f,0.30703733f,0.56907264f},0.01262652f,0.00876023f},
    {{-0.03034931f,0.37554333f,0.32431353f},{0.54008290f,-0.17816708f,0.82253690f},{-0.03344309f,0.37586760f,0.32767347f},{-0.82620101f,0.07393303f,0.55850318f},0.00843599f,0.00546851f}
};
inline constexpr Orbit air[]={
    {{0.01372340f,0.06268493f,0.29715034f},{-0.24231494f,-0.35963095f,0.90108215f},{0.01830726f,0.06182652f,0.29961785f},{0.97004316f,-0.10638026f,0.21840219f},0.01157211f,0.00622949f},
    {{-0.01372340f,0.06268493f,0.29715034f},{0.24231494f,-0.35963095f,0.90108215f},{-0.01830726f,0.06182652f,0.29961785f},{-0.97004316f,-0.10638026f,0.21840219f},0.01157211f,0.00622949f}
};
inline float S(float u,float a,float b){
    float t=std::clamp((u-a)/(b-a),0.f,1.f);
    return t*t*(3.f-2.f*t);
}
inline XMMATRIX Rigid(const Motor& m){
    auto t=XMMatrixRotationQuaternion(m.r);
    t.r[3]=XMVectorSetW(2.f*XMQuaternionMultiply(XMQuaternionConjugate(m.r),m.d),1.f);
    return t;
}
inline XMMATRIX Pivot(const XMFLOAT3& o,const XMMATRIX& m){
    return XMMatrixTranslation(-o.x,-o.y,-o.z)*m*XMMatrixTranslation(o.x,o.y,o.z);
}
inline float Aperture(bool sky,unsigned i,float clock){
    const bool satellite=!sky && (i&1);
    const float offset=satellite?.25f:(i==0?.059f:0.f);
    if(!sky && PiratePrologue::Introducing()){
        const float t=PiratePrologue::Crest()-offset;
        // Lid catches for an instant before the nictitating fold clears.
        return .12f*S(t,3.865f,4.019f)+.79f*S(t,4.051f,4.468f)+.09f*S(t,4.415f,4.875f)
            -.16f*(S(t,5.914f,6.33f)-S(t,6.33f,7.08f));
    }
    const float u=std::fmod(std::max(0.f,clock-offset)+(sky?2.48f:1.23f),sky?7.61f:10.15f);
    return 1.f-.94f*(S(u,.03f,.18f)-S(u,.207f,.497f))-.051f*(1.f+std::sin(clock*1.67f));
}
inline void Watch(std::array<Motor,SkyMotorCount>& motors,bool sky,float clock){
    const auto skull=Rigid(motors[sky?1:6]);
    for(unsigned i=0;i<(sky?2u:4u);++i){
        const auto& socket=sky?air[i]:sea[i];
        const float sign=socket.pivot.x<0?-1.f:1.f;
        const auto hinge=XMLoadFloat3(&socket.hinge);
        const float open=std::clamp(Aperture(sky,i,clock),0.f,1.f);
        auto lid=[&](float angle){
            return Pivot(socket.pivot,XMMatrixRotationAxis(hinge,sign*open*angle))*skull;
        };
        motors[48+2*i].Set(lid(.766f));
        motors[49+2*i].Set(lid(-.512f));
        const float refocus=(!sky&&PiratePrologue::Introducing())?
            S(PiratePrologue::Crest(),4.213f,4.475f)-S(PiratePrologue::Crest(),5.164f,6.7f):0.f;
        const auto slide=XMMatrixRotationAxis(hinge,sign*open*(-.089f*refocus+.025f*std::sin(clock*1.71f)))*
            XMMatrixRotationAxis(XMVector3Cross(hinge,XMLoadFloat3(&socket.out)),
                open*(.117f*refocus+.064f*std::sin(clock*.777f)));
        motors[56+i].Set(Pivot(socket.pivot,slide)*skull);
    }
}
} // Anatomy
