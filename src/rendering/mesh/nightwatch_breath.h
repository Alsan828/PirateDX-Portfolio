#pragma once
// In Nightwatch. The respiratory cycle and the delay between cartilage,
// soft tissue and the thin crests are evaluated in the creature's space.
namespace Anatomy {
struct Valve {XMFLOAT3 pin,axis,towards;};
inline constexpr Valve opercula[2][6]={
    {
        {{-0.06953900f,0.30791940f,0.24342420f},{-0.35818840f,-0.44555640f,-0.82047582f},{-0.86000000f,-0.86224394f,0.38164896f}},
        {{-0.06759195f,0.29171940f,0.24375420f},{-0.45975767f,-0.46758331f,-0.75497598f},{-0.86000000f,-0.83663986f,0.37031600f}},
        {{-0.06496376f,0.27551940f,0.24408420f},{-0.80459893f,-0.34714945f,-0.48177569f},{-0.86000000f,-0.83136799f,0.36798255f}},
        {{0.02389852f,0.30791940f,0.22242420f},{-0.03370853f,0.47694909f,0.87828430f},{0.86000000f,-0.91380594f,0.40447148f}},
        {{0.02414434f,0.29171940f,0.22275420f},{-0.12102459f,0.52266118f,0.84390659f},{0.86000000f,-0.90997680f,0.40277661f}},
        {{0.02405073f,0.27551940f,0.22308420f},{-0.16938873f,0.57615724f,0.79959383f},{0.86000000f,-0.91329660f,0.40424604f}}
    },
    {
        {{-0.02599970f,-0.02788380f,0.13975930f},{0.49514321f,-0.57947154f,0.64733758f},{-0.86000000f,0.71752476f,0.69462503f}},
        {{-0.02572109f,-0.01408380f,0.15295930f},{0.22856556f,-0.64931479f,0.72536066f},{-0.86000000f,0.71736098f,0.69446648f}},
        {{-0.02470564f,-0.00028380f,0.16615930f},{0.18684817f,-0.65522433f,0.73196232f},{-0.86000000f,0.68021089f,0.65850203f}},
        {{0.02590170f,-0.02788380f,0.13975930f},{0.49843687f,0.57821405f,-0.64593281f},{0.86000000f,0.71390914f,0.69112480f}},
        {{0.02576052f,-0.01408380f,0.15295930f},{0.22690053f,0.64957452f,-0.72565081f},{0.86000000f,0.71793513f,0.69502231f}},
        {{0.02458330f,-0.00028380f,0.16615930f},{0.18910326f,0.65493647f,-0.73164074f},{0.86000000f,0.67400364f,0.65249289f}}
    }
};
inline XMMATRIX Between(const XMMATRIX& a,const XMMATRIX& b,float ratio,const XMFLOAT3& axis){
    const auto first=XMQuaternionNormalize(XMQuaternionRotationMatrix(a));
    const auto last=XMQuaternionNormalize(XMQuaternionRotationMatrix(b));
    auto m=XMMatrixRotationQuaternion(XMQuaternionSlerp(first,last,ratio));
    const auto p=XMLoadFloat3(&axis);
    const auto centre=XMVectorLerp(XMVector3TransformCoord(p,a),XMVector3TransformCoord(p,b),ratio);
    m.r[3]=XMVectorSetW(centre-XMVector3TransformNormal(p,m),1.f);
    return m;
}
inline float Lung(bool wing,float time,float delay=0.f){
    const float t=time-delay;
    const float f=t*(wing?1.763f:1.372f)+.171f*std::sin(t*.647f);
    const float breath=.5f+.472f*std::sin(f-.296f*std::cos(f))+.047f*std::sin(2.f*f+.33f);
    if(wing || !PiratePrologue::Witness::part())return std::clamp(breath,0.f,1.f);
    const float age=PiratePrologue::Crest()-delay;
    const float expand=S(age,2.31f,3.85f)-S(age,4.04f,6.12f);
    const float held=S(age,.83f,2.382f)-S(age,5.893f,7.564f);
    return std::clamp(breath+(expand-breath)*held,0.f,1.f);
}
inline void Breathe(std::array<Motor,SkyMotorCount>& motors,const FlightPulse* wing,
        const Gesture::Spine* trail,bool owned,float time){
    const bool sky=wing!=nullptr;
    const Gesture::Spine neutral{};
    const auto& spine=trail?*trail:neutral;
    const auto skull=Rigid(motors[sky?1:6]);
    const auto chest=Rigid(motors[0]);
    const auto windpipe=sky?Rigid(motors[33]):Between(chest,skull,.311f,{-.021f,.24f,.196f});
    const auto shock=owned?Reaction::Whole(sky,.058f):XMFLOAT3{};
    const auto wave=owned?Reaction::Whole(sky,.238f):XMFLOAT3{};
    const float charge=PiratePrologue::Witness::part() && !sky?
        S(PiratePrologue::Crest(),1.83f,2.36f)-S(PiratePrologue::Crest(),5.061f,6.164f):0.f;
    const float fill=Lung(sky,time)-.398f;
    const float sheath=Lung(sky,time,.125f)-.398f;
    const float reaction=spine.neck.at-spine.ribs.at;
    const float bend=.139f*reaction+.089f*spine.neck.at;
    const float twist=.101f*(spine.shoulder.at-spine.ribs.at)+.062f*spine.shoulder.at;
    const float loose=std::clamp((spine.shoulder.at-spine.eye.at)+.421f*spine.tip.at,-1.6f,1.6f);
    const float strength=(sky?.88f:1.f+.78f*charge);
    const float still=sky?wing->phase:time*1.529f;
    for(unsigned i=0;i<2;i++){
        const float side=i?1.f:-1.f;
        const float follow=std::sin(still-1.564f+.381f*side);
        // The head carries the front rim, the neck takes the rear edge.
        const auto hinge=sky?Between(windpipe,skull,.137f,{0.f,-.011f,.158f}):
            Between(chest,skull,.731f,{-.023f,.286f,.239f});
        auto bellows=XMMatrixTranslation(side*.0038f*fill,.0023f*fill,.0021f*fill)*hinge;
        motors[34+i].Set(bellows);
        for(unsigned j=0;j<3;j++){
            const unsigned slot=3*i+j;
            const auto& aperture=opercula[sky?1:0][slot];
            const float delay=.097f+.126f*j+.044f*i;
            const float open=std::clamp(.08f+.881f*Lung(sky,time,delay)+.055f*follow+.176f*std::abs(shock.x),0.f,1.f);
            const float soft=Lung(sky,time,delay+.123f);
            const auto& d=aperture.towards;
            const auto rot=XMMatrixRotationAxis(XMLoadFloat3(&aperture.axis),open*(sky?.677f:.801f));
            const float height=sky?.00217f:.00283f;
            // Hinged, polished lip lifts. The flexible filaments lag by
            // another eighth second and are exposed through the parting.
            motors[36+slot].Set(Pivot(aperture.pin,rot)*XMMatrixTranslation(
                side*height*.313f*open,-d.y*height*open,-d.z*height*open)*bellows);
            motors[42+slot].Set(XMMatrixTranslation(side*.00118f*soft,d.y*height*soft,d.z*height*soft)*bellows);
        }
        if(sky){
            const float beat=std::sin(wing->cycle-.32f);
            const float rise=(.0056f*fill-.0021f*beat);
            const XMFLOAT3 arm{side*.035f,-.018f,.046f};
            motors[80+i].Set(Pivot(arm,XMMatrixRotationRollPitchYaw(.036f*beat,twist,
                .062f*side*beat+.044f*loose))*chest);
            motors[82+i].Set(XMMatrixTranslation(side*rise,.0043f*fill-.0056f*beat,0)*chest);
            motors[84+i].Set(XMMatrixTranslation(side*.0048f*sheath,-.0057f*sheath,.0016f*sheath)*windpipe);
            const float flex=.078f*follow+.136f*loose+.172f*wave.x;
            // Leading enamel holds its silhouette while the trailing red
            // fins retain momentum from the previous bank.
            for(unsigned j=0;j<2;++j){
                const XMFLOAT3 joint{side*.024f,.057f+.022f*j,.204f};
                const auto r=XMMatrixRotationRollPitchYaw(.114f*std::sin(still-1.43f*j-.57f)+.078f*wave.z,
                    flex+side*.108f*std::sin(still-1.18f*j-1.14f),side*.068f*beat);
                motors[86+i+2*j].Set(Pivot(joint,r)*Between(windpipe,skull,.73f+.21f*j,joint));
            }
        }else{
            const XMFLOAT3 throat{-.021f,.205f,.181f},arm{side*.079f,.117f,.081f};
            const float stretch=strength*fill,after=strength*sheath;
            motors[8+i].Set(Pivot(throat,XMMatrixRotationRollPitchYaw(.018f*after,bend,-.035f*reaction))*
                XMMatrixTranslation(side*.0064f*stretch,.0051f*stretch,.0068f*stretch)*windpipe);
            motors[10+i].Set(Pivot(arm,XMMatrixRotationRollPitchYaw(.022f*fill,twist,.042f*side*sheath))*
                XMMatrixTranslation(side*.0042f*after,.0036f*after,.0036f*stretch)*chest);
            motors[12+i].Set(XMMatrixTranslation(side*.0132f*stretch,.0061f*stretch,.0112f*stretch)*chest);
            motors[14+i].Set(XMMatrixTranslation(side*.0082f*after,-.0034f*after,.0094f*after)*chest);
            for(unsigned j=0;j<3;j++){
                const float u=float(j)*.5f;
                const XMFLOAT3 axis{side*.037f,.36f-.108f*u,.193f-.039f*u};
                const float ripple=std::sin(still-1.489f*u+.24f*side);
                const auto r=XMMatrixRotationRollPitchYaw(.073f*ripple+.15f*wave.z-.087f*after,
                    .147f*loose+.197f*wave.x+side*.083f*std::sin(still-.865f-u),
                    side*(.121f*ripple+.157f*wave.y));
                motors[16+i+2*j].Set(Pivot(axis,r)*Between(chest,skull,.936f-.79f*u,axis));
            }
            const auto fin=Rigid(motors[1+i]);
            const auto r=XMMatrixRotationRollPitchYaw(.095f*follow,.128f*wave.x+.073f*loose,
                side*(.107f*std::sin(still-1.743f)+.154f*wave.z));
            motors[22+i].Set(Pivot({side*.182f,.004f,.113f},r)*fin);
        }
    }
}
} // Anatomy
