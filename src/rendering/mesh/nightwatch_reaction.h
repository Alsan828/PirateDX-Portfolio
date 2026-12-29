#pragma once
// Included inside Nightwatch. Four concurrent local contacts share the
// skinning pass. The slower mass response rings out after its source fades.
namespace Reaction {
struct Lobe {
    XMFLOAT3 p{},d{};
    float started=-200.f,energy=0;
    std::uint64_t generation=0;
};
struct Ring {
    std::array<Lobe,8> notes{};
    unsigned cursor=0;
};
inline Ring sea{},air{};
inline float Now(){return PiratePrologue::Active()?PiratePrologue::Total():float(g_game.timeSeconds);}
inline void Touch(bool sky,const PiratePlayerColossusContact::Contact& hit,
                  const XMFLOAT3& bind,const XMFLOAT4X4& pivot,float impulse){
    if(!Enabled())return;
    Ring& rack=sky?air:sea;
    Lobe& l=rack.notes[rack.cursor++%rack.notes.size()];
    l.started=Now();l.energy=std::clamp(impulse*.039f,.56f,1.21f);
    l.generation=hit.generation;
    auto inv=XMMatrixInverse(nullptr,XMLoadFloat4x4(&pivot));
    auto local=XMLoadFloat3(&hit.localPoint)+XMLoadFloat3(&bind);
    // The contact hull is intentionally coarse. Project onto the nearest
    // point of the loaded skin before applying a small local displacement.
    auto best=local;
    float error=.18f*.18f;
    const auto& chart=assets[unsigned(sky?Asset::Sky:Asset::Leviathan)].batches;
    if(!chart.empty())for(const auto& v:chart.front().points){
        const auto q=XMLoadFloat3(&v.p);
        const float d2=XMVectorGetX(XMVector3LengthSq(q-local));
        if(d2<error){error=d2;best=q;}
    }
    XMStoreFloat3(&l.p,best);
    XMStoreFloat3(&l.d,-XMVector3Normalize(XMVector3TransformNormal(XMLoadFloat3(&hit.normal),inv)));
    if(PiratePrologue::Review()){
        char line[226]{};
        std::snprintf(line,sizeof(line),"t=%.3f sky=%d piece=%d point=(%.4f %.4f %.4f) inside=(%.3f %.3f %.3f) pulse=%.3f",
            l.started,int(sky),hit.part,l.p.x,l.p.y,l.p.z,l.d.x,l.d.y,l.d.z,l.energy);
        WriteRuntimeDiagnostic("undertow_impact",line);
    }
}
inline bool Live(bool sky){
    using namespace PiratePlayerColossusContact;
    return CurrentForm()==(sky?Form::SkyRavager:Form::Leviathan);
}
inline XMFLOAT3 Whole(bool sky,float behind=0.f){
    XMFLOAT3 response{};
    if(!Live(sky))return response;
    const auto generation=PiratePlayerColossusContact::Generation();
    for(const auto& l:(sky?air:sea).notes){
        if(!l.generation || l.generation!=generation)continue;
        const float a=Now()-l.started-.099f-behind;
        if(a<=0.f||a>1.725f)continue;
        const float k=l.energy*std::exp(-3.21f*a)*std::sin(8.83f*a)*1.74f*
            (1.f-Anatomy::S(a,1.36f,1.7f));
        response.x+=k*(l.d.x*.73f-l.p.x*2.16f);
        response.y+=k*(l.d.y-.88f*l.p.y);
        response.z+=k*(l.d.z*.79f-1.18f*l.p.z);
    }
    return {std::tanh(response.x),std::tanh(response.y),std::tanh(response.z)};
}
inline void Bake(bool sky,FlowBlock& block){
    if(!Live(sky))return;
    const Ring& rack=sky?air:sea;
    const auto generation=PiratePlayerColossusContact::Generation();
    unsigned h=0;
    for(unsigned i=0;i<rack.notes.size() && h<4;i++){
        const auto& l=rack.notes[(rack.cursor+7u-i)%rack.notes.size()];
        if(!l.generation || l.generation!=generation)continue;
        const float a=Now()-l.started;
        if(a<0.f||a>.64f)continue;
        const float r=(sky?.036f:.048f)+std::min(a,.34f)*.163f;
        const float depth=l.energy*(sky?.0079f:.0114f)*std::exp(-7.62f*a)*
            std::sin(27.4f*a+.13f)*(1.f-Anatomy::S(a,.44f,.639f));
        block.motors[(92+h)*2]={l.p.x,l.p.y,l.p.z,1.f/(r*r)};
        block.motors[(92+h)*2+1]={l.d.x*depth,l.d.y*depth,l.d.z*depth,a};
        ++h;
    }
    block.weather.x=float(h);
}
inline void Push(const FlowBlock& block,XMVECTOR& p,XMVECTOR& n,XMVECTOR& u){
    if(block.weather.x<1.f)return;
    for(int i=0;i<int(block.weather.x);++i){
        const auto& source=block.motors[(92+i)*2];
        const auto q=p-XMVectorSetW(XMLoadFloat4(&source),0);
        const auto d=XMVectorSetW(XMLoadFloat4(block.motors+(92+i)*2+1),0);
        const float f=std::clamp(1.f-XMVectorGetX(XMVector3LengthSq(q))*source.w,0.f,1.f);
        const auto g=q*(-6.f*source.w*f*f);
        p+=d*(f*f*f);
        u+=d*XMVectorGetX(XMVector3Dot(g,u));
        n-=g*(XMVectorGetX(XMVector3Dot(n,d))/std::max(.4f,1.f+XMVectorGetX(XMVector3Dot(g,d))));
    }
    n=XMVector3Normalize(n);u=XMVector3Normalize(u);
}
} // Reaction
