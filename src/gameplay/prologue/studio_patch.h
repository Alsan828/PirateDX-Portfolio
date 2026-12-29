#pragma once
// Adapt a flat performance to the triangles visible below it. The input
// stepper remains in level space. The resulting pose is for rendering only.
namespace Studio {
// Preserve rolling contact on the inclined plane itself. The segment
// under load moves from heel to toe. Track the same sole samples across
// frames even as the ankle pitches and the character turns.
struct GradeMemory{
    std::vector<XMFLOAT4> studs;
    float time=-70.f,previous=0.f;
    XMFLOAT3 offset{};
};
inline GradeMemory banks[2][2];
template<class Height>
inline bool FollowShore(const Library& m,Pose& p,Id id,XMMATRIX& world,Height&& sand,bool crouch,bool carrying){
    if(id>Joe)return false;
    auto& g=pace[id];
    if(g.sole[0].tread.empty() || g.sole[1].tread.empty())return false;
    const float unit=Magnitude(world.r[0]);
    if(unit<.33f || unit>.47f)return false;
    const auto root=world.r[3];
    const float x=XMVectorGetX(root),z=XMVectorGetZ(root);
    // Fade while leaving the pier. Stepping on another platform, jumping
    // and swimming must retain their own vertical motion.
    if(z<360.89f)return false;
    const float y=XMVectorGetY(root),base=sand(x,z);
    const float blend=Rise(z,360.89f,361.67f)*(1.f-Rise(std::abs(y-base),.066f,.133f));
    if(blend<=.00001f)return false;
    const auto sample=[&](XMVECTOR local){
        const auto at=XMVector3TransformCoord(local,world);
        const float floor=sand(XMVectorGetX(at),XMVectorGetZ(at));
        return std::clamp((floor-base)/unit,-.41f,.41f);
    };
    const auto plane=[&](XMVECTOR center,float span){
        const auto a=XMVectorSet(span,0,0,0),b=XMVectorSet(0,0,span,0);
        const float k=blend/(2.f*span);
        const float u=std::clamp(k*(sample(center+a)-sample(center-a)),-.56f,.56f);
        const float v=std::clamp(k*(sample(center+b)-sample(center-b)),-.56f,.56f);
        return SwingBetween(XMVectorSet(0,1,0,0),XMVectorSet(-u,1,-v,0));
    };
    // When the third and fourth supports (knee, index) touch, the whole
    // triangle between the pelvis, knee and reaching finger follows the bank.
    const float kneel=crouch && id==Bell?1.f-Rise(XMVectorGetY(p.bone[1].p),.603f,.884f):0.f;
    if(kneel>.0001f){
        const auto lean=BlendRotation(XMQuaternionIdentity(),plane(XMVectorZero(),.346f),kneel);
        for(size_t j=1;j<m.joints.size();++j){
            if(j==g.sole[0].shoe || j==g.sole[1].shoe || j==g.sole[0].tip || j==g.sole[1].tip)continue;
            Swivel(p.bone[j],lean);
        }
    }
    const auto up=XMVector3Rotate(XMVectorSet(0,1,0,0),plane(XMVectorZero(),.489f));
    const auto fall=GroundVector(up);
    const float slope=Magnitude(fall);
    const float adapt=Rise(slope,.018f,.095f)*Rise(g.speed,.04f,1.36f)*(1.f-kneel);
    const float scale=adapt*.403f;
    const auto shift=fall*scale;
    const float preload=.327f*adapt*slope;
    const auto offset=XMVectorSetY(shift,-preload);
    float settle=0.f;
    XMVECTOR targets[2]{};
    for(int j=0;j<2;++j){
        const auto& leg=g.sole[j];
        auto& ankle=p.bone[leg.shoe];auto& ball=p.bone[leg.tip];
        // Pivot about the bottom of the shoe, not the ankle joint. The
        // original toe break, heel lift and airborne clearance survive intact.
        const auto at=GroundVector(XMVectorLerp(ankle.p,ball.p,.54f))*(1.f-kneel);
        const auto turn=plane(at,.172f+.174f*kneel);
        const auto lift=XMVectorSet(0,sample(at)*blend,0,0);
        targets[j]=at+XMVector3Rotate(ankle.p-at,turn)+lift;
        if(!crouch && z>365.f){
            auto& state=banks[int(id)][j];
            const float dt=Total()-state.time;
            const bool past=dt>.00001f && dt<.088f && state.studs.size()==leg.tread.size();
            const float gap=leg.priorHeight;
            const float grip=past?1.f-Rise(std::max(gap,state.previous),.0103f,.0202f):0.f;
            const float focus=Rise(slope,.012f,.057f)*Rise(z,365.05f,365.966f);
            if(focus>0.f && gap<.062f){
                if(state.studs.size()!=leg.tread.size())state.studs.resize(leg.tread.size());
                XMVECTOR diff=XMVectorZero(),contact=XMVectorZero();
                float weight=0.f,nearWeight=0.f,limit=1e4f,contactHeight=0.f;
                auto pick=XMVectorZero();
                for(size_t i=0;i<leg.tread.size();++i){
                    const auto& item=leg.tread[i];
                    const auto xyz=XMLoadFloat3(&item.point);
                    const auto point=XMVector3Rotate(xyz-at,turn)+at+lift;
                    auto& prior=state.studs[i];
                    const float h=item.point.y-gap;
                    const auto now=XMVector3TransformCoord(point,world);
                    if(std::max(h,prior.w)<limit){
                        limit=std::max(h,prior.w);
                        pick=GroundVector(XMLoadFloat4(&prior)-now);
                    }
                    if(h<.0021f){
                        const float w=1.f-Rise(h,.00043f,.0015f);
                        contact+=point*w;nearWeight+=w;contactHeight+=w*h;
                        const float load=1.f-Rise(std::max(h,prior.w),.00045f,.00137f);
                        diff+=(XMLoadFloat4(&prior)-now)*load;
                        weight+=load;
                    }
                    XMStoreFloat4(&prior,XMVectorSetW(now,h));
                }
                const auto carry=past?XMLoadFloat3(&state.offset)*std::exp(-dt*25.f):XMVectorZero();
                diff=weight>.001f?GroundVector(diff)/weight:pick;
                diff=LimitLength(XMVectorLerp(carry,diff,grip),unit*.038f)*focus;
                XMStoreFloat3(&state.offset,diff);
                for(auto& old:state.studs)XMStoreFloat4(&old,XMLoadFloat4(&old)+diff);
                const float k=1.f/(unit*unit);
                const auto dx=XMVectorSet(Dot3(diff,world.r[0])*k,0.f,Dot3(diff,world.r[2])*k,0.f);
                targets[j]+=dx;
                if(nearWeight>.001f){
                    const auto pt=contact/nearWeight+dx;
                    const float h=sample(pt)*blend-XMVectorGetY(pt)+gap+contactHeight/nearWeight;
                    const float amount=focus*(1.f-Rise(gap,.023f,.062f));
                    targets[j]+=XMVectorSet(0,std::clamp(h,-.012f,.012f)*amount,0,0);
                }
            }else state.offset={};
            state.previous=gap;
            state.time=Total();
        }
        ankle.q=XMQuaternionMultiply(ankle.q,turn);
        ball.q=XMQuaternionMultiply(ball.q,turn);
        const auto hip=p.bone[leg.upper].p+offset;
        const auto span=GroundVector(targets[j]-hip);
        const float reach=leg.femur+leg.shin-.0012f-.0063f*adapt;
        const float safe=std::sqrt(std::max(.000001f,reach*reach-Dot3(span,span)));
        const float needed=XMVectorGetY(hip-targets[j])-safe;
        const float release=Rise(leg.priorHeight,.001f,.012f)*adapt;
        const float gap=.0076f*adapt;
        const float required=.5f*(needed+std::sqrt(needed*needed+gap*gap));
        targets[j]=XMVectorSetY(targets[j],XMVectorGetY(targets[j])+release*required);
        settle=std::max(settle,required*(1.f-release));
    }
    settle=std::min(.251f,settle);
    const float down=blend*(y-base)/unit;
    world.r[3]=XMVectorSetY(root,y-unit*down);
    const auto dy=XMVectorSet(0,1,0,0);
    for(size_t j=1;j<m.joints.size();++j){
        const auto bone=m.joints[j].source;
        if(bone==17 || bone==18 || bone==21 || bone==22)continue;
        // Keep existing hand targets with their object, even on a slope.
        const float k=carrying && bone>=2 && bone<16?(bone==2?.47f:1.f):0.f;
        p.bone[j].p+=offset*(1.f-k)+dy*(k*down-(1.f-k)*settle);
    }
    for(int j=0;j<2;++j){
        auto& leg=g.sole[j];
        const auto prior=leg.goal;
        leg.goal=targets[j];
        leg.Plant(m,p,false);
        leg.goal=prior;
    }
    return true;
}
#ifndef GULLHOOK_OFFLINE
inline void TakeGround(const Library& m,Pose& p,Id id,XMMATRIX& world,std::string_view take){
    if(id>Joe || g_game.mode!=PlayerMode::IslandWalk || Stage()<3 || Stage()>5)return;
    const auto index=g_game.activeWorldIslandIndex;
    if(!IsValidWorldIslandIndex(index))return;
    const auto& island=g_game.islands[index];
    if(!PirateGullhook::IsCove(island))return;
    const bool carrying=take=="RestWithProp" || take=="TravelWithProp";
    if(!carrying && take!="Travel" && take!="Breathe" && take!="Footprints")return;
    if(carrying){
        world=SetFeet(world);
        const auto offset=XMVectorSet(0,.03f/.66f,0,0);
        for(size_t j=0;j<m.joints.size();++j)p.bone[j].p-=offset;
    }
    const float mark=XMVectorGetY(world.r[3]);
    const auto height=[&](float x,float z){
        const auto d=QueryIslandSurfaceDown({x,mark,z},0.f,mark+.48f,IslandSurfaceQueryMask::Walkable,0,false);
        if(d.hit.hit && std::abs(d.hit.position.y-mark)<.47f)
            return d.hit.position.y-kWorldIslandTerrainGroundClearance;
        return IslandWorldHeightAt(island,x,z);
    };
    FollowShore(m,p,id,world,height,take=="Footprints",carrying);
}
#endif
}
