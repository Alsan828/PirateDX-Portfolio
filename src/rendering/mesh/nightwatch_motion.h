#pragma once
#include "nightwatch_asset.h"
namespace PiratePrologue::Passage { inline DirectX::XMMATRIX LiftAlignment(); }
namespace Nightwatch {
inline void Submit(RenderMesh mesh,const XMMATRIX& world,float scale,bool creature=false){
    Object obj;obj.mesh=std::move(mesh);obj.scale={scale,scale,scale};
    SetObjectWorldOverride(obj,world);
    if(creature)obj.graphicsGroup=PirateGraphics::RenderGroup::Actors;
    g_dynamicObjects.push_back(std::move(obj));
}
// Skin in actor space. All passes share a single coherent pose (including
// reflections and the shadow caster). Never overwrite a prior animal's stream.
struct Motor {
    XMVECTOR r,d;
    void Set(XMMATRIX m){
        r=XMQuaternionNormalize(XMQuaternionRotationMatrix(m));
        d=XMQuaternionMultiply(r,XMVectorSetW(m.r[3],0))*.5f;
    }
};
#include "nightwatch_fins.h"
#include "nightwatch_anatomy.h"
#include "nightwatch_reaction.h"
#include "nightwatch_breath.h"
inline bool Form(Asset id,const XMFLOAT4X4* world,const XMFLOAT3* bind,
                 unsigned joints,float scale,const XMFLOAT4X4* skyJaw=nullptr,const FlightPulse* pulse=nullptr,bool owned=false,const Gesture::Spine* spine=nullptr){
    if(!Enabled())return false;
    auto& model=Load(id);if(model.batches.empty())return false;
    const auto actor=XMLoadFloat4x4(world);
    const auto toBody=XMMatrixInverse(nullptr,actor);
    std::array<Motor,SkyMotorCount> motors{};
    if(id==Asset::Sky && (!skyJaw || !pulse || joints!=9))return false;
    for(unsigned i=0;i<joints+(skyJaw?1u:0u);++i){
        const auto& b=bind[i==joints?1:i];
        auto m=XMMatrixTranslation(-b.x,-b.y,-b.z);
        if(!skyJaw){
            // Tripo bind is a full roar with the outer flipper swept forward.
            // Supply a relaxed jaw and sweep at rest underneath the live rig.
            if(i==7)m=m*XMMatrixRotationX(-.49f);
            if(i==1){
                const XMFLOAT3 p{-.094f,.085f,.166f};
                m=XMMatrixTranslation(-p.x,-p.y,-p.z)*XMMatrixRotationY(-1.92f)*
                  XMMatrixTranslation(p.x-b.x,p.y-b.y,p.z-b.z);
            }
        }
        motors[i].Set(m*XMLoadFloat4x4(i==joints?skyJaw:world+i)*toBody);
    }
    if(pulse && skyJaw)ArticulateFins(motors,*pulse,world,bind,toBody);
    const float lifeTime=PiratePrologue::Active()?PiratePrologue::Total():(pulse?pulse->clock:float(g_game.timeSeconds));
    Anatomy::Watch(motors,skyJaw!=nullptr,lifeTime);
    Anatomy::Breathe(motors,pulse,spine,owned,lifeTime);
    FlowBlock block{};
    block.kind=skyJaw?1u:0u;
    static_assert(sizeof(block.motors)==sizeof(motors));
    std::memcpy(block.motors,motors.data(),sizeof(block.motors));
    if(owned)Reaction::Bake(skyJaw!=nullptr,block);
    const auto displayed=id==Asset::Sky?actor*PiratePrologue::Passage::LiftAlignment():actor;
    for(auto& b:model.batches){
        auto& frame=Acquire(b);
        const auto solve=[&](Vertex* vertices,AuthoredNormalTangent* normals){
            for(size_t i=0;i<b.points.size();++i){
                const auto& p=b.points[i];const auto& link=b.links[i];
                auto a=motors[link.id[0]];
                if(link.weight[0]!=255){
                    XMVECTOR r=a.r*float(link.weight[0]),d=a.d*float(link.weight[0]);
                    for(int j=1;j<4 && link.weight[j];++j){
                        auto& l=motors[link.id[j]];
                        const float w=float(link.weight[j])*(XMVectorGetX(XMVector4Dot(l.r,a.r))<0?-1.f:1.f);
                        r+=l.r*w;d+=l.d*w;
                    }
                    const auto inv=XMVector4ReciprocalLength(r);
                    a={r*inv,d*inv};
                }
                const auto rot=a.r;
                auto pos=XMLoadFloat3(&p.p),norm=XMLoadFloat3(&p.n),tan=XMLoadFloat4(&p.t);
                Reaction::Push(block,pos,norm,tan);
                const auto xyz=XMVector3Rotate(pos,rot)+
                    2.f*XMQuaternionMultiply(XMQuaternionConjugate(rot),a.d);
                Vertex v{{},{1,1,1,1},p.uv,{0,skyJaw?-33.f:-32.f}};
                XMStoreFloat3(&v.position,xyz);
                AuthoredNormalTangent basis;
                XMStoreFloat3(&basis.normal,XMVector3Rotate(norm,rot));
                XMStoreFloat4(&basis.tangent,XMVector3Rotate(tan,rot));
                basis.tangent.w=p.t.w;vertices[i]=v;normals[i]=basis;
            }
        };
        if(frame.moving[0]){
            RunStream(b,frame,block);
            CompareFlow(b,frame,1u,solve);
        }else{
            Discard<Vertex> vertices(frame.mesh.vertexBuffer.Get());
            Discard<AuthoredNormalTangent> normals(frame.surface->normalTangentBuffer.Get());
            solve(vertices.dest,normals.dest);
        }
        Submit(frame.mesh,displayed,scale,true);
    }
    return true;
}
inline RenderMesh Fly(Batch& b,float time,float wind,float wear,bool home,float phaseOffset){
    auto& f=Acquire(b);
    const bool flag=b.kind==Material::Flag;
    const float phase=time*(flag?5.2f:1.43f)+phaseOffset;
    const float load=(flag?.27f:.112f)*(.65f+.65f*wind);
    const auto solve=[&](Vertex* dest,AuthoredNormalTangent*){
        for(size_t i=0;i<b.points.size();++i){
            const auto& p=b.points[i];auto position=p.p;
            const auto& link=b.links[i];
            const float u=link.id[3]/255.f,y=link.id[2]/255.f;
            const float ripple=std::sin(phase+position.y*.91f+position.x*.57f-position.z*.7f);
            const float flex=(link.id[0]/255.f)*load;
            const float flutter=std::sin(phase*1.57f+position.y*2.7f+position.z*2.f);
            if(flag||link.id[1])position.x+=flex*(ripple+.29f*flutter);
            else position.z+=flex*(ripple+.29f*flutter);
            position.y+=flex*(flag?.48f:.13f)*flutter;
            const float loose=4.f*u*(1.f-u)*(1.f-y);
            const float strain=wear*loose;
            position.y-=.12f*strain;
            // The damage field is stable in sheet space. Holes use interpolated
            // vertex alpha so that their shape also reaches the sun shadow pass.
            float coverage=1.f;
            const float tear=link.weight[0]/255.f;
            if(wear>0.f && b.kind==Material::Sail){
                coverage=std::clamp(.505f+(tear-wear)*5.7f,0.f,1.f);
                const float flap=std::max(0.f,1.f-std::abs(wear-tear)*7.f)*wear;
                position.y+=.043f*flap*flutter;
                if(link.id[1])position.x+=.092f*flap*flutter;
                else position.z+=.092f*flap*flutter;
            }
            const float soot=1.f-.34f*strain-.26f*(1.f-coverage);
            dest[i]={position,{soot,flag?.5f:1.f,home?2.f:1.f,coverage},p.uv,{0,-30.f-wear}};
        }
    };
    if(f.moving[0]){
        FlowBlock block{};
        block.kind=flag?3u:b.kind==Material::Sail?2u:4u;
        block.home=home?1u:0u;
        block.weather={phase,load,wear,0.f};
        RunStream(b,f,block);
        CompareFlow(b,f,wear>.5f?4u:wear>.0f?2u:1u,solve);
    }else{
        Discard<Vertex> vb(f.mesh.vertexBuffer.Get());
        solve(vb.dest,nullptr);
    }
    return f.mesh;
}
inline bool Ship(Asset id,const XMMATRIX& hull,int ownerIndex,float seed){
    if(!Enabled()||!(PiratePrologue::Active()||Tidebreak::Active()))return false;
    auto& mdl=Load(id);if(mdl.batches.empty())return false;
    const auto tm=g_game.timeSeconds;
    const float gust=std::clamp(g_game.windGust,0.f,1.f);
    const bool home=Tidebreak::Active() && ownerIndex==0;
    const float wear=Tidebreak::Running()?std::clamp((Tidebreak::duel.wear[std::clamp(ownerIndex,0,2)].impacts-2)*
        (Tidebreak::InStory()?.086f:.039f),0.f,.89f):0.f;
    for(auto& batch:mdl.batches){
        XMMATRIX mat=hull;
        if(batch.kind==Material::Wheel){
            const float turn=.075f*std::sin(tm*1.82f)+g_game.shipRudder*.41f;
            mat=XMMatrixTranslation(0,-4.24f,4.48f)*XMMatrixRotationZ(turn)*
                XMMatrixTranslation(0,4.24f,-4.48f)*hull;
        }
        auto mesh=Canvas(batch.kind)?Fly(batch,tm+seed,gust,wear,home,seed):batch.base;
        Submit(std::move(mesh),mat,kFixedShipAssetScale);
    }
    return true;
}
}
